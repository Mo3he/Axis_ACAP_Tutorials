// Modbus server (from the Industrial track, lessons 1 and 6): the camera as a
// Modbus TCP server. A PLC or a SCADA system reads the results the app
// reports, and may change some of the app's settings.
//
// The address map is made when the app is built, from the list `main.cpp`
// hands over, in that order, so an address never moves:
//   Input registers (function 4)
//     N        the N-th number reading, as a signed 16-bit value: the reading
//              times Modbus_Scale, rounded. 0 until a value has come.
//     100 + S  how often the S-th state turned on (counts up to 65535, then
//              starts again at 0)
//   Discrete inputs (function 2)
//     S        the S-th state: 1 while it is on
//   Holding registers (functions 3, 6 and 16)
//     K        the K-th setting in Modbus_Writable, as a signed 16-bit whole
//              number; a write changes the app's setting
// Text readings are not served.
//
// Settings (prefix Modbus_):
//   Port      the TCP port to listen on
//   Scale     a reading is multiplied by this before it is rounded
//   Writable  settings a PLC may change, such as Threshold_Level
//   Send      the route: which results are served (the others stay 0)
//
// The sockets run on the main loop, so a request is answered at once, from
// the app's own data, with no locks.
#pragma once

#include <chrono>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gio/gio.h>

#include "app.h"

// One result the app reports, for the address map.
struct ModbusSignal {
    std::string source;
    std::string name;
    std::string label;
    std::string kind;  // "number", "string" or "state"
    std::string unit;
};

class ModbusServer final : public Sink {
public:
    ModbusServer(App& app, std::vector<ModbusSignal> signals);
    ~ModbusServer() override;
    ModbusServer(const ModbusServer&)            = delete;
    ModbusServer& operator=(const ModbusServer&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    struct Number {
        std::string key, label;
        std::optional<double> value;
    };
    struct State {
        std::string key, label;
        bool active    = false;
        uint16_t count = 0;
        bool seen      = false;  // a message came for it
        bool replayed  = false;  // the route dropped it: the next message is its state, not a change
    };
    struct Client;
    struct Written {
        int16_t value;
        Clock::time_point when;
    };

    void listen_on(int port);
    void describe_map() const;
    void accept(GSocketConnection* connection);
    bool serve(Client& client);
    void drop(Client& client, const std::string& why);
    void check_idle();
    std::vector<uint8_t> answer(const std::vector<uint8_t>& pdu, const std::string& client);
    std::vector<uint8_t> write_holding(uint8_t function, unsigned start, const std::vector<int16_t>& values,
                                       const std::string& client);
    uint16_t input_register(size_t index) const;
    int16_t holding_register(size_t index);

    static gboolean on_incoming(GSocketService* service, GSocketConnection* connection, GObject* source,
                                gpointer self) noexcept;
    static gboolean on_ready(GSocket* socket, GIOCondition condition, gpointer client) noexcept;
    static gboolean on_idle_check(gpointer self) noexcept;

    App& app_;
    std::vector<Number> numbers_;
    std::vector<State> states_;
    std::vector<std::string> not_served_;  // text readings, and numbers past address 99
    std::map<std::string, size_t> number_at_, state_at_;  // "source/name" -> index

    int port_  = 0;  // the port listened on now; 0: none
    int scale_ = 0;  // 0: settings not read yet
    std::vector<std::string> writable_;
    std::string writable_text_;
    std::map<size_t, Written> written_;  // a write the settings don't show yet
    Route route_;

    Handle<GSocketService, g_object_unref> service_;
    std::list<std::unique_ptr<Client>> clients_;
    guint idle_check_ = 0;
};
