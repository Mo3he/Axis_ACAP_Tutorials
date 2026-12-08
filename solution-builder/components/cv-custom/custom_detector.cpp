#include "custom_detector.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <syslog.h>
#include <unistd.h>

static constexpr const char* LABELS_PATH = "model/custom-labels.txt";
static constexpr float IOU_THRESHOLD     = 0.45f;
static constexpr size_t MAX_CANDIDATES   = 300;

// Each larod device, and the model trained for it: model/custom-<model>.tflite.
// Best first; the CPU can run either.
static constexpr struct {
    const char* device;
    const char* model;
} DEVICES[] = {
    {"a9-dlpu-tflite", "artpec9"},
    {"axis-a8-dlpu-tflite", "artpec8"},
    {"cpu-tflite", "artpec9"},
    {"cpu-tflite", "artpec8"},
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

CustomDetector::Model::~Model() {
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

CustomDetector::CustomDetector(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), labels_(load_labels(LABELS_PATH)) {}

// 1. Load the model, on the pipeline's thread: the first load on a camera
//    can take a minute, and the rest of the app runs meanwhile. Returns
//    false while the AI accelerator isn't ready yet.
bool CustomDetector::load(const Frame& frame) {
    if (Clock::now() < retry_at_) {
        return false;
    }
    larodError* error = nullptr;
    if (!model_) {
        auto m = std::make_unique<Model>();
        if (!larodConnect(&m->conn, &error)) {
            fail("Could not connect to larod", error);
        }
        // The first device the camera has, with a model for it in model/.
        std::string name;
        for (const auto& [device, model] : DEVICES) {
            std::string path = std::string("model/custom-") + model + ".tflite";
            m->device        = larodGetDevice(m->conn, device, 0, &error);
            larodClearError(&error);
            if (m->device && g_file_test(path.c_str(), G_FILE_TEST_EXISTS)) {
                syslog(LOG_INFO, "Using larod device %s with %s", device, path.c_str());
                name = model;
                break;
            }
            m->device = nullptr;
        }
        if (!m->device) {
            throw std::runtime_error("No model in model/ for this camera's AI accelerator");
        }
        // The export step writes "scale zero_point" next to each model: the
        // numbers that turn the model's 8-bit output back into real values.
        std::string quantization = "model/custom-" + name + ".txt";
        gchar* text              = nullptr;
        bool read = g_file_get_contents(quantization.c_str(), &text, nullptr, nullptr) &&
                    std::sscanf(text, "%f %d", &m->scale, &m->zero_point) == 2;
        g_free(text);
        if (!read) {
            throw std::runtime_error("Could not read the scale and zero point from " + quantization);
        }
        std::string path = "model/custom-" + name + ".tflite";
        m->fd            = open(path.c_str(), O_RDONLY);
        if (m->fd < 0) {
            throw std::runtime_error("Could not open " + path + ": " + std::strerror(errno));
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
    if (m.num_outputs != 1) {
        throw std::runtime_error("Expected one model output (a YOLOv5 model), got " + std::to_string(m.num_outputs));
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

    // The output is [1, rows, 5 + classes]: for a 416x416 model, 10647 rows.
    const larodTensorDims* out_dims = larodGetTensorDims(m.outputs[0], &error);
    if (!out_dims || out_dims->len != 3 || out_dims->dims[2] != 5 + labels_.size()) {
        larodClearError(&error);
        throw std::runtime_error("The model's output doesn't match the " + std::to_string(labels_.size()) +
                                 " labels in " + LABELS_PATH);
    }
    m.rows      = out_dims->dims[1];
    size_t size = 0;
    m.raw       = static_cast<const uint8_t*>(map_tensor(m.mapped, m.outputs[0], PROT_READ, size));
    syslog(LOG_INFO, "Output: %zu candidates x (5 + %zu classes), scale %g, zero point %d", m.rows, labels_.size(),
           m.scale, m.zero_point);

    // 2. The preprocessing model, as in lesson 3: an NV12 frame in, the
    //    model's RGB picture out, cropped to the middle square and scaled.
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

    // Two jobs, chained by their tensors: the preprocessing's output is the
    // model's input.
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

// How much two boxes overlap: the shared area divided by the combined area.
static float iou(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1) {
    float w     = std::min(ax1, bx1) - std::max(ax0, bx0);
    float h     = std::min(ay1, by1) - std::max(ay0, by0);
    float inter = w > 0 && h > 0 ? w * h : 0;
    float total = (ax1 - ax0) * (ay1 - ay0) + (bx1 - bx0) * (by1 - by0) - inter;
    return total > 0 ? inter / total : 0;
}

// Lesson 5's parse_yolo(): turns YOLOv5's raw output into a short list of
// objects. Each of the `rows` candidates is 5 + classes bytes: x, y, w, h
// (box center and size), objectness (is there anything here?), then one
// score per class.
std::vector<CustomDetector::Box> CustomDetector::parse_yolo(float threshold) const {
    const Model& m      = *model_;
    size_t num_classes  = labels_.size();
    size_t row_size     = 5 + num_classes;
    auto value          = [&m](uint8_t byte) { return (static_cast<int>(byte) - m.zero_point) * m.scale; };  // 1. dequantize
    std::vector<Box> found;
    for (size_t r = 0; r < m.rows && found.size() < MAX_CANDIDATES; r++) {
        const uint8_t* row = m.raw + r * row_size;
        float objectness   = value(row[4]);
        if (objectness < threshold) {
            continue;  // most rows are empty background: skip them early
        }
        size_t best_cls = 0;
        float best      = 0;
        for (size_t c = 0; c < num_classes; c++) {
            float p = value(row[5 + c]);
            if (p > best) {
                best     = p;
                best_cls = c;
            }
        }
        float score = objectness * best;  // 2. filter
        if (score < threshold) {
            continue;
        }
        float x = value(row[0]), y = value(row[1]);
        float w = value(row[2]), h = value(row[3]);
        found.push_back({x - w / 2, y - h / 2, x + w / 2, y + h / 2, score, best_cls});
    }
    // 3. Non-maximum suppression: best first, and drop any later box of the
    //    same class that mostly overlaps one already kept.
    std::sort(found.begin(), found.end(), [](const Box& a, const Box& b) { return a.score > b.score; });
    std::vector<Box> kept;
    for (const Box& box : found) {
        bool duplicate = std::any_of(kept.begin(), kept.end(), [&box](const Box& k) {
            return k.cls == box.cls && iou(k.x0, k.y0, k.x1, k.y1, box.x0, box.y0, box.x1, box.y1) > IOU_THRESHOLD;
        });
        if (!duplicate) {
            kept.push_back(box);
        }
    }
    return kept;
}

void CustomDetector::analyze(const Frame& frame, const Settings& settings) {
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

    // 4. Parse the output (dequantize, filter, NMS). The boxes are fractions
    //    of the square the model saw; the message gives them as fractions of
    //    the whole picture.
    float threshold       = settings.number("Custom_MinConfidence", 40, 1, 99) / 100.0f;
    std::vector<Box> kept = parse_yolo(threshold);
    double total_ms       = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    Detections found{instance_, "objects", "Objects", {}};
    std::string line;
    for (const Box& box : kept) {
        double x0 = std::clamp(box.x0, 0.0f, 1.0f), y0 = std::clamp(box.y0, 0.0f, 1.0f);
        double x1 = std::clamp(box.x1, 0.0f, 1.0f), y1 = std::clamp(box.y1, 0.0f, 1.0f);
        Detection object;
        object.label  = labels_[box.cls];
        object.score  = box.score;
        object.left   = (m.crop_x + x0 * m.crop_size) / frame.width;
        object.top    = (m.crop_y + y0 * m.crop_size) / frame.height;
        object.width  = (x1 - x0) * m.crop_size / frame.width;
        object.height = (y1 - y0) * m.crop_size / frame.height;
        char text[160];
        std::snprintf(text, sizeof(text), "%s%s %.0f%% at x %.2f-%.2f y %.2f-%.2f", line.empty() ? "" : "; ",
                      object.label.c_str(), object.score * 100, object.left, object.left + object.width, object.top,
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
        syslog(LOG_INFO, "[%.1f ms] %zu object%s: %s", total_ms, shown, shown == 1 ? "" : "s",
               shown ? line.c_str() : "none above the minimum confidence");
    }
}
