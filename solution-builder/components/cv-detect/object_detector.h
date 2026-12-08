// Object detector (from the Computer vision track, lesson 3): a neural
// network, SSD MobileNet v2, finds the everyday things it knows (people,
// cars, dogs and 70 more, from the COCO dataset) and where they are. It runs
// on the camera's AI accelerator with larod, or on the processor, and larod
// also converts the frames to what the model takes.
//
// Settings (prefix Detect_):
//   MinConfidence  how sure, in percent, the model must be to report an object
//
// Reports what it found in each frame as Detections "objects" (label, score
// and box of each), and the reading "count", how many there are.
#pragma once

#include <larod.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "pipeline.h"

class ObjectDetector final : public Analyzer {
public:
    ObjectDetector(App& app, std::string instance);

    // Every frame (5 a second), as fast as the model can go.
    std::chrono::milliseconds interval() const override { return std::chrono::milliseconds(200); }
    void analyze(const Frame& frame, const Settings& settings) override;

private:
    // The order the model returns its four output lists in.
    enum { OUT_BOXES, OUT_CLASSES, OUT_SCORES, OUT_COUNT, NUM_OUTPUTS };

    // larod's objects, as in lesson 3's main(). The destructor frees them in
    // the order the lesson's last lines do.
    struct Model {
        larodConnection* conn     = nullptr;
        const larodDevice* device = nullptr;
        int fd                    = -1;  // the model file
        larodModel* model         = nullptr;
        larodTensor** inputs      = nullptr;
        size_t num_inputs         = 0;
        larodTensor** outputs     = nullptr;
        size_t num_outputs        = 0;
        larodModel* pp            = nullptr;  // the preprocessing
        larodTensor** pp_inputs   = nullptr;
        size_t pp_num_inputs      = 0;
        larodTensor** pp_outputs  = nullptr;
        size_t pp_num_outputs     = 0;
        larodMap* crop            = nullptr;
        larodJobRequest* pp_job   = nullptr;
        larodJobRequest* job      = nullptr;
        std::vector<std::pair<void*, size_t>> mapped;  // tensors mapped into memory

        uint8_t* frame        = nullptr;  // the preprocessing's input: an NV12 frame
        size_t frame_size     = 0;
        const float* out[NUM_OUTPUTS] = {};
        size_t max_detections = 10;
        // The middle square of the frame, which the model sees, in pixels.
        int crop_x = 0, crop_y = 0, crop_size = 0;

        Model() = default;
        Model(const Model&)            = delete;
        Model& operator=(const Model&) = delete;
        ~Model();
    };

    bool load(const Frame& frame);

    App& app_;
    std::string instance_;
    std::vector<std::string> labels_;  // line number = class number
    std::unique_ptr<Model> model_;
    Clock::time_point retry_at_;  // the accelerator wasn't ready: try again then
    Clock::time_point log_at_;    // the next log line
};
