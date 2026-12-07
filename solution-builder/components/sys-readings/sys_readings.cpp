#include "sys_readings.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <syslog.h>

// The whole file as text, or nothing when it can't be read.
static std::optional<std::string> read_file(const char* path) {
    gchar* text = nullptr;
    if (!g_file_get_contents(path, &text, nullptr, nullptr)) {
        return std::nullopt;
    }
    std::string result(text);
    g_free(text);
    return result;
}

SysReadings::SysReadings(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)) {}

SysReadings::~SysReadings() {
    if (timer_) {
        g_source_remove(timer_);
    }
}

void SysReadings::on_settings(const Settings& settings) {
    int interval = settings.number("Sys_IntervalSeconds", 5, 1, 3600);
    if (interval == interval_) {
        return;
    }
    interval_ = interval;
    if (timer_) {
        g_source_remove(timer_);
    }
    timer_ = g_timeout_add_seconds(interval_, on_timer, this);
    syslog(LOG_INFO, "Readings every %d s", interval_);
    read();  // the first readings at once
}

gboolean SysReadings::on_timer(gpointer self) noexcept {
    try {
        static_cast<SysReadings*>(self)->read();
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Readings: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

void SysReadings::read() {
    if (auto text = read_file("/sys/class/thermal/thermal_zone0/temp")) {
        app_.post(Observation{instance_, "temperature", "Temperature",
                              std::atoi(text->c_str()) / 1000.0, "°C"});
    }
    if (auto text = read_file("/proc/loadavg")) {  // "0.52 0.48 0.40 ..."
        app_.post(Observation{instance_, "cpu_load", "CPU load",
                              std::round(g_ascii_strtod(text->c_str(), nullptr) * 100) / 100, ""});
    }
    if (auto text = read_file("/proc/meminfo")) {
        const char* total     = std::strstr(text->c_str(), "MemTotal:");
        const char* available = std::strstr(text->c_str(), "MemAvailable:");
        if (total && available) {
            double t = g_ascii_strtod(total + std::strlen("MemTotal:"), nullptr);
            double a = g_ascii_strtod(available + std::strlen("MemAvailable:"), nullptr);
            app_.post(Observation{instance_, "memory", "Memory", std::round(100.0 * (t - a) / t), "%"});
        }
    }
}
