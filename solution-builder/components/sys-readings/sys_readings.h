// Camera health (from the Overlays track, lesson 2, and the IoT track,
// lesson 1): the chip temperature, how busy the processor is, and memory
// in use, read from Linux every few seconds.
//
// Settings (prefix Sys_):
//   IntervalSeconds  how often to read
//
// Reports the readings "temperature" (°C), "cpu_load" and "memory" (%).
// It needs no video: it runs on the main loop, with a timer.
#pragma once

#include <optional>
#include <string>

#include "app.h"

class SysReadings final : public Source {
public:
    SysReadings(App& app, std::string instance);
    ~SysReadings() override;
    SysReadings(const SysReadings&)            = delete;
    SysReadings& operator=(const SysReadings&) = delete;

    void on_settings(const Settings& settings) override;

private:
    void read();
    static gboolean on_timer(gpointer self) noexcept;

    App& app_;
    std::string instance_;
    int interval_ = 0;
    guint timer_  = 0;
};
