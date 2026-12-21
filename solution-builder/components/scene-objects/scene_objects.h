// Objects from the camera's own analytics: AXIS OS tracks people and vehicles
// in the picture all the time and publishes what it finds, frame by frame, as
// AXIS Scene Metadata. This part subscribes to it through Device Data Hub, a
// publish/subscribe service inside the camera, so the app needs no neural
// network and no video.
//
// Settings (prefix Scene_):
//   MinConfidence  how sure, in percent, the camera must be of what it is
//   Unclassified   also report things that move before the camera knows what
//                  they are, with the label "object"
//
// Reports the detections "objects" and the reading "count". A Human is called
// "person", as the object detector calls it, so the other parts work with both.
//
// Connecting can block, which the main loop must never do, so a thread does
// it, and connects again when the connection is lost. The data arrives on a
// thread of the library, and goes to the main loop with App::post().
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <datahub/client.h>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "app.h"
#include "handles.h"

class SceneObjects final : public Source, public Worker {
public:
    SceneObjects(App& app, std::string instance);
    ~SceneObjects() override;
    SceneObjects(const SceneObjects&)            = delete;
    SceneObjects& operator=(const SceneObjects&) = delete;

    void on_settings(const Settings& settings) override;
    void stop_and_join() override;

private:
    using Clock      = std::chrono::steady_clock;
    using Client     = Handle<DHClient, dh_client_destroy>;
    using Subscriber = Handle<DHSubscriber, dh_subscriber_destroy>;

    static void on_data(const DHTopicSample* sample, void* self) noexcept;

    void run(std::stop_token stop);
    void subscribe(Client& client, Subscriber& subscriber);
    void received(const char* json);

    App& app_;
    std::string instance_;
    std::optional<Registration> registration_;  // so the app stops the thread before the sinks finish

    std::atomic<int> min_confidence_ = 50;
    std::atomic<bool> unclassified_  = false;

    // The library's thread only.
    size_t logged_count_ = 0;
    Clock::time_point logged_;

    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::jthread thread_;
};
