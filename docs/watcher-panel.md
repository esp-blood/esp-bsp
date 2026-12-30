# SenseCAP Watcher SPD2010

The [Blood panel driver](../boards/sensecap-watcher/panel.blood) targets the
412 × 412 Watcher display. It runs only when called. The [demo record](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md)
covers visible output on one device. Board revision, signal timing and
calibrated color checks remain open.

## Two entry paths

The default package needs no vendor files. Hand it a powered, initialized
SPD2010 configured for RGB565, no mirroring, no offset and display on. Stop
the previous SPI3 owner and call `watcher_panel_attach(polls)` after boot.
It claims CS first, sets up the other outputs and routes SPI3 with CS last.
GPIO45 selects VDD_SPI at reset (ESP32-S3 TRM v1.8 §8.4). Check the board
revision and strap release before driving this pad.

For a cold panel, build the optional startup package below. The application
must serialize access to the bus and panel, keep the backlight off during
startup and supply a clock for the waits. No function sleeps or tracks progress.

1. Initialize the board bus and call `watcher_lcd_power_on(polls)` under
   exclusive access to the PCA9535. The LCD shares its rail with touch.
   Wait at least 50 ms after enabling power.
2. Call `watcher_panel_attach(polls)` once after boot.
3. Read `watcher_panel_init_count()` and call
   `watcher_panel_init_step(index, polls)` in order starting at zero. Stop
   before the count. Each call sends one command and returns the minimum
   wait in milliseconds before the next command. A negative value is an error.
4. After all 408 steps, draw a test pattern and enable the backlight separately.

| Index | Operation | Wait after success |
| --- | --- | --- |
| 0 | Software reset | 20 ms |
| 1–3 | Select user commands, RGB order, 16-bit color | 0 ms |
| 4–404 | First 401 commands of the pinned table | 0 ms |
| 405 | Last table command, sleep out, no data bytes | 120 ms |
| 406–407 | Disable mirroring, display on | 0 ms |

`polls` is a per-operation polling budget of 1–65535 iterations, independent
of elapsed milliseconds. Attach and draw return zero on success. Invalid
arguments return `-1` before hardware access. A HAL error stops the sequence
at the first failure and propagates unchanged. Earlier pin changes, power
and partial commands can remain in effect. Stop on error, regain exclusive
control and establish a known controller state before restarting.

## Small writes

- `watcher_panel_fill(x, y, width, height, rgb565, polls)` fills a positive
  rectangle of at most 32 pixels with one color in `0x0000..0xffff`.
- `watcher_panel_span(x, y, count, first, second, polls)` writes 1–4 pixels
  in one row. Pack pixel 0 in the low 16 bits of `first`, pixel 1 in the
  high 16 bits, then repeat for `second`. Unused halfwords are ignored.
  For a buffer with row padding, advance by the caller's stride between rows.

Coordinates are zero-based. Out-of-range windows are rejected in full.
Each operation sends CASET and RASET (PASET) with inclusive big-endian
endpoints, then RAMWR. Headers carry an 8-bit opcode and a 24-bit address
`command << 8` on one wire. Opcode `0x02` uses single-wire parameters.
Opcode `0x32` uses four data lines for tightly packed RGB565, high byte first.
Each small window fits the 64-byte SPI3 FIFO.

## Solid rectangles

Call `watcher_panel_rect(x, y, width, height, rgb565, polls)` for a solid
fill up to the entire screen. Pass positive dimensions and a color in
`0x0000..0xffff`. The driver clips signed coordinates to the 412 × 412
display. A valid rectangle outside the display returns zero without I/O.
The small fill and span APIs retain their strict bounds.

One visible rectangle uses one CASET, one RASET and one RAMWR.
The [SPI3 driver](https://github.com/esp-blood/esp-hal/blob/main/docs/qspi.md#repeating-a-word) repeats the swapped RGB565
value without a framebuffer. CS stays low across RAMWR data chunks,
following Espressif's
[color transfer](https://github.com/espressif/esp-idf/blob/7101770dc6db2667b3c477cc31365dd1acd6db4e/components/esp_lcd/spi/esp_lcd_panel_io_spi.c#L320-L412).
Use a polling budget large enough for a full 16,384-pixel chunk.
The [host integration test](../tests/boards/sensecap-watcher/integration.c)
checks the three commands, RGB565 byte order, final partial chunk and
failure paths. A full screen takes 13 SPI3 launches in this model.
Check visible output across chunk boundaries and measure elapsed time
on the board.

## Optional startup input and host replay

Provide the exact [Espressif driver source](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c)
from `espressif/esp_lcd_spd2010` 1.0.2. If a local copy is available,
set `PANEL_SOURCE` to its path. Otherwise download the pinned file once
outside the checkout. Run from the esp-bsp root in Bash.

```bash
work=$(mktemp -d)
export PANEL_SOURCE="$work/esp_lcd_spd2010.c"
curl -fL --proto '=https' https://raw.githubusercontent.com/espressif/esp-iot-solution/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c -o "$PANEL_SOURCE"
echo "96abc66d799b4afc195e375ac3b75b957a24fc16c5e15948c0d1f0c77bdf9536  $PANEL_SOURCE" | shasum -a 256 -c -
```

After [host setup](watcher.md#board-checks), run the panel replay without
connecting a device.

```bash
python3 tests/check-watcher-bsp.py host --panel-source "$PANEL_SOURCE"
```

The [staging tool](../tools/watcher_panel.py) reads the driver as data.
It requires file SHA-256
`96abc66d799b4afc195e375ac3b75b957a24fc16c5e15948c0d1f0c77bdf9536`
and checks the packed sequence against an independent digest before writing.
The output includes a private 2,856-byte Blood constant. Each record holds
command, byte count, delay in milliseconds and four zero-padded data bytes.
The [host replay](../tests/boards/sensecap-watcher/panel.c) checks the entire
sequence, delays, frame widths and error propagation at each HAL call.

The upstream [license](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/license.txt)
is Apache-2.0. The generated file carries Espressif's 2023 copyright notice,
license identifier and modification note. Keep vendor input, generated source
and binaries outside version control. Include the derived data in the
[release license review](licensing.md) before any distribution.

## Evidence and open checks

- [Seeed firmware at 8e37f7cc](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/tree/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher)
  defines CLK 7, D0–D3 9/1/14/13, CS 45, no dedicated reset and RGB geometry
  in `include/sensecap-watcher.h`. The `bsp_lcd_pannel_init` implementation
  selects SPI3 mode 3 at 40 MHz, then reset, init, mirror and display on.
- CodeCraft hardware reference `e9305c77`, Watcher `targets/bsp/src/bsp_display.c`
  provides the 50 ms rail wait. Its reset comment conflicts with the pinned
  driver. The driver's `panel_spd2010_reset` sends software reset when the
  reset pad is absent. The optional sequence follows that implementation.
- The pinned driver's `tx_param`, `tx_color` and `panel_spd2010_draw_bitmap`
  establish wire framing and window bounds. ESP-IDF v6.0.2
  `components/esp_lcd/spi/esp_lcd_panel_io_spi.c` selects quad for color.
  Espressif's `test_apps/main/test_esp_lcd_spd2010.c` swaps RGB565 bytes.
  CodeCraft's `display_color_bars/main/main.c` passes native words directly.
  Verify clock, CS, delays and high-byte-first red, green, blue and white
  spans at the panel center on the actual board. Host replay cannot settle
  the visible color order.
