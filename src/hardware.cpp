#include "hardware.hpp"

#include <chrono>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <unistd.h>

namespace car {
namespace {
constexpr std::size_t kGpioMapLength = 4096;
constexpr std::size_t kGpSet0 = 7;   // 0x1C / 4
constexpr std::size_t kGpClr0 = 10;  // 0x28 / 4
}

HBridgeChannelState SimulatedHBridgeDriver::channelFromValue(double value) {
    HBridgeChannelState channel;
    const double v = clamp(value, -1.0, 1.0);
    channel.pwm_percent = static_cast<int>(std::lround(std::abs(v) * 100.0));
    if (v > 0.001) {
        channel.in1 = true;
        channel.in2 = false;
    } else if (v < -0.001) {
        channel.in1 = false;
        channel.in2 = true;
    }
    return channel;
}

void SimulatedHBridgeDriver::apply(const WheelCommand& command) {
    state_.left = channelFromValue(command.left);
    state_.right = channelFromValue(command.right);
}

GpioHBridgeDriver::GpioHBridgeDriver(HBridgePins pins,
                                     bool invert_left,
                                     bool invert_right,
                                     int pwm_frequency_hz)
    : pins_(pins),
      invert_left_(invert_left),
      invert_right_(invert_right),
      pwm_frequency_hz_(std::max(50, std::min(pwm_frequency_hz, 500))) {}

GpioHBridgeDriver::~GpioHBridgeDriver() {
    stop();
}

bool GpioHBridgeDriver::start(std::string& error) {
    if (ready()) return true;

    gpio_fd_ = ::open("/dev/gpiomem", O_RDWR | O_SYNC);
    if (gpio_fd_ < 0) {
        error = std::string("nao foi possivel abrir /dev/gpiomem: ") + std::strerror(errno) +
                ". Execute na Raspberry Pi e confirme que o usuario pertence ao grupo gpio";
        return false;
    }

    void* mapped = ::mmap(nullptr, kGpioMapLength, PROT_READ | PROT_WRITE,
                          MAP_SHARED, gpio_fd_, 0);
    if (mapped == MAP_FAILED) {
        error = std::string("mmap de /dev/gpiomem falhou: ") + std::strerror(errno);
        ::close(gpio_fd_);
        gpio_fd_ = -1;
        return false;
    }
    gpio_ = static_cast<volatile std::uint32_t*>(mapped);

    configureOutput(pins_.ena);
    configureOutput(pins_.in1);
    configureOutput(pins_.in2);
    configureOutput(pins_.in3);
    configureOutput(pins_.in4);
    configureOutput(pins_.enb);

    // Estado seguro antes de iniciar o PWM.
    writePin(pins_.ena, false);
    writePin(pins_.enb, false);
    writePin(pins_.in1, false);
    writePin(pins_.in2, false);
    writePin(pins_.in3, false);
    writePin(pins_.in4, false);

    ready_.store(true);
    running_.store(true);
    pwm_thread_ = std::thread(&GpioHBridgeDriver::pwmLoop, this);
    return true;
}

void GpioHBridgeDriver::stop() {
    running_.store(false);
    if (pwm_thread_.joinable()) pwm_thread_.join();

    if (gpio_ != nullptr) {
        std::lock_guard<std::mutex> lock(io_mutex_);
        writePin(pins_.ena, false);
        writePin(pins_.enb, false);
        writePin(pins_.in1, false);
        writePin(pins_.in2, false);
        writePin(pins_.in3, false);
        writePin(pins_.in4, false);
    }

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

HBridgeChannelState GpioHBridgeDriver::channelFromValue(double value, bool inverted) {
    const double effective = inverted ? -value : value;
    HBridgeChannelState channel;
    const double v = clamp(effective, -1.0, 1.0);
    channel.pwm_percent = static_cast<int>(std::lround(std::abs(v) * 100.0));
    if (v > 0.001) {
        channel.in1 = true;
        channel.in2 = false;
    } else if (v < -0.001) {
        channel.in1 = false;
        channel.in2 = true;
    }
    return channel;
}

void GpioHBridgeDriver::configureOutput(int bcm_pin) {
    if (bcm_pin < 0 || bcm_pin > 53) {
        throw std::out_of_range("GPIO BCM fora da faixa valida");
    }
    const std::size_t register_index = static_cast<std::size_t>(bcm_pin / 10);
    const int shift = (bcm_pin % 10) * 3;
    std::uint32_t value = gpio_[register_index];
    value &= ~(0b111u << shift);
    value |= (0b001u << shift);  // função OUTPUT
    gpio_[register_index] = value;
}

void GpioHBridgeDriver::writePin(int bcm_pin, bool high) {
    if (gpio_ == nullptr) return;
    const std::uint32_t mask = 1u << (bcm_pin % 32);
    const std::size_t bank_offset = static_cast<std::size_t>(bcm_pin / 32);
    gpio_[(high ? kGpSet0 : kGpClr0) + bank_offset] = mask;
}

void GpioHBridgeDriver::setDirectionPins(const HBridgeState& next) {
    writePin(pins_.in1, next.left.in1);
    writePin(pins_.in2, next.left.in2);
    writePin(pins_.in3, next.right.in1);
    writePin(pins_.in4, next.right.in2);
}

void GpioHBridgeDriver::apply(const WheelCommand& command) {
    if (!ready()) return;

    HBridgeState next;
    next.left = channelFromValue(command.left, invert_left_);
    next.right = channelFromValue(command.right, invert_right_);

    // Break-before-make: desliga os enables antes de alterar o sentido.
    {
        std::lock_guard<std::mutex> lock(io_mutex_);
        left_duty_.store(0);
        right_duty_.store(0);
        writePin(pins_.ena, false);
        writePin(pins_.enb, false);
        setDirectionPins(next);
        left_duty_.store(next.left.pwm_percent);
        right_duty_.store(next.right.pwm_percent);
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        state_ = next;
    }
}

HBridgeState GpioHBridgeDriver::state() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return state_;
}

void GpioHBridgeDriver::pwmLoop() {
    using clock = std::chrono::steady_clock;
    const auto period = std::chrono::microseconds(1'000'000 / pwm_frequency_hz_);
    auto cycle_start = clock::now();

    while (running_.load()) {
        cycle_start += period;
        const int left = std::max(0, std::min(left_duty_.load(), 100));
        const int right = std::max(0, std::min(right_duty_.load(), 100));

        {
            std::lock_guard<std::mutex> lock(io_mutex_);
            writePin(pins_.ena, left > 0);
            writePin(pins_.enb, right > 0);
        }

        const auto left_off = cycle_start - period + period * left / 100;
        const auto right_off = cycle_start - period + period * right / 100;

        if (left > 0 && left < 100 && left_off <= right_off) {
            std::this_thread::sleep_until(left_off);
            std::lock_guard<std::mutex> lock(io_mutex_);
            writePin(pins_.ena, false);
        }
        if (right > 0 && right < 100 && right_off <= left_off) {
            std::this_thread::sleep_until(right_off);
            std::lock_guard<std::mutex> lock(io_mutex_);
            writePin(pins_.enb, false);
        }
        if (left > 0 && left < 100 && left_off > right_off) {
            std::this_thread::sleep_until(left_off);
            std::lock_guard<std::mutex> lock(io_mutex_);
            writePin(pins_.ena, false);
        }
        if (right > 0 && right < 100 && right_off > left_off) {
            std::this_thread::sleep_until(right_off);
            std::lock_guard<std::mutex> lock(io_mutex_);
            writePin(pins_.enb, false);
        }

        std::this_thread::sleep_until(cycle_start);
    }
}

}  // namespace car
