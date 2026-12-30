#!/bin/bash
# No serial device access. Use a matching sibling SDK and its tool cache.
set -euo pipefail
cd "$(dirname "$0")/../.."
unset IDF_PATH IDF_TOOLS_PATH IDF_PYTHON_ENV_PATH
tools=${ESP_BLOOD_CACHE:-$HOME/Library/Caches/esp-blood-dev}/standalone
export PATH="$tools/xtensa-esp-elf/bin:$tools/qemu/bin:$tools/esptool/bin:$PATH"
: "${PANEL_SOURCE:?set PANEL_SOURCE to the pinned Espressif panel file}"
python3 tests/check-watcher-image.py
for target in host esp32s3; do
    python3 tests/check-watcher-bsp.py "$target"
    python3 tests/check-watcher-bsp.py "$target" --panel-source "$PANEL_SOURCE"
done
