// Modbus client (from the Industrial track, lesson 2): the app reads a PLC
// over Modbus TCP. It asks for one holding register every Plc_PollSeconds,
// as a SCADA system does, and reports it as the reading "value".
//
// Settings (prefix Plc_):
//   Address      the PLC's IP address or host name; empty: don't read
//   Port         its Modbus TCP port: 502 for a real PLC
//   UnitId       the unit ID, 1 for most PLCs
//   Register     the holding register to read, from 0
//   PollSeconds  how often to ask, 1 to 60
//   Scale        the value is the register divided by this
//   Signed       read the 16 bits as a signed number
//
// Reports the reading "value" and the state "offline": on while the PLC
// can't be reached or answers with an exception.
//
// The network can block, which the main loop must never do, so a worker
// thread polls the PLC and hands the results over with App::post().
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <gio/gio.h>

#include "app.h"

class PlcReader final : public Source, public Worker {
public:
    PlcReader(App& app, std::string instance);
    ~PlcReader() override;
    PlcReader(const PlcReader&)            = delete;
    PlcReader& operator=(const PlcReader&) = delete;

    void on_settings(const Settings& settings) override;
    void stop_and_join() override;

private:
    struct Config {
        std::string address;
        int port         = 502;
        int unit         = 1;
        int reg          = 0;
        int poll_seconds = 1;
        double scale     = 1;
        bool is_signed   = false;
        bool operator==(const Config&) const = default;
    };
    // What one request found.
    struct Answer {
        enum class Kind { value, refused, lost } kind = Kind::lost;
        uint16_t raw = 0;
        std::string text;  // what went wrong
    };

    void poll(std::stop_token stop);
    Answer read_register(GSocketConnection* connection, const Config& config, uint16_t transaction);
    void report(bool offline, const std::string& address);
    void problem(const std::string& text);

    App& app_;
    std::string instance_;
    Handle<GCancellable, g_object_unref> cancel_;
    std::optional<Registration> registration_;  // so the app stops the worker before the sinks finish

    std::mutex mutex_;  // guards config_ and changes_
    std::condition_variable_any wake_;
    Config config_;
    unsigned changes_ = 0;

    // The worker's own.
    std::optional<bool> offline_;  // the state last reported
    std::string last_problem_;     // so one problem is logged once, not at every try
    bool value_logged_ = false;
    std::jthread thread_;
};
