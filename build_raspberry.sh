#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
cmake -S "$PROJECT_DIR" -B "$PROJECT_DIR/build"
cmake --build "$PROJECT_DIR/build" -j2
ctest --test-dir "$PROJECT_DIR/build" --output-on-failure

echo "Built: $PROJECT_DIR/build/raspberry_car"
echo "Sensor test: $PROJECT_DIR/build/raspberry_car --ultrasonic --port 8080"
echo "Full run:   $PROJECT_DIR/build/raspberry_car --gpio --ultrasonic --port 8080"
