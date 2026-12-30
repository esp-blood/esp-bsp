# SenseCAP Watcher native BSP

[Board code](../boards/sensecap-watcher/board.blood) uses the ESP32-S3 HAL
directly. All operations are explicit. Linking the package leaves pads,
peripheral clocks and power rails untouched. The physical board revision is
unknown. One [physical demo](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md) exercised the board calls.
Electrical measurements are pending. Keep [board checks](#board-checks)
separate from [running the application](https://github.com/esp-blood/demos/blob/main/docs/native.md).

## Before use

- Match the actual PCB, SoC package and wiring to the
  [Seeed pin definitions](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/include/sensecap-watcher.h).
  Use stable independent power. The system hold changes only on explicit request.
  The BSP leaves the charger configuration alone.
- Reserve pads and controllers after boot. Serialize complete calls, including
  all reads and writes to the shared expander. No other task, interrupt, core
  or I²C master may update its state during a call. The BSP has no owner table
  or lock. Check the [GPIO requirements](https://github.com/esp-blood/esp-hal/blob/main/docs/gpio-init.md) before attaching.
- Status and control arguments use signed 32-bit values. DMA addresses and lengths use unsigned words. Setup
  and control return 0 on success. Stop on the first error. A failure can leave pads,
  controllers or outputs partially configured. Review the state and follow
  [I²C recovery](https://github.com/esp-blood/esp-hal/blob/main/docs/i2c.md) before retrying a failed transaction.

## Bus and button

Verify a 40 MHz crystal, external pull-ups compatible with both sides of the
bus and no differential clock on GPIO47/48. Check the voltage domain first.
GPIO47/48 operate at 1.8 V on ESP32-S3R8V and ESP32-S3R16V per the
[ESP32-S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf)
v2.2 p. 18 note 4.

1. Call `watcher_bus_init()` once. It releases SDA GPIO47 and SCL GPIO48 as
   open-drain lines with internal pulls disabled, following Seeed's
   [bsp_i2c_bus_init](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c#L230-L245).
   If either sample is low, it returns −8 before enabling I²C0. Otherwise
   it sets up I²C0 for 400 kHz. It sends no transaction to the expander.
2. Call `watcher_button(polls)` for the active-low push switch. It reads
   the PCA9535 at 7-bit address `0x21`, checks P0.3 is an input (−8 on
   mismatch) and accounts for the polarity register. It returns 1 for
   pressed, 0 for released or a negative error. This never writes a
   configuration or output register. Reading input port 0 can acknowledge
   a pending interrupt on that port. Coordinate with any interrupt consumer.

Pass 1–65535 for `polls` in each expander API. Values outside this range
return −1 before I/O. The budget applies to each HAL wait. It is not a
duration. The [PCA9535 datasheet](https://www.ti.com/lit/ds/symlink/pca9535.pdf)
SCPS129K §8.3.2.3 describes the register map, latch, polarity and direction.
The reference BSP at CodeCraft revision `e9305c77` confirms the address in
`devices/sensecap-watcher/targets/bsp/src/bsp_io_expander.c`.

## Wheel

Disable pad JTAG on GPIO41 and GPIO42, confirm external bias on both
phases and call `watcher_wheel_init()` to configure both inputs without
pulls. This is independent of the I²C button.

- `watcher_wheel_read()` returns the two-bit state `AB`, with GPIO41 as A
  and GPIO42 as B. It samples A, B, A and reports −8 when A changes during
  sampling. Ignore failed samples. These reads are not atomic.
- Keep the last valid state in the application. Call
  `watcher_wheel_step(previous, current)` only on valid samples. This pure
  function returns +1 per edge for `00 → 10 → 11 → 01 → 00`, −1 per reverse
  edge and 0 for no change. Unlike the I/O functions, −1 is a valid count.
  Out-of-range inputs return −2. If both bits changed, −3 means a skipped
  transition. Rebase on the current state without counting that transition.

The sign follows the PCNT edge and level actions in the reference
`bsp_knob.c` at `e9305c77`. Polling can miss edges and has no hardware glitch
filter. Debounce and calibration of direction and counts per detent belong
to the application.

## Battery and system power

The [power driver](../boards/sensecap-watcher/battery.blood) shares I2C0 with
the button, [speaker](watcher-audio.md) and [microphone](watcher-mic.md).
Serialize complete calls. Use [bus recovery](watcher-recovery.md) after an
interrupted read. Never replay a failed write without first inspecting the
actual latch and direction. Pass a polling budget from 1 through 65,535.

- `watcher_battery_status(polls)` reads the [PCA9535](https://www.ti.com/lit/ds/symlink/pca9535.pdf)
  input directions, polarity and levels. The result encodes VBUS in bit 0,
  asserted /CHRG in bit 1, asserted /DONE in bit 2 and the physical P1.5
  level in bit 3. Negative values signal failure. Mask off bit 3 for the UI.
  The [Seeed schematic](https://github.com/Seeed-Studio/OSHW-SenseCAP-Watcher/blob/3ca69aefa8441f57d38993a39df714048633d032/Hardware/SenseCAP_Watcher_v1.0_SCH.pdf#page=4)
  and BSP disagree about P1.5 and the charging helper. Preserve raw status.
  Neither a cell-presence flag nor state of charge is available.
- `watcher_battery_raw(polls)` reserves ADC1 and GPIO3 after strapping.
  Start TIMG1/T1 with APB divided by 80. Allow the P1.7 divider to settle.
  The [raw ADC sample](https://github.com/esp-blood/esp-hal/blob/main/docs/adc.md) has no millivolt calibration. The driver
  restores the original gate settings. Stop on −9 and inspect the divider
  after recovering the bus because its state is then uncertain.
- `watcher_battery_hold(enable, polls)` preloads P1.2 and configures it
  as an output. Pass 1 to request continued battery power or 0 to release.
  Releasing the hold on battery alone can cut power immediately. See the
  [Seeed implementation](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c#L350-L353).

## LCD power and backlight

Only enable the rail after confirming that system power is stable, that
the shared LCD and touch devices can be powered and that all attached signal
lines are safe. Board initialization alone leaves the rail unchanged.

1. After bus setup, explicitly call `watcher_lcd_power_on(polls)`. It reads
   port 1 output and direction, sets only P1.1 in the latch, checks readback,
   then clears only P1.1 in the direction register to drive high. It skips
   unchanged writes and checks both whole bytes. A mismatch returns −8.
   A failed write may already have reached the chip. A successful readback
   does not measure the rail. No system power bit or power-off API is used.
2. Allow at least 50 ms before using the panel, following Seeed's
   [bsp_io_expander_init](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c#L145-L171)
   and the shared-rail sequence in `bsp_display.c` at `e9305c77`. The
   caller supplies the delay and handles panel initialization separately.
3. Reserve [LEDC](https://github.com/esp-blood/esp-hal/blob/main/docs/pwm.md) channel 1 and timer 1. Call
   `watcher_backlight_init()` for GPIO8 at 5 kHz, active high, starting
   at zero duty. A second init returns −3 before changing GPIO8. If pad
   setup or routing fails, the BSP attempts to stop the new channel.
   Once the display is ready, use
   `watcher_backlight_set(percent)`. It clamps to 0–100 and requests
   `floor(1024 × percent / 100)` counts per the
   [Seeed backlight driver](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c#L565-L601).
   A −3 result can indicate a pending update or inactive channel. Check
   the binding and wait for completion before another request.

## Capacitive touch

The [SPD2010 reader](../boards/sensecap-watcher/touch.blood) uses I2C1
independently of the expander. The [Seeed board definitions](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/include/sensecap-watcher.h#L95-L100)
assign SDA to GPIO39, SCL to GPIO38 and the interrupt to expander P0.5.
Release pad JTAG, keep P0.5 as an input and leave the shared LCD reset
alone. Power the panel and complete [panel startup](watcher-panel.md)
first. Reserve TIMG1/T1 at divider 80 with APB at most 80 MHz.

1. Call `watcher_touch_init(polls)`. It checks both released open-drain
   lines, enables I2C1 at a requested 400 kHz and reads 18 bytes from
   address `0x53`. Success confirms the transfer only.
2. Wait at least 50 ms, call `watcher_touch_read(polls)` to wake the
   controller and wait at least another 100 ms. This follows the
   [vendor sequence](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c#L718-L766).
3. Poll one call at a time using a budget in 1–65535. The reader captures
   the timer during each delay. Save any previous capture before calling.
   A positive result encodes the first active point. Subtract one, then
   take bits 0–8 for X and bits 9–17 for Y. Both are in 0–411 with no swap
   or mirroring. Zero means no active point in that sample. Negative values
   are errors. The BSP uses −8 for stuck lines and malformed replies.
   Follow [I²C recovery](https://github.com/esp-blood/esp-hal/blob/main/docs/i2c.md#errors) before reusing a faulted bus.

The [wire reference](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd_touch/esp_lcd_touch_spd2010/esp_lcd_touch_spd2010.c#L235-L477)
uses separate transactions with at least 200 µs between them. Each
response must fit a 32-byte FIFO. A contact frame contains a four-byte
header and up to four six-byte records. Zero weight denotes release.
The reader checks at most 16 continuation statuses. It exposes one point
and discards gestures. [Host replay](../tests/boards/sensecap-watcher/touch.blood)
exercises handoff, malformed packets, timeout and injected failures.

## Verification boundary

The [host tests](../tests/boards/sensecap-watcher/host.blood) use a fake HAL.
They exercise error propagation at every setup step, stuck lines, button
polarity, all 65,536 output and direction byte pairs, mismatched readback,
interrupted writes, wheel transitions and brightness limits. On a matched
board, separately check bus levels and timing, button and encoder behavior,
unchanged power controls, rail stabilization and the LEDC waveform before
claiming physical support.

See the [panel contract](watcher-panel.md) for SPI3 setup, startup
records and RGB565 writes. The [integration test](../tests/boards/sensecap-watcher/integration.blood)
replaces only MMIO and checks the Blood HAL beneath the BSP, including
a second backlight init while the first channel still owns GPIO8.

## Board checks

On Apple Silicon macOS, install the Xcode command line tools and
[Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/main/docs/build.md#prepare-a-clean-cache).
Select the [esp-tools revision](https://github.com/esp-blood/esp-hal/blob/main/docs/build.md#select-esp-tools)
named in the [pinned SDK](../sdk.rev)'s `tools.rev`. Run from the esp-bsp
root with the three repositories side by side.

The [test runner](../tests/check/main.blood) uses `esp deps sdk` to
export the pinned commit from `../esp-hal` into a temporary directory.
If the SDK is elsewhere, export `ESP_BLOOD_ROOT` with its absolute path.
A shallow clone can lack the required commit. The checks run offline.

```bash
export PATH="$PWD/../esp-tools/bin:$PATH"
esp run tools/ci/check
esp run tests/check host
```

For the ESP32-S3 probe and [ROM image tests](watcher-flash.md), prepare
the [standalone toolchain](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#prepare-the-tools).
The probe uses the target Blood compiler, Espressif LLVM, Xtensa GCC
and QEMU. Neither check opens a device port.

```bash
esp run tests/check esp32s3
esp run tests/check image
```

The default package excludes the panel startup records. To include all 408
records, [prepare the panel source](watcher-panel.md#optional-startup-input-and-host-replay)
and repeat both BSP profiles.

```bash
esp run tests/check host --panel-source "$PANEL_SOURCE"
esp run tests/check esp32s3 --panel-source "$PANEL_SOURCE"
```

The [QEMU probe](../tests/boards/sensecap-watcher/probe/main.blood) reports
`WATCHER BSP OK` after testing both wheel directions, missed transitions
and invalid states. It leaves the expander, power rails and display alone.
Only [hardware observations](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md) establish physical
behavior. Keep emulator images off real devices.

## Watcher divider probe

The [Watcher BSP](../boards/sensecap-watcher/battery.blood) reserves ADC1
channel 2 on GPIO3 after boot and uses attenuation code 3. A 2026-12-30 RAM probe
(`rec1`, image SHA-256
`29e7058f9bf6578544882da31646ab0c45f3beccc171da72fd218ac8da175818`)
swept all four codes on one SenseCAP Watcher, ESP32-S3 v0.2, PCB revision
unknown. The medians of three consecutive samples at code 3 were 1943,
3053 and 1943 counts as the divider switched off, on and off. With the
divider on, the [vendor attenuation](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/include/sensecap-watcher.h#L58-L61)
of 1 clipped at 4095 in all three samples.

The probe demonstrated a response to switching the divider on this unit.
It had no calibrated input or reference measurement. Do not treat the
off-state reading as a zero correction or infer battery voltage, cell
presence or state of charge from these counts.

## PSRAM probes

The [SPI1 measurement](https://github.com/esp-blood/esp-blood/blob/ebbab254635b33ef9b3f3ca0b25d33caf66ec72f/docs/psram.md#evidence)
used a standard Watcher with a 40 MHz crystal and ESP32-S3 v0.2 on
2026-12-30 UTC. The PCB revision was unknown. The RAM diagnostic at SDK
base `224de9d` compared 23 words per pass with two patterns. Its ELF SHA-256
was `f5c9e10ea225b708634f5ce0eb7db983909c1ba39df8059c23da06fd0cd52fab`.

The [earlier SDK host fixture](https://github.com/esp-blood/esp-blood/blob/ebbab254635b33ef9b3f3ca0b25d33caf66ec72f/tests/hal/psram.c#L40-L44)
cites a separate bench identifier, `d2` image `1ce93aa64352a005`. Its
initial MR0/MR1 pair is `0x0d09`, MR2/MR3 is `0x6093`, MR4 is `0x40` and
MR8 is `0x05`. The [full-array check](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#memory-microphone-and-scheduler)
used a different RAM image and tested every word in the 8 MiB mapping.
