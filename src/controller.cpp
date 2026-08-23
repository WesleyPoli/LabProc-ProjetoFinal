#include "controller.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace car {

CollisionAvoidanceController::CollisionAvoidanceController(double stop_distance_m,
                                                           double release_distance_m)
    : stop_distance_m_(stop_distance_m),
      release_distance_m_(release_distance_m) {
    if (stop_distance_m_ <= 0.0 || release_distance_m_ <= stop_distance_m_) {
        throw std::invalid_argument(
            "release distance must be greater than a positive stop distance");
    }
}

WheelCommand CollisionAvoidanceController::differentialMix(double throttle,
                                                            double steering) {
    WheelCommand result;
    result.left = throttle - steering;
    result.right = throttle + steering;

    const double peak = std::max(std::abs(result.left), std::abs(result.right));
    if (peak > 1.0) {
        result.left /= peak;
        result.right /= peak;
    }
    return result;
}

ControllerOutput CollisionAvoidanceController::compute(
    const ControlCommand& requested,
    const SensorReadings& sensors) {
    ControllerOutput out;
    out.corrected = requested;
    out.corrected.throttle = clamp(requested.throttle, -1.0, 1.0);
    out.corrected.steering = clamp(requested.steering, -1.0, 1.0);

    if (!sensors.front_enabled) {
        forward_blocked_ = false;
    } else if (!sensors.front_valid) {
        // Fail safe: if the enabled sensor has no recent valid reading, the car
        // may reverse away from danger but may not drive forward blindly.
        forward_blocked_ = true;
    } else if (!forward_blocked_ && sensors.front_m <= stop_distance_m_) {
        forward_blocked_ = true;
    } else if (forward_blocked_ && sensors.front_m >= release_distance_m_) {
        forward_blocked_ = false;
    }

    if (!forward_blocked_) {
        out.wheels = differentialMix(out.corrected.throttle,
                                     out.corrected.steering);
        return out;
    }

    out.avoidance.active = true;
    out.avoidance.forward_blocked = true;
    if (!sensors.front_valid) {
        out.avoidance.reason = "front sensor unavailable: reverse only";
    } else {
        out.avoidance.reason = "front obstacle at stop distance: reverse only";
    }

    constexpr double kReverseDeadband = 0.04;
    if (out.corrected.throttle >= -kReverseDeadband) {
        // Forward, neutral steering-only and pivot commands all become STOP.
        out.corrected.throttle = 0.0;
        out.corrected.steering = 0.0;
        out.wheels = {0.0, 0.0};
        return out;
    }

    // While blocked, constrain steering so neither wheel can become positive.
    // This allows reverse curves but forbids a pivot that would drive one wheel
    // toward the obstacle.
    const double maximum_reverse_steering = -out.corrected.throttle;
    out.corrected.steering = clamp(out.corrected.steering,
                                   -maximum_reverse_steering,
                                   maximum_reverse_steering);
    out.wheels = differentialMix(out.corrected.throttle,
                                 out.corrected.steering);

    // Final safety invariant: both wheel commands must be <= 0 while blocked.
    out.wheels.left = std::min(0.0, out.wheels.left);
    out.wheels.right = std::min(0.0, out.wheels.right);
    return out;
}

}  // namespace car
