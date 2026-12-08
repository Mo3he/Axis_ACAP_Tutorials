#include "classifier.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <syslog.h>
#include <unistd.h>
#include <utility>

static constexpr const char* MODEL_PATH  = "model/classify.tflite";
static constexpr const char* LABELS_PATH = "model/classify-labels.txt";
static constexpr size_t TOP_N            = 3;
static constexpr int STEADY_SECONDS      = 2;

// Best first. The first device the camera has is used.
static constexpr const char* PREFERRED_DEVICES[] = {
    "a9-dlpu-tflite",       // ARTPEC-9 deep learning processing unit
    "axis-a8-dlpu-tflite",  // ARTPEC-8 deep learning processing unit
    "cpu-tflite",           // any camera, slow fallback
};

// Throws "what: larod's message", and frees larod's error.
[[noreturn]] static void fail(const std::string& what, larodError*& error) {
    std::string message = what + ": " + (error ? error->msg : "unknown error");
    larodClearError(&error);
    throw std::runtime_error(message);
}

static std::vector<std::string> load_labels(const char* path) {
    gchar* text = nullptr;
    if (!g_file_get_contents(path, &text, nullptr, nullptr)) {
        throw std::runtime_error(std::string("Could not read ") + path);
    }
    gchar** lines = g_strsplit(g_strchomp(text), "\n", -1);
    std::vector<std::string> labels(lines, lines + g_strv_length(lines));
    g_strfreev(lines);
    g_free(text);
    return labels;
}

// Map a tensor's memory into this process, so it can be read or written
// directly.
static void* map_tensor(larodTensor* tensor, int prot, size_t& size) {
    larodError* error = nullptr;
    int fd            = larodGetTensorFd(tensor, &error);
    if (fd == LAROD_INVALID_FD) {
        fail("Could not get the tensor's file descriptor", error);
    }
    if (!larodGetTensorFdSize(tensor, &size, &error)) {
        fail("Could not get the tensor's size", error);
    }
    void* data = mmap(nullptr, size, prot, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) {
        throw std::runtime_error(std::string("Could not map a tensor: ") + std::strerror(errno));
    }
    return data;
}

// Lesson 2's nv12_to_rgb(), the standard BT.601 formulas in whole numbers,
// on the middle square of the frame. The lesson asked VDO for a square
// picture, which the camera crops from the middle of its view; here every
// part shares one 640x360 stream, so the crop is done here. Each pixel of the
// model's picture takes the nearest pixel of the square, which scales it
// down at the same time.
static void nv12_to_rgb(const Frame& frame, uint8_t* rgb, unsigned width, unsigned height, size_t rgb_pitch) {
    int side                = std::min(frame.width, frame.height);
    int left                = ((frame.width - side) / 2) & ~1;
    int top                 = ((frame.height - side) / 2) & ~1;
    const uint8_t* uv_plane = frame.data + static_cast<size_t>(frame.pitch) * frame.height;
    for (unsigned y = 0; y < height; y++) {
        int fy                = top + static_cast<int>(y * side / height);
        const uint8_t* y_row  = frame.data + static_cast<size_t>(fy) * frame.pitch;
        const uint8_t* uv_row = uv_plane + static_cast<size_t>(fy / 2) * frame.pitch;
        uint8_t* out          = rgb + y * rgb_pitch;
        for (unsigned x = 0; x < width; x++) {
            int fx = left + static_cast<int>(x * side / width);
            int c  = y_row[fx] - 16;
            int d  = uv_row[fx & ~1] - 128;
            int e  = uv_row[fx | 1] - 128;
            int r  = (298 * c + 409 * e + 128) >> 8;
            int g  = (298 * c - 100 * d - 208 * e + 128) >> 8;
            int b  = (298 * c + 516 * d + 128) >> 8;
            out[3 * x]     = static_cast<uint8_t>(std::clamp(r, 0, 255));
            out[3 * x + 1] = static_cast<uint8_t>(std::clamp(g, 0, 255));
            out[3 * x + 2] = static_cast<uint8_t>(std::clamp(b, 0, 255));
        }
    }
}

// "dining table, board" is one class with two names: either one counts.
static bool is_named(const std::string& label, const std::string& name) {
    size_t start = 0;
    while (start <= label.size()) {
        size_t end = std::min(label.find(',', start), label.size());
        std::string part(label, start, end - start);
        part.erase(0, part.find_first_not_of(' '));
        if (g_ascii_strcasecmp(part.c_str(), name.c_str()) == 0) {
            return true;
        }
        start = end + 1;
    }
    return false;
}

Classifier::Model::~Model() {
    if (input) {
        munmap(input, input_size);
    }
    if (output) {
        munmap(const_cast<uint8_t*>(output), output_size);
    }
    if (job) {
        larodDestroyJobRequest(&job);
    }
    if (inputs) {
        larodDestroyTensors(conn, &inputs, num_inputs, nullptr);
    }
    if (outputs) {
        larodDestroyTensors(conn, &outputs, num_outputs, nullptr);
    }
    if (model) {
        larodDestroyModel(&model);
    }
    if (conn) {
        larodDisconnect(&conn, nullptr);
    }
    if (fd >= 0) {
        close(fd);
    }
}

Classifier::Classifier(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), labels_(load_labels(LABELS_PATH)) {}

// 1. Load the model, on the pipeline's thread: the first load on a camera can
//    take a minute, and the rest of the app runs meanwhile. Returns false
//    while the AI accelerator isn't ready yet; analyze() tries again later.
bool Classifier::load() {
    if (Clock::now() < retry_at_) {
        return false;
    }
    larodError* error = nullptr;
    if (!model_) {
        auto m = std::make_unique<Model>();
        if (!larodConnect(&m->conn, &error)) {
            fail("Could not connect to larod", error);
        }
        for (const char* name : PREFERRED_DEVICES) {
            m->device = larodGetDevice(m->conn, name, 0, &error);
            if (m->device) {
                syslog(LOG_INFO, "Using larod device %s", name);
                break;
            }
            larodClearError(&error);
        }
        if (!m->device) {
            throw std::runtime_error("None of the supported larod devices is available");
        }
        m->fd = open(MODEL_PATH, O_RDONLY);
        if (m->fd < 0) {
            throw std::runtime_error(std::string("Could not open ") + MODEL_PATH + ": " + std::strerror(errno));
        }
        model_ = std::move(m);
        syslog(LOG_INFO, "Loading model (the first load on a camera can take a minute)");
    }
    Model& m   = *model_;
    auto start = Clock::now();
    m.model    = larodLoadModel(m.conn, m.fd, m.device, LAROD_ACCESS_PRIVATE, instance_.c_str(), nullptr, &error);
    if (!m.model) {
        // Right after the camera starts, the accelerator may not be powered yet.
        if (error->code == LAROD_ERROR_POWER_NOT_AVAILABLE) {
            larodClearError(&error);
            syslog(LOG_INFO, "AI accelerator not powered yet, retrying");
            retry_at_ = Clock::now() + std::chrono::seconds(2);
            return false;
        }
        fail("Could not load the model", error);
    }
    syslog(LOG_INFO, "Model loaded in %lld ms",
           static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()));

    // 2. Tensors: larod allocates them, and the app maps them, so it can
    //    write the input and read the output directly.
    m.inputs = larodAllocModelInputs(m.conn, m.model, LAROD_FD_PROP_MAP | LAROD_FD_PROP_READWRITE, &m.num_inputs,
                                     nullptr, &error);
    if (!m.inputs) {
        fail("Could not allocate the input tensors", error);
    }
    m.outputs = larodAllocModelOutputs(m.conn, m.model, LAROD_FD_PROP_MAP | LAROD_FD_PROP_READWRITE,
                                       &m.num_outputs, nullptr, &error);
    if (!m.outputs) {
        fail("Could not allocate the output tensors", error);
    }
    // The input is NHWC: batch, height, width, channels (RGB).
    const larodTensorDims* dims       = larodGetTensorDims(m.inputs[0], &error);
    const larodTensorPitches* pitches = dims ? larodGetTensorPitches(m.inputs[0], &error) : nullptr;
    if (!dims || !pitches || dims->len != 4 || dims->dims[3] != 3) {
        fail("Unexpected input tensor shape", error);
    }
    m.height    = dims->dims[1];
    m.width     = dims->dims[2];
    m.row_pitch = pitches->pitches[2];
    syslog(LOG_INFO, "Model input %ux%u RGB, %zu output%s", m.width, m.height, m.num_outputs,
           m.num_outputs == 1 ? "" : "s");

    m.input       = static_cast<uint8_t*>(map_tensor(m.inputs[0], PROT_READ | PROT_WRITE, m.input_size));
    m.output      = static_cast<const uint8_t*>(map_tensor(m.outputs[0], PROT_READ, m.output_size));
    m.output_type = larodGetTensorDataType(m.outputs[0], &error);
    if (m.output_type == LAROD_TENSOR_DATA_TYPE_INVALID) {
        fail("Could not get the output's data type", error);
    }

    // A job request ties the model to its tensors. It's made once, and run
    // for every frame.
    m.job = larodCreateJobRequest(m.model, m.inputs, m.num_inputs, m.outputs, m.num_outputs, nullptr, &error);
    if (!m.job) {
        fail("Could not create the inference job", error);
    }
    return true;
}

void Classifier::analyze(const Frame& frame, const Settings& settings) {
    if (!announced_) {
        announced_ = true;
        report_state(true);
    }
    if ((!model_ || !model_->job) && !load()) {
        return;
    }
    Model& m = *model_;

    // 3. Convert the frame straight into the model's input tensor, and run
    //    inference.
    nv12_to_rgb(frame, m.input, m.width, m.height, m.row_pitch);
    auto start        = Clock::now();
    larodError* error = nullptr;
    if (!larodRunJob(m.conn, m.job, &error)) {
        if (error->code == LAROD_ERROR_POWER_NOT_AVAILABLE) {
            larodClearError(&error);
            return;  // try again with the next frame
        }
        fail("Inference failed", error);
    }
    double inference_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();

    // 4. The output is one score per class. Quantized models output 0 to
    //    255, float models 0 to 1. Keep the TOP_N highest.
    bool is_float = m.output_type == LAROD_TENSOR_DATA_TYPE_FLOAT32;
    size_t count  = std::min(is_float ? m.output_size / sizeof(float) : m.output_size, labels_.size());
    std::vector<std::pair<float, size_t>> scores(count);
    for (size_t c = 0; c < count; c++) {
        float score = is_float ? reinterpret_cast<const float*>(m.output)[c] : m.output[c] / 255.0f;
        scores[c]   = {score, c};
    }
    size_t top_n = std::min(TOP_N, count);
    std::partial_sort(scores.begin(), scores.begin() + top_n, scores.end(),
                      [](const auto& a, const auto& b) { return a.first > b.first; });

    std::string watch = settings.text("Classify_Watch");
    watch.erase(0, watch.find_first_not_of(' '));
    watch.erase(watch.find_last_not_of(' ') + 1);
    float min_confidence = settings.number("Classify_MinConfidence", 50, 1, 99) / 100.0f;
    bool seen            = false;
    std::string line;
    for (size_t i = 0; i < top_n; i++) {
        const auto& [score, cls] = scores[i];
        char percent[16];
        std::snprintf(percent, sizeof(percent), " %.0f%%", score * 100);
        // Labels can contain commas ("studio couch, day bed"), so separate with |.
        line += (i ? " | " : "") + labels_[cls] + percent;
        if (!watch.empty() && score >= min_confidence && is_named(labels_[cls], watch)) {
            seen = true;
        }
    }
    syslog(LOG_INFO, "[%.1f ms] %s", inference_ms, line.c_str());
    if (top_n == 0) {
        return;
    }
    top_   = labels_[scores[0].second];
    score_ = std::round(scores[0].first * 100);
    app_.post(Observation{instance_, "top", "Top class", top_, ""});
    app_.post(Observation{instance_, "score", "Top score", score_, "%"});

    // 5. The watched thing: follow a new answer once it has lasted
    //    STEADY_SECONDS.
    if (watch != watch_) {
        watch_ = watch;
        syslog(LOG_INFO, "Watching for %s", watch_.empty() ? "nothing" : watch_.c_str());
    }
    steady_ = seen == seen_ ? 0 : steady_ + 1;
    if (steady_ >= STEADY_SECONDS) {
        seen_   = seen;
        steady_ = 0;
        report_state(false);
        syslog(LOG_INFO, "%s: %s", seen_ ? "Seen" : "No longer seen", watch_.empty() ? "(nothing)" : watch_.c_str());
    }
}

void Classifier::finish() {
    if (seen_) {
        seen_ = false;
        report_state(false);
    }
}

void Classifier::report_state(bool initial) {
    app_.post(StateChange{instance_, "seen", "Watched thing seen", seen_, initial,
                          {{"watch", watch_}, {"score", std::to_string(static_cast<int>(score_))}}});
}
