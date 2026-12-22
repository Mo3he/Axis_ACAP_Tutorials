#include "enip_reader.h"

#include <algorithm>
#include <chrono>
#include <libplctag.h>
#include <syslog.h>

static constexpr int TIMEOUT_MS  = 2000;  // for connecting, and for an answer
static constexpr int RETRY_S     = 5;     // between tries while the PLC is away
static constexpr size_t MAX_TAGS = 4;

static std::string trimmed(std::string text) {
    text.erase(0, text.find_first_not_of(" \t"));
    text.erase(text.find_last_not_of(" \t") + 1);
    return text;
}

// Is the PLC or the network the problem? libplctag answers every problem with
// a negative status. The others are about one tag, such as a name the PLC
// doesn't have or an array index past the end: the PLC did answer.
static bool is_connection_problem(int status) {
    switch (status) {
        case PLCTAG_ERR_TIMEOUT:
        case PLCTAG_ERR_BAD_CONNECTION:
        case PLCTAG_ERR_BAD_GATEWAY:
        case PLCTAG_ERR_BAD_DEVICE:
        case PLCTAG_ERR_BAD_REPLY:
        case PLCTAG_ERR_BAD_STATUS:
        case PLCTAG_ERR_NO_RESOURCES:
        case PLCTAG_ERR_REMOTE_ERR:
        case PLCTAG_ERR_ABORT:
        case PLCTAG_ERR_OPEN:
        case PLCTAG_ERR_CLOSE:
        case PLCTAG_ERR_READ:
        case PLCTAG_ERR_WRITE: return true;
        default: return false;
    }
}

// The PLC sends each value's data type along, as a number.
static std::string type_name(int code) {
    switch (code) {
        case 0xC1: return "BOOL";
        case 0xC2: return "SINT";
        case 0xC3: return "INT";
        case 0xC4: return "DINT";
        case 0xC5: return "LINT";
        case 0xCA: return "REAL";
        case 0xCB: return "LREAL";
        default: return "another type";
    }
}

EnipReader::EnipReader(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {
    plc_tag_set_debug_level(PLCTAG_DEBUG_NONE);
    registration_.emplace(app.add_worker(*this));
    thread_ = std::jthread([this](std::stop_token stop) { poll(stop); });
}

EnipReader::~EnipReader() {
    stop_and_join();
}

void EnipReader::stop_and_join() {
    thread_.request_stop();
    if (thread_.joinable()) {
        thread_.join();  // a request that waits for its answer ends within TIMEOUT_MS
        plc_tag_shutdown();
    }
}

// Reads "Name:TYPE;Name:TYPE" into a list, and logs each entry it can't use.
std::vector<EnipReader::TagSpec> EnipReader::parse_tags(const std::string& text) {
    std::vector<TagSpec> tags;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end       = std::min(text.find(';', start), text.size());
        std::string item = trimmed(text.substr(start, end - start));
        start            = end + 1;
        if (item.empty()) {
            continue;
        }
        // The last colon: a program tag has one in its name, Program:Main.Count.
        size_t colon = item.rfind(':');
        std::string name = trimmed(item.substr(0, colon));
        std::string type = colon == std::string::npos ? "" : trimmed(item.substr(colon + 1));
        for (char& c : type) {
            c = g_ascii_toupper(c);
        }
        // The name goes into libplctag's attribute text, where & and = have a
        // meaning, so only the characters a tag name has are allowed.
        bool valid = !name.empty();
        for (char c : name) {
            valid = valid && (g_ascii_isalnum(c) || c == '_' || c == '.' || c == '[' || c == ']' || c == ':');
        }
        if (!valid) {
            syslog(LOG_WARNING, "Enip: '%s' isn't a tag name", name.c_str());
        } else if (tags.size() == MAX_TAGS) {
            syslog(LOG_WARNING, "Enip: %s left out: %zu tags at most", name.c_str(), MAX_TAGS);
        } else if (type == "DINT") {
            tags.push_back({name, Type::dint});
        } else if (type == "INT") {
            tags.push_back({name, Type::int16});
        } else if (type == "REAL") {
            tags.push_back({name, Type::real});
        } else if (type == "BOOL") {
            tags.push_back({name, Type::boolean});
        } else {
            syslog(LOG_WARNING, "Enip: %s needs a type: %s:DINT, INT, REAL or BOOL", name.c_str(), name.c_str());
        }
    }
    return tags;
}

void EnipReader::on_settings(const Settings& settings) {
    Config config;
    config.address      = trimmed(settings.text("Enip_Address"));
    config.port         = settings.number("Enip_Port", 44818, 1, 65535);
    config.path         = trimmed(settings.text("Enip_Path", "1,0"));
    config.poll_seconds = settings.number("Enip_PollSeconds", 1, 1, 60);
    if ((config.address + config.path).find_first_of("&=") != std::string::npos) {
        syslog(LOG_WARNING, "Enip: Enip_Address and Enip_Path can't contain & or =: not reading");
        config.address.clear();
    }
    config.tags = parse_tags(settings.text("Enip_Tags"));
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
        syslog(LOG_INFO, "Enip: no address set (Enip_Address): not reading");
    } else {
        syslog(LOG_INFO, "Enip: %s:%d, path %s, %zu tag(s) every %d s", config.address.c_str(), config.port,
               config.path.c_str(), config.tags.size(), config.poll_seconds);
    }
}

// --- The worker ----------------------------------------------------------

void EnipReader::OpenTag::close() {
    if (handle > 0) {
        plc_tag_destroy(handle);
    }
    handle = 0;
}

// Opens a tag. The first one also connects to the PLC. Returns libplctag's
// status: below 0 is a problem.
int EnipReader::open(OpenTag& tag, const Config& config) {
    std::string attributes = "protocol=ab-eip&plc=controllogix&gateway=" + config.address + ":" +
                             std::to_string(config.port) + "&path=" + config.path + "&name=" + tag.spec.name;
    int32_t handle = plc_tag_create(attributes.c_str(), TIMEOUT_MS);
    if (handle < 0) {
        return handle;
    }
    tag.handle = handle;
    return PLCTAG_STATUS_OK;
}

// Is the tag in the PLC the type that Enip_Tags says? Read as another type,
// the bytes would make a number that looks real and is wrong. Returns what is
// wrong, or nothing.
std::string EnipReader::wrong_type(const OpenTag& tag) {
    int expected = 0xC4, size = 4;
    switch (tag.spec.type) {
        case Type::dint: break;
        case Type::int16: expected = 0xC3, size = 2; break;
        case Type::real: expected = 0xCA; break;
        case Type::boolean: expected = 0xC1, size = 1; break;
    }
    // One bit of a number, such as Status.3, has the number's type.
    size_t dot     = tag.spec.name.rfind('.');
    const bool bit = tag.spec.type == Type::boolean && dot != std::string::npos && dot + 1 < tag.spec.name.size() &&
                     tag.spec.name.find_first_not_of("0123456789", dot + 1) == std::string::npos;
    uint8_t type[64] = {};
    int length       = plc_tag_get_byte_array_attribute(tag.handle, "raw_tag_type_bytes", type, sizeof(type));
    if (!bit && length >= 1 && type[0] != expected) {
        return "it is " + type_name(type[0]) + " in the PLC, not " + type_name(expected);
    }
    if (plc_tag_get_size(tag.handle) < size) {
        return "the PLC sent too little for " + type_name(expected);
    }
    return "";
}

// The value libplctag read last, as the tag's type.
Value EnipReader::value_of(const OpenTag& tag) {
    switch (tag.spec.type) {
        case Type::dint: return static_cast<double>(plc_tag_get_int32(tag.handle, 0));
        case Type::int16: return static_cast<double>(plc_tag_get_int16(tag.handle, 0));
        case Type::boolean: return plc_tag_get_uint8(tag.handle, 0) != 0;
        case Type::real: break;
    }
    // A REAL has about 7 digits: 24.8 comes as 24.7999992. Round it to those.
    char text[32];
    g_ascii_formatd(text, sizeof(text), "%.7g", static_cast<double>(plc_tag_get_float32(tag.handle, 0)));
    return g_ascii_strtod(text, nullptr);
}

// A problem is logged once, not at every try.
void EnipReader::problem(const std::string& text) {
    if (text != last_problem_) {
        last_problem_ = text;
        syslog(LOG_WARNING, "Enip: %s", text.c_str());
    }
}

void EnipReader::report(bool offline, const std::string& address) {
    if (offline_ == offline && address == address_) {
        return;
    }
    bool first = !offline_;
    offline_   = offline;
    address_   = address;  // another PLC is news too, even with the same state
    if (!address.empty()) {
        syslog(LOG_INFO, "Enip: PLC %s (%s)", offline ? "unreachable" : "reachable", address.c_str());
    }
    app_.post(StateChange{instance_, "offline", "PLC unreachable", offline, first, {{"address", address}}});
}

// A tag that had a value has none now. "--" takes the place of the last
// number, which would otherwise stay on the video as if it were still true.
void EnipReader::no_value(OpenTag& tag, size_t index) {
    if (tag.logged) {
        tag.logged = false;
        app_.post(Observation{instance_, "tag" + std::to_string(index + 1), tag.spec.name, std::string("--"), ""});
    }
}

// Open the tags, read them, hand over the values, wait, repeat.
void EnipReader::poll(std::stop_token stop) try {
    using Clock = std::chrono::steady_clock;
    std::vector<OpenTag> tags;
    unsigned used = 0;  // which settings the tags were made from
    Clock::time_point next_open;

    while (!stop.stop_requested()) {
        Config config;
        bool changed = false;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, stop, [&] { return changes_ > 0; });
            if (stop.stop_requested()) {
                break;
            }
            config  = config_;
            changed = used != changes_;
            used    = changes_;
        }
        if (changed) {
            for (size_t i = 0; i < tags.size(); i++) {
                no_value(tags[i], i);  // the old settings' numbers don't stay on the video
            }
            tags.clear();
            for (const TagSpec& spec : config.tags) {
                tags.emplace_back(spec);
            }
            last_problem_.clear();
            next_open = {};
        }
        // Sleeps, but wakes early when the app stops or the settings change.
        auto pause = [&](int seconds) {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, stop, std::chrono::seconds(seconds), [&] { return changes_ != used; });
        };
        std::string address = config.address + ":" + std::to_string(config.port);
        if (config.address.empty() || tags.empty()) {
            if (offline_ == true) {
                report(false, "");  // not reading: nothing is unreachable
            }
            pause(RETRY_S);
            continue;
        }

        // Tags that aren't open (a wrong name, or the PLC was away) are tried
        // again every RETRY_S; the open ones are read every time.
        const bool try_open = Clock::now() >= next_open;
        if (try_open) {
            next_open = Clock::now() + std::chrono::seconds(RETRY_S);
        }
        int lost = PLCTAG_STATUS_OK;  // set when the PLC itself doesn't answer
        for (size_t i = 0; i < tags.size() && lost == PLCTAG_STATUS_OK && !stop.stop_requested(); i++) {
            OpenTag& tag = tags[i];
            if (tag.handle <= 0 && !try_open) {
                continue;
            }
            int status = tag.handle > 0 ? PLCTAG_STATUS_OK : open(tag, config);
            if (status == PLCTAG_STATUS_OK) {
                status = plc_tag_read(tag.handle, TIMEOUT_MS);
            }
            std::string wrong = status == PLCTAG_STATUS_OK ? wrong_type(tag) : "";
            if (status == PLCTAG_STATUS_OK && wrong.empty()) {
                Value value = value_of(tag);
                if (!tag.logged) {
                    syslog(LOG_INFO, "Enip: read %s %s", tag.spec.name.c_str(), to_text(value).c_str());
                }
                tag.logged = true;
                tag.problem.clear();
                report(false, address);
                app_.post(Observation{instance_, "tag" + std::to_string(i + 1), tag.spec.name, value, ""});
            } else if (!is_connection_problem(status)) {
                tag.close();
                no_value(tag, i);
                std::string text = "can't read tag " + tag.spec.name + ": " +
                                   (wrong.empty() ? plc_tag_decode_error(status) : wrong);
                if (status == PLCTAG_ERR_BAD_PARAM) {
                    text += " (if every tag has this: is Enip_Path right?)";
                }
                if (text != tag.problem) {
                    tag.problem = text;
                    syslog(LOG_WARNING, "Enip: %s", text.c_str());
                }
                report(false, address);  // the PLC did answer
            } else {
                lost = status;
            }
        }
        if (stop.stop_requested()) {
            break;
        }
        if (lost != PLCTAG_STATUS_OK) {
            for (size_t i = 0; i < tags.size(); i++) {
                tags[i].close();
                no_value(tags[i], i);
            }
            next_open = {};
            problem("no answer from the PLC at " + address + ": " + plc_tag_decode_error(lost) +
                    "; trying again every " + std::to_string(RETRY_S) + " s");
            report(true, address);
            pause(RETRY_S);
            continue;
        }
        last_problem_.clear();
        pause(config.poll_seconds);
    }
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Enip: the reader stopped: %s", e.what());
}
