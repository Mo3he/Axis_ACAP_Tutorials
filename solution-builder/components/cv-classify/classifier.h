// Classifier (from the Computer vision track, lesson 2): once a second, a
// neural network, MobileNetV2, names what the camera sees: one of the 1000
// kinds of things in the ImageNet photo collection, such as "coffee mug".
// It runs on the camera's AI accelerator with larod, or on the processor.
//
// Settings (prefix Classify_):
//   Watch          a kind of thing to watch for, such as "coffee mug"
//   MinConfidence  how sure, in percent, the model must be about it
//
// Reports the readings "top" (the best answer) and "score" (%), and the state
// "seen", which is on while the watched thing is among the three best answers
// and sure enough; it follows a new answer only once it has lasted two
// seconds.
#pragma once

#include <larod.h>
#include <memory>
#include <string>
#include <vector>

#include "pipeline.h"

class Classifier final : public Analyzer {
public:
    Classifier(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    // larod's objects, as in lesson 2's main(). The destructor frees them in
    // the order the lesson's last lines do.
    struct Model {
        larodConnection* conn          = nullptr;
        const larodDevice* device      = nullptr;
        int fd                         = -1;  // the model file
        larodModel* model              = nullptr;
        larodTensor** inputs           = nullptr;
        size_t num_inputs              = 0;
        larodTensor** outputs          = nullptr;
        size_t num_outputs             = 0;
        larodJobRequest* job           = nullptr;
        uint8_t* input                 = nullptr;  // the input tensor, mapped
        size_t input_size              = 0;
        const uint8_t* output          = nullptr;  // the output tensor, mapped
        size_t output_size             = 0;
        larodTensorDataType output_type = LAROD_TENSOR_DATA_TYPE_UINT8;
        unsigned width = 0, height = 0;  // the picture the model takes
        size_t row_pitch = 0;            // bytes per row of the input tensor

        Model() = default;
        Model(const Model&)            = delete;
        Model& operator=(const Model&) = delete;
        ~Model();
    };

    bool load();
    void report_state(bool initial);

    App& app_;
    std::string instance_;
    std::vector<std::string> labels_;  // line number = class number
    std::unique_ptr<Model> model_;
    Clock::time_point retry_at_;  // the accelerator wasn't ready: try again then
    std::string top_;
    double score_     = 0;
    std::string watch_;
    bool seen_        = false;  // the state the others know about
    bool announced_   = false;
    int steady_       = 0;
};
