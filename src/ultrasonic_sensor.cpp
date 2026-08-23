#include "ultrasonic_sensor.hpp"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>

namespace car {
namespace {
using clock_type = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr std::size_t kGpioMapLength = 4096;
constexpr std::size_t kGpSet0 = 7;    // 0x1C / 4
constexpr std::size_t kGpClr0 = 10;   // 0x28 / 4
constexpr std::size_t kGpLev0 = 13;   // 0x34 / 4
constexpr auto kEchoStartTimeout = 30ms;
constexpr auto kEchoEndTimeout = 30ms;
constexpr auto kFreshReadingLimit = 350ms;
constexpr double kSpeedOfSoundMps = 343.0;
constexpr double kMinimumDistanceM = 0.02;
constexpr double kMaximumDistanceM = 4.0;

void spinFor(std::chrono::microseconds duration) {
    const auto end = clock_type::now() + duration;
    while (clock_type::now() < end) {
        // A short busy wait gives a more reliable trigger pulse than a normal
        // userspace sleep, whose scheduler granularity may be much larger.
    }
}
}  // namespace

HcSr04Sensor::HcSr04Sensor(HcSr04Pins pins,
                           std::chrono::milliseconds sample_period)
    : pins_(pins),
      sample_period_(sample_period < 60ms ? 60ms : sample_period) {}

HcSr04Sensor::~HcSr04Sensor() {
    stop();
}

bool HcSr04Sensor::start(std::string& error) {
    if (ready_.load()) return true;
    if (pins_.trigger < 0 || pins_.trigger > 53 ||
        pins_.echo < 0 || pins_.echo > 53 ||
        pins_.trigger == pins_.echo) {
        error = "invalid HC-SR04 BCM pin mapping";
        return false;
    }

    gpio_fd_ = ::open("/dev/gpiomem", O_RDWR | O_SYNC);
    if (gpio_fd_ < 0) {
        error = std::string("could not open /dev/gpiomem for HC-SR04: ") +
                std::strerror(errno) +
                ". Add the user to the gpio group and reboot";
        return false;
    }

    void* mapped = ::mmap(nullptr, kGpioMapLength, PROT_READ | PROT_WRITE,
                          MAP_SHARED, gpio_fd_, 0);
    if (mapped == MAP_FAILED) {
        error = std::string("HC-SR04 mmap of /dev/gpiomem failed: ") +
                std::strerror(errno);
        ::close(gpio_fd_);
        gpio_fd_ = -1;
        return false;
    }
    gpio_ = static_cast<volatile std::uint32_t*>(mapped);

    configureOutput(pins_.trigger);
    configureInput(pins_.echo);
    writePin(pins_.trigger, false);
    std::this_thread::sleep_for(3ms);

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        has_success_ = false;
        last_distance_m_ = 0.0;
        last_error_ = "waiting for first echo";
    }

    ready_.store(true);
    running_.store(true);
    measurement_thread_ = std::thread(&HcSr04Sensor::measurementLoop, this);
    return true;
}

void HcSr04Sensor::stop() {
    running_.store(false);
    if (measurement_thread_.joinable()) measurement_thread_.join();

    if (gpio_ != nullptr) writePin(pins_.trigger, false);
    ready_.store(false);

    if (gpio_ != nullptr) {
        ::munmap(const_cast<std::uint32_t*>(gpio_), kGpioMapLength);
        gpio_ = nullptr;
    }
    if (gpio_fd_ >= 0) {
        ::close(gpio_fd_);
        gpio_fd_ = -1;
    }
}

FrontDistanceReading HcSr04Sensor::reading() const {
    FrontDistanceReading result;
    result.enabled = true;
    result.ready = ready_.load();

    std::lock_guard<std::mutex> lock(state_mutex_);
    result.distance_m = last_distance_m_;
    result.error = last_error_;

    if (has_success_) {
        result.age_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            clock_type::now() - last_success_)
                            .count();
        result.valid = result.ready && result.age_ms <= kFreshReadingLimit.count();
    }

    if (result.valid) {
        result.error.clear();
    } else if (result.error.empty()) {
        result.error = "HC-SR04 reading is stale";
    }
    return result;
}

void HcSr04Sensor::configureOutput(int bcm_pin) {
    const std::size_t register_index = static_cast<std::size_t>(bcm_pin / 10);
    const int shift = (bcm_pin % 10) * 3;
    std::uint32_t value = gpio_[register_index];
    value &= ~(0b111u << shift);
    value |= (0b001u << shift);
    gpio_[register_index] = value;
}

void HcSr04Sensor::configureInput(int bcm_pin) {
    const std::size_t register_index = static_cast<std::size_t>(bcm_pin / 10);
    const int shift = (bcm_pin % 10) * 3;
    std::uint32_t value = gpio_[register_index];
    value &= ~(0b111u << shift);
    gpio_[register_index] = value;
}

void HcSr04Sensor::writePin(int bcm_pin, bool high) {
    if (gpio_ == nullptr) return;
    const std::uint32_t mask = 1u << (bcm_pin % 32);
    const std::size_t bank_offset = static_cast<std::size_t>(bcm_pin / 32);
    gpio_[(high ? kGpSet0 : kGpClr0) + bank_offset] = mask;
}

bool HcSr04Sensor::readPin(int bcm_pin) const {
    if (gpio_ == nullptr) return false;
    const std::uint32_t mask = 1u << (bcm_pin % 32);
    const std::size_t bank_offset = static_cast<std::size_t>(bcm_pin / 32);
    return (gpio_[kGpLev0 + bank_offset] & mask) != 0;
}

HcSr04Sensor::Measurement HcSr04Sensor::measureOnce() {
    Measurement result;
    if (gpio_ == nullptr) {
        result.error = "GPIO memory is not mapped";
        return result;
    }

    // Refuse to trigger while ECHO is already stuck high.
    const auto echo_low_deadline = clock_type::now() + 3ms;
    while (readPin(pins_.echo)) {
        if (!running_.load()) return result;
        if (clock_type::now() >= echo_low_deadline) {
            result.error = "ECHO is stuck high; check wiring and voltage divider";
            return result;
        }
    }

    writePin(pins_.trigger, false);
    spinFor(3us);
    writePin(pins_.trigger, true);
    spinFor(12us);
    writePin(pins_.trigger, false);

    const auto rise_deadline = clock_type::now() + kEchoStartTimeout;
    while (!readPin(pins_.echo)) {
        if (!running_.load()) return result;
        if (clock_type::now() >= rise_deadline) {
            result.error = "timeout waiting for ECHO to rise";
            return result;
        }
    }
    const auto echo_start = clock_type::now();

    const auto fall_deadline = echo_start + kEchoEndTimeout;
    while (readPin(pins_.echo)) {
        if (!running_.load()) return result;
        if (clock_type::now() >= fall_deadline) {
            result.error = "timeout waiting for ECHO to fall";
            return result;
        }
    }
    const auto echo_end = clock_type::now();

    const double pulse_seconds =
        std::chrono::duration<double>(echo_end - echo_start).count();
    const double distance_m = pulse_seconds * kSpeedOfSoundMps / 2.0;
    if (distance_m < kMinimumDistanceM || distance_m > kMaximumDistanceM) {
        result.error = "distance outside HC-SR04 usable range";
        return result;
    }

    result.valid = true;
    result.distance_m = distance_m;
    return result;
}

void HcSr04Sensor::measurementLoop() {
    auto next_sample = clock_type::now();
    while (running_.load()) {
        const Measurement measurement = measureOnce();
        const auto now = clock_type::now();
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            if (measurement.valid) {
                has_success_ = true;
                last_distance_m_ = measurement.distance_m;
                last_success_ = now;
                last_error_.clear();
            } else if (!measurement.error.empty()) {
                last_error_ = measurement.error;
            }
        }

        next_sample += sample_period_;
        if (next_sample < clock_type::now()) next_sample = clock_type::now();
        std::this_thread::sleep_until(next_sample);
    }
}

}  // namespace car
