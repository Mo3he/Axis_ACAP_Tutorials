// Modbus client (from the Industrial track, lesson 2): the app reads a PLC
// over Modbus TCP. It asks for a holding register every Plc_PollSeconds, as a
// SCADA system does, and reports it as the reading "value"; up to three more
// values are "value2" to "value4".
//
// Settings (prefix Plc_):
//   Address      the PLC's IP address or host name; empty: don't read
//   Port         its Modbus TCP port: 502 for a real PLC
//   UnitId       the unit ID, 1 for most PLCs
//   Register     the holding register to read, from 0
//   PollSeconds  how often to ask, 1 to 60
//   Scale        the value is the register divided by this
//   Signed       read the 16 bits as a signed number
//   More         more values, as NAME:REGISTER:TYPE:SCALE, separated by ;
//                TYPE is u16 (the default), s16, u32, s32 or f32; the 32-bit
//                ones take two registers. SCALE is 1 if left out
//   WordOrder    which of those two registers is the high one: high or low first
//
// Reports the reading "value" and the state "offline": on while the PLC
// can't be reached or refuses the first register. Another value that can't be
// read is "--".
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
#include <vector>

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
    enum class Type { u16, s16, u32, s32, f32 };
    // One value from Plc_More.
    struct Extra {
        std::string name;
        int reg      = 0;
        Type type    = Type::u16;
        double scale = 1;
        bool operator==(const Extra&) const = default;
    };
    struct Config {
        std::string address;
        int port         = 502;
        int unit         = 1;
        int reg          = 0;
        int poll_seconds = 1;
        double scale     = 1;
        bool is_signed   = false;
        std::vector<Extra> more;
        bool low_word_first = false;
        bool operator==(const Config&) const = default;
    };
    // What one request found.
    struct Answer {
        enum class Kind { value, refused, lost } kind = Kind::lost;
        std::vector<uint16_t> raw;  // the registers
        std::string text;           // what went wrong
    };

    void poll(std::stop_token stop);
    static std::vector<Extra> parse_more(const std::string& text);
    Answer read_registers(GSocketConnection* connection, int unit, int reg, int count);
    bool read_more(GSocketConnection* connection, const Config& config);
    void no_values(const Config& config);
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
    std::string address_;          // and the address it was about
    std::string last_problem_;     // so one problem is logged once, not at every try
    bool value_logged_    = false;  // the register has a value, and the first one is in the log
    uint16_t transaction_ = 0;
    // For each value of Plc_More: whether it has a value now, and its last problem.
    struct Shown {
        bool value = false;
        std::string problem;
    };
    std::vector<Shown> more_;
    std::jthread thread_;
};
