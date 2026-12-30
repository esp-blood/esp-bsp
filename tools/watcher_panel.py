#!/usr/bin/env python3
"""Stage optional SPD2010 software startup in a temporary Watcher package."""
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BOARD = ROOT / "boards/sensecap-watcher"
# espressif/esp-iot-solution 1f855ac00e3fdb33773c8ba5893d4f98f1d9b576,
# components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c (1.0.2, Apache-2.0).
SOURCE_SHA256 = "96abc66d799b4afc195e375ac3b75b957a24fc16c5e15948c0d1f0c77bdf9536"
STREAM_SHA256 = "dd5a045bba28dd8ab74ac55b347c68053f0895b0bbe29e3a6362b04b9daa6f47"


def record(command, data=b"", delay=0):
    if len(data) > 4:
        raise ValueError("expected a single FIFO word")
    return bytes((command, len(data), delay)) + data.ljust(4, b"\0")


def startup(source):
    # Read and verify the exact bytes parsed below. Do not compile,
    # preprocess or otherwise execute vendor code.
    raw = Path(source).read_bytes()
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256:
        raise ValueError("expected esp_lcd_spd2010.c 1.0.2 SHA-256 " + SOURCE_SHA256)
    # Seeed-Studio/SenseCAP-Watcher-Firmware 8e37f7cc bsp_lcd_pannel_init
    # and esp_lcd_spd2010.c lines 78–95, 179–194, 608–668. No reset pad,
    # software reset, user command set, RGB, 16 bits per pixel.
    rows = [record(0x01, delay=20), record(0xff, b"\x20\x10\x00"),
            record(0x36, b"\x00"), record(0x3a, b"\x55")]
    table = raw.decode().split("vendor_specific_init_default[] = {", 1)[1].split("};", 1)[0]
    for line in table.splitlines():
        line = line.split("//", 1)[0].strip()
        if not line:
            continue
        row = re.fullmatch(r"\{(0x[\da-fA-F]+),\s*\(uint8_t \[\]\)\{([^}]*)\},\s*(\d+),\s*(\d+)\},", line)
        if not row:
            raise ValueError("unsupported default table entry")
        cmd, operands, count, delay = row.groups()
        data = bytes(int(byte, 0) for byte in operands.split(","))
        # The final sleep-out row has dummy storage but data_bytes == 0.
        if int(count) > len(data):
            raise ValueError("short parameter list")
        rows.append(record(int(cmd, 16), data[:int(count)], int(delay)))
    # esp_lcd_spd2010.c lines 715–732, 751–765. No user-page MADCTL
    # overrides in this exact table. Watcher mirror(false,false), display on.
    rows.extend([record(0x36, b"\x00"), record(0x29)])
    stream = b"".join(rows)
    if len(rows) != 408 or hashlib.sha256(stream).hexdigest() != STREAM_SHA256:
        raise ValueError("unexpected Watcher startup sequence")
    return stream


def render(stream):
    # Keep the table in read-only data. A local array would materialize all
    # 2,856 bytes on the stack on each call and introduce a memset import.
    literal = "".join(f"\\x{byte:02x}" for byte in stream)
    return f'''// SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
// SPDX-License-Identifier: Apache-2.0
// Modified from esp_lcd_spd2010.c 1.0.2, SHA-256 {SOURCE_SHA256}.
// Generated for Watcher RGB565. Commands repacked as indexed Blood records.
namespace watcher

priv const PANEL_INIT_COUNT: i32 = {len(stream) // 7}
priv const PANEL_INIT_DATA: [u8; {len(stream)}] = b"{literal}"

@export("watcher_panel_init_count")
pub fn panel_init_count() -> i32 {{
    PANEL_INIT_COUNT
}}

@export("watcher_panel_init_step")
pub fn panel_init_step(index: i32, polls: i32) -> i32 needs {{ PanelBus }} {{
    if index < 0 || index >= PANEL_INIT_COUNT || polls < 1 || polls > 65535 {{ return -1 }}
    let table: [u8] = PANEL_INIT_DATA
    let i = index.to_u64() * 7u64
    let lo = table[i + 3].to_u32() | (table[i + 4].to_u32() << 8u32)
    let hi = table[i + 5].to_u32() | (table[i + 6].to_u32() << 8u32)
    let status = panel_param(table[i].to_i32(), table[i + 1].to_i32(), lo | (hi << 16u32), polls)
    if status != 0 {{ return status }}
    table[i + 2].to_i32()
}}
'''


def stage(source, out):
    init = render(startup(source))
    out = Path(out).resolve()
    if ROOT == out or ROOT in out.parents:
        raise ValueError("stage the vendor-derived package outside the repository")
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        raise ValueError("expected an empty staging directory")
    files = {p.name: p.read_text() for p in BOARD.glob("*.blood")}
    key = "symbols: ["
    if files["package.blood"].count(key) != 1 or "panel_init.blood" in files:
        raise ValueError("unexpected Watcher package")
    files["package.blood"] = files["package.blood"].replace(
        key, key + '\n            "watcher_panel_init_count",\n            "watcher_panel_init_step",')
    files["panel_init.blood"] = init
    for name, body in files.items():
        (out / name).write_text(body)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: watcher_panel.py <esp_lcd_spd2010.c> <empty-stage-directory>")
    try:
        stage(sys.argv[1], sys.argv[2])
    except (OSError, ValueError) as error:
        sys.exit(f"watcher panel: {error}")
