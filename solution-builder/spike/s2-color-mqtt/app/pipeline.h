// The video pipeline: one thread that takes frames from the camera and hands
// each one to the analyzers, each at its own pace.
#pragma once

#include <chrono>
#include <cstdint>
#include <thread>
#include <vdo-stream.h>
#include <vector>

#include "app.h"

// One NV12 frame, borrowed: valid only during Analyzer::analyze().
struct Frame {
    const uint8_t* data;  // the Y plane, then the UV plane at data + pitch * height
    int width;
    int height;
    int pitch;  // bytes from one row to the next
    Clock::time_point at;
};

// Looks at frames, on the pipeline's thread. It must not touch sinks or
// axparameter: it reports through App::post() and App::set_param().
class Analyzer {
public:
    virtual ~Analyzer() = default;
    virtual std::chrono::milliseconds interval() const = 0;
    virtual void analyze(const Frame& frame, const Settings& settings) = 0;
    // The pipeline is stopping: report final states.
    virtual void finish() {}
};

class FramePipeline final : public Worker {
public:
    struct Spec {
        unsigned width;
        unsigned height;
        double fps;
    };
    FramePipeline(App& app, Spec spec);
    ~FramePipeline() override;

    void add(Analyzer& analyzer);  // before start()
    void start();
    void stop_and_join() override;

private:
    struct Slot {
        Analyzer* analyzer;
        Clock::time_point due;
    };
    void run(std::stop_token stop) noexcept;
    void loop(std::stop_token stop);

    App& app_;
    unsigned camera_ = 1;
    int width_ = 0, height_ = 0, pitch_ = 0;
    Handle<VdoStream, g_object_unref> stream_;
    std::vector<Slot> slots_;
    std::jthread thread_;  // last: stopped and joined before the stream goes
};
