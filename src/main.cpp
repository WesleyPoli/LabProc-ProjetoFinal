#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "controller.hpp"
#include "hardware.hpp"
#include "ultrasonic_sensor.hpp"
#include "web_control_server.hpp"

namespace {
std::atomic<bool> keep_running{true};

void handleSignal(int) {
    keep_running.store(false);
}

struct Options {
    std::string bind_address{"0.0.0.0"};
    std::uint16_t port{8080};
    bool gpio{false};
    bool invert_left{false};
    bool invert_right{false};
    bool ultrasonic{false};
    int ultrasonic_trigger_pin{23};
    int ultrasonic_echo_pin{24};
    double stop_distance_cm{10.0};
    double release_distance_cm{12.0};
    double mock_distance_cm{-1.0};
    int duration_seconds{0};
    std::string web_root;
};

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--bind" && i + 1 < argc) {
            options.bind_address = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            const int parsed = std::stoi(argv[++i]);
            if (parsed < 1 || parsed > 65535) {
                throw std::invalid_argument("--port must be between 1 and 65535");
            }
            options.port = static_cast<std::uint16_t>(parsed);
        } else if (arg == "--duration" && i + 1 < argc) {
            options.duration_seconds = std::stoi(argv[++i]);
            if (options.duration_seconds < 0) {
                throw std::invalid_argument("--duration cannot be negative");
            }
        } else if (arg == "--web-root" && i + 1 < argc) {
            options.web_root = argv[++i];
        } else if (arg == "--gpio") {
            options.gpio = true;
        } else if (arg == "--invert-left") {
            options.invert_left = true;
        } else if (arg == "--invert-right") {
            options.invert_right = true;
        } else if (arg == "--ultrasonic") {
            options.ultrasonic = true;
        } else if (arg == "--trig-pin" && i + 1 < argc) {
            options.ultrasonic_trigger_pin = std::stoi(argv[++i]);
        } else if (arg == "--echo-pin" && i + 1 < argc) {
            options.ultrasonic_echo_pin = std::stoi(argv[++i]);
        } else if (arg == "--stop-distance-cm" && i + 1 < argc) {
            options.stop_distance_cm = std::stod(argv[++i]);
        } else if (arg == "--release-distance-cm" && i + 1 < argc) {
            options.release_distance_cm = std::stod(argv[++i]);
        } else if (arg == "--mock-distance-cm" && i + 1 < argc) {
            options.mock_distance_cm = std::stod(argv[++i]);
        } else if (arg == "--help") {
            std::cout
                << "Usage: raspberry_car [options]\n"
                << "  --gpio             enable the Raspberry Pi H-bridge driver\n"
                << "  --invert-left      invert the left motor direction\n"
                << "  --invert-right     invert the right motor direction\n"
                << "  --ultrasonic       enable the HC-SR04 front sensor\n"
                << "  --trig-pin N       HC-SR04 Trigger BCM pin (default 23)\n"
                << "  --echo-pin N       HC-SR04 Echo BCM pin (default 24)\n"
                << "  --stop-distance-cm N     block forward at/below N cm (default 10)\n"
                << "  --release-distance-cm N  unblock at/above N cm (default 12)\n"
                << "  --mock-distance-cm N     fixed test distance; no sensor hardware\n"
                << "  --bind ADDRESS     HTTP/WebSocket bind address (default 0.0.0.0)\n"
                << "  --port N           HTTP/WebSocket port (default 8080)\n"
                << "  --web-root DIR     web asset directory (auto-detected by default)\n"
                << "  --duration N       stop after N seconds; 0 means run until Ctrl+C\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("unknown or incomplete option: " + arg);
        }
    }
    if (options.stop_distance_cm <= 0.0) {
        throw std::invalid_argument("--stop-distance-cm must be positive");
    }
    if (options.release_distance_cm <= options.stop_distance_cm) {
        throw std::invalid_argument(
            "--release-distance-cm must be greater than --stop-distance-cm");
    }
    if (options.mock_distance_cm != -1.0 && options.mock_distance_cm <= 0.0) {
        throw std::invalid_argument(
            "--mock-distance-cm must be positive when provided");
    }
    if (options.ultrasonic &&
        (options.ultrasonic_trigger_pin < 0 || options.ultrasonic_trigger_pin > 53 ||
         options.ultrasonic_echo_pin < 0 || options.ultrasonic_echo_pin > 53 ||
         options.ultrasonic_trigger_pin == options.ultrasonic_echo_pin)) {
        throw std::invalid_argument("invalid HC-SR04 BCM pin mapping");
    }
    if (options.ultrasonic && options.mock_distance_cm > 0.0) {
        throw std::invalid_argument(
            "use either --ultrasonic or --mock-distance-cm, not both");
    }
    return options;
}

bool hasRequiredWebAssets(const std::filesystem::path& path) {
    return std::filesystem::is_directory(path) &&
           std::filesystem::is_regular_file(path / "index.html") &&
           std::filesystem::is_regular_file(path / "app.js") &&
           std::filesystem::is_regular_file(path / "styles.css");
}

std::filesystem::path executablePath(const char* argv0) {
    std::error_code error;
    const auto proc_path = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !proc_path.empty()) return proc_path;

    std::filesystem::path fallback(argv0 == nullptr ? "raspberry_car" : argv0);
    if (fallback.is_relative()) fallback = std::filesystem::current_path() / fallback;
    return std::filesystem::weakly_canonical(fallback, error);
}

std::filesystem::path resolveWebRoot(const std::string& requested, const char* argv0) {
    std::vector<std::filesystem::path> candidates;
    if (!requested.empty()) {
        std::filesystem::path path(requested);
        if (path.is_relative()) path = std::filesystem::current_path() / path;
        candidates.push_back(path);
    } else {
        const auto executable = executablePath(argv0);
        candidates.push_back(std::filesystem::current_path() / "web");
        candidates.push_back(executable.parent_path() / "web");
        candidates.push_back(executable.parent_path().parent_path() / "web");
    }

    std::set<std::string> checked;
    for (auto candidate : candidates) {
        std::error_code error;
        candidate = std::filesystem::weakly_canonical(candidate, error);
        if (error) continue;
        if (!checked.insert(candidate.string()).second) continue;
        if (hasRequiredWebAssets(candidate)) return candidate;
    }

    std::ostringstream message;
    message << "could not locate web assets. Checked:";
    for (const auto& candidate : candidates) message << "\n  - " << candidate.string();
    message << "\nUse --web-root /absolute/path/to/web";
    throw std::runtime_error(message.str());
}

std::vector<std::string> ipv4Addresses() {
    std::vector<std::string> addresses;
    ifaddrs* interfaces = nullptr;
    if (::getifaddrs(&interfaces) != 0) return addresses;

    for (ifaddrs* item = interfaces; item != nullptr; item = item->ifa_next) {
        if (item->ifa_addr == nullptr || item->ifa_addr->sa_family != AF_INET) continue;
        if ((item->ifa_flags & IFF_UP) == 0 || (item->ifa_flags & IFF_LOOPBACK) != 0) continue;

        char buffer[INET_ADDRSTRLEN]{};
        const auto* address = reinterpret_cast<const sockaddr_in*>(item->ifa_addr);
        if (::inet_ntop(AF_INET, &address->sin_addr, buffer, sizeof(buffer)) != nullptr) {
            addresses.emplace_back(buffer);
        }
    }
    ::freeifaddrs(interfaces);

    std::sort(addresses.begin(), addresses.end());
    addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());
    return addresses;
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

car::ControlCommand stoppedCommand(std::uint64_t sequence = 0) {
    car::ControlCommand command;
    command.sequence = sequence;
    return command;
}

std::string telemetryJson(std::uint64_t tick,
                          const car::ControlCommand& requested,
                          const car::ControllerOutput& output,
                          const car::SensorReadings& sensors,
                          const car::HBridgeState& bridge,
                          const car::IMotorDriver& motor_driver,
                          const car::WebControlServer& server,
                          bool hardware_ready,
                          const std::string& hardware_error,
                          double stop_distance_cm,
                          double release_distance_cm) {
    std::ostringstream json;
    json << std::fixed << std::setprecision(4)
         << "{\"type\":\"telemetry\""
         << ",\"tick\":" << tick
         << ",\"clients\":" << server.connectedClients()
         << ",\"commandAgeMs\":" << server.commandAgeMs()
         << ",\"sourceActive\":" << (requested.from_network ? "true" : "false")
         << ",\"driver\":\"" << motor_driver.name() << "\""
         << ",\"hardwareReady\":" << (hardware_ready ? "true" : "false")
         << ",\"hardwareError\":\"" << jsonEscape(hardware_error) << "\""
         << ",\"requested\":{\"sequence\":" << requested.sequence
         << ",\"throttle\":" << requested.throttle
         << ",\"steering\":" << requested.steering << "}"
         << ",\"corrected\":{\"throttle\":" << output.corrected.throttle
         << ",\"steering\":" << output.corrected.steering << "}"
         << ",\"wheels\":{\"left\":" << output.wheels.left
         << ",\"right\":" << output.wheels.right << "}"
         << ",\"bridge\":{\"leftPwm\":" << bridge.left.pwm_percent
         << ",\"rightPwm\":" << bridge.right.pwm_percent
         << ",\"leftIn1\":" << (bridge.left.in1 ? "true" : "false")
         << ",\"leftIn2\":" << (bridge.left.in2 ? "true" : "false")
         << ",\"rightIn1\":" << (bridge.right.in1 ? "true" : "false")
         << ",\"rightIn2\":" << (bridge.right.in2 ? "true" : "false") << "}"
         << ",\"ultrasonic\":{\"enabled\":"
         << (sensors.front_enabled ? "true" : "false")
         << ",\"ready\":" << (sensors.front_ready ? "true" : "false")
         << ",\"valid\":" << (sensors.front_valid ? "true" : "false")
         << ",\"distanceCm\":";
    if (sensors.front_valid) {
        json << sensors.front_m * 100.0;
    } else {
        json << "null";
    }
    json << ",\"ageMs\":" << sensors.front_age_ms
         << ",\"error\":\"" << jsonEscape(sensors.front_error) << "\""
         << ",\"stopDistanceCm\":" << stop_distance_cm
         << ",\"releaseDistanceCm\":" << release_distance_cm
         << ",\"forwardBlocked\":"
         << (output.avoidance.forward_blocked ? "true" : "false") << "}"
         << ",\"avoidance\":{\"active\":"
         << (output.avoidance.active ? "true" : "false")
         << ",\"forwardBlocked\":"
         << (output.avoidance.forward_blocked ? "true" : "false")
         << ",\"reason\":\"" << jsonEscape(output.avoidance.reason) << "\"}}";
    return json.str();
}

void printServerAddresses(const Options& options, const std::filesystem::path& web_root) {
    std::cout << "[server] web root: " << web_root << '\n';
    std::cout << "[server] listening on " << options.bind_address << ':' << options.port << '\n';
    std::cout << "[server] local health check: http://127.0.0.1:" << options.port
              << "/health\n";

    if (options.bind_address == "0.0.0.0" || options.bind_address == "*") {
        for (const auto& address : ipv4Addresses()) {
            std::cout << "[server] open from phone: http://" << address << ':' << options.port << "/\n";
        }
    } else if (options.bind_address != "127.0.0.1") {
        std::cout << "[server] open from phone: http://" << options.bind_address << ':'
                  << options.port << "/\n";
    }
    std::cout << std::flush;
}

bool pinConflictsWithHBridge(int pin, const car::HBridgePins& bridge) {
    return pin == bridge.ena || pin == bridge.in1 || pin == bridge.in2 ||
           pin == bridge.in3 || pin == bridge.in4 || pin == bridge.enb;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace std::chrono_literals;

    Options options;
    std::filesystem::path web_root;
    try {
        options = parseOptions(argc, argv);
        web_root = resolveWebRoot(options.web_root, argv[0]);
    } catch (const std::exception& error) {
        std::cerr << "Startup error: " << error.what() << "\nUse --help for options.\n";
        return 1;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    car::WebControlServer server(options.bind_address, options.port, web_root.string());
    std::string server_error;
    if (!server.start(server_error)) {
        std::cerr << "Server startup failed: " << server_error << '\n';
        return 2;
    }
    printServerAddresses(options, web_root);

    const car::HBridgePins pins{};
    const car::HcSr04Pins ultrasonic_pins{
        options.ultrasonic_trigger_pin, options.ultrasonic_echo_pin};
    if (options.ultrasonic && options.gpio &&
        (pinConflictsWithHBridge(ultrasonic_pins.trigger, pins) ||
         pinConflictsWithHBridge(ultrasonic_pins.echo, pins))) {
        std::cerr << "Startup error: HC-SR04 pins conflict with H-bridge pins.\n";
        server.stop();
        return 3;
    }

    std::unique_ptr<car::IMotorDriver> motor_driver =
        std::make_unique<car::SimulatedHBridgeDriver>();
    bool hardware_ready = !options.gpio;
    std::string hardware_error;

    if (options.gpio) {
        auto gpio_driver = std::make_unique<car::GpioHBridgeDriver>(
            pins, options.invert_left, options.invert_right, 200);
        if (gpio_driver->start(hardware_error)) {
            motor_driver = std::move(gpio_driver);
            hardware_ready = true;
            std::cout << "[gpio] H-bridge enabled using BCM pins "
                      << "ENA=" << pins.ena << " IN1=" << pins.in1 << " IN2=" << pins.in2
                      << " IN3=" << pins.in3 << " IN4=" << pins.in4 << " ENB=" << pins.enb
                      << '\n' << std::flush;
        } else {
            hardware_ready = false;
            std::cerr << "[gpio] initialization failed: " << hardware_error << '\n'
                      << "[gpio] server remains available in safe simulation mode; no GPIO is driven.\n"
                      << std::flush;
        }
    } else {
        std::cout << "[gpio] simulation mode; start with --gpio after network testing.\n"
                  << std::flush;
    }

    std::unique_ptr<car::HcSr04Sensor> ultrasonic_sensor;
    std::string ultrasonic_error;
    if (options.ultrasonic) {
        ultrasonic_sensor = std::make_unique<car::HcSr04Sensor>(ultrasonic_pins);
        if (ultrasonic_sensor->start(ultrasonic_error)) {
            std::cout << "[ultrasonic] HC-SR04 enabled using BCM Trigger="
                      << ultrasonic_pins.trigger << " Echo=" << ultrasonic_pins.echo
                      << " (stop=" << options.stop_distance_cm
                      << " cm, release=" << options.release_distance_cm << " cm)\n"
                      << std::flush;
        } else {
            std::cerr << "[ultrasonic] initialization failed: " << ultrasonic_error << '\n'
                      << "[ultrasonic] fail-safe active: forward motion is blocked; reverse remains available.\n"
                      << std::flush;
        }
    } else if (options.mock_distance_cm > 0.0) {
        std::cout << "[ultrasonic] mock distance enabled: "
                  << options.mock_distance_cm << " cm\n" << std::flush;
    } else {
        std::cout << "[ultrasonic] disabled; no forward obstacle interlock.\n"
                  << std::flush;
    }

    car::CollisionAvoidanceController controller(
        options.stop_distance_cm / 100.0,
        options.release_distance_cm / 100.0);
    constexpr double dt_s = 0.02;
    (void)dt_s;
    constexpr auto control_period = 20ms;
    constexpr auto command_watchdog = 600ms;
    constexpr std::uint64_t telemetry_divider = 5;
    const auto start = std::chrono::steady_clock::now();
    auto next_tick = start;
    std::uint64_t tick = 0;

    while (keep_running.load()) {
        const auto now = std::chrono::steady_clock::now();
        if (options.duration_seconds > 0 &&
            std::chrono::duration<double>(now - start).count() >= options.duration_seconds) {
            break;
        }

        car::ControlCommand requested = server.latestCommand(command_watchdog);
        if (!requested.from_network) requested = stoppedCommand(tick);

        car::SensorReadings sensors;
        if (options.ultrasonic) {
            sensors.front_enabled = true;
            if (ultrasonic_sensor) {
                const car::FrontDistanceReading reading = ultrasonic_sensor->reading();
                sensors.front_ready = reading.ready;
                sensors.front_valid = reading.valid;
                sensors.front_m = reading.distance_m;
                sensors.front_age_ms = reading.age_ms;
                sensors.front_error =
                    (!reading.ready && !ultrasonic_error.empty())
                        ? ultrasonic_error
                        : reading.error;
            } else {
                sensors.front_error = ultrasonic_error;
            }
        } else if (options.mock_distance_cm > 0.0) {
            sensors.front_enabled = true;
            sensors.front_ready = true;
            sensors.front_valid = true;
            sensors.front_m = options.mock_distance_cm / 100.0;
            sensors.front_age_ms = 0;
        }

        const car::ControllerOutput output = controller.compute(requested, sensors);
        motor_driver->apply(output.wheels);

        if (tick % telemetry_divider == 0) {
            const car::HBridgeState bridge = motor_driver->state();
            server.publishTelemetry(telemetryJson(
                tick, requested, output, sensors, bridge, *motor_driver, server,
                hardware_ready, hardware_error, options.stop_distance_cm,
                options.release_distance_cm));
        }

        if (sensors.front_enabled && tick % 50 == 0) {
            if (sensors.front_valid) {
                std::cout << "[ultrasonic] distance=" << std::fixed
                          << std::setprecision(1) << sensors.front_m * 100.0
                          << " cm forwardBlocked="
                          << (output.avoidance.forward_blocked ? "yes" : "no")
                          << '\n' << std::flush;
            } else {
                std::cout << "[ultrasonic] no valid reading: "
                          << sensors.front_error
                          << " forwardBlocked=yes\n" << std::flush;
            }
        }

        ++tick;
        next_tick += control_period;
        std::this_thread::sleep_until(next_tick);
    }

    motor_driver->apply({0.0, 0.0});
    if (ultrasonic_sensor) ultrasonic_sensor->stop();
    server.stop();
    std::cout << "[server] stopped safely.\n";
    return 0;
}
