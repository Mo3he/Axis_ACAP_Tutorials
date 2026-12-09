// The app: the main loop, the settings, and the queue that carries messages
// from worker threads to the sinks.
//
// Threads: only the main thread runs sinks and calls axparameter. Workers
// (the video pipeline) hand results over with post(), set_param() or exit(),
// which are safe from any thread.
#pragma once

#include <atomic>
#include <axsdk/axparameter.h>
#include <chrono>
#include <deque>
#include <functional>
#include <glib.h>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "handles.h"
#include "message.h"

using Clock = std::chrono::steady_clock;

// A snapshot of every setting. It never changes; a settings change makes a
// new one.
class Settings {
public:
    explicit Settings(std::map<std::string, std::string, std::less<>> values)
        : values_(std::move(values)) {}
    std::string text(std::string_view name, std::string_view fallback = "") const;
    // A copy with some settings changed.
    std::shared_ptr<const Settings> with(const std::map<std::string, std::string>& changes) const;
    int number(std::string_view name, int fallback, int min, int max) const;

private:
    std::map<std::string, std::string, std::less<>> values_;
};

// Which results a sink gets, from a setting such as Mqtt_Send: "*" for all,
// or a list of "source/name", such as "color/match,gauge/value".
class Route {
public:
    explicit Route(std::string_view list = "*");
    bool allows(std::string_view key) const;
    bool all() const { return all_; }

private:
    bool all_ = true;
    std::vector<std::string> keys_;
};

// The "source/name" of any message: what a Route lists.
std::string key_of(const Message& message);

// Receives messages on the main thread.
class Sink {
public:
    virtual ~Sink() = default;
    virtual void on_message(const Message& message) = 0;
    virtual void on_settings(const Settings& settings) { (void)settings; }
    // The app is stopping: send last words (e.g. "offline") before `deadline`.
    virtual void finish(Clock::time_point deadline) { (void)deadline; }
};

// Produces results on the main loop, e.g. with a timer. Gets the settings
// the same way sinks do.
class Source {
public:
    virtual ~Source() = default;
    virtual void on_settings(const Settings& settings) { (void)settings; }
};

// A thread the app must stop before the sinks finish.
class Worker {
public:
    virtual ~Worker() = default;
    virtual void stop_and_join() = 0;
};

// Undoes add_sink() or add_worker() when it goes away.
class Registration {
public:
    explicit Registration(std::function<void()> undo) : undo_(std::move(undo)) {}
    Registration(Registration&& other) noexcept : undo_(std::exchange(other.undo_, nullptr)) {}
    Registration(const Registration&)            = delete;
    Registration& operator=(const Registration&) = delete;
    Registration& operator=(Registration&&)      = delete;
    ~Registration() {
        if (undo_) {
            undo_();
        }
    }

private:
    std::function<void()> undo_;
};

// Throws std::runtime_error with "what: <GError message>", and frees the error.
[[noreturn]] void throw_error(const std::string& what, GError* error);

class App {
public:
    App(const char* name, std::vector<std::string> param_names);
    ~App();
    App(const App&)            = delete;
    App& operator=(const App&) = delete;

    std::shared_ptr<const Settings> settings() const { return settings_.load(); }
    // A file in the app's own folder for data it keeps: the camera keeps it
    // when the app is upgraded, and removes it with the app.
    std::string storage(const std::string& file) const { return "/usr/local/packages/" + name_ + "/localdata/" + file; }

    // Safe from any thread.
    void post(Message message);
    void set_param(std::string name, std::string value);
    void exit(std::string reason, int code);

    // Main thread.
    [[nodiscard]] Registration add_source(Source& source);
    // route_param: the setting that says which results it gets; none: all.
    [[nodiscard]] Registration add_sink(Sink& sink, std::string route_param = {});
    [[nodiscard]] Registration add_worker(Worker& worker);
    int run();  // until SIGTERM, SIGINT or exit()

private:
    struct SetParam {
        std::string name, value;
    };
    struct Exit {
        std::string reason;
        int code;
    };
    using Item = std::variant<Message, SetParam, Exit>;

    std::shared_ptr<const Settings> read_settings() const;
    void push(Item item);
    void drain();
    bool pending();
    void deliver(const Message& message);
    std::vector<Sink*> sinks() const;
    void shutdown();
    void settings_changed(const Settings& settings);

    static void on_param_changed(const gchar* name, const gchar* value, gpointer self) noexcept;
    static gboolean on_apply_settings(gpointer self) noexcept;
    static gboolean on_wake(gint fd, GIOCondition condition, gpointer self) noexcept;
    static gboolean on_signal(gpointer self) noexcept;

    std::string name_;
    std::vector<std::string> param_names_;
    Handle<GMainLoop, g_main_loop_unref> loop_;
    Handle<AXParameter, ax_parameter_free> params_;
    std::atomic<std::shared_ptr<const Settings>> settings_;
    std::vector<Source*> sources_;
    struct Connected {
        Sink* sink;
        std::string route_param;
        Route route;
    };
    std::vector<Connected> sinks_;
    std::map<std::string, StateChange> states_;  // "source/name" -> latest, for new routes
    std::vector<Worker*> workers_;

    std::mutex mutex_;  // guards the three below
    std::deque<Item> ordered_;
    std::map<std::string, Message> latest_;  // "source/name" -> newest reading or detections
    bool accepting_ = true;

    int wake_fd_       = -1;
    guint wake_source_ = 0;
    guint sigterm_     = 0;
    guint sigint_      = 0;
    std::atomic<guint> apply_source_{0};
    std::mutex changes_mutex_;                     // guards changes_
    std::map<std::string, std::string> changes_;  // reported by axparameter, not yet applied
    struct OwnWrite {
        std::string value;
        Clock::time_point when;
    };
    std::map<std::string, OwnWrite> own_writes_;  // main thread: saved by set_param()
    std::atomic<bool> listening_{true};  // settings callbacks still wanted
    int exit_code_    = EXIT_SUCCESS;
    bool shut_down_   = false;
};
