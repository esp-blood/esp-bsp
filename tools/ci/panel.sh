#!/bin/bash
# Stage only the pinned, data-only source for the board tests.
set -euo pipefail
: "${PANEL_SOURCE:?set PANEL_SOURCE to a new file path}"
if [[ -e $PANEL_SOURCE || -L $PANEL_SOURCE ]]; then
    echo "panel: expected a new PANEL_SOURCE path" >&2
    exit 1
fi
curl -qfsSL --proto '=https' --retry 3 \
    https://raw.githubusercontent.com/espressif/esp-iot-solution/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c \
    -o "$PANEL_SOURCE"
"${ESP:-esp}" run "$(dirname "$0")/../panel" check "$PANEL_SOURCE"
