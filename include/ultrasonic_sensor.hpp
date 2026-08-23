#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace car {

struct FrontDistanceReading {
    bool enabled{false};
    bool ready{false};
    bool valid{false};
    double distance_m{0.0};
    long age_ms{-1};
    std::string error;
};

struct HcSr04Pins {
    // BCM numbering.
    int trigger{23};
    int echo{24};
};

// HC-SR04 front-distance sensor using /dev/gpiomem.
//
// IMPORTANT: HC-SR04 ECHO is a 5 V signal. It must be reduced to 3.3 V
// before reaching the Raspberry Pi GPIO input, for example with a 1 kOhm / 2
// kOhm voltage divider.
class HcSr04Sensor final {
public:
    explicit HcSr04Sensor(HcSr04Pins pins = {},
                          std::chrono::milliseconds sample_period =
                              std::chrono::milliseconds(70));
    ~HcSr04Sensor();

    HcSr04Sensor(const HcSr04Sensor&) = delete;
    HcSr04Sensor& operator=(const HcSr04Sensor&) = delete;

    bool start(std::string& error);
    void stop();
    FrontDistanceReading reading() const;
    HcSr04Pins pins() const { return pins_; }

private:
    struct Measurement {
        bool valid{false};
        double distance_m{0.0};
        std::string error;
    };

    void configureOutput(int bcm_pin);
    void configureInput(int bcm_pin);
    void writePin(int bcm_pin, bool high);
    bool readPin(int bcm_pin) const;
    Measurement measureOnce();
    void measurementLoop();

    HcSr04Pins pins_;
    std::chrono::milliseconds sample_period_;

    int gpio_fd_{-1};
    volatile std::uint32_t* gpio_{nullptr};
    std::atomic<bool> ready_{false};
    std::atomic<bool> running_{false};
    std::thread measurement_thread_;

    mutable std::mutex state_mutex_;
    bool has_success_{false};
    double last_distance_m_{0.0};
    std::chrono::steady_clock::time_point last_success_{};
    std::string last_error_;
};

}  // namespace car
