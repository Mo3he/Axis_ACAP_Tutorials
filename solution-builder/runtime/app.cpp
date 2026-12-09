#include "app.h"

#include <algorithm>
#include <cstdlib>
#include <glib-unix.h>
#include <sys/eventfd.h>
#include <syslog.h>
#include <unistd.h>

// At most this many state changes wait for the main loop. Readings don't
// count: only the newest one per name is kept.
static constexpr size_t MAX_WAITING = 1000;

// --- 1. The settings snapshot --------------------------------------------

std::string Settings::text(std::string_view name, std::string_view fallback) const {
    auto it = values_.find(name);
    return it != values_.end() ? it->second : std::string(fallback);
}

std::shared_ptr<const Settings> Settings::with(const std::map<std::string, std::string>& changes) const {
    auto values = values_;
    for (const auto& [name, value] : changes) {
        values[name] = value;
    }
    return std::make_shared<const Settings>(std::move(values));
}

int Settings::number(std::string_view name, int fallback, int min, int max) const {
    auto it = values_.find(name);
    if (it == values_.end() || it->second.empty()) {
        return fallback;
    }
    char* end   = nullptr;
    long number = std::strtol(it->second.c_str(), &end, 10);
    if (*end != '\0') {
        return fallback;
    }
    return static_cast<int>(std::clamp<long>(number, min, max));
}

Route::Route(std::string_view list) : all_(list == "*") {
    std::string text(list);
    if (all_) {
        return;
    }
    size_t start = 0;
    while (start <= text.size()) {
        size_t end      = text.find(',', start);
        std::string key = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        key.erase(0, key.find_first_not_of(' '));
        key.erase(key.find_last_not_of(' ') + 1);
        if (!key.empty()) {
            keys_.push_back(key);
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
}

bool Route::allows(std::string_view key) const {
    return all_ || std::find(keys_.begin(), keys_.end(), key) != keys_.end();
}

std::string key_of(const Message& message) {
    return std::visit([](const auto& m) { return m.source + "/" + m.name; }, message);
}

void throw_error(const std::string& what, GError* error) {
    std::string message = what + ": " + (error ? error->message : "unknown error");
    if (error) {
        g_error_free(error);
    }
    throw std::runtime_error(message);
}

// --- 2. Start and stop ---------------------------------------------------

App::App(const char* name, std::vector<std::string> param_names)
    : name_(name), param_names_(std::move(param_names)), loop_(g_main_loop_new(nullptr, FALSE)) {
    // Libraries such as fontconfig (used to draw text) keep a cache; the
    // app's own writable folder is the place for it.
    std::string cache = "/usr/local/packages/" + name_ + "/localdata";
    setenv("XDG_CACHE_HOME", cache.c_str(), 1);

    GError* error = nullptr;
    params_.reset(ax_parameter_new(name, &error));
    if (!params_) {
        throw_error("Could not open the settings", error);
    }
    settings_.store(read_settings());

    // Workers wake the main loop by writing to this file descriptor.
    wake_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (wake_fd_ < 0) {
        throw std::runtime_error("Could not create the wake-up descriptor");
    }
    wake_source_ = g_unix_fd_add(wake_fd_, G_IO_IN, on_wake, this);
    sigterm_     = g_unix_signal_add(SIGTERM, on_signal, this);
    sigint_      = g_unix_signal_add(SIGINT, on_signal, this);

    for (const std::string& param : param_names_) {
        if (!ax_parameter_register_callback(params_.get(), param.c_str(), on_param_changed, this,
                                            &error)) {
            throw_error("Could not watch the setting " + param, error);
        }
    }
}

App::~App() {
    shutdown();
    params_.reset();  // removes the settings callbacks while `this` is whole
    for (guint id : {wake_source_, sigterm_, sigint_}) {
        if (id) {
            g_source_remove(id);
        }
    }
    if (wake_fd_ >= 0) {
        close(wake_fd_);
    }
}

int App::run() {
    syslog(LOG_INFO, "Running");
    g_main_loop_run(loop_.get());
    shutdown();
    syslog(LOG_INFO, "Stopped");
    return exit_code_;
}

// The order matters, and is the same however the app stops:
//   1. no more settings changes
//   2. stop the workers, so nothing new is produced
//   3. deliver what they produced, including their last state changes
//   4. let the sinks send their last messages, with a deadline
// The sinks themselves are destroyed later, by main(), in reverse order.
void App::shutdown() {
    if (shut_down_) {
        return;
    }
    shut_down_ = true;
    syslog(LOG_INFO, "Stopping");

    // Callbacks that still arrive are ignored; ax_parameter_free() removes
    // them. (Unregistering one by one is slow: it can take seconds.)
    listening_ = false;
    if (guint id = apply_source_.exchange(0)) {
        g_source_remove(id);
    }

    for (Worker* worker : std::vector<Worker*>(workers_)) {
        worker->stop_and_join();
    }

    // A rule can answer a message with a new one: deliver until all is said.
    for (int round = 0; round < 3 && pending(); ++round) {
        drain();
    }
    {
        std::lock_guard lock(mutex_);
        accepting_ = false;
    }

    auto deadline = Clock::now() + std::chrono::seconds(3);
    for (Sink* sink : sinks()) {
        try {
            sink->finish(deadline);
        } catch (const std::exception& e) {
            syslog(LOG_WARNING, "A sink failed to finish: %s", e.what());
        }
    }
}

Registration App::add_source(Source& source) {
    sources_.push_back(&source);
    source.on_settings(*settings());
    return Registration([this, &source] { std::erase(sources_, &source); });
}

Registration App::add_sink(Sink& sink, std::string route_param) {
    Route route(route_param.empty() ? "*" : settings()->text(route_param, "*"));
    sinks_.push_back({&sink, std::move(route_param), std::move(route)});
    sink.on_settings(*settings());
    return Registration([this, &sink] {
        std::erase_if(sinks_, [&sink](const Connected& c) { return c.sink == &sink; });
    });
}

// A copy of the list: a sink may add or remove sinks while it's called.
std::vector<Sink*> App::sinks() const {
    std::vector<Sink*> list;
    for (const Connected& c : sinks_) {
        list.push_back(c.sink);
    }
    return list;
}

Registration App::add_worker(Worker& worker) {
    workers_.push_back(&worker);
    return Registration([this, &worker] { std::erase(workers_, &worker); });
}

// --- 3. Settings changes -------------------------------------------------

std::shared_ptr<const Settings> App::read_settings() const {
    std::map<std::string, std::string, std::less<>> values;
    for (const std::string& param : param_names_) {
        gchar* value = nullptr;
        if (ax_parameter_get(params_.get(), param.c_str(), &value, nullptr)) {
            values[param] = value;
        }
        g_free(value);
    }
    return std::make_shared<const Settings>(std::move(values));
}

// Runs on axparameter's thread, which must not call axparameter: note the
// change, and schedule the work a moment later, once every changed setting
// has arrived.
void App::on_param_changed(const gchar* name, const gchar* value, gpointer self) noexcept {
    App* app = static_cast<App*>(self);
    if (!app->listening_ || !name || !value) {
        return;
    }
    try {
        std::string key = name;  // "Color_Area", or "root.app_name.Color_Area"
        key             = key.substr(key.rfind('.') + 1);
        std::lock_guard lock(app->changes_mutex_);
        app->changes_[key] = value;
    } catch (...) {
        return;
    }
    guint none = 0;
    guint id   = g_timeout_add(300, on_apply_settings, app);
    if (!app->apply_source_.compare_exchange_strong(none, id)) {
        g_source_remove(id);  // already scheduled
    }
}

// Calls can arrive late and out of order, so the value that came with the
// last one isn't always the current one: read each changed setting again.
// One exception: a call that only echoes a value the app saved itself a
// moment ago, while reading it back still gives the old value.
gboolean App::on_apply_settings(gpointer self) noexcept {
    App* app = static_cast<App*>(self);
    app->apply_source_ = 0;
    try {
        std::map<std::string, std::string> changes;
        {
            std::lock_guard lock(app->changes_mutex_);
            changes.swap(app->changes_);
        }
        auto now = Clock::now();
        std::erase_if(app->own_writes_, [now](const auto& write) {
            return now - write.second.when > std::chrono::seconds(5);
        });
        for (auto& [name, value] : changes) {
            auto own       = app->own_writes_.find(name);
            bool echo      = own != app->own_writes_.end() && value == own->second.value;
            gchar* current = nullptr;
            if (!echo && ax_parameter_get(app->params_.get(), name.c_str(), &current, nullptr)) {
                value = current;
            }
            g_free(current);
        }
        auto settings = app->settings()->with(changes);
        app->settings_.store(settings);
        syslog(LOG_INFO, "Settings changed");
        app->settings_changed(*settings);
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Could not apply the settings: %s", e.what());
    }
    return G_SOURCE_REMOVE;
}

// Tell every source and sink. Analyzers don't need this: they get the
// current settings with every frame.
void App::settings_changed(const Settings& settings) {
    for (Source* source : std::vector<Source*>(sources_)) {
        source->on_settings(settings);
    }
    // A route that now lets a state through: that sink gets its current
    // value, after its own settings, so it needn't wait for the next change.
    std::vector<std::pair<Sink*, StateChange>> replay;
    for (Connected& c : sinks_) {
        if (c.route_param.empty()) {
            continue;
        }
        Route route(settings.text(c.route_param, "*"));
        for (const auto& [key, state] : states_) {
            if (route.allows(key) && !c.route.allows(key)) {
                replay.emplace_back(c.sink, state);
            }
        }
        c.route = std::move(route);
    }
    for (Sink* sink : sinks()) {
        sink->on_settings(settings);
    }
    for (auto& [sink, state] : replay) {
        try {
            sink->on_message(state);
        } catch (const std::exception& e) {
            syslog(LOG_WARNING, "A sink failed: %s", e.what());
        }
    }
}

void App::set_param(std::string name, std::string value) {
    push(SetParam{std::move(name), std::move(value)});
}

// --- 4. Messages from other threads ---------------------------------------

void App::post(Message message) {
    push(std::move(message));
}

void App::exit(std::string reason, int code) {
    push(Exit{std::move(reason), code});
}

void App::push(Item item) {
    {
        std::lock_guard lock(mutex_);
        if (!accepting_) {
            return;
        }
        // Readings and detections: only the newest of each is kept.
        std::string key;
        if (Message* message = std::get_if<Message>(&item)) {
            if (const Observation* reading = std::get_if<Observation>(message)) {
                key = reading->source + "/" + reading->name;
            } else if (const Detections* found = std::get_if<Detections>(message)) {
                key = found->source + "/" + found->name;
            }
        }
        if (!key.empty()) {
            latest_[key] = std::move(std::get<Message>(item));
        } else if (ordered_.size() < MAX_WAITING) {
            ordered_.push_back(std::move(item));
        } else {
            syslog(LOG_ERR, "Too many messages waiting; dropping one");
        }
    }
    uint64_t one = 1;
    if (write(wake_fd_, &one, sizeof(one)) < 0) {
        // Full counter: the main loop is already due to wake up.
    }
}

gboolean App::on_wake(gint fd, GIOCondition, gpointer self) noexcept {
    uint64_t count = 0;
    if (read(fd, &count, sizeof(count)) < 0) {
        // Nothing to read: another wake-up got there first.
    }
    try {
        static_cast<App*>(self)->drain();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Could not deliver messages: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

void App::drain() {
    std::deque<Item> ordered;
    std::map<std::string, Message> latest;
    {
        std::lock_guard lock(mutex_);
        ordered.swap(ordered_);
        latest.swap(latest_);
    }
    for (Item& item : ordered) {
        if (const Message* message = std::get_if<Message>(&item)) {
            deliver(*message);
        } else if (const SetParam* set = std::get_if<SetParam>(&item)) {
            GError* error = nullptr;
            if (!ax_parameter_set(params_.get(), set->name.c_str(), set->value.c_str(), TRUE,
                                  &error)) {
                syslog(LOG_WARNING, "Could not save %s: %s", set->name.c_str(),
                       error ? error->message : "?");
                g_clear_error(&error);
            } else {
                // axparameter doesn't report the app's own changes back to
                // it, and reading it back at once may still give the old
                // value: put the new value in the snapshot directly.
                own_writes_[set->name] = {set->value, Clock::now()};
                auto settings = this->settings()->with({{set->name, set->value}});
                settings_.store(settings);
                settings_changed(*settings);
            }
        } else if (const Exit* stop = std::get_if<Exit>(&item)) {
            syslog(stop->code == EXIT_SUCCESS ? LOG_INFO : LOG_ERR, "%s", stop->reason.c_str());
            exit_code_ = stop->code;
            g_main_loop_quit(loop_.get());
        }
    }
    for (auto& [key, message] : latest) {
        deliver(message);
    }
}

bool App::pending() {
    std::lock_guard lock(mutex_);
    return !ordered_.empty() || !latest_.empty();
}

// To every sink whose route lets the message through.
void App::deliver(const Message& message) {
    std::string key = key_of(message);
    if (const StateChange* state = std::get_if<StateChange>(&message)) {
        states_[key] = *state;
    }
    std::vector<Sink*> to;
    for (const Connected& c : sinks_) {
        if (c.route.allows(key)) {
            to.push_back(c.sink);
        }
    }
    for (Sink* sink : to) {
        try {
            sink->on_message(message);
        } catch (const std::exception& e) {
            syslog(LOG_WARNING, "A sink failed: %s", e.what());
        }
    }
}

gboolean App::on_signal(gpointer self) noexcept {
    g_main_loop_quit(static_cast<App*>(self)->loop_.get());
    return G_SOURCE_CONTINUE;
}
