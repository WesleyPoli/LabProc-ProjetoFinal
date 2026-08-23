#include "web_control_server.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <netinet/in.h>
#include <sstream>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

namespace car {
namespace {
constexpr std::size_t kMaximumHttpRequest = 16 * 1024;
constexpr std::size_t kMaximumWebSocketPayload = 16 * 1024;
constexpr std::string_view kWebSocketGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

bool writeAll(int fd, const void* data, std::size_t length, int flags = MSG_NOSIGNAL) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::size_t written_total = 0;
    while (written_total < length) {
        const ssize_t written = ::send(fd, bytes + written_total, length - written_total, flags);
        if (written > 0) {
            written_total += static_cast<std::size_t>(written);
        } else if (written < 0 && errno == EINTR) {
            continue;
        } else {
            return false;
        }
    }
    return true;
}

bool readExact(int fd, void* data, std::size_t length) {
    auto* bytes = static_cast<std::uint8_t*>(data);
    std::size_t read_total = 0;
    while (read_total < length) {
        const ssize_t received = ::recv(fd, bytes + read_total, length - read_total, 0);
        if (received > 0) {
            read_total += static_cast<std::size_t>(received);
        } else if (received < 0 && errno == EINTR) {
            continue;
        } else {
            return false;
        }
    }
    return true;
}

std::string trim(std::string value) {
    const auto not_space = [](unsigned char c) { return !std::isspace(c); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string headerValue(const std::string& request, const std::string& requested_name) {
    std::istringstream input(request);
    std::string line;
    const std::string expected = lower(requested_name);
    std::getline(input, line);  // request line
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        if (lower(trim(line.substr(0, colon))) == expected) {
            return trim(line.substr(colon + 1));
        }
    }
    return {};
}

// Compact SHA-1 implementation used only for the RFC 6455 handshake.
std::array<std::uint8_t, 20> sha1(std::string_view input) {
    std::vector<std::uint8_t> message(input.begin(), input.end());
    const std::uint64_t bit_length = static_cast<std::uint64_t>(message.size()) * 8u;
    message.push_back(0x80);
    while ((message.size() % 64) != 56) message.push_back(0x00);
    for (int i = 7; i >= 0; --i) {
        message.push_back(static_cast<std::uint8_t>((bit_length >> (i * 8)) & 0xffu));
    }

    std::uint32_t h0 = 0x67452301u;
    std::uint32_t h1 = 0xEFCDAB89u;
    std::uint32_t h2 = 0x98BADCFEu;
    std::uint32_t h3 = 0x10325476u;
    std::uint32_t h4 = 0xC3D2E1F0u;

    const auto rotate_left = [](std::uint32_t value, unsigned count) {
        return (value << count) | (value >> (32u - count));
    };

    for (std::size_t offset = 0; offset < message.size(); offset += 64) {
        std::array<std::uint32_t, 80> words{};
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t j = offset + i * 4;
            words[i] = (static_cast<std::uint32_t>(message[j]) << 24) |
                       (static_cast<std::uint32_t>(message[j + 1]) << 16) |
                       (static_cast<std::uint32_t>(message[j + 2]) << 8) |
                       static_cast<std::uint32_t>(message[j + 3]);
        }
        for (std::size_t i = 16; i < 80; ++i) {
            words[i] = rotate_left(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^
                                       words[i - 16],
                                   1);
        }

        std::uint32_t a = h0;
        std::uint32_t b = h1;
        std::uint32_t c = h2;
        std::uint32_t d = h3;
        std::uint32_t e = h4;

        for (std::size_t i = 0; i < 80; ++i) {
            std::uint32_t f = 0;
            std::uint32_t k = 0;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999u;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }
            const std::uint32_t temp = rotate_left(a, 5) + f + e + k + words[i];
            e = d;
            d = c;
            c = rotate_left(b, 30);
            b = a;
            a = temp;
        }

        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    std::array<std::uint8_t, 20> digest{};
    const std::array<std::uint32_t, 5> hashes{h0, h1, h2, h3, h4};
    for (std::size_t i = 0; i < hashes.size(); ++i) {
        digest[i * 4] = static_cast<std::uint8_t>((hashes[i] >> 24) & 0xffu);
        digest[i * 4 + 1] = static_cast<std::uint8_t>((hashes[i] >> 16) & 0xffu);
        digest[i * 4 + 2] = static_cast<std::uint8_t>((hashes[i] >> 8) & 0xffu);
        digest[i * 4 + 3] = static_cast<std::uint8_t>(hashes[i] & 0xffu);
    }
    return digest;
}

std::string base64(const std::uint8_t* data, std::size_t length) {
    static constexpr char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    result.reserve(((length + 2) / 3) * 4);
    for (std::size_t i = 0; i < length; i += 3) {
        const std::uint32_t first = data[i];
        const std::uint32_t second = (i + 1 < length) ? data[i + 1] : 0;
        const std::uint32_t third = (i + 2 < length) ? data[i + 2] : 0;
        const std::uint32_t packed = (first << 16) | (second << 8) | third;
        result.push_back(alphabet[(packed >> 18) & 0x3f]);
        result.push_back(alphabet[(packed >> 12) & 0x3f]);
        result.push_back(i + 1 < length ? alphabet[(packed >> 6) & 0x3f] : '=');
        result.push_back(i + 2 < length ? alphabet[packed & 0x3f] : '=');
    }
    return result;
}

std::string websocketAccept(const std::string& key) {
    const std::string source = key + std::string(kWebSocketGuid);
    const auto digest = sha1(source);
    return base64(digest.data(), digest.size());
}

std::string mimeType(const std::string& path) {
    if (path.size() >= 5 && path.substr(path.size() - 5) == ".html") return "text/html; charset=utf-8";
    if (path.size() >= 3 && path.substr(path.size() - 3) == ".js") return "application/javascript; charset=utf-8";
    if (path.size() >= 4 && path.substr(path.size() - 4) == ".css") return "text/css; charset=utf-8";
    if (path.size() >= 4 && path.substr(path.size() - 4) == ".svg") return "image/svg+xml";
    if (path.size() >= 12 && path.substr(path.size() - 12) == ".webmanifest") return "application/manifest+json";
    return "application/octet-stream";
}

bool sendHttp(int fd,
              int status,
              const std::string& reason,
              const std::string& content_type,
              const std::string& body,
              const std::string& extra_headers = {}) {
    std::ostringstream headers;
    headers << "HTTP/1.1 " << status << ' ' << reason << "\r\n"
            << "Content-Type: " << content_type << "\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Cache-Control: no-store\r\n"
            << "X-Content-Type-Options: nosniff\r\n"
            << extra_headers
            << "Connection: close\r\n\r\n";
    const std::string header_text = headers.str();
    return writeAll(fd, header_text.data(), header_text.size()) &&
           writeAll(fd, body.data(), body.size());
}

std::string readFile(const std::string& path, bool& ok) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        ok = false;
        return {};
    }
    std::ostringstream contents;
    contents << input.rdbuf();
    ok = true;
    return contents.str();
}

std::size_t findJsonValue(const std::string& json, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    const std::size_t key_position = json.find(needle);
    if (key_position == std::string::npos) return std::string::npos;
    const std::size_t colon = json.find(':', key_position + needle.size());
    if (colon == std::string::npos) return std::string::npos;
    std::size_t value = colon + 1;
    while (value < json.size() && std::isspace(static_cast<unsigned char>(json[value]))) ++value;
    return value;
}

bool jsonString(const std::string& json, const std::string& key, std::string& result) {
    std::size_t value = findJsonValue(json, key);
    if (value == std::string::npos || value >= json.size() || json[value] != '"') return false;
    ++value;
    std::string parsed;
    bool escaped = false;
    for (; value < json.size(); ++value) {
        const char c = json[value];
        if (escaped) {
            parsed.push_back(c);
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '"') {
            result = parsed;
            return true;
        } else {
            parsed.push_back(c);
        }
    }
    return false;
}

bool jsonNumber(const std::string& json, const std::string& key, double& result) {
    const std::size_t value = findJsonValue(json, key);
    if (value == std::string::npos) return false;
    const char* begin = json.c_str() + value;
    char* end = nullptr;
    errno = 0;
    const double parsed = std::strtod(begin, &end);
    if (begin == end || errno == ERANGE || !std::isfinite(parsed)) return false;
    result = parsed;
    return true;
}

std::string jsonEscape(const std::string& text) {
    std::ostringstream out;
    for (const unsigned char c : text) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<int>(c) << std::dec;
                } else {
                    out << static_cast<char>(c);
                }
        }
    }
    return out.str();
}

long long steadyMilliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

}  // namespace

struct WebControlServer::Client {
    std::uint64_t id{0};
    int fd{-1};
    std::atomic<bool> alive{true};
    std::mutex send_mutex;
};

WebControlServer::WebControlServer(std::string bind_address,
                                   std::uint16_t port,
                                   std::string web_root)
    : bind_address_(std::move(bind_address)),
      port_(port),
      web_root_(std::move(web_root)) {}

WebControlServer::~WebControlServer() {
    stop();
}

bool WebControlServer::start(std::string& error) {
    if (running_.load()) return true;

    if (!std::filesystem::is_regular_file(std::filesystem::path(web_root_) / "index.html")) {
        error = "web root does not contain index.html: " + web_root_;
        return false;
    }

    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        error = std::string("socket TCP falhou: ") + std::strerror(errno);
        return false;
    }

    int reuse = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port_);
    if (bind_address_.empty() || bind_address_ == "*" || bind_address_ == "0.0.0.0") {
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        bind_address_ = "0.0.0.0";
    } else if (::inet_pton(AF_INET, bind_address_.c_str(), &address.sin_addr) != 1) {
        error = "invalid IPv4 bind address: " + bind_address_;
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        error = "could not bind " + bind_address_ + ":" + std::to_string(port_) +
                ": " + std::strerror(errno);
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    if (::listen(listen_fd_, 8) < 0) {
        error = std::string("listen failed: ") + std::strerror(errno);
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    running_.store(true);
    accept_thread_ = std::thread(&WebControlServer::acceptLoop, this);
    return true;
}

void WebControlServer::stop() {
    const bool was_running = running_.exchange(false);
    if (!was_running && listen_fd_ < 0) return;

    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }

    if (accept_thread_.joinable()) accept_thread_.join();

    {
        std::lock_guard<std::mutex> lock(clients_mutex_);
        for (const auto& client : clients_) {
            client->alive.store(false);
            if (client->fd >= 0) ::shutdown(client->fd, SHUT_RDWR);
        }
    }

    for (auto& thread : client_threads_) {
        if (thread.joinable()) thread.join();
    }
    client_threads_.clear();

    {
        std::lock_guard<std::mutex> lock(clients_mutex_);
        clients_.clear();
    }

    {
        std::lock_guard<std::mutex> lock(command_mutex_);
        latest_ = ControlCommand{};
        last_command_ = {};
        latest_client_id_ = 0;
        controller_client_id_ = 0;
    }
}

void WebControlServer::acceptLoop() {
    while (running_.load()) {
        sockaddr_in peer{};
        socklen_t peer_length = sizeof(peer);
        const int client_fd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&peer), &peer_length);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            if (!running_.load()) break;
            continue;
        }

        timeval receive_timeout{};
        receive_timeout.tv_sec = 2;
        receive_timeout.tv_usec = 0;
        ::setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &receive_timeout,
                     sizeof(receive_timeout));

        timeval send_timeout{};
        send_timeout.tv_sec = 2;
        send_timeout.tv_usec = 0;
        ::setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, &send_timeout,
                     sizeof(send_timeout));

        const std::uint64_t client_id = next_client_id_.fetch_add(1);
        std::lock_guard<std::mutex> lock(clients_mutex_);
        client_threads_.emplace_back(&WebControlServer::handleConnection, this,
                                     client_fd, client_id);
    }
}

void WebControlServer::handleConnection(int client_fd, std::uint64_t client_id) {
    std::string request;
    std::array<char, 2048> buffer{};
    while (request.find("\r\n\r\n") == std::string::npos &&
           request.size() < kMaximumHttpRequest) {
        const ssize_t received = ::recv(client_fd, buffer.data(), buffer.size(), 0);
        if (received > 0) {
            request.append(buffer.data(), static_cast<std::size_t>(received));
        } else if (received < 0 && errno == EINTR) {
            continue;
        } else {
            ::close(client_fd);
            return;
        }
    }

    if (request.size() >= kMaximumHttpRequest || request.find("\r\n\r\n") == std::string::npos) {
        sendHttp(client_fd, 431, "Request Header Fields Too Large", "text/plain; charset=utf-8",
                 "Request too large\n");
        ::close(client_fd);
        return;
    }

    const bool became_websocket = handleHttpRequest(client_fd, client_id, request);
    if (!became_websocket) ::close(client_fd);
}

bool WebControlServer::handleHttpRequest(int client_fd,
                                         std::uint64_t client_id,
                                         const std::string& request) {
    std::istringstream first_line_stream(request.substr(0, request.find("\r\n")));
    std::string method;
    std::string target;
    std::string version;
    first_line_stream >> method >> target >> version;

    if (method != "GET") {
        sendHttp(client_fd, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                 "Only GET is supported\n", "Allow: GET\r\n");
        return false;
    }

    const std::size_t query_position = target.find('?');
    if (query_position != std::string::npos) target.resize(query_position);

    if (target == "/health") {
        std::ostringstream body;
        body << "{\"status\":\"ok\",\"transport\":\"websocket\","
             << "\"bind\":\"" << jsonEscape(bind_address_) << "\","
             << "\"port\":" << port_ << ",\"websocketPath\":\"/ws\"}";
        sendHttp(client_fd, 200, "OK", "application/json; charset=utf-8", body.str());
        return false;
    }

    const std::string upgrade = lower(headerValue(request, "Upgrade"));
    const std::string connection = lower(headerValue(request, "Connection"));
    if (target == "/ws" && upgrade == "websocket" &&
        connection.find("upgrade") != std::string::npos) {
        const std::string key = headerValue(request, "Sec-WebSocket-Key");
        const std::string ws_version = headerValue(request, "Sec-WebSocket-Version");
        if (key.empty() || ws_version != "13") {
            sendHttp(client_fd, 400, "Bad Request", "text/plain; charset=utf-8",
                     "Invalid WebSocket handshake\n");
            return false;
        }

        std::ostringstream response;
        response << "HTTP/1.1 101 Switching Protocols\r\n"
                 << "Upgrade: websocket\r\n"
                 << "Connection: Upgrade\r\n"
                 << "Sec-WebSocket-Accept: " << websocketAccept(key) << "\r\n\r\n";
        const std::string response_text = response.str();
        if (!writeAll(client_fd, response_text.data(), response_text.size())) return false;

        timeval no_timeout{};
        ::setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &no_timeout, sizeof(no_timeout));

        auto client = std::make_shared<Client>();
        client->id = client_id;
        client->fd = client_fd;
        std::ostringstream hello;
        hello << "{\"type\":\"hello\",\"clientId\":" << client->id
              << ",\"serverTime\":" << steadyMilliseconds()
              << ",\"watchdogMs\":600}";
        if (!sendWebSocketText(client, hello.str())) {
            ::close(client_fd);
            return true;
        }
        {
            std::lock_guard<std::mutex> lock(clients_mutex_);
            clients_.push_back(client);
        }
        websocketLoop(client);
        removeClient(client->id);
        ::close(client_fd);
        return true;
    }

    if (target == "/") target = "/index.html";

    // Whitelist static assets and reject path traversal.
    static const std::array<std::string, 5> allowed{
        "/index.html", "/app.js", "/styles.css", "/manifest.webmanifest", "/favicon.svg"};
    if (std::find(allowed.begin(), allowed.end(), target) == allowed.end()) {
        sendHttp(client_fd, 404, "Not Found", "text/plain; charset=utf-8", "Not found\n");
        return false;
    }

    bool file_ok = false;
    const std::string body = readFile(web_root_ + target, file_ok);
    if (!file_ok) {
        sendHttp(client_fd, 404, "Not Found", "text/plain; charset=utf-8",
                 "Static asset not found. Check --web-root.\n");
        return false;
    }

    sendHttp(client_fd, 200, "OK", mimeType(target), body);
    return false;
}

void WebControlServer::websocketLoop(const std::shared_ptr<Client>& client) {
    while (running_.load() && client->alive.load()) {
        std::array<std::uint8_t, 2> header{};
        if (!readExact(client->fd, header.data(), header.size())) break;

        const bool final = (header[0] & 0x80u) != 0;
        const std::uint8_t opcode = header[0] & 0x0fu;
        const bool masked = (header[1] & 0x80u) != 0;
        std::uint64_t payload_length = header[1] & 0x7fu;

        if (!final || !masked) break;
        if (payload_length == 126) {
            std::array<std::uint8_t, 2> extended{};
            if (!readExact(client->fd, extended.data(), extended.size())) break;
            payload_length = (static_cast<std::uint64_t>(extended[0]) << 8) |
                             static_cast<std::uint64_t>(extended[1]);
        } else if (payload_length == 127) {
            std::array<std::uint8_t, 8> extended{};
            if (!readExact(client->fd, extended.data(), extended.size())) break;
            payload_length = 0;
            for (const std::uint8_t byte : extended) payload_length = (payload_length << 8) | byte;
        }

        if (payload_length > kMaximumWebSocketPayload) break;

        std::array<std::uint8_t, 4> masking_key{};
        if (!readExact(client->fd, masking_key.data(), masking_key.size())) break;
        std::string payload(static_cast<std::size_t>(payload_length), '\0');
        if (payload_length > 0 && !readExact(client->fd, payload.data(), payload.size())) break;
        for (std::size_t i = 0; i < payload.size(); ++i) {
            payload[i] = static_cast<char>(
                static_cast<std::uint8_t>(payload[i]) ^ masking_key[i % masking_key.size()]);
        }

        if (opcode == 0x1u) {
            processWebSocketText(client, payload);
        } else if (opcode == 0x8u) {
            sendWebSocketFrame(client, 0x8u, {});
            break;
        } else if (opcode == 0x9u) {
            if (!sendWebSocketFrame(client, 0xAu, payload)) break;
        } else if (opcode != 0xAu) {
            break;
        }
    }
    client->alive.store(false);
}

void WebControlServer::processWebSocketText(const std::shared_ptr<Client>& client,
                                             const std::string& message) {
    std::string type;
    if (!jsonString(message, "type", type)) return;

    if (type == "claim") {
        bool granted = false;
        std::uint64_t owner = 0;
        {
            std::lock_guard<std::mutex> lock(command_mutex_);
            if (controller_client_id_ == 0 || controller_client_id_ == client->id) {
                controller_client_id_ = client->id;
                latest_ = ControlCommand{};
                last_command_ = std::chrono::steady_clock::now();
                latest_client_id_ = client->id;
                granted = true;
            }
            owner = controller_client_id_;
        }
        if (granted) {
            sendWebSocketText(client, "{\"type\":\"controlGranted\"}");
        } else {
            std::ostringstream denied;
            denied << "{\"type\":\"controlDenied\",\"ownerClientId\":"
                   << owner << '}';
            sendWebSocketText(client, denied.str());
        }
    } else if (type == "release") {
        std::lock_guard<std::mutex> lock(command_mutex_);
        if (controller_client_id_ == client->id) {
            controller_client_id_ = 0;
            latest_ = ControlCommand{};
            last_command_ = {};
            latest_client_id_ = 0;
        }
    } else if (type == "control") {
        double sequence_number = 0.0;
        double throttle = 0.0;
        double steering = 0.0;
        if (!jsonNumber(message, "sequence", sequence_number) ||
            !jsonNumber(message, "throttle", throttle) ||
            !jsonNumber(message, "steering", steering)) {
            return;
        }

        ControlCommand command;
        command.sequence = sequence_number <= 0.0
            ? 0
            : static_cast<std::uint64_t>(std::min(
                  sequence_number, static_cast<double>(std::numeric_limits<std::uint64_t>::max())));
        command.throttle = clamp(throttle, -1.0, 1.0);
        command.steering = clamp(steering, -1.0, 1.0);
        command.from_network = true;

        {
            std::lock_guard<std::mutex> lock(command_mutex_);
            if (controller_client_id_ != client->id) return;
            latest_ = command;
            last_command_ = std::chrono::steady_clock::now();
            latest_client_id_ = client->id;
        }
    } else if (type == "stop") {
        std::uint64_t revoked_client = 0;
        {
            std::lock_guard<std::mutex> lock(command_mutex_);
            revoked_client = controller_client_id_;
            latest_ = ControlCommand{};
            last_command_ = {};
            latest_client_id_ = 0;
            controller_client_id_ = 0;
        }
        if (revoked_client != 0) {
            std::ostringstream revoked;
            revoked << "{\"type\":\"controlRevoked\",\"clientId\":"
                    << revoked_client << ",\"reason\":\"emergencyStop\"}";
            publishTelemetry(revoked.str());
        }
    } else if (type == "ping") {
        double client_time = 0.0;
        jsonNumber(message, "clientTime", client_time);
        std::ostringstream pong;
        pong << "{\"type\":\"pong\",\"clientTime\":" << std::fixed
             << std::setprecision(3) << client_time
             << ",\"serverTime\":" << steadyMilliseconds() << '}';
        sendWebSocketText(client, pong.str());
    } else if (type == "identify") {
        std::string name;
        jsonString(message, "name", name);
        const std::string acknowledgement =
            "{\"type\":\"identified\",\"name\":\"" + jsonEscape(name) + "\"}";
        sendWebSocketText(client, acknowledgement);
    }
}

void WebControlServer::removeClient(std::uint64_t client_id) {
    {
        std::lock_guard<std::mutex> lock(clients_mutex_);
        clients_.erase(std::remove_if(clients_.begin(), clients_.end(),
                                      [client_id](const auto& client) {
                                          return client->id == client_id;
                                      }),
                       clients_.end());
    }

    std::lock_guard<std::mutex> lock(command_mutex_);
    if (latest_client_id_ == client_id || controller_client_id_ == client_id) {
        latest_ = ControlCommand{};
        last_command_ = {};
        latest_client_id_ = 0;
        controller_client_id_ = 0;
    }
}

bool WebControlServer::sendWebSocketText(const std::shared_ptr<Client>& client,
                                         const std::string& text) {
    return sendWebSocketFrame(client, 0x1u, text);
}

bool WebControlServer::sendWebSocketFrame(const std::shared_ptr<Client>& client,
                                          std::uint8_t opcode,
                                          const std::string& payload) {
    if (!client->alive.load()) return false;

    std::vector<std::uint8_t> frame;
    frame.reserve(payload.size() + 10);
    frame.push_back(static_cast<std::uint8_t>(0x80u | (opcode & 0x0fu)));
    if (payload.size() <= 125) {
        frame.push_back(static_cast<std::uint8_t>(payload.size()));
    } else if (payload.size() <= 65535) {
        frame.push_back(126);
        frame.push_back(static_cast<std::uint8_t>((payload.size() >> 8) & 0xffu));
        frame.push_back(static_cast<std::uint8_t>(payload.size() & 0xffu));
    } else {
        frame.push_back(127);
        const std::uint64_t length = payload.size();
        for (int shift = 56; shift >= 0; shift -= 8) {
            frame.push_back(static_cast<std::uint8_t>((length >> shift) & 0xffu));
        }
    }
    frame.insert(frame.end(), payload.begin(), payload.end());

    std::lock_guard<std::mutex> lock(client->send_mutex);
    if (!writeAll(client->fd, frame.data(), frame.size(), MSG_NOSIGNAL)) {
        client->alive.store(false);
        ::shutdown(client->fd, SHUT_RDWR);
        return false;
    }
    return true;
}

ControlCommand WebControlServer::latestCommand(std::chrono::milliseconds timeout) {
    std::uint64_t revoked_client = 0;
    ControlCommand result;
    {
        std::lock_guard<std::mutex> lock(command_mutex_);
        const auto now = std::chrono::steady_clock::now();
        if (last_command_.time_since_epoch().count() == 0) return ControlCommand{};
        if (now - last_command_ > timeout) {
            revoked_client = controller_client_id_;
            latest_ = ControlCommand{};
            last_command_ = {};
            latest_client_id_ = 0;
            controller_client_id_ = 0;
            result = ControlCommand{};
        } else {
            result = latest_;
        }
    }

    if (revoked_client != 0) {
        std::ostringstream revoked;
        revoked << "{\"type\":\"controlRevoked\",\"clientId\":"
                << revoked_client << ",\"reason\":\"watchdog\"}";
        publishTelemetry(revoked.str());
    }
    return result;
}

void WebControlServer::publishTelemetry(const std::string& json_message) {
    std::vector<std::shared_ptr<Client>> snapshot;
    {
        std::lock_guard<std::mutex> lock(clients_mutex_);
        snapshot = clients_;
    }
    for (const auto& client : snapshot) {
        sendWebSocketText(client, json_message);
    }
}

std::size_t WebControlServer::connectedClients() const {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    return static_cast<std::size_t>(std::count_if(
        clients_.begin(), clients_.end(), [](const auto& client) { return client->alive.load(); }));
}

long WebControlServer::commandAgeMs() const {
    std::lock_guard<std::mutex> lock(command_mutex_);
    if (last_command_.time_since_epoch().count() == 0) return -1;
    return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - last_command_)
                                 .count());
}

}  // namespace car
