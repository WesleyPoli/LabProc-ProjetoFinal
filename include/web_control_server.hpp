#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "types.hpp"

namespace car {

// Combined HTTP and WebSocket server used by the Raspberry Pi host.
//
// HTTP:
//   GET /              -> web/index.html
//   GET /app.js        -> web/app.js
//   GET /styles.css    -> web/styles.css
//
// WebSocket:
//   ws://<raspberry-pi>:<port>/ws
//
// Incoming control message:
//   {"type":"control","sequence":1,"throttle":0.4,"steering":-0.2}
//
// A watchdog in latestCommand() returns a stopped command when the browser has
// not sent a valid command within the requested timeout.
class WebControlServer {
public:
    WebControlServer(std::string bind_address, std::uint16_t port, std::string web_root);
    ~WebControlServer();

    WebControlServer(const WebControlServer&) = delete;
    WebControlServer& operator=(const WebControlServer&) = delete;

    bool start(std::string& error);
    void stop();

    ControlCommand latestCommand(std::chrono::milliseconds timeout);
    void publishTelemetry(const std::string& json_message);

    bool running() const { return running_.load(); }
    std::size_t connectedClients() const;
    long commandAgeMs() const;
    std::uint16_t port() const { return port_; }

private:
    struct Client;

    void acceptLoop();
    void handleConnection(int client_fd, std::uint64_t client_id);
    bool handleHttpRequest(int client_fd,
                           std::uint64_t client_id,
                           const std::string& request);
    void websocketLoop(const std::shared_ptr<Client>& client);
    void processWebSocketText(const std::shared_ptr<Client>& client,
                              const std::string& message);
    void removeClient(std::uint64_t client_id);

    static bool sendWebSocketText(const std::shared_ptr<Client>& client,
                                  const std::string& text);
    static bool sendWebSocketFrame(const std::shared_ptr<Client>& client,
                                   std::uint8_t opcode,
                                   const std::string& payload);

    std::string bind_address_;
    std::uint16_t port_;
    std::string web_root_;
    int listen_fd_{-1};
    std::atomic<bool> running_{false};
    std::thread accept_thread_;
    std::atomic<std::uint64_t> next_client_id_{1};

    mutable std::mutex clients_mutex_;
    std::vector<std::shared_ptr<Client>> clients_;
    std::vector<std::thread> client_threads_;

    mutable std::mutex command_mutex_;
    ControlCommand latest_{};
    std::chrono::steady_clock::time_point last_command_{};
    std::uint64_t latest_client_id_{0};
    std::uint64_t controller_client_id_{0};
};

}  // namespace car
