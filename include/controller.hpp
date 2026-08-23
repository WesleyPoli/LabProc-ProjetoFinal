#pragma once

#include "types.hpp"

namespace car {

struct ControllerOutput {
    ControlCommand corrected;
    WheelCommand wheels;
    AvoidanceState avoidance;
};

// Applies a latched front-obstacle interlock.
//
// Once the front sensor reaches stop_distance_m, all forward and pivot commands
// are rejected. Reverse remains available. The latch clears only when the
// measured distance reaches release_distance_m, which prevents rapid on/off
// oscillation around the 10 cm threshold.
class CollisionAvoidanceController {
public:
    explicit CollisionAvoidanceController(double stop_distance_m = 0.10,
                                           double release_distance_m = 0.12);

    ControllerOutput compute(const ControlCommand& requested,
                             const SensorReadings& sensors);

    bool forwardBlocked() const { return forward_blocked_; }
    double stopDistanceM() const { return stop_distance_m_; }
    double releaseDistanceM() const { return release_distance_m_; }

private:
    static WheelCommand differentialMix(double throttle, double steering);

    double stop_distance_m_;
    double release_distance_m_;
    bool forward_blocked_{false};
};

}  // namespace car
