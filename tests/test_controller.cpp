#include <cmath>
#include <iostream>
#include <stdexcept>

#include "controller.hpp"

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

car::ControlCommand command(double throttle, double steering = 0.0) {
    car::ControlCommand value;
    value.throttle = throttle;
    value.steering = steering;
    value.from_network = true;
    return value;
}

car::SensorReadings sensor(double centimetres, bool valid = true) {
    car::SensorReadings value;
    value.front_enabled = true;
    value.front_ready = valid;
    value.front_valid = valid;
    value.front_m = centimetres / 100.0;
    return value;
}

bool nearZero(double value) {
    return std::abs(value) < 1e-9;
}
}  // namespace

int main() {
    try {
        car::CollisionAvoidanceController controller(0.10, 0.12);

        auto out = controller.compute(command(0.50, 0.10), sensor(50.0));
        require(!out.avoidance.forward_blocked, "clear path should not block");
        require(out.wheels.left > 0.0 && out.wheels.right > 0.0,
                "clear path should allow forward movement");

        out = controller.compute(command(0.60, 0.25), sensor(10.0));
        require(out.avoidance.forward_blocked, "10 cm should latch the block");
        require(nearZero(out.wheels.left) && nearZero(out.wheels.right),
                "forward should stop at 10 cm");

        out = controller.compute(command(0.0, 1.0), sensor(9.0));
        require(nearZero(out.wheels.left) && nearZero(out.wheels.right),
                "pivot should be prohibited while blocked");

        out = controller.compute(command(-0.55, 1.0), sensor(9.0));
        require(out.wheels.left <= 0.0 && out.wheels.right <= 0.0,
                "blocked reverse must never command a forward wheel");
        require(out.wheels.left < 0.0 || out.wheels.right < 0.0,
                "reverse should remain available");

        out = controller.compute(command(0.50), sensor(11.0));
        require(out.avoidance.forward_blocked,
                "hysteresis should keep the block at 11 cm");
        require(nearZero(out.wheels.left) && nearZero(out.wheels.right),
                "forward should remain stopped at 11 cm");

        out = controller.compute(command(0.50), sensor(12.0));
        require(!out.avoidance.forward_blocked,
                "12 cm should release the block");
        require(out.wheels.left > 0.0 && out.wheels.right > 0.0,
                "forward should resume after release distance");

        auto invalid = sensor(0.0, false);
        invalid.front_error = "timeout";
        out = controller.compute(command(0.50), invalid);
        require(out.avoidance.forward_blocked,
                "invalid enabled sensor should fail safe");
        require(nearZero(out.wheels.left) && nearZero(out.wheels.right),
                "invalid sensor should block forward");
        out = controller.compute(command(-0.40), invalid);
        require(out.wheels.left < 0.0 && out.wheels.right < 0.0,
                "invalid sensor should still allow reverse");

        car::SensorReadings disabled;
        out = controller.compute(command(0.50), disabled);
        require(!out.avoidance.forward_blocked,
                "disabled sensor should not apply interlock");
        require(out.wheels.left > 0.0,
                "disabled sensor should allow normal control");

        std::cout << "controller safety interlock: PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "controller safety interlock: FAIL: " << error.what() << '\n';
        return 1;
    }
}
