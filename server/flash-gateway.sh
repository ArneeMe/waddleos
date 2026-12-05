#!/usr/bin/env bash
# Flashes the gateway (Heltec V4 on the Pi's USB) with a new app image, keeping
# what it holds (its counter, network and kept packets live outside the app).
#   sudo bash server/flash-gateway.sh <waddle-gateway.bin> <release asset id>
# `waddle mesh server` runs it when the release has a gateway image this Pi has
# not flashed yet (the id is kept in /var/lib/waddlemesh/gateway-image).
set -euo pipefail
image=$1
id=$2
port=$(python3 -c 'import json; print(json.load(open("/etc/waddlemesh.json")).get("gateway", "/dev/ttyACM0"))' 2>/dev/null ||
  echo /dev/ttyACM0)
[ -e "$port" ] || { echo "no gateway on $port"; exit 1; }

# esptool: from Debian, else in its own venv.
tool=()
for name in esptool esptool.py; do
  if command -v "$name" >/dev/null; then tool=("$name"); break; fi
done
if [ ${#tool[@]} -eq 0 ]; then
  apt-get install -y -qq esptool >/dev/null 2>&1 || true
  for name in esptool esptool.py; do
    if command -v "$name" >/dev/null; then tool=("$name"); break; fi
  done
fi
if [ ${#tool[@]} -eq 0 ]; then
  [ -x /opt/waddlemesh/esptool/bin/python ] || python3 -m venv /opt/waddlemesh/esptool
  /opt/waddlemesh/esptool/bin/pip install -q esptool
  tool=(/opt/waddlemesh/esptool/bin/python -m esptool)
fi

# The server lets go of the port while flashing, and starts again whatever happens.
systemctl stop waddlemesh
trap 'systemctl start waddlemesh' EXIT
"${tool[@]}" --chip esp32s3 --port "$port" --baud 921600 write_flash 0x10000 "$image" >/dev/null
echo "$id" > /var/lib/waddlemesh/gateway-image
echo "FLASHED"
