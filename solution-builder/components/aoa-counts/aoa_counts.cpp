#include "aoa_counts.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <ctime>
#include <gio/gio.h>
#include <syslog.h>

static constexpr const char* AOA_API  = "http://127.0.0.12/local/objectanalytics/control.cgi";
static constexpr guint CHECK_SECONDS  = 30;
static constexpr int NO_SUCH_METHOD   = 2005;  // an older AOA
// Each request may hold up the main loop this long at most. The camera
// answers a request to itself in milliseconds.
static constexpr long TIMEOUT_MS = 2000;

// The camera gives each app that asks a VAPIX account over D-Bus (the
// manifest lists the method, resources.dbus). The account's name may only
// have letters, digits and dashes, so "my_app" asks for "my-app".
static std::string vapix_credentials(const std::string& app_name) {
    std::string account = app_name;
    std::replace_if(account.begin(), account.end(), [](unsigned char c) { return !std::isalnum(c); }, '-');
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

static std::string text_of(const json_t* object, const char* key) {
    const char* text = json_string_value(json_object_get(object, key));
    return text ? text : "";
}

AoaCounts::AoaCounts(App& app, std::string instance, const std::string& app_name)
    : app_(app), instance_(std::move(instance)), credentials_(vapix_credentials(app_name)) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        throw std::runtime_error("Could not start libcurl");
    }
    curl_.reset(curl_easy_init());
    headers_.reset(curl_slist_append(nullptr, "Content-Type: application/json"));
    // Basic authentication is fine here: the request never leaves the camera.
    if (!curl_ || !headers_ || curl_easy_setopt(curl_.get(), CURLOPT_URL, AOA_API) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_USERPWD, credentials_.c_str()) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_BASIC)) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_HTTPHEADER, headers_.get()) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_TIMEOUT_MS, TIMEOUT_MS) != CURLE_OK ||
        curl_easy_setopt(curl_.get(), CURLOPT_WRITEFUNCTION, on_data) != CURLE_OK) {
        throw std::runtime_error("Could not set up libcurl");
    }
    events_.reset(ax_event_handler_new());
    if (!events_) {
        throw std::runtime_error("Could not connect to the event system");
    }
    timer_ = g_timeout_add_seconds(CHECK_SECONDS, on_timer, this);
}

AoaCounts::~AoaCounts() {
    g_source_remove(timer_);
    if (crossing_) {
        g_source_remove(crossing_);
    }
    save();
    events_.reset();  // ends the subscriptions too
    curl_.reset();
    curl_global_cleanup();
}

void AoaCounts::on_settings(const Settings& settings) {
    zero_hour_ = settings.number("Aoa_ZeroHour", 0, 0, 24);
    Config config;
    config.scenario     = settings.number("Aoa_Scenario", 1, INT_MIN, INT_MAX);
    config.scenario_out = settings.number("Aoa_ScenarioOut", 0, INT_MIN, INT_MAX);
    config.human        = settings.text("Aoa_Class", "human") != "total";
    if (config == config_) {
        return;  // another part's settings changed
    }
    save();
    disconnect();
    config_ = config;
    count_.reset();  // the old count says nothing about the new scenario
    lines_.reset();
    load();
    connected_ = connect();
}

// Every 30 seconds: is AOA still there, and does it agree?
gboolean AoaCounts::on_timer(gpointer data) noexcept {
    AoaCounts& self = *static_cast<AoaCounts*>(data);
    try {
        if (!self.connected_) {
            self.connected_ = self.connect();
        } else if (!self.read()) {
            self.disconnect();
        }
        self.start_the_day();
        self.save();
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Aoa: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// --- Asking AOA -------------------------------------------------------------------

// Sends one request and returns the "data" of the answer, or nothing after
// reporting why not.
AoaCounts::Json AoaCounts::aoa_api(const char* method, int scenario) {
    error_code_ = 0;
    Json request(json_pack("{s:s, s:s}", "apiVersion", "1.0", "method", method));
    if (request && scenario != 0) {  // an ID can also be negative
        json_object_set_new(request.get(), "params", json_pack("{s:i}", "scenario", scenario));
    }
    char* text = request ? json_dumps(request.get(), JSON_COMPACT) : nullptr;
    if (!text) {
        fail("could not build the request");
        return nullptr;
    }
    std::string body = text, answer;
    std::free(text);
    long status  = 0;
    CURLcode res = curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDS, body.c_str());
    if (res == CURLE_OK) {
        res = curl_easy_setopt(curl_.get(), CURLOPT_WRITEDATA, &answer);
    }
    if (res == CURLE_OK) {
        res = curl_easy_perform(curl_.get());
    }
    if (res == CURLE_OK) {
        res = curl_easy_getinfo(curl_.get(), CURLINFO_RESPONSE_CODE, &status);
    }
    if (res != CURLE_OK) {
        fail(std::string("no answer: ") + curl_easy_strerror(res));
        return nullptr;
    }
    if (status != 200) {
        fail(status == 404   ? "not installed on this camera"
             : status >= 500 ? "not running: start it on the camera's Apps page"
                             : "HTTP " + std::to_string(status));
        return nullptr;
    }
    // The API answers 200 even when it refuses: then there is an "error".
    Json reply(json_loads(answer.c_str(), 0, nullptr));
    if (json_t* error = json_object_get(reply.get(), "error")) {
        json_t* code = json_object_get(error, "code");  // a string in some versions
        error_code_  = json_is_string(code) ? std::atoi(json_string_value(code))
                                            : static_cast<int>(json_integer_value(code));
        if (error_code_ != NO_SUCH_METHOD) {
            fail(text_of(error, "message") + " (code " + std::to_string(error_code_) + ")");
        }
        return nullptr;
    }
    Json data(json_incref(json_object_get(reply.get(), "data")));
    if (!data) {
        fail("an answer without data");
    }
    return data;
}

// Finds a scenario in AOA's configuration, notes its type, and gives the
// name its events have, such as Device1Scenario2.
bool AoaCounts::find_scenario(const Json& config, int id, std::string& topic) {
    std::string known;
    size_t i;
    json_t* item;
    json_array_foreach(json_object_get(config.get(), "scenarios"), i, item) {
        int item_id      = static_cast<int>(json_integer_value(json_object_get(item, "id")));
        std::string type = text_of(item, "type");
        known += (known.empty() ? "" : ", ") + std::to_string(item_id) + " (" + type + ")";
        if (item_id != id) {
            continue;
        }
        // Some versions write the type with other capitals.
        bool line = g_ascii_strcasecmp(type.c_str(), "crosslineCounting") == 0;
        if (!line && g_ascii_strcasecmp(type.c_str(), "occupancyInArea") != 0) {
            return fail("scenario " + std::to_string(id) + " is of type " + type + ", which doesn't count");
        }
        if (config_.scenario_out != 0 && !line) {
            return fail("in minus out needs two crossline counting scenarios, and " + std::to_string(id) +
                        " is of type " + type);
        }
        occupancy_    = !line;
        json_t* image = json_array_get(json_object_get(item, "devices"), 0);
        auto device   = std::max<json_int_t>(json_integer_value(json_object_get(image, "id")), 1);
        topic         = "Device" + std::to_string(device) + "Scenario" + std::to_string(id);
        return true;
    }
    return fail("there is no scenario " + std::to_string(id) + ". There is: " + (known.empty() ? "none" : known));
}

bool AoaCounts::connect() {
    bool two = config_.scenario_out != 0;
    if (two && config_.scenario == config_.scenario_out) {
        return fail("in and out are the same scenario");
    }
    Json config = aoa_api("getConfiguration");
    std::array<std::string, 2> topics;
    if (!config || !find_scenario(config, config_.scenario, topics[0]) ||
        (two && !find_scenario(config, config_.scenario_out, topics[1]))) {
        return false;
    }
    // Subscribe before reading, so no change falls in between.
    if (!subscribe(topics[0], subscriptions_[0]) || (two && !subscribe(topics[1], subscriptions_[1])) || !read()) {
        disconnect();
        return false;
    }
    syslog(LOG_INFO, "Aoa: using scenario %d%s (%s), counting %s", config_.scenario,
           two ? (" for in and " + std::to_string(config_.scenario_out) + " for out").c_str() : "",
           occupancy_ ? "occupancy in area" : "crossline", config_.human ? "people" : "all objects");
    return true;
}

// A new event handler instead of ax_event_handler_unsubscribe(), which blocks
// the main loop. Freeing the old one ends its subscriptions.
void AoaCounts::disconnect() {
    connected_ = false;
    if (crossing_) {
        g_source_remove(crossing_);
        crossing_ = 0;
    }
    if (subscriptions_[0] || subscriptions_[1]) {
        subscriptions_ = {};
        events_.reset(ax_event_handler_new());
        if (!events_) {
            throw std::runtime_error("Could not connect to the event system");
        }
    }
}

// --- The count ----------------------------------------------------------------------

bool AoaCounts::read() {
    if (occupancy_) {
        return read_occupancy();
    }
    Lines now;
    if (!read_line(config_.scenario, now[0]) ||
        (config_.scenario_out != 0 && !read_line(config_.scenario_out, now[1]))) {
        return false;
    }
    if (config_.scenario_out != 0) {
        in_minus_out(now);
    } else {
        set_count(now[0].total);
    }
    return true;
}

bool AoaCounts::read_occupancy() {
    Json data = aoa_api("getOccupancy", config_.scenario);
    if (!data) {
        if (error_code_ != NO_SUCH_METHOD) {
            return false;
        }
        if (unavailable_.value_or(true)) {
            fail("this version only tells the count when it changes: waiting for that");
        }
        return true;  // an older AOA can't be asked, but its events have the count
    }
    json_t* value = json_object_get(data.get(), key());
    if (!json_is_integer(value)) {
        return fail("scenario " + std::to_string(config_.scenario) + " doesn't count " + what());
    }
    set_count(json_integer_value(value));
    return true;
}

bool AoaCounts::read_line(int scenario, Line& line) {
    Json data = aoa_api("getAccumulatedCounts", scenario);
    if (!data) {
        return error_code_ == NO_SUCH_METHOD ? fail("this version can't tell its line counts: update it") : false;
    }
    json_t* total = json_object_get(data.get(), config_.human ? "totalHuman" : "total");
    if (!json_is_integer(total)) {
        return fail("scenario " + std::to_string(scenario) + " doesn't count " + what());
    }
    // As seconds: the same moment can be written in more than one time zone.
    std::string reset = text_of(data.get(), "resetTime");
    if (GDateTime* time = g_date_time_new_from_iso8601(reset.c_str(), nullptr)) {
        reset = std::to_string(g_date_time_to_unix(time));
        g_date_time_unref(time);
    }
    line = {json_integer_value(total), reset};
    return true;
}

// AOA only knows the totals, not how many are inside: add what is new since
// the last reading. AOA can set a total back to 0, by hand or every day; then
// everything in the new total is new.
void AoaCounts::in_minus_out(const Lines& now) {
    auto news = [&](size_t i) {
        const Line& before = (*lines_)[i];
        bool was_reset     = now[i].total < before.total || now[i].reset != before.reset;
        return was_reset ? now[i].total : now[i].total - before.total;
    };
    int64_t count = count_.value_or(0);
    if (lines_) {
        count = std::max<int64_t>(count + news(0) - news(1), 0);
    } else {
        syslog(LOG_INFO, "Aoa: in minus out starts at 0");
    }
    unsaved_ = unsaved_ || lines_ != now;
    lines_   = now;
    set_count(count);
}

// In minus out: a missed person would stay in the count for ever, so it can
// start at 0 again every day, at an hour when nobody is inside.
void AoaCounts::start_the_day() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    bool new_hour = last_hour_ >= 0 && last_hour_ != local.tm_hour;
    last_hour_    = local.tm_hour;
    if (!lines_ || !new_hour || zero_hour_ == 0 || local.tm_hour != zero_hour_ % 24) {
        return;
    }
    syslog(LOG_INFO, "Aoa: a new day, in minus out starts at 0");
    unsaved_ = true;
    if (connected_) {
        set_count(0);
    } else {
        count_ = 0;  // shown when Object Analytics is back
    }
}

void AoaCounts::set_count(int64_t count) {
    report(false, "");
    if (count_ != count) {
        syslog(LOG_INFO, "Aoa: count %lld", static_cast<long long>(count));
    }
    count_ = count;
    app_.post(Observation{instance_, "count", "Count", static_cast<double>(count), ""});
}

// --- Keeping in minus out ---------------------------------------------------------

// The saved count and totals belong together. After a restart, the crossings
// the app missed are the difference between the saved totals and AOA's.
void AoaCounts::load() {
    if (config_.scenario_out == 0) {
        return;
    }
    Json saved(json_load_file(app_.storage("aoa.json").c_str(), 0, nullptr));
    int in = 0, out = 0, human = 0;
    json_int_t count = 0, total_in = 0, total_out = 0;
    const char *reset_in = nullptr, *reset_out = nullptr;
    if (saved &&
        json_unpack(saved.get(), "{s:i, s:i, s:b, s:I, s:I, s:s, s:I, s:s}", "scenario", &in, "scenario_out", &out,
                    "human", &human, "count", &count, "in", &total_in, "in_reset", &reset_in, "out", &total_out,
                    "out_reset", &reset_out) == 0 &&
        Config{in, out, human != 0} == config_ && count >= 0) {
        count_ = count;
        lines_ = Lines{Line{total_in, reset_in}, Line{total_out, reset_out}};
        syslog(LOG_INFO, "Aoa: the saved count is %lld", static_cast<long long>(count));
    }
}

// Not at every crossing: that would wear the camera's flash memory.
void AoaCounts::save() {
    if (!unsaved_ || !lines_ || !count_) {
        return;
    }
    const Line &in = (*lines_)[0], &out = (*lines_)[1];
    Json state(json_pack("{s:i, s:i, s:b, s:I, s:I, s:s, s:I, s:s}", "scenario", config_.scenario, "scenario_out",
                         config_.scenario_out, "human", config_.human ? 1 : 0, "count",
                         static_cast<json_int_t>(*count_), "in", static_cast<json_int_t>(in.total), "in_reset",
                         in.reset.c_str(), "out", static_cast<json_int_t>(out.total), "out_reset", out.reset.c_str()));
    // Writes a new file and then renames it, so that a power cut leaves a whole one.
    char* text = state ? json_dumps(state.get(), JSON_COMPACT) : nullptr;
    bool saved = text && g_file_set_contents(app_.storage("aoa.json").c_str(), text, -1, nullptr);
    std::free(text);
    if (!saved) {
        syslog(LOG_WARNING, "Aoa: could not save the count");
        return;
    }
    unsaved_ = false;
}

// --- AOA's events -----------------------------------------------------------------

// The topic is tnsaxis:CameraApplicationPlatform / ObjectAnalytics /
// Device1Scenario2, for scenario 2 on the camera's first image.
bool AoaCounts::subscribe(const std::string& topic, guint& subscription) {
    const char* levels[]    = {"CameraApplicationPlatform", "ObjectAnalytics", topic.c_str()};
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    for (size_t i = 0; i < std::size(levels); i++) {
        ax_event_key_value_set_add_key_value(set, ("topic" + std::to_string(i)).c_str(), "tnsaxis", levels[i],
                                             AX_VALUE_TYPE_STRING, nullptr);
    }
    GError* error = nullptr;
    gboolean ok   = ax_event_handler_subscribe(events_.get(), set, &subscription, on_event, this, &error);
    ax_event_key_value_set_free(set);
    if (!ok) {
        std::string why = error ? error->message : "?";
        g_clear_error(&error);
        subscription = 0;
        return fail("could not subscribe to " + topic + ": " + why);
    }
    return true;
}

// axevent calls this on the main loop. An occupancy event has the count in it.
// A crossline event only says that something crossed. The totals are read a
// moment later, once for all the events that came in the meantime.
void AoaCounts::on_event(guint subscription, AXEvent* event, gpointer data) noexcept {
    AoaCounts& self = *static_cast<AoaCounts*>(data);
    try {
        bool ours  = subscription == self.subscriptions_[0] || subscription == self.subscriptions_[1];
        gint count = 0;
        if (ours && self.connected_) {
            if (!self.occupancy_) {
                if (self.crossing_ == 0) {
                    self.crossing_ = g_timeout_add(200, on_crossing, &self);
                }
            } else if (ax_event_key_value_set_get_integer(ax_event_get_key_value_set(event), self.key(), nullptr,
                                                          &count, nullptr)) {
                self.set_count(count);
            }
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Aoa: %s", e.what());
    }
    ax_event_free(event);
}

gboolean AoaCounts::on_crossing(gpointer data) noexcept {
    AoaCounts& self = *static_cast<AoaCounts*>(data);
    self.crossing_  = 0;
    try {
        if (self.connected_ && !self.read()) {
            self.disconnect();  // on_timer() tries again
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Aoa: %s", e.what());
    }
    return G_SOURCE_REMOVE;
}

// --- Reporting ----------------------------------------------------------------------

// Always false, so that a caller can return it.
bool AoaCounts::fail(const std::string& reason) {
    report(true, reason);
    app_.post(Observation{instance_, "count", "Count", std::string("--"), ""});
    return false;
}

void AoaCounts::report(bool unavailable, const std::string& reason) {
    if (unavailable_ == unavailable && reason == reason_) {
        return;
    }
    if (unavailable) {
        syslog(LOG_WARNING, "Aoa: no count: AXIS Object Analytics: %s", reason.c_str());
    }
    bool first   = !unavailable_;
    unavailable_ = unavailable;
    reason_      = reason;
    app_.post(StateChange{instance_, "unavailable", "Count unavailable", unavailable, first, {{"reason", reason}}});
}
