#!/bin/bash
# Build the ESP32-C5 firmware in Docker. Output: out/<version>/esp32c5. Needs a Docker image named espsoup-idf:<first 10 digits of the pinned commit> with ESP-IDF in /opt/esp/idf.
set -euo pipefail
cd "$(dirname "$0")"
ref=$(python3 -c "import json;print(next(p['idf_ref'] for p in json.load(open('firmware-targets.json'))['profiles'] if p['id']=='esp32c5'))")
version=${1:-dev}
docker run --rm -e OPENSSL_armcap=0 -v "$PWD:/work/firmware" "espsoup-idf:${ref:0:10}" bash -c \
  ". /opt/esp/idf/export.sh >/dev/null && python tools/build_firmware.py --profile esp32c5 --version '$version' --output /work/firmware/out/$version --jobs 8"
