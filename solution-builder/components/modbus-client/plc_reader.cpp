#include "plc_reader.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <syslog.h>
#include <vector>

static constexpr int TIMEOUT_S = 5;  // for connecting, and for an answer
static constexpr int RETRY_S   = 5;  // between tries while the PLC is away
static constexpr size_t MAX_MORE = 3;

static uint16_t get16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] << 8 | p[1]);
}

static void put16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(value >> 8);
    out.push_back(value & 0xff);
}

static const char* exception_name(int code) {
    switch (code) {
        case 1: return "illegal function";
        case 2: return "illegal data address";
        case 3: return "illegal data value";
        case 4: return "server device failure";
        case 10: return "gateway path unavailable";
        case 11: return "gateway target device failed to respond";
        default: return "unknown exception";
    }
}

PlcReader::PlcReader(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), cancel_(g_cancellable_new()) {
    registration_.emplace(app.add_worker(*this));
    thread_ = std::jthread([this](std::stop_token stop) { poll(stop); });
}

PlcReader::~PlcReader() {
    stop_and_join();
}

void PlcReader::stop_and_join() {
    thread_.request_stop();
    g_cancellable_cancel(cancel_.get());  // an answer being waited for
    if (thread_.joinable()) {
        thread_.join();
    }
}

// Reads "Name:Register:Type:Scale;..." into a list, and logs each entry it
// can't use. Type and scale can be left out.
std::vector<PlcReader::Extra> PlcReader::parse_more(const std::string& text) {
    static constexpr std::pair<const char*, Type> TYPES[] = {
        {"u16", Type::u16}, {"s16", Type::s16}, {"u32", Type::u32}, {"s32", Type::s32}, {"f32", Type::f32}};
    std::vector<Extra> more;
    gchar** entries = g_strsplit(text.c_str(), ";", -1);
    for (gchar** entry = entries; *entry; entry++) {
        if (!*g_strstrip(*entry)) {
            continue;
        }
        gchar** parts = g_strsplit(*entry, ":", -1);
        const guint n = g_strv_length(parts);
        for (guint i = 0; i < n; i++) {
            g_strstrip(parts[i]);
        }
        Extra extra;
        gint64 reg = 0;
        bool ok    = n >= 2 && n <= 4 && *parts[0] && g_ascii_string_to_signed(parts[1], 10, 0, 65535, &reg, nullptr);
        if (ok) {
            extra.name = parts[0];
            extra.reg  = static_cast<int>(reg);
        }
        if (ok && n >= 3) {
            auto type = std::find_if(std::begin(TYPES), std::end(TYPES),
                                     [&](const auto& t) { return g_ascii_strcasecmp(t.first, parts[2]) == 0; });
            ok        = type != std::end(TYPES);
            if (ok) {
                extra.type = type->second;
            }
        }
        if (ok && n == 4) {
            gchar* end  = nullptr;
            extra.scale = g_ascii_strtod(parts[3], &end);
            ok          = end != parts[3] && *end == '\0' && extra.scale > 0;
        }
        if (!ok) {
            syslog(LOG_WARNING, "Plc: '%s' left out of Plc_More: write NAME:REGISTER:TYPE:SCALE, such as Temp:1:s16:10",
                   *entry);
        } else if (more.size() == MAX_MORE) {
            syslog(LOG_WARNING, "Plc: %s left out of Plc_More: %zu more values at most", extra.name.c_str(), MAX_MORE);
        } else {
            more.push_back(extra);
        }
        g_strfreev(parts);
    }
    g_strfreev(entries);
    return more;
}

void PlcReader::on_settings(const Settings& settings) {
    Config config;
    config.address      = settings.text("Plc_Address");
    config.address.erase(0, config.address.find_first_not_of(" \t"));
    config.address.erase(config.address.find_last_not_of(" \t") + 1);
    config.port         = settings.number("Plc_Port", 502, 1, 65535);
    config.unit         = settings.number("Plc_UnitId", 1, 0, 255);
    config.reg          = settings.number("Plc_Register", 0, 0, 65535);
    config.poll_seconds = settings.number("Plc_PollSeconds", 1, 1, 60);
    config.is_signed    = settings.text("Plc_Signed", "no") == "yes";
    std::string scale   = settings.text("Plc_Scale", "1");
    char* end           = nullptr;
    config.scale        = g_ascii_strtod(scale.c_str(), &end);
    if (scale.empty() || *end != '\0' || !(config.scale > 0)) {
        syslog(LOG_WARNING, "Plc: Plc_Scale '%s' is not a number above 0, using 1", scale.c_str());
        config.scale = 1;
    }
    config.more           = parse_more(settings.text("Plc_More"));
    config.low_word_first = settings.text("Plc_WordOrder", "high") == "low";
    {
        std::lock_guard lock(mutex_);
        if (changes_ > 0 && config == config_) {
            return;  // another part's settings changed
        }
        config_ = config;
        changes_++;
    }
    wake_.notify_all();
    if (config.address.empty()) {
        syslog(LOG_INFO, "Plc: no address set (Plc_Address): not reading");
    } else {
        syslog(LOG_INFO, "Plc: %s:%d, unit %d, register %d every %d s, scale %g, %s", config.address.c_str(),
               config.port, config.unit, config.reg, config.poll_seconds, config.scale,
               config.is_signed ? "signed" : "unsigned");
    }
}

// --- The worker ----------------------------------------------------------

// Asks for count holding registers (function 3), from reg on. A PLC's
// exception is an answer, not a lost connection: it comes back as `refused`.
PlcReader::Answer PlcReader::read_registers(GSocketConnection* connection, int unit, int reg, int count) {
    const uint16_t transaction = ++transaction_;
    std::vector<uint8_t> request;
    put16(request, transaction);
    put16(request, 0);  // protocol: Modbus
    put16(request, 6);  // 6 bytes follow
    request.push_back(static_cast<uint8_t>(unit));
    request.push_back(3);  // read holding registers
    put16(request, static_cast<uint16_t>(reg));
    put16(request, static_cast<uint16_t>(count));

    auto lost = [](const std::string& text) { return Answer{Answer::Kind::lost, {}, text}; };
    GError* error      = nullptr;
    GOutputStream* out = g_io_stream_get_output_stream(G_IO_STREAM(connection));
    GInputStream* in   = g_io_stream_get_input_stream(G_IO_STREAM(connection));
    std::array<uint8_t, 7> header;
    gsize got = 0;
    if (!g_output_stream_write_all(out, request.data(), request.size(), nullptr, cancel_.get(), &error) ||
        !g_input_stream_read_all(in, header.data(), header.size(), &got, cancel_.get(), &error) ||
        got != header.size()) {
        std::string text = error ? error->message : "the PLC closed the connection";
        g_clear_error(&error);
        return lost(text);
    }
    const uint16_t length = get16(&header[4]);
    if (get16(&header[0]) != transaction || get16(&header[2]) != 0 || length < 3 || length > 254) {
        return lost("the PLC's answer isn't Modbus TCP");
    }
    std::vector<uint8_t> pdu(length - 1);
    if (!g_input_stream_read_all(in, pdu.data(), pdu.size(), &got, cancel_.get(), &error) || got != pdu.size()) {
        std::string text = error ? error->message : "the PLC closed the connection";
        g_clear_error(&error);
        return lost(text);
    }
    if (pdu[0] == (3 | 0x80)) {  // an exception: the PLC said no, and why
        return {Answer::Kind::refused, {},
                "the PLC refused to read register " + std::to_string(reg) + ": exception " +
                    std::to_string(pdu[1]) + ", " + exception_name(pdu[1])};
    }
    if (pdu[0] != 3 || pdu.size() != 2 + 2u * count || pdu[1] != 2 * count) {
        return lost("the PLC's answer isn't what was asked for");
    }
    std::vector<uint16_t> registers;
    for (int i = 0; i < count; i++) {
        registers.push_back(get16(&pdu[2 + 2 * i]));
    }
    return {Answer::Kind::value, registers, ""};
}

// The values of Plc_More, one request each, on the same connection. A value
// the PLC refuses is about that value only. False: the connection is lost.
bool PlcReader::read_more(GSocketConnection* connection, const Config& config) {
    more_.resize(config.more.size());
    for (size_t i = 0; i < config.more.size(); i++) {
        const Extra& extra = config.more[i];
        const bool wide    = extra.type == Type::u32 || extra.type == Type::s32 || extra.type == Type::f32;
        Answer answer      = read_registers(connection, config.unit, extra.reg, wide ? 2 : 1);
        if (answer.kind == Answer::Kind::lost) {
            return false;
        }
        const std::string name = "value" + std::to_string(i + 2);
        Shown& shown           = more_[i];
        if (answer.kind == Answer::Kind::refused) {
            if (answer.text != shown.problem) {
                shown.problem = answer.text;
                syslog(LOG_WARNING, "Plc: %s: %s", extra.name.c_str(), answer.text.c_str());
            }
            shown.value = false;
            app_.post(Observation{instance_, name, extra.name, std::string("--"), ""});
            continue;
        }
        const uint16_t first = answer.raw[0];
        uint32_t both        = 0;
        if (wide) {
            both = config.low_word_first ? static_cast<uint32_t>(answer.raw[1]) << 16 | first
                                         : static_cast<uint32_t>(first) << 16 | answer.raw[1];
        }
        double value = 0;
        switch (extra.type) {
            case Type::u16: value = first; break;
            case Type::s16: value = static_cast<int16_t>(first); break;
            case Type::u32: value = both; break;
            case Type::s32: value = static_cast<int32_t>(both); break;
            case Type::f32: value = static_cast<double>(std::bit_cast<float>(both)); break;
        }
        value /= extra.scale;
        if (!shown.value) {
            syslog(LOG_INFO, "Plc: read %s %s (register %d)", extra.name.c_str(), to_text(value).c_str(), extra.reg);
        }
        shown = {true, ""};
        app_.post(Observation{instance_, name, extra.name, value, ""});
    }
    return true;
}

// The PLC is away: "--" takes the place of the last numbers, which would
// otherwise stay on the video as if they were still true.
void PlcReader::no_values(const Config& config) {
    if (value_logged_) {
        app_.post(Observation{instance_, "value", "PLC value", std::string("--"), ""});
        value_logged_ = false;
    }
    for (size_t i = 0; i < more_.size() && i < config.more.size(); i++) {
        if (more_[i].value) {
            app_.post(Observation{instance_, "value" + std::to_string(i + 2), config.more[i].name, std::string("--"), ""});
        }
        more_[i] = {};
    }
}

// A problem is logged once, not at every try.
void PlcReader::problem(const std::string& text) {
    if (text != last_problem_) {
        last_problem_ = text;
        syslog(LOG_WARNING, "Plc: %s", text.c_str());
    }
}

void PlcReader::report(bool offline, const std::string& address) {
    if (offline_ == offline && address == address_) {
        return;
    }
    bool first = !offline_;
    offline_   = offline;
    address_   = address;  // another PLC is news too, even with the same state
    if (!address.empty()) {
        syslog(LOG_INFO, "Plc: PLC %s (%s)", offline ? "unreachable" : "reachable", address.c_str());
    }
    app_.post(StateChange{instance_, "offline", "PLC unreachable", offline, first, {{"address", address}}});
}

// Connect, ask, hand over the answer, wait, repeat.
void PlcReader::poll(std::stop_token stop) try {
    Handle<GSocketClient, g_object_unref> client(g_socket_client_new());
    g_socket_client_set_timeout(client.get(), TIMEOUT_S);
    Handle<GSocketConnection, g_object_unref> connection;
    std::optional<Config> used;

    // Sleeps, but wakes early when the app stops or the settings change.
    auto pause = [&](std::chrono::seconds time, unsigned changes) {
        std::unique_lock lock(mutex_);
        wake_.wait_for(lock, stop, time, [&] { return changes_ != changes; });
    };

    while (!stop.stop_requested()) {
        Config config;
        unsigned changes = 0;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, stop, [&] { return changes_ > 0; });
            if (stop.stop_requested()) {
                break;
            }
            config  = config_;
            changes = changes_;
        }
        if (!used || !(*used == config)) {
            connection.reset();  // the settings changed: connect again
            if (used) {
                no_values(*used);  // the old settings' numbers don't stay on the video
            }
            used = config;
            last_problem_.clear();
            more_.clear();
        }
        std::string address = config.address + ":" + std::to_string(config.port);
        if (config.address.empty()) {
            if (offline_ == true) {
                report(false, "");  // not reading: nothing is unreachable
            }
            pause(std::chrono::seconds(RETRY_S), changes);
            continue;
        }
        // Many PLCs close a connection that was idle for a while; a request
        // on it then fails although the PLC is there.
        const bool reused = static_cast<bool>(connection);
        if (!connection) {
            GError* error = nullptr;
            connection.reset(g_socket_client_connect_to_host(client.get(), config.address.c_str(),
                                                             static_cast<guint16>(config.port), cancel_.get(), &error));
            if (!connection) {
                if (!stop.stop_requested()) {
                    no_values(config);
                    problem("can't reach the PLC at " + address + ": " + (error ? error->message : "?") +
                            "; trying again every " + std::to_string(RETRY_S) + " s");
                    report(true, address);
                }
                g_clear_error(&error);
                pause(std::chrono::seconds(RETRY_S), changes);
                continue;
            }
            syslog(LOG_INFO, "Plc: connected to the PLC at %s", address.c_str());
        }
        Answer answer = read_registers(connection.get(), config.unit, config.reg, 1);
        if (stop.stop_requested()) {
            break;
        }
        switch (answer.kind) {
            case Answer::Kind::value: {
                int raw      = config.is_signed ? static_cast<int16_t>(answer.raw[0]) : answer.raw[0];
                double value = raw / config.scale;
                if (!value_logged_) {
                    value_logged_ = true;
                    syslog(LOG_INFO, "Plc: read %g (register %d)", value, config.reg);
                }
                report(false, address);
                app_.post(Observation{instance_, "value", "PLC value", value, ""});
                if (read_more(connection.get(), config)) {
                    last_problem_.clear();
                } else {
                    connection.reset();  // connect again at the next turn
                    problem("the PLC closed the connection at a value of Plc_More");
                    no_values(config);
                }
                pause(std::chrono::seconds(config.poll_seconds), changes);
                break;
            }
            case Answer::Kind::refused:
                problem(answer.text);
                no_values(config);
                report(true, address);
                pause(std::chrono::seconds(config.poll_seconds), changes);
                break;
            case Answer::Kind::lost:
                connection.reset();
                if (reused) {
                    break;  // ask again at once, on a new connection; offline only if that fails too
                }
                problem("lost the PLC: " + answer.text);
                no_values(config);
                report(true, address);
                pause(std::chrono::seconds(RETRY_S), changes);
                break;
        }
    }
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Plc: the reader stopped: %s", e.what());
}
