#include "digital_output.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <gio/gio.h>
#include <syslog.h>

static constexpr const char* PORT_API = "http://127.0.0.12/axis-cgi/io/portmanagement.cgi";
// Each request may hold up the main loop this long at most. The camera
// answers a request to itself in milliseconds.
static constexpr std::chrono::milliseconds TIMEOUT{2000};

// The camera gives each app that asks a VAPIX account over D-Bus (the
// manifest lists the method, resources.dbus). The account's name may only
// have letters, digits and dashes, so "my_app" asks for "my-app".
static std::string vapix_credentials(const std::string& app_name) {
    std::string account = app_name;
    std::replace_if(account.begin(), account.end(),
                    [](unsigned char c) { return !std::isalnum(c); }, '-');
    GError* error = nullptr;
    Handle<GDBusConnection, g_object_unref> bus(g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error));
    if (!bus) {
        throw_error("Could not connect to D-Bus", error);
    }
    Handle<GVariant, g_variant_unref> result(g_dbus_connection_call_sync(
        bus.get(), "com.axis.HTTPConf1", "/com/axis/HTTPConf1/VAPIXServiceAccounts1",
        "com.axis.HTTPConf1.VAPIXServiceAccounts1", "GetCredentials", g_variant_new("(s)", account.c_str()),
        G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, -1, nullptr, &error));
    if (!result) {
        throw_error("Could not get a VAPIX account '" + account + "'", error);
    }
    const gchar* text = nullptr;
    g_variant_get(result.get(), "(&s)", &text);  // "user:password", owned by result
    return text;
}

// libcurl hands over the answer in pieces.
static size_t on_data(char* data, size_t size, size_t count, void* answer) noexcept {
    try {
        static_cast<std::string*>(answer)->append(data, size * count);
        return size * count;
    } catch (...) {
        return 0;  // tells libcurl to stop
    }
}

DigitalOutput::DigitalOutput(App& app, const std::string& app_name, std::vector<OutputStateSpec> states)
    : states_(std::move(states)) {
    (void)app;
    credentials_ = vapix_credentials(app_name);
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        throw std::runtime_error("Could not start libcurl");
    }
    curl_.reset(curl_easy_init());
    headers_.reset(curl_slist_append(nullptr, "Content-Type: application/json"));
    // The options that are the same for every request. Basic authentication
    // is fine here: the request never leaves the camera.
    if (!curl_ || !headers_ || curl_easy_setopt(curl_.get(), CURLOPT_URL, PORT_API) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_USERPWD, credentials_.c_str()) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_BASIC)) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_HTTPHEADER, headers_.get()) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_WRITEFUNCTION, on_data) != CURLE_OK) {
        throw std::runtime_error("Could not set up libcurl");
    }
    syslog(LOG_INFO, "Output: got a VAPIX account from the camera");
}

DigitalOutput::~DigitalOutput() {
    curl_.reset();
    curl_global_cleanup();
}

// --- VAPIX --------------------------------------------------------------------

// Sends one request to the I/O port management API and returns the "data" of
// its answer, or nothing after logging why not.
DigitalOutput::Json DigitalOutput::port_api(Json request, std::chrono::milliseconds timeout) {
    char* text = request ? json_dumps(request.get(), JSON_COMPACT) : nullptr;
    if (!text) {
        syslog(LOG_ERR, "Output: could not build the request");
        return nullptr;
    }
    std::string body = text;
    std::free(text);
    std::string answer;
    long status  = 0;
    CURLcode res = curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDS, body.c_str());
    if (res == CURLE_OK) {
        res = curl_easy_setopt(curl_.get(), CURLOPT_WRITEDATA, &answer);
    }
    if (res == CURLE_OK) {
        res = curl_easy_setopt(curl_.get(), CURLOPT_TIMEOUT_MS, static_cast<long>(std::max<long>(timeout.count(), 1)));
    }
    if (res == CURLE_OK) {
        res = curl_easy_perform(curl_.get());
    }
    if (res == CURLE_OK) {
        res = curl_easy_getinfo(curl_.get(), CURLINFO_RESPONSE_CODE, &status);
    }
    if (res != CURLE_OK) {
        syslog(LOG_ERR, "Output: VAPIX request failed: %s", curl_easy_strerror(res));
        return nullptr;
    }
    if (status != 200) {
        syslog(LOG_ERR, "Output: VAPIX answered HTTP %ld: %s", status, answer.c_str());
        return nullptr;
    }
    // The API answers 200 even when it refuses: then there is an "error".
    json_error_t parse_error;
    Json reply(json_loads(answer.c_str(), 0, &parse_error));
    if (!reply) {
        syslog(LOG_ERR, "Output: VAPIX answer is not JSON: %s", parse_error.text);
        return nullptr;
    }
    if (json_t* error = json_object_get(reply.get(), "error")) {
        const char* message = json_string_value(json_object_get(error, "message"));
        syslog(LOG_ERR, "Output: VAPIX refused %s: %s (code %d)",
               json_string_value(json_object_get(reply.get(), "method")), message ? message : "?",
               static_cast<int>(json_integer_value(json_object_get(error, "code"))));
        return nullptr;
    }
    return Json(json_incref(json_object_get(reply.get(), "data")));
}

// The API numbers ports from 0, as text: the web page's port 2 is "1".
static std::string port_id(int port) {
    return std::to_string(port - 1);
}

// Is the port an output, and which circuit state is active? The one that
// isn't its normal state: "closed" when the normal state is "open".
bool DigitalOutput::find_port() {
    Json data = port_api(Json(json_pack("{s:s, s:s}", "apiVersion", "1.0", "method", "getPorts")), TIMEOUT);
    if (!data) {
        return false;
    }
    std::string id = port_id(port_);
    size_t i;
    json_t* item;
    json_array_foreach(json_object_get(data.get(), "items"), i, item) {
        const char* item_id = json_string_value(json_object_get(item, "port"));
        if (!item_id || id != item_id) {
            continue;
        }
        const char* direction = json_string_value(json_object_get(item, "direction"));
        const char* normal    = json_string_value(json_object_get(item, "normalState"));
        if (!direction || std::string(direction) != "output") {
            syslog(LOG_ERR, "Output: port %d is not an output (direction: %s)", port_, direction ? direction : "?");
            return false;
        }
        bool normal_closed = normal && std::string(normal) == "closed";
        off_state_         = normal_closed ? "closed" : "open";
        on_state_          = normal_closed ? "open" : "closed";
        return true;
    }
    syslog(LOG_ERR, "Output: the camera has no I/O port %d", port_);
    return false;
}

bool DigitalOutput::set_output(bool active, std::chrono::milliseconds timeout) {
    std::string id = port_id(port_);
    Json data      = port_api(Json(json_pack("{s:s, s:s, s:{s:[{s:s, s:s}]}}", "apiVersion", "1.0", "method",
                                             "setPorts", "params", "ports", "port", id.c_str(), "state",
                                             (active ? on_state_ : off_state_).c_str())),
                              timeout);
    if (data) {
        output_ = active;
    }
    return data != nullptr;
}

// Active for PulseMs, then back to normal: the camera runs the sequence, so
// the pulse is as long as asked even if the app is busy.
void DigitalOutput::pulse() {
    std::string id = port_id(port_);
    Json data      = port_api(Json(json_pack("{s:s, s:s, s:{s:s, s:[{s:s, s:i}, {s:s, s:i}]}}", "apiVersion",
                                             "1.0", "method", "setStateSequence", "params", "port", id.c_str(),
                                             "sequence", "state", on_state_.c_str(), "time", pulse_ms_, "state",
                                             off_state_.c_str(), "time", 0)),
                              TIMEOUT);
    if (data) {
        output_ = false;  // where the sequence ends
        syslog(LOG_INFO, "Output %d: pulse of %d ms (%s on)", port_, pulse_ms_, label_.c_str());
    }
}

// --- The logic ------------------------------------------------------------------

void DigitalOutput::on_settings(const Settings& settings) {
    int port            = settings.number("Output_Port", 2, 1, 64);
    std::string follows = settings.text("Output_Follows");
    std::string mode    = settings.text("Output_Mode", "follow");
    int pulse_ms        = settings.number("Output_PulseMs", 1000, 100, 60000);
    Mode new_mode       = mode == "invert" ? Mode::invert : mode == "pulse" ? Mode::pulse : Mode::follow;
    if (configured_ && port == port_ && follows == follows_ && new_mode == mode_ && pulse_ms == pulse_ms_) {
        return;  // another part's settings changed
    }
    if (configured_ && port != port_ && usable_) {
        set_output(false, TIMEOUT);  // leave the old port off
    }
    bool new_port = !configured_ || port != port_;
    configured_   = true;
    port_         = port;
    follows_      = follows;
    mode_         = new_mode;
    pulse_ms_     = pulse_ms;

    key_.clear();
    label_.clear();
    for (const OutputStateSpec& state : states_) {
        std::string key = state.source + "/" + state.name;
        if (follows_.empty() || follows_ == key || follows_ == state.label) {
            key_   = key;
            label_ = state.label;
            break;
        }
    }
    const char* mode_name = mode_ == Mode::invert ? "invert" : mode_ == Mode::pulse ? "pulse" : "follow";
    if (key_.empty()) {
        syslog(LOG_WARNING, "Output: there is no state '%s'; output %d stays off", follows_.c_str(), port_);
    } else {
        syslog(LOG_INFO, "Output: port %d follows %s (%s), mode %s", port_, label_.c_str(), key_.c_str(),
               mode_name);
    }
    if (new_port) {
        output_.reset();
        usable_ = find_port();
    }
    apply(false);
}

void DigitalOutput::on_message(const Message& message) {
    const StateChange* state = std::get_if<StateChange>(&message);
    if (!state) {
        return;  // readings and detections don't switch outputs
    }
    std::string key = state->source + "/" + state->name;
    auto before     = known_.find(key);
    bool changed    = before == known_.end() || before->second != state->active;
    known_[key]     = state->active;
    if (key == key_ && changed) {
        // The first report after the start is no change: it never pulses.
        apply(state->active && !state->initial);
    }
}

// Sets the output from the followed state. `turned_on` is true only when the
// state has just turned on: that, and only that, starts a pulse.
void DigitalOutput::apply(bool turned_on) {
    if (!usable_) {
        return;
    }
    auto it = key_.empty() ? known_.end() : known_.find(key_);
    if (it == known_.end() || mode_ == Mode::pulse) {
        if (turned_on) {
            pulse();
        } else if (output_ != false && set_output(false, TIMEOUT)) {
            syslog(LOG_INFO, "Output %d: inactive", port_);  // nothing to follow yet, or between pulses
        }
        return;
    }
    bool want = mode_ == Mode::follow ? it->second : !it->second;
    if (output_ != want && set_output(want, TIMEOUT)) {
        syslog(LOG_INFO, "Output %d: %s (%s %s)", port_, want ? "active" : "inactive", label_.c_str(),
               it->second ? "on" : "off");
    }
}

// The app is stopping: no output stays on after it's gone.
void DigitalOutput::finish(Clock::time_point deadline) {
    if (!usable_ || output_ == false) {
        return;
    }
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if (set_output(false, std::clamp(left, std::chrono::milliseconds(100), TIMEOUT))) {
        syslog(LOG_INFO, "Output %d: inactive (stopping)", port_);
    }
}
