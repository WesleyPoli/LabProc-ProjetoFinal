#!/usr/bin/env bash
set -euo pipefail

if [[ ${EUID} -ne 0 ]]; then
  echo "Run with sudo: sudo $0" >&2
  exit 1
fi

systemctl disable --now raspberry-car.service 2>/dev/null || true
rm -f /etc/systemd/system/raspberry-car.service
systemctl daemon-reload
echo "raspberry-car.service removed. Project files were not deleted."
