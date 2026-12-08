// Your own detector (from the Computer vision track, lesson 5): a YOLOv5
// model that you trained on your own pictures, exported as an 8-bit TFLite
// file for your camera's chip. As it comes, it's the lesson's sample, which
// finds hard hats ("hardhat") and heads without one ("no-hardhat").
// ARTPEC-8 and ARTPEC-9 need slightly different models, so the app carries
// one of each and picks the right one.
//
// Settings (prefix Custom_):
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

class CustomDetector final : public Analyzer {
public:
    CustomDetector(App& app, std::string instance);

    // Every frame (5 a second), as fast as the model can go.
    std::chrono::milliseconds interval() const override { return std::chrono::milliseconds(200); }
    void analyze(const Frame& frame, const Settings& settings) override;

private:
    // One candidate: its corners, as fractions of the model's picture.
    struct Box {
        float x0, y0, x1, y1;
        float score;
        size_t cls;
    };

    // larod's objects, as in lesson 5's main(). The destructor frees them in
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

        uint8_t* frame     = nullptr;  // the preprocessing's input: an NV12 frame
        size_t frame_size  = 0;
        const uint8_t* raw = nullptr;  // the model's output table
        size_t rows        = 0;        // candidates in it
        float scale        = 0;        // real value = (byte - zero_point) * scale
        int zero_point     = 0;
        // The middle square of the frame, which the model sees, in pixels.
        int crop_x = 0, crop_y = 0, crop_size = 0;

        Model() = default;
        Model(const Model&)            = delete;
        Model& operator=(const Model&) = delete;
        ~Model();
    };

    bool load(const Frame& frame);
    std::vector<Box> parse_yolo(float threshold) const;

    App& app_;
    std::string instance_;
    std::vector<std::string> labels_;  // line number = class number
    std::unique_ptr<Model> model_;
    Clock::time_point retry_at_;  // the accelerator wasn't ready: try again then
    Clock::time_point log_at_;    // the next log line
};
