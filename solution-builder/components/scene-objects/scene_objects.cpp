#include "scene_objects.h"

#include <algorithm>
#include <cstdio>
#include <jansson.h>
#include <stdexcept>
#include <syslog.h>

static constexpr const char* TOPIC = "com.axis.scene.frame.v1";
static constexpr int CHANNEL       = 1;  // the camera's first view
static constexpr auto RETRY        = std::chrono::seconds(5);

// The library reports an error through a DHError that the caller must free.
static void check(DHError*& error, const char* what) {
    if (error) {
        std::string text = std::string(what) + ": " + dh_error_to_string(error);
        dh_error_destroy(error);
        error = nullptr;
        throw std::runtime_error(text);
    }
}

// "Human" becomes "person", as the object detector calls it, and
// "LicensePlate" becomes "license plate".
static std::string label_of(const std::string& type) {
    if (type == "Human") {
        return "person";
    }
    std::string label;
    for (char c : type) {
        if (g_ascii_isupper(c) && !label.empty()) {
            label += ' ';
        }
        label += g_ascii_tolower(c);
    }
    return label;
}

SceneObjects::SceneObjects(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {
    registration_.emplace(app.add_worker(*this));
    thread_ = std::jthread([this](std::stop_token stop) { run(stop); });
}

SceneObjects::~SceneObjects() {
    stop_and_join();
}

void SceneObjects::stop_and_join() {
    thread_.request_stop();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void SceneObjects::on_settings(const Settings& settings) {
    min_confidence_ = settings.number("Scene_MinConfidence", 50, 1, 99);
    unclassified_   = settings.text("Scene_Unclassified", "no") == "yes";
}

// Connects, and asks for one topic of one channel.
void SceneObjects::subscribe(Client& client, Subscriber& subscriber) {
    DHError* error = nullptr;
    client.reset(dh_client_create(instance_.c_str(), &error));
    check(error, "can't make a client");
    // The library's own messages: problems only.
    dh_client_set_logging(client.get(), DH_LOG_ERROR, DH_LOG_TARGET_SYSLOG, nullptr);
    dh_client_connect(client.get(), &error);
    check(error, "can't connect");
    subscriber.reset(dh_client_create_subscriber(client.get(), instance_.c_str(), &error));
    check(error, "can't make a subscriber");
    dh_subscriber_set_data_callback(subscriber.get(), on_data, this, &error);
    check(error, "can't set the callback");

    Handle<DHInstanceKeys, dh_instance_keys_destroy> keys(dh_instance_keys_create());
    dh_instance_keys_add_integer(keys.get(), "channel_id", CHANNEL, &error);
    check(error, "can't choose the channel");
    Handle<DHFilter, dh_filter_destroy> filter(dh_filter_create());
    dh_filter_add_topic_name(filter.get(), TOPIC, &error);
    check(error, "can't choose the topic");
    dh_filter_add_instance(filter.get(), keys.get(), &error);
    check(error, "can't choose the channel");
    Handle<DHSubscribeOptions, dh_subscribe_options_destroy> options(dh_subscribe_options_create());
    dh_subscribe_options_add_filter(options.get(), filter.get(), &error);
    check(error, "can't set the filter");
    dh_subscribe_options_set_enable_data_updates(options.get(), true);
    dh_subscriber_subscribe(subscriber.get(), options.get(), &error);
    check(error, "can't subscribe");
}

// The thread: connects, and looks every RETRY if the connection is still there.
// Right after an install the camera drops it once, while it sets up the app's access.
void SceneObjects::run(std::stop_token stop) try {
    Client client;
    Subscriber subscriber;
    std::string last_problem;
    while (!stop.stop_requested()) {
        if (!client || dh_client_get_connection_state(client.get()) != DH_CONN_CONNECTED) {
            const bool lost = client != nullptr;
            subscriber.reset();
            client.reset();
            if (lost) {
                syslog(LOG_WARNING, "Scene: lost Device Data Hub; connecting again");
                app_.post(Detections{instance_, "objects", "Objects", {}});
                app_.post(Observation{instance_, "count", "Objects found", std::string("--"), ""});
            }
            try {
                subscribe(client, subscriber);
                last_problem.clear();
                syslog(LOG_INFO, "Scene: subscribed to %s, channel %d", TOPIC, CHANNEL);
            } catch (const std::exception& e) {
                subscriber.reset();
                client.reset();
                if (last_problem != e.what()) {
                    last_problem = e.what();
                    syslog(LOG_WARNING, "Scene: %s; trying again every %d s", e.what(), static_cast<int>(RETRY.count()));
                }
            }
        }
        std::unique_lock lock(mutex_);
        wake_.wait_for(lock, stop, RETRY, [] { return false; });
    }
    subscriber.reset();  // no more callbacks after this
    if (client) {
        dh_client_disconnect(client.get(), nullptr);
    }
} catch (const std::exception& e) {
    app_.exit(std::string("Scene: ") + e.what(), 1);
}

// Runs on a thread of the library, for every frame with news.
void SceneObjects::on_data(const DHTopicSample* sample, void* self) noexcept {
    try {
        const char* json = dh_topic_data_get_json_data(dh_topic_sample_get_data(sample));
        if (json) {
            static_cast<SceneObjects*>(self)->received(json);
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Scene: %s", e.what());
    }
}

// One frame. "detections" isn't there when the camera sees nothing, and an
// object has no "class" until the camera knows what it is.
void SceneObjects::received(const char* json) {
    Handle<json_t, json_decref> root(json_loads(json, 0, nullptr));
    if (!root) {
        syslog(LOG_WARNING, "Scene: a message that isn't JSON");
        return;
    }
    const double min_score = min_confidence_ / 100.0;
    Detections found{instance_, "objects", "Objects", {}};
    std::string line;
    size_t i = 0;
    json_t* item;
    json_array_foreach(json_object_get(root.get(), "detections"), i, item) {
        const json_t* box   = json_object_get(item, "bounding_box");
        const json_t* kind  = json_object_get(item, "class");
        const char* type    = json_string_value(json_object_get(kind, "type"));
        const double score  = type ? json_number_value(json_object_get(kind, "score")) : 1;
        if (!box || (type ? score < min_score : !unclassified_)) {
            continue;
        }
        auto side = [box](const char* name) {
            return std::clamp(json_number_value(json_object_get(box, name)), 0.0, 1.0);
        };
        Detection object;
        object.label  = type ? label_of(type) : "object";
        object.score  = score;
        object.left   = side("left");
        object.top    = side("top");
        object.width  = std::max(0.0, side("right") - object.left);
        object.height = std::max(0.0, side("bottom") - object.top);
        char text[160];
        std::snprintf(text, sizeof(text), "%s%s %.0f%% at x %.2f-%.2f y %.2f-%.2f", line.empty() ? "" : "; ",
                      object.label.c_str(), score * 100, object.left, object.left + object.width, object.top,
                      object.top + object.height);
        line += text;
        found.objects.push_back(std::move(object));
    }
    const size_t count = found.objects.size();
    app_.post(std::move(found));
    app_.post(Observation{instance_, "count", "Objects found", static_cast<double>(count), ""});

    // A log line when the number changes, at most once a second.
    const auto now = Clock::now();
    if (count != logged_count_ && now - logged_ >= std::chrono::seconds(1)) {
        logged_count_ = count;
        logged_       = now;
        syslog(LOG_INFO, "Scene: %zu objects%s%s", count, count ? ": " : "", line.c_str());
    }
}
