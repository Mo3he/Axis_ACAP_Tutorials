// EtherNet/IP tags (from the Industrial track, lesson 10): the app reads named
// tags, such as Tank_Level, from a ControlLogix PLC, with the libplctag
// library. It only reads: it never writes a tag.
//
// Settings (prefix Enip_):
//   Address      the PLC's IP address or host name; empty: don't read
//   Port         its EtherNet/IP port: 44818 for a real PLC
//   Path         the route to the PLC's CPU: 1,0 is slot 0 of the rack
//   Tags         NAME:TYPE, separated by ;, up to four. TYPE is DINT, INT,
//                REAL or BOOL
//   PollSeconds  how often to ask, 1 to 60
//
// Reports the readings "tag1" to "tag4", in the order of Tags, each with the
// tag's name as its label, and the state "offline": on while the PLC can't be
// reached. A tag that can't be read any more becomes "--".
//
// libplctag waits for the network, which the main loop must never do, so a
// worker thread polls the PLC and hands the results over with App::post().
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "app.h"

class EnipReader final : public Source, public Worker {
public:
    EnipReader(App& app, std::string instance);
    ~EnipReader() override;
    EnipReader(const EnipReader&)            = delete;
    EnipReader& operator=(const EnipReader&) = delete;

    void on_settings(const Settings& settings) override;
    void stop_and_join() override;

private:
    enum class Type { dint, int16, real, boolean };
    struct TagSpec {
        std::string name;
        Type type = Type::dint;
        bool operator==(const TagSpec&) const = default;
    };
    struct Config {
        std::string address;
        int port = 44818;
        std::string path;
        std::vector<TagSpec> tags;
        int poll_seconds = 1;
        bool operator==(const Config&) const = default;
    };
    // A tag the worker has open: closed again when this goes.
    class OpenTag {
    public:
        explicit OpenTag(TagSpec tag) : spec(std::move(tag)) {}
        ~OpenTag() { close(); }
        OpenTag(OpenTag&& other) noexcept
            : spec(std::move(other.spec)), problem(std::move(other.problem)), logged(other.logged),
              handle(std::exchange(other.handle, 0)) {}
        OpenTag& operator=(OpenTag&&) = delete;
        void close();

        TagSpec spec;
        std::string problem;  // the last one, so it is logged once, not at every try
        bool logged    = false;  // it has a value, and the first one is in the log
        int32_t handle = 0;  // libplctag's number for the tag, 0: not open
    };

    static std::vector<TagSpec> parse_tags(const std::string& text);
    static std::string wrong_type(const OpenTag& tag);
    static Value value_of(const OpenTag& tag);
    void poll(std::stop_token stop);
    int open(OpenTag& tag, const Config& config);
    void no_value(OpenTag& tag, size_t index);
    void report(bool offline, const std::string& address);
    void problem(const std::string& text);

    App& app_;
    std::string instance_;
    std::optional<Registration> registration_;  // so the app stops the worker before the sinks finish

    std::mutex mutex_;  // guards config_ and changes_
    std::condition_variable_any wake_;
    Config config_;
    unsigned changes_ = 0;

    // The worker's own.
    std::optional<bool> offline_;  // the state last reported
    std::string address_;          // and the address it was about
    std::string last_problem_;
    std::jthread thread_;
};
