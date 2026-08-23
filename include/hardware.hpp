#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

#include "types.hpp"

namespace car {

class IMotorDriver {
public:
    virtual ~IMotorDriver() = default;
    virtual void apply(const WheelCommand& command) = 0;
    virtual HBridgeState state() const = 0;
    virtual const char* name() const = 0;
};

// Safe dry-run driver. It calculates the H-bridge state but never touches GPIO.
class SimulatedHBridgeDriver final : public IMotorDriver {
public:
    void apply(const WheelCommand& command) override;
    HBridgeState state() const override { return state_; }
    const char* name() const override { return "SIMULATED"; }

private:
    static HBridgeChannelState channelFromValue(double value);
    HBridgeState state_{};
};

struct HBridgePins {
    // BCM numbering.
    int ena{16};
    int in1{20};
    int in2{21};
    int in3{26};
    int in4{19};
    int enb{13};
};

// Raspberry Pi /dev/gpiomem driver.
// ENA and ENB receive software PWM; IN1..IN4 set motor direction.
class GpioHBridgeDriver final : public IMotorDriver {
public:
    explicit GpioHBridgeDriver(HBridgePins pins = {},
                               bool invert_left = false,
                               bool invert_right = false,
                               int pwm_frequency_hz = 200);
    ~GpioHBridgeDriver() override;

    GpioHBridgeDriver(const GpioHBridgeDriver&) = delete;
    GpioHBridgeDriver& operator=(const GpioHBridgeDriver&) = delete;

    bool start(std::string& error);
    void stop();
    bool ready() const { return ready_.load(); }

    void apply(const WheelCommand& command) override;
    HBridgeState state() const override;
    const char* name() const override { return "GPIO"; }

private:
    static HBridgeChannelState channelFromValue(double value, bool inverted);
    void configureOutput(int bcm_pin);
    void writePin(int bcm_pin, bool high);
    void setDirectionPins(const HBridgeState& next);
    void pwmLoop();

    HBridgePins pins_;
    bool invert_left_;
    bool invert_right_;
    int pwm_frequency_hz_;

    int gpio_fd_{-1};
    volatile std::uint32_t* gpio_{nullptr};
    std::atomic<bool> ready_{false};
    std::atomic<bool> running_{false};
    std::atomic<int> left_duty_{0};
    std::atomic<int> right_duty_{0};
    mutable std::mutex io_mutex_;
    mutable std::mutex state_mutex_;
    HBridgeState state_{};
    std::thread pwm_thread_;
};

}  // namespace car
