# esp-bsp · SenseCAP Watcher drivers for ESP32-S3

<a href="README.zh_CN.md">简体中文</a> · [Release notes](RELEASE_NOTES.md) · [Board guide](docs/watcher.md) · [CI](docs/ci.md)

This Blood board support package (BSP) drives the SenseCAP Watcher
without ESP-IDF. The [drivers](boards/sensecap-watcher) use
[esp-hal](https://github.com/esp-blood/esp-hal) for the SPD2010 display
and touch controller, wheel, button, power and audio. To see them work
together, start with the [Watcher demo](https://github.com/esp-blood/demos/blob/v0.1.0-alpha/docs/native.md).

> **v0.1.0-alpha · Source only.** The [bench record](docs/qualification.md)
> covers one standard Watcher with an unknown PCB revision. Watcher Plus,
> other PCB revisions and long-duration operation remain unverified.

## Test the drivers without a board

Use Bash, Git and Xcode Command Line Tools on Apple Silicon macOS.
In an empty directory, clone each repository at the alpha tag.
The [SDK pin](sdk.rev) selects esp-hal, whose `tools.rev` selects [esp-tools](https://github.com/esp-blood/esp-tools).

```bash
set -eo pipefail
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-hal.git
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-tools.git
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-bsp.git
cd esp-bsp
git -C ../esp-hal switch --detach "$(cat sdk.rev)"
git -C ../esp-tools switch --detach "$(cat ../esp-hal/tools.rev)"
```

From the SDK root, install [host Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/v0.1.0-alpha/docs/build.md#prepare-a-clean-cache)
and return to the esp-bsp root. If you already have the repositories,
use a clean esp-tools checkout at the selected revision. The commands
below check that revision before running the tests.

```bash
set -eo pipefail
export ESP_BLOOD_ROOT="$PWD/../esp-hal"
tools_rev=$(git -C "$ESP_BLOOD_ROOT" show "$(cat sdk.rev):tools.rev")
test "$(git -C ../esp-tools rev-parse HEAD)" = "$tools_rev"
export PATH="$PWD/../esp-tools/bin:$PATH"
esp run tools/ci/check
esp run tests/check host
```

The [test runner](tests/check/main.blood) exports the pinned SDK commit
from the local clone. Adjust `ESP_BLOOD_ROOT` if the SDK lives elsewhere.
Host tests simulate peripherals and inject bus faults. The
[integration test](tests/boards/sensecap-watcher/integration.blood)
runs the Blood HAL with simulated register access.

## Boot the test in QEMU

In the SDK checkout, [prepare the standalone tools](https://github.com/esp-blood/esp-hal/blob/v0.1.0-alpha/docs/standalone.md#prepare-the-tools).
If the cache already contains host Blood, resume manual setup at Espressif
LLVM. The automated installer needs a fresh cache. Return to the esp-bsp
root in the same shell.

```bash
esp run tests/check esp32s3
esp run tests/check image
```

Look for `WATCHER BSP OK` in QEMU. The probe tests boot and wheel decoding.
The image check packs test files and rejects malformed inputs offline.
Neither command opens a serial port.

The default tests need no vendor data. To replay all 408 panel startup
records on the host and build the probe with the same data,
[prepare the pinned SPD2010 file](docs/watcher-panel.md#optional-startup-input-and-host-replay)
and set `PANEL_SOURCE` to its absolute path.

```bash
esp run tests/check host --panel-source "$PANEL_SOURCE"
esp run tests/check esp32s3 --panel-source "$PANEL_SOURCE"
```

## Connect an application

| Task | Start here |
| --- | --- |
| Reserve pins, read the button and wheel, control battery hold | [Board contract](docs/watcher.md) and [I²C recovery](docs/watcher-recovery.md) |
| Draw RGB565 rectangles and read a contact | [Display](docs/watcher-panel.md) and [touch](docs/watcher.md#capacitive-touch) |
| Play a cue or sample a level | [Speaker](docs/watcher-audio.md) and [microphone](docs/watcher-mic.md) |
| Pack and inspect a physical image | [ROM image and recovery](docs/watcher-flash.md) |

During the [operator check](https://github.com/esp-blood/demos/blob/v0.1.0-alpha/docs/watcher-validation.md#operator-check-after-the-tool-migration),
the display worked and both the wheel and slider adjusted brightness.
A short press restored 50%. Tapping the red drop played two notes.

**Never flash a QEMU image.** The physical profile targets ESP32-S3
silicon v0.2 with 32 MiB flash. Writing at offset zero replaces the
bootloader and bypasses the previous OTA flow. Vendor recovery is untested.
Confirm the board, port and write authorization before any device write.

## License

Original source is available under [MIT OR Apache-2.0](LICENSE.md).
Keep vendor data and firmware out of source distributions. See
[third-party notices](THIRD_PARTY.md) and [panel data terms](docs/licensing.md).
