#!/bin/bash
# Stage only the pinned, data-only source for the board tests.
set -euo pipefail
: "${PANEL_SOURCE:?set PANEL_SOURCE to a new file path}"
[[ ! -e $PANEL_SOURCE ]]
curl -qfsSL --proto '=https' --retry 3 \
    https://raw.githubusercontent.com/espressif/esp-iot-solution/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c \
    -o "$PANEL_SOURCE"
python3 -B - "$(dirname "$0")/.." "$PANEL_SOURCE" <<'PY'
import sys
sys.path.insert(0, sys.argv[1])
from watcher_panel import startup
print("Verified", len(startup(sys.argv[2])), "packed panel bytes")
PY
