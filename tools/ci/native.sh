#!/bin/bash
# No serial device access. Use a matching sibling SDK and its tool cache.
set -euo pipefail
cd "$(dirname "$0")/../.."
unset IDF_PATH IDF_TOOLS_PATH IDF_PYTHON_ENV_PATH
cache=${ESP_BLOOD_CACHE:-$HOME/Library/Caches/esp-blood-dev}
export ESP=${ESP:-$PWD/../esp-tools/bin/esp}
export BLOOD="$cache/blood-host/blood" BLOOD_OFFLINE=1
export PATH="${ESP%/*}:$cache/blood-host:$cache/standalone/xtensa-esp-elf/bin:$cache/standalone/qemu/bin:$PATH"

: "${PANEL_SOURCE:?set PANEL_SOURCE to the pinned Espressif panel file}"
"$ESP" run tests/check image
for target in host esp32s3; do
    "$ESP" run tests/check "$target"
    "$ESP" run tests/check "$target" --panel-source "$PANEL_SOURCE"
done
