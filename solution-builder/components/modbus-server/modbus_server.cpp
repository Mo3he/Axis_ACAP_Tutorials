#include "modbus_server.h"

#include <algorithm>
#include <cmath>
#include <syslog.h>

// Modbus exception codes: the answer when a request can't be served.
enum : uint8_t { ILLEGAL_FUNCTION = 1, ILLEGAL_ADDRESS = 2, ILLEGAL_VALUE = 3, DEVICE_FAILURE = 4 };

static constexpr size_t MAX_CLIENTS     = 8;
static constexpr int IDLE_TIMEOUT_S     = 60;
static constexpr size_t COUNT_BASE      = 100;  // input register of the first state's count
static constexpr size_t MAX_NUMBERS     = COUNT_BASE;
static constexpr auto WRITE_SHOWS_WITHIN = std::chrono::seconds(5);

static uint16_t get16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] << 8 | p[1]);
}

static void put16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(value >> 8);
    out.push_back(value & 0xff);
}

static int16_t to_int16(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    return static_cast<int16_t>(std::clamp(std::round(value), -32768.0, 32767.0));
}

// A connection: its socket is a source on the main loop.
struct ModbusServer::Client {
    ModbusServer* owner = nullptr;
    Handle<GSocketConnection, g_object_unref> connection;
    GSocket* socket = nullptr;  // the connection's, not owned
    std::string address;
    std::vector<uint8_t> buffer;  // what came, not yet a whole request
    Clock::time_point last = Clock::now();
    guint source           = 0;
    std::string why;  // set when serve() says the client is done

    Client()                         = default;
    Client(const Client&)            = delete;
    Client& operator=(const Client&) = delete;
    ~Client() {
        if (source) {
            g_source_remove(source);
        }
        if (connection) {
            g_io_stream_close(G_IO_STREAM(connection.get()), nullptr, nullptr);
        }
    }
};

ModbusServer::ModbusServer(App& app, std::vector<ModbusSignal> signals) : app_(app) {
    for (const ModbusSignal& s : signals) {
        std::string key = s.source + "/" + s.name;
        if (s.kind == "number" && numbers_.size() < MAX_NUMBERS) {
            number_at_[key] = numbers_.size();
            numbers_.push_back({key, s.label, std::nullopt});
        } else if (s.kind == "state") {
            state_at_[key] = states_.size();
            states_.push_back({key, s.label});
        } else {
            not_served_.push_back(key + (s.kind == "number" ? " (too many numbers)" : " (text)"));
        }
    }
    for (const std::string& item : not_served_) {
        syslog(LOG_INFO, "Modbus: not served: %s", item.c_str());
    }
    idle_check_ = g_timeout_add_seconds(10, on_idle_check, this);
}

ModbusServer::~ModbusServer() {
    if (idle_check_) {
        g_source_remove(idle_check_);
    }
    clients_.clear();
    if (service_) {
        g_socket_service_stop(service_.get());
        g_socket_listener_close(G_SOCKET_LISTENER(service_.get()));
    }
}

// --- Settings and the address map ----------------------------------------

void ModbusServer::on_settings(const Settings& settings) {
    int port     = settings.number("Modbus_Port", 1502, 1, 65535);
    int scale    = settings.number("Modbus_Scale", 10, 1, 1000);
    std::string writable = settings.text("Modbus_Writable");
    route_       = Route(settings.text("Modbus_Send", "*"));

    // A result the route no longer lets through goes back to 0.
    for (Number& n : numbers_) {
        if (!route_.allows(n.key)) {
            n.value.reset();
        }
    }
    for (State& s : states_) {
        if (!route_.allows(s.key)) {
            // If it comes back on the route, the app hands over its state
            // again (when it has one): that isn't a turn-on to count.
            s.replayed = s.replayed || s.seen;
            s.active   = false;
            s.count    = 0;
        }
    }

    if (writable != writable_text_ || scale != scale_) {
        writable_text_ = writable;
        scale_         = scale;
        writable_.clear();
        gchar** names = g_strsplit(writable.c_str(), ",", -1);
        for (gchar** name = names; *name; name++) {
            std::string item = g_strstrip(*name);
            if (!item.empty()) {
                writable_.push_back(item);
            }
        }
        g_strfreev(names);
        written_.clear();
        describe_map();
    }
    if (port != port_) {
        listen_on(port);
    }
}

// The map a PLC programmer needs, in the log.
void ModbusServer::describe_map() const {
    for (size_t i = 0; i < numbers_.size(); i++) {
        syslog(LOG_INFO, "Modbus: input register %zu = %s (x%d)", i, numbers_[i].key.c_str(), scale_);
    }
    for (size_t i = 0; i < states_.size(); i++) {
        syslog(LOG_INFO, "Modbus: discrete input %zu = %s, count in input register %zu", i,
               states_[i].key.c_str(), COUNT_BASE + i);
    }
    for (size_t i = 0; i < writable_.size(); i++) {
        syslog(LOG_INFO, "Modbus: holding register %zu = %s (writable)", i, writable_[i].c_str());
    }
}

void ModbusServer::listen_on(int port) {
    if (service_) {
        g_socket_service_stop(service_.get());
        g_socket_listener_close(G_SOCKET_LISTENER(service_.get()));
        service_.reset();
    }
    port_ = 0;  // so setting any port, even the old one, tries again
    Handle<GSocketService, g_object_unref> service(g_socket_service_new());
    GError* error = nullptr;
    if (!g_socket_listener_add_inet_port(G_SOCKET_LISTENER(service.get()), static_cast<guint16>(port), nullptr,
                                         &error)) {
        // Usually something else on the camera already uses the port. The app
        // keeps running, so a new Modbus_Port fixes it without a reinstall.
        syslog(LOG_ERR, "Modbus: could not listen on port %d: %s. Set Modbus_Port to another number.", port,
               error ? error->message : "?");
        g_clear_error(&error);
        return;
    }
    g_signal_connect(service.get(), "incoming", G_CALLBACK(on_incoming), this);
    g_socket_service_start(service.get());
    service_ = std::move(service);
    port_    = port;
    syslog(LOG_INFO, "Modbus: server on port %d", port);
}

// --- Results -------------------------------------------------------------

void ModbusServer::on_message(const Message& message) {
    if (const Observation* reading = std::get_if<Observation>(&message)) {
        auto at            = number_at_.find(reading->source + "/" + reading->name);
        const double* real = std::get_if<double>(&reading->value);
        if (at != number_at_.end() && real) {
            numbers_[at->second].value = *real;
        }
    } else if (const StateChange* change = std::get_if<StateChange>(&message)) {
        auto at = state_at_.find(change->source + "/" + change->name);
        if (at == state_at_.end()) {
            return;
        }
        State& state = states_[at->second];
        // The first report is the state the app found, not a change; so is
        // the state handed over again when the route lets it through again.
        if (change->active && !state.active && !change->initial && !state.replayed) {
            state.count++;  // wraps at 65535
        }
        state.active   = change->active;
        state.seen     = true;
        state.replayed = false;
    }
}

uint16_t ModbusServer::input_register(size_t index) const {
    if (index < numbers_.size()) {
        const auto& value = numbers_[index].value;
        return value ? static_cast<uint16_t>(to_int16(*value * scale_)) : 0;
    }
    return states_[index - COUNT_BASE].count;
}

// The setting's value as a whole number; a write that the settings don't
// show yet counts as the value.
int16_t ModbusServer::holding_register(size_t index) {
    std::string text = app_.settings()->text(writable_[index]);
    char* end        = nullptr;
    double value     = g_ascii_strtod(text.c_str(), &end);
    int16_t current  = text.empty() || end == text.c_str() ? 0 : to_int16(value);
    auto written     = written_.find(index);
    if (written == written_.end()) {
        return current;
    }
    if (written->second.value == current || Clock::now() - written->second.when > WRITE_SHOWS_WITHIN) {
        written_.erase(written);
        return current;
    }
    return written->second.value;
}

// --- Modbus --------------------------------------------------------------

// Answers one request: pdu is the function code and its data, without the
// 7-byte header. Returns the answer, also without the header.
std::vector<uint8_t> ModbusServer::answer(const std::vector<uint8_t>& pdu, const std::string& client) {
    const uint8_t function = pdu[0];
    auto fail              = [&](uint8_t code) { return std::vector<uint8_t>{uint8_t(function | 0x80), code}; };
    std::vector<uint8_t> out{function};

    switch (function) {
        case 2:    // read discrete inputs
        case 3:    // read holding registers
        case 4: {  // read input registers
            if (pdu.size() != 5) {
                return fail(ILLEGAL_VALUE);
            }
            const unsigned start = get16(&pdu[1]), count = get16(&pdu[3]);
            if (count < 1 || count > (function == 2 ? 2000u : 125u)) {
                return fail(ILLEGAL_VALUE);
            }
            if (function == 2) {
                if (start + count > states_.size()) {
                    return fail(ILLEGAL_ADDRESS);
                }
                // Bits, 8 to a byte, the first in the lowest bit.
                std::vector<uint8_t> bits((count + 7) / 8, 0);
                for (unsigned i = 0; i < count; i++) {
                    if (states_[start + i].active) {
                        bits[i / 8] |= 1 << (i % 8);
                    }
                }
                out.push_back(static_cast<uint8_t>(bits.size()));
                out.insert(out.end(), bits.begin(), bits.end());
            } else if (function == 3) {
                if (start + count > writable_.size()) {
                    return fail(ILLEGAL_ADDRESS);
                }
                out.push_back(static_cast<uint8_t>(count * 2));
                for (unsigned i = start; i < start + count; i++) {
                    put16(out, static_cast<uint16_t>(holding_register(i)));
                }
            } else {
                // The numbers from 0, the counts from COUNT_BASE: all asked
                // for must exist.
                for (unsigned i = start; i < start + count; i++) {
                    if (i >= numbers_.size() && (i < COUNT_BASE || i - COUNT_BASE >= states_.size())) {
                        return fail(ILLEGAL_ADDRESS);
                    }
                }
                out.push_back(static_cast<uint8_t>(count * 2));
                for (unsigned i = start; i < start + count; i++) {
                    put16(out, input_register(i));
                }
            }
            return out;
        }
        case 6: {  // write one holding register
            if (pdu.size() != 5) {
                return fail(ILLEGAL_VALUE);
            }
            auto result = write_holding(function, get16(&pdu[1]), {static_cast<int16_t>(get16(&pdu[3]))}, client);
            return result.size() == 2 ? result : pdu;  // function 6 echoes the request
        }
        case 16: {  // write several holding registers
            if (pdu.size() < 6) {
                return fail(ILLEGAL_VALUE);
            }
            const unsigned count = get16(&pdu[3]);
            if (count < 1 || count > 123 || pdu[5] != count * 2u || pdu.size() != 6 + count * 2u) {
                return fail(ILLEGAL_VALUE);
            }
            std::vector<int16_t> values;
            for (unsigned i = 0; i < count; i++) {
                values.push_back(static_cast<int16_t>(get16(&pdu[6 + i * 2])));
            }
            auto result = write_holding(function, get16(&pdu[1]), values, client);
            if (result.size() == 2) {
                return result;
            }
            put16(out, get16(&pdu[1]));
            put16(out, static_cast<uint16_t>(count));
            return out;
        }
        default:
            return fail(ILLEGAL_FUNCTION);
    }
}

// Saves the values as the settings from holding register `start` on. Returns
// an exception answer (2 bytes), or an empty vector when it is done.
std::vector<uint8_t> ModbusServer::write_holding(uint8_t function, unsigned start,
                                                 const std::vector<int16_t>& values, const std::string& client) {
    auto fail = [&](uint8_t code) { return std::vector<uint8_t>{uint8_t(function | 0x80), code}; };
    if (start + values.size() > writable_.size()) {
        return fail(ILLEGAL_ADDRESS);
    }
    auto settings    = app_.settings();
    const char* none = "\x1f";  // no setting has this value
    for (size_t i = 0; i < values.size(); i++) {
        if (settings->text(writable_[start + i], none) == none) {
            syslog(LOG_WARNING, "Modbus: %s is not a setting of this app (Modbus_Writable)",
                   writable_[start + i].c_str());
            return fail(DEVICE_FAILURE);
        }
    }
    for (size_t i = 0; i < values.size(); i++) {
        const std::string& name = writable_[start + i];
        // PLCs often write the same value at every scan: saving it again
        // would write the flash and tell every part each time.
        auto pending = written_.find(start + i);
        bool waiting = pending != written_.end() && Clock::now() - pending->second.when <= WRITE_SHOWS_WITHIN;
        if (waiting ? pending->second.value == values[i] : settings->text(name) == std::to_string(values[i])) {
            continue;
        }
        app_.set_param(name, std::to_string(values[i]));
        written_[start + i] = {values[i], Clock::now()};
        syslog(LOG_INFO, "Modbus: %s set %s to %d (holding register %zu)", client.c_str(), name.c_str(),
               values[i], start + i);
    }
    return {};
}

// --- Connections, on the main loop ----------------------------------------

gboolean ModbusServer::on_incoming(GSocketService*, GSocketConnection* connection, GObject*,
                                   gpointer self) noexcept {
    try {
        static_cast<ModbusServer*>(self)->accept(connection);
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Modbus: %s", e.what());
    }
    return TRUE;
}

void ModbusServer::accept(GSocketConnection* connection) {
    std::string address     = "a client";
    GSocketAddress* remote = g_socket_connection_get_remote_address(connection, nullptr);
    if (remote) {
        if (GInetSocketAddress* inet = G_IS_INET_SOCKET_ADDRESS(remote) ? G_INET_SOCKET_ADDRESS(remote) : nullptr) {
            gchar* ip = g_inet_address_to_string(g_inet_socket_address_get_address(inet));
            address   = ip;
            g_free(ip);
        }
        g_object_unref(remote);
    }
    if (clients_.size() >= MAX_CLIENTS) {
        syslog(LOG_WARNING, "Modbus: %s refused: %zu clients are connected", address.c_str(), MAX_CLIENTS);
        return;  // the connection closes when the service lets go of it
    }
    auto client        = std::make_unique<Client>();
    client->owner      = this;
    client->connection.reset(G_SOCKET_CONNECTION(g_object_ref(connection)));
    client->socket     = g_socket_connection_get_socket(connection);
    client->address    = address;
    g_socket_set_blocking(client->socket, FALSE);
    GSource* source = g_socket_create_source(client->socket, G_IO_IN, nullptr);
    g_source_set_callback(source, reinterpret_cast<GSourceFunc>(G_CALLBACK(on_ready)), client.get(), nullptr);
    client->source = g_source_attach(source, nullptr);
    g_source_unref(source);
    syslog(LOG_INFO, "Modbus: %s connected", address.c_str());
    clients_.push_back(std::move(client));
}

gboolean ModbusServer::on_ready(GSocket*, GIOCondition, gpointer data) noexcept {
    Client& client       = *static_cast<Client*>(data);
    ModbusServer* server = client.owner;
    try {
        if (server->serve(client)) {
            return G_SOURCE_CONTINUE;
        }
    } catch (const std::exception& e) {
        client.why = std::string("failed: ") + e.what();
    }
    client.source = 0;  // this return removes the source
    server->drop(client, client.why);
    return G_SOURCE_REMOVE;
}

// Reads what has come and answers every whole request in it. Each starts
// with the 7-byte MBAP header: transaction id, protocol id (0), length, unit
// id. Returns false when the client is done, with the reason in why.
bool ModbusServer::serve(Client& client) {
    uint8_t chunk[512];
    GError* error = nullptr;
    gssize got    = g_socket_receive(client.socket, reinterpret_cast<gchar*>(chunk), sizeof(chunk), nullptr, &error);
    if (got < 0) {
        bool nothing = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK);
        client.why   = nothing ? "" : std::string("read failed: ") + error->message;
        g_clear_error(&error);
        return nothing;
    }
    if (got == 0) {
        client.why = "disconnected";
        return false;
    }
    client.last = Clock::now();
    client.buffer.insert(client.buffer.end(), chunk, chunk + got);

    while (client.buffer.size() >= 7) {
        const uint8_t* b      = client.buffer.data();
        const uint16_t length = get16(&b[4]);  // the unit id and the request after it
        if (get16(&b[2]) != 0 || length < 2 || length > 254) {
            syslog(LOG_WARNING, "Modbus: %s sent something that isn't Modbus TCP; hanging up",
                   client.address.c_str());
            client.why.clear();  // said already
            return false;
        }
        if (client.buffer.size() < 6u + length) {
            break;  // the rest comes later
        }
        std::vector<uint8_t> pdu(client.buffer.begin() + 7, client.buffer.begin() + 6 + length);
        const auto reply = answer(pdu, client.address);
        // The same transaction id and unit id, so the client can match them up.
        std::vector<uint8_t> frame;
        frame.reserve(7 + reply.size());
        put16(frame, get16(&b[0]));
        put16(frame, 0);
        put16(frame, static_cast<uint16_t>(reply.size() + 1));
        frame.push_back(b[6]);
        for (uint8_t byte : reply) {
            frame.push_back(byte);
        }
        client.buffer.erase(client.buffer.begin(), client.buffer.begin() + 6 + length);
        gssize sent = g_socket_send(client.socket, reinterpret_cast<const gchar*>(frame.data()), frame.size(),
                                    nullptr, &error);
        if (sent != static_cast<gssize>(frame.size())) {
            client.why = std::string("write failed: ") + (error ? error->message : "incomplete");
            g_clear_error(&error);
            return false;
        }
    }
    return true;
}

void ModbusServer::drop(Client& client, const std::string& why) {
    if (!why.empty()) {
        syslog(LOG_INFO, "Modbus: %s %s", client.address.c_str(), why.c_str());
    }
    clients_.remove_if([&client](const std::unique_ptr<Client>& c) { return c.get() == &client; });
}

gboolean ModbusServer::on_idle_check(gpointer self) noexcept {
    try {
        static_cast<ModbusServer*>(self)->check_idle();
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Modbus: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// A client that has been silent for IDLE_TIMEOUT_S is dropped.
void ModbusServer::check_idle() {
    auto now = Clock::now();
    for (auto it = clients_.begin(); it != clients_.end();) {
        if (now - (*it)->last > std::chrono::seconds(IDLE_TIMEOUT_S)) {
            syslog(LOG_INFO, "Modbus: %s was silent for %d s; hanging up", (*it)->address.c_str(), IDLE_TIMEOUT_S);
            it = clients_.erase(it);
        } else {
            ++it;
        }
    }
}
