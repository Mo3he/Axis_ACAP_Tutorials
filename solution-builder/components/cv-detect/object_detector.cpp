#include "object_detector.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <syslog.h>
#include <unistd.h>

static constexpr const char* MODEL_PATH  = "model/detect.tflite";
static constexpr const char* LABELS_PATH = "model/detect-labels.txt";

// Best first. The first device the camera has is used.
static constexpr const char* PREFERRED_DEVICES[] = {
    "a9-dlpu-tflite",       // ARTPEC-9
    "axis-a8-dlpu-tflite",  // ARTPEC-8
    "cpu-tflite",           // any camera, slow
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
// directly. The model remembers it, to unmap it at the end.
static void* map_tensor(std::vector<std::pair<void*, size_t>>& mapped, larodTensor* tensor, int prot,
                        size_t& size) {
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
    mapped.emplace_back(data, size);
    return data;
}

ObjectDetector::Model::~Model() {
    for (auto [data, size] : mapped) {
        munmap(data, size);
    }
    if (job) {
        larodDestroyJobRequest(&job);
    }
    if (pp_job) {
        larodDestroyJobRequest(&pp_job);
    }
    if (crop) {
        larodDestroyMap(&crop);
    }
    if (pp_inputs) {
        larodDestroyTensors(conn, &pp_inputs, pp_num_inputs, nullptr);
    }
    if (pp_outputs) {
        larodDestroyTensors(conn, &pp_outputs, pp_num_outputs, nullptr);
    }
    if (pp) {
        larodDestroyModel(&pp);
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

ObjectDetector::ObjectDetector(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), labels_(load_labels(LABELS_PATH)) {}

// 1. Load the model, as in lesson 2, on the pipeline's thread: the first
//    load on a camera can take a minute, and the rest of the app runs
//    meanwhile. Returns false while the AI accelerator isn't ready yet.
bool ObjectDetector::load(const Frame& frame) {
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

    // The model's tensors. Its input is only needed for its shape: the
    // preprocessing's output takes its place.
    m.inputs = larodAllocModelInputs(m.conn, m.model, 0, &m.num_inputs, nullptr, &error);
    if (!m.inputs) {
        fail("Could not allocate the input tensors", error);
    }
    m.outputs = larodAllocModelOutputs(m.conn, m.model, LAROD_FD_PROP_MAP | LAROD_FD_PROP_READWRITE,
                                       &m.num_outputs, nullptr, &error);
    if (!m.outputs) {
        fail("Could not allocate the output tensors", error);
    }
    if (m.num_outputs != NUM_OUTPUTS) {
        throw std::runtime_error("Expected 4 model outputs, got " + std::to_string(m.num_outputs));
    }
    const larodTensorDims* dims       = larodGetTensorDims(m.inputs[0], &error);
    const larodTensorPitches* pitches = dims ? larodGetTensorPitches(m.inputs[0], &error) : nullptr;
    if (!dims || !pitches || dims->len != 4) {
        fail("Unexpected input tensor shape", error);
    }
    size_t model_h   = dims->dims[1];
    size_t model_w   = dims->dims[2];
    size_t row_pitch = pitches->pitches[2];
    syslog(LOG_INFO, "Model input %zux%zu RGB", model_w, model_h);
    for (int i = 0; i < NUM_OUTPUTS; i++) {
        size_t size = 0;
        m.out[i]    = static_cast<const float*>(map_tensor(m.mapped, m.outputs[i], PROT_READ, size));
    }
    const larodTensorDims* score_dims = larodGetTensorDims(m.outputs[OUT_SCORES], &error);
    if (score_dims && score_dims->len > 0) {
        m.max_detections = score_dims->dims[score_dims->len - 1];
    }
    larodClearError(&error);

    // 2. The preprocessing model: an NV12 frame in, the model's RGB picture
    //    out. It also crops and scales: the model sees the middle square of
    //    the frame, as in the lesson, where the camera cropped it.
    larodMap* map = larodCreateMap(&error);
    if (!map || !larodMapSetStr(map, "image.input.format", "nv12", &error) ||
        !larodMapSetIntArr2(map, "image.input.size", frame.width, frame.height, &error) ||
        !larodMapSetInt(map, "image.input.row-pitch", frame.pitch, &error) ||
        !larodMapSetStr(map, "image.output.format", "rgb-interleaved", &error) ||
        !larodMapSetIntArr2(map, "image.output.size", model_w, model_h, &error) ||
        !larodMapSetInt(map, "image.output.row-pitch", row_pitch, &error)) {
        if (map) {
            larodDestroyMap(&map);
        }
        fail("Could not describe the preprocessing", error);
    }
    // cpu-proc exists on every camera and is fast enough for small images.
    const larodDevice* cpu = larodGetDevice(m.conn, "cpu-proc", 0, &error);
    if (cpu) {
        m.pp = larodLoadModel(m.conn, -1, cpu, LAROD_ACCESS_PRIVATE, "", map, &error);
    }
    larodDestroyMap(&map);
    if (!m.pp) {
        fail("Could not create the preprocessing", error);
    }
    m.pp_inputs = larodAllocModelInputs(m.conn, m.pp, LAROD_FD_PROP_MAP | LAROD_FD_PROP_READWRITE,
                                        &m.pp_num_inputs, nullptr, &error);
    if (!m.pp_inputs) {
        fail("Could not allocate the preprocessing's input", error);
    }
    m.pp_outputs = larodAllocModelOutputs(m.conn, m.pp, 0, &m.pp_num_outputs, nullptr, &error);
    if (!m.pp_outputs) {
        fail("Could not allocate the preprocessing's output", error);
    }
    m.frame = static_cast<uint8_t*>(map_tensor(m.mapped, m.pp_inputs[0], PROT_READ | PROT_WRITE, m.frame_size));

    // The crop goes with the job: x, y, width and height, in pixels. NV12
    // keeps color for 2x2 pixels, so it starts on an even pixel.
    m.crop_size = std::min(frame.width, frame.height);
    m.crop_x    = ((frame.width - m.crop_size) / 2) & ~1;
    m.crop_y    = ((frame.height - m.crop_size) / 2) & ~1;
    m.crop      = larodCreateMap(&error);
    if (!m.crop || !larodMapSetIntArr4(m.crop, "image.input.crop", m.crop_x, m.crop_y, m.crop_size, m.crop_size, &error)) {
        fail("Could not describe the crop", error);
    }

    // 3. Two jobs, chained by their tensors: the preprocessing's output is
    //    the model's input, so the RGB picture is never copied.
    m.pp_job = larodCreateJobRequest(m.pp, m.pp_inputs, m.pp_num_inputs, m.pp_outputs, m.pp_num_outputs, m.crop,
                                     &error);
    if (!m.pp_job) {
        fail("Could not create the preprocessing job", error);
    }
    m.job = larodCreateJobRequest(m.model, m.pp_outputs, m.pp_num_outputs, m.outputs, m.num_outputs, nullptr, &error);
    if (!m.job) {
        fail("Could not create the inference job", error);
    }
    syslog(LOG_INFO, "Frames: %dx%d NV12, row pitch %d; the model sees the middle %dx%d", frame.width, frame.height,
           frame.pitch, m.crop_size, m.crop_size);
    return true;
}

void ObjectDetector::analyze(const Frame& frame, const Settings& settings) {
    if ((!model_ || !model_->job) && !load(frame)) {
        return;
    }
    Model& m = *model_;

    // An NV12 frame is the Y plane (one byte per pixel) followed by the UV
    // plane (half as many rows), both with the same row pitch.
    size_t frame_bytes = static_cast<size_t>(frame.pitch) * frame.height * 3 / 2;
    std::memcpy(m.frame, frame.data, std::min(m.frame_size, frame_bytes));

    auto start        = Clock::now();
    larodError* error = nullptr;
    if (!larodRunJob(m.conn, m.pp_job, &error)) {
        fail("Preprocessing failed", error);
    }
    if (!larodRunJob(m.conn, m.job, &error)) {
        if (error->code == LAROD_ERROR_POWER_NOT_AVAILABLE) {
            larodClearError(&error);
            return;  // try again with the next frame
        }
        fail("Inference failed", error);
    }
    double inference_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();

    // 4. Read the four lists. Only the first `count` entries are valid. A box
    //    is top, left, bottom, right, as fractions of the square the model
    //    saw; the message gives them as fractions of the whole picture.
    float threshold = settings.number("Detect_MinConfidence", 50, 1, 99) / 100.0f;
    size_t count    = std::min(static_cast<size_t>(m.out[OUT_COUNT][0]), m.max_detections);
    Detections found{instance_, "objects", "Objects", {}};
    std::string line;
    for (size_t i = 0; i < count; i++) {
        float score = m.out[OUT_SCORES][i];
        if (score < threshold) {
            continue;
        }
        size_t cls         = static_cast<size_t>(m.out[OUT_CLASSES][i]);
        const float* box   = &m.out[OUT_BOXES][i * 4];
        double top         = std::clamp(box[0], 0.0f, 1.0f), left = std::clamp(box[1], 0.0f, 1.0f);
        double bottom      = std::clamp(box[2], 0.0f, 1.0f), right = std::clamp(box[3], 0.0f, 1.0f);
        Detection object;
        object.label  = cls < labels_.size() ? labels_[cls] : "?";
        object.score  = score;
        object.left   = (m.crop_x + left * m.crop_size) / frame.width;
        object.top    = (m.crop_y + top * m.crop_size) / frame.height;
        object.width  = (right - left) * m.crop_size / frame.width;
        object.height = (bottom - top) * m.crop_size / frame.height;
        char text[160];
        std::snprintf(text, sizeof(text), "%s%s %.0f%% at x %.2f-%.2f y %.2f-%.2f", line.empty() ? "" : "; ",
                      object.label.c_str(), score * 100, object.left, object.left + object.width, object.top,
                      object.top + object.height);
        line += text;
        found.objects.push_back(std::move(object));
    }
    size_t shown = found.objects.size();
    app_.post(Observation{instance_, "count", "Objects found", static_cast<double>(shown), ""});
    app_.post(std::move(found));

    // The lesson's log line, once a second.
    if (frame.at >= log_at_) {
        log_at_ = frame.at + std::chrono::seconds(1);
        syslog(LOG_INFO, "[%.1f ms] %zu object%s: %s", inference_ms, shown, shown == 1 ? "" : "s",
               shown ? line.c_str() : "none above the minimum confidence");
    }
}
