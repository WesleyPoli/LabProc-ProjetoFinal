# Changelog

## HC-SR04 front safety revision

- Added a real HC-SR04 GPIO driver using `/dev/gpiomem`.
- Added default BCM mappings TRIG 23 and ECHO 24.
- Added configurable sensor pins and stop/release thresholds.
- Added a latched 10 cm forward interlock with 12 cm hysteresis.
- Added reverse-only behavior while blocked.
- Prevented steering pivots or reverse curves that would command either wheel forward.
- Added fail-safe reverse-only behavior for missing or stale sensor readings.
- Added a fixed mock-distance mode for hardware-free testing.
- Added ultrasonic telemetry and a browser warning banner.
- Added controller unit tests and blocked/reverse-only WebSocket integration tests.
- Updated systemd installation to accept sensor options.

## WebSocket-only server revision

- Removed the local text interface and local input controller.
- Reduced the host to one HTTP/WebSocket control path.
- Added automatic web asset discovery from the project or build directory.
- Added explicit `0.0.0.0` binding by default and a configurable `--bind` option.
- Added `GET /health` for local and network diagnostics.
- Added startup output listing usable Raspberry Pi IPv4 addresses.
- Kept the web server running in safe simulation mode when GPIO initialization fails.
- Added clearer bind, asset and GPIO startup errors.
- Retained exclusive browser ownership, the command watchdog, telemetry, touch control and phone motion control.
