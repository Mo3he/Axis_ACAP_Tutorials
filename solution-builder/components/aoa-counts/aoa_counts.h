// Counts from AXIS Object Analytics (AOA), the camera's own app for people
// and vehicles. You make a scenario in AOA, and this part passes on its
// number: how many are in an area now ("occupancy in area"), or how many
// crossed a line since AOA last reset its count ("crossline counting").
//
// Settings (prefix Aoa_):
//   Scenario     the number of the scenario in AOA
//   ScenarioOut  a second crossline scenario, for the other direction: the
//                count is then in minus out, never below 0. 0: not used
//   Class        human or total (all objects of the scenario)
//
// Reports the reading "count", and the state "unavailable" while AOA doesn't
// answer or the scenario isn't right. The reading is "--" then, never the last
// number: an old count would look real.
//
// AOA sends a camera event at every change. Every 30 seconds the part also
// asks AOA for the count itself, so that a missed event or an AOA that
// stopped is noticed, and a scenario that is made later is found.
#pragma once

#include <array>
#include <axsdk/axevent.h>
#include <cstdint>
#include <curl/curl.h>
#include <jansson.h>
#include <optional>
#include <string>

#include "app.h"

class AoaCounts final : public Source {
public:
    AoaCounts(App& app, std::string instance, const std::string& app_name);
    ~AoaCounts() override;
    AoaCounts(const AoaCounts&)            = delete;
    AoaCounts& operator=(const AoaCounts&) = delete;

    void on_settings(const Settings& settings) override;

private:
    using Json = Handle<json_t, json_decref>;

    struct Config {
        int scenario = 0, scenario_out = 0;
        bool human                             = true;
        bool operator==(const Config&) const = default;
    };
    // A crossline scenario's total, and when AOA last set it back to 0.
    struct Line {
        int64_t total = 0;
        std::string reset;
        bool operator==(const Line&) const = default;
    };
    using Lines = std::array<Line, 2>;  // in, out

    bool connect();
    bool find_scenario(const Json& config, int id, std::string& topic);
    bool subscribe(const std::string& topic, guint& subscription);
    void disconnect();
    bool read();
    bool read_occupancy();
    bool read_line(int scenario, Line& line);
    void in_minus_out(const Lines& now);
    void start_the_day();
    void load();
    void save();
    Json aoa_api(const char* method, int scenario = 0);
    bool fail(const std::string& reason);
    void set_count(int64_t count);
    void report(bool unavailable, const std::string& reason);
    const char* key() const { return config_.human ? "human" : "total"; }
    const char* what() const { return config_.human ? "people" : "objects"; }

    static void on_event(guint subscription, AXEvent* event, gpointer self) noexcept;
    static gboolean on_timer(gpointer self) noexcept;
    static gboolean on_crossing(gpointer self) noexcept;

    App& app_;
    std::string instance_;
    std::string credentials_;
    Handle<CURL, curl_easy_cleanup> curl_;
    Handle<curl_slist, curl_slist_free_all> headers_;
    Handle<AXEventHandler, ax_event_handler_free> events_;
    guint timer_    = 0;
    guint crossing_ = 0;  // 0: no crossing waits to be read

    Config config_;
    std::array<guint, 2> subscriptions_{};  // 0: none
    bool connected_ = false;
    bool occupancy_ = false;  // the scenario's type; false: crossline
    int error_code_ = 0;      // AOA's own code for the last failed request
    std::optional<int64_t> count_;
    std::optional<bool> unavailable_;  // as last reported
    std::string reason_;

    std::optional<Lines> lines_;  // in minus out: the totals count_ is based on
    bool unsaved_  = false;
    int zero_hour_ = 0;   // 1 to 24, or 0: never
    int last_hour_ = -1;  // at the last check; -1: none yet
};
