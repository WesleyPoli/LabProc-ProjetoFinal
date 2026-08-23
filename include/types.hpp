#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace car {

constexpr double kPi = 3.14159265358979323846;

inline double clamp(double value, double lo, double hi) {
    return std::max(lo, std::min(value, hi));
}

inline double normalizeAngle(double angle) {
    while (angle > kPi) angle -= 2.0 * kPi;
    while (angle < -kPi) angle += 2.0 * kPi;
    return angle;
}

struct Pose2D {
    double x_m{0.0};
    double y_m{0.0};
    double heading_rad{0.0};
};

struct ControlCommand {
    double throttle{0.0};   // -1: full reverse, +1: full forward
    double steering{0.0};   // -1: right, +1: left
    std::uint64_t sequence{0};
    bool from_network{false};
};

struct WheelCommand {
    double left{-0.0};      // -1..+1
    double right{-0.0};     // -1..+1
};

struct SensorReadings {
    bool front_enabled{false};
    bool front_ready{false};
    bool front_valid{false};
    double front_m{0.0};
    long front_age_ms{-1};
    std::string front_error;
};

struct AvoidanceState {
    bool active{false};
    bool forward_blocked{false};
    std::string reason{"clear"};
};

struct HBridgeChannelState {
    bool in1{false};
    bool in2{false};
    int pwm_percent{0};
};

struct HBridgeState {
    HBridgeChannelState left;
    HBridgeChannelState right;
};

}  // namespace car
