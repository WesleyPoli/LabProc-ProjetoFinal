#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat >&2 <<'USAGE'
Usage:
  sudo ./deploy/install_service.sh [options]

Options passed to the service:
  --gpio
  --ultrasonic
  --trig-pin N
  --echo-pin N
  --stop-distance-cm N
  --release-distance-cm N
  --invert-left
  --invert-right
USAGE
}

if [[ ${EUID} -ne 0 ]]; then
  echo "Run this installer with sudo." >&2
  usage
  exit 1
fi

MODE_ARGS=()
while [[ $# -gt 0 ]]; do
  case "$1" in
    --gpio|--ultrasonic|--invert-left|--invert-right)
      MODE_ARGS+=("$1")
      shift
      ;;
    --trig-pin|--echo-pin|--stop-distance-cm|--release-distance-cm)
      [[ $# -ge 2 ]] || { usage; exit 1; }
      MODE_ARGS+=("$1" "$2")
      shift 2
      ;;
    *)
      echo "Unsupported service option: $1" >&2
      usage
      exit 1
      ;;
  esac
done

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TARGET_USER="${SUDO_USER:-root}"
TARGET_GROUP="$(id -gn "$TARGET_USER")"

if [[ "$TARGET_USER" != "root" ]]; then
  usermod -aG gpio "$TARGET_USER" || true
fi

sudo -u "$TARGET_USER" cmake -S "$PROJECT_DIR" -B "$PROJECT_DIR/build"
sudo -u "$TARGET_USER" cmake --build "$PROJECT_DIR/build" -j2

EXEC_ARGS=""
for argument in "${MODE_ARGS[@]}"; do
  EXEC_ARGS+=" $argument"
done

cat > /etc/systemd/system/raspberry-car.service <<SERVICE
[Unit]
Description=Raspberry Pi WebSocket RC Car
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$TARGET_USER
Group=$TARGET_GROUP
SupplementaryGroups=gpio
WorkingDirectory=$PROJECT_DIR
ExecStart=$PROJECT_DIR/build/raspberry_car$EXEC_ARGS --bind 0.0.0.0 --port 8080 --web-root $PROJECT_DIR/web
Restart=on-failure
RestartSec=2
NoNewPrivileges=true

[Install]
WantedBy=multi-user.target
SERVICE

systemctl daemon-reload
systemctl enable --now raspberry-car.service
sleep 1
systemctl --no-pager --full status raspberry-car.service || true

echo
echo "Local check: curl http://127.0.0.1:8080/health"
echo "Phone URL:  http://<address-shown-in-journal>:8080/"
echo "Logs:       journalctl -u raspberry-car -n 100 --no-pager"
