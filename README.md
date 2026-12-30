# esp-bsp

<a href="README.zh_CN.md">简体中文</a> · [Release notes](RELEASE_NOTES.md) · [CI](docs/ci.md)

**Native Blood board support for the ESP32-S3 SenseCAP Watcher.**
The [drivers](boards/sensecap-watcher) connect the display, touch controller,
wheel, power and audio hardware to [esp-hal](https://github.com/esp-blood/esp-hal).
The [Watcher demo](https://github.com/esp-blood/demos/blob/main/docs/native.md)
owns the UI and runs without ESP-IDF.

> **v0.1.0-alpha · Private source preview.** The [bench record](docs/qualification.md)
> covers one standard Watcher with an unknown PCB revision. Watcher Plus,
> other PCB revisions and long-duration operation remain unverified.

## Test the drivers without a board

On Apple Silicon macOS, use Bash, Git, Xcode Command Line Tools and
[Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/main/docs/build.md#prepare-a-clean-cache).
Start in the esp-bsp root with trusted private checkouts of esp-hal and
[esp-tools](https://github.com/esp-blood/esp-tools) alongside it. Use the
[SDK revision](sdk.rev) and the esp-tools commit in that SDK's `tools.rev`.
The commands below check the launcher revision before running the tests.

```bash
set -eo pipefail
export ESP_BLOOD_ROOT="$PWD/../esp-hal"
tools_rev=$(git -C "$ESP_BLOOD_ROOT" show "$(cat sdk.rev):tools.rev")
test "$(git -C ../esp-tools rev-parse HEAD)" = "$tools_rev"
export PATH="$PWD/../esp-tools/bin:$PATH"
esp run tools/ci/check
esp run tests/check host
```

The [test runner](tests/check) exports the pinned SDK from the local clone.
Adjust `ESP_BLOOD_ROOT` if the SDK lives elsewhere. The Blood tests simulate
peripherals and inject bus faults. The [integration check](tests/boards/sensecap-watcher/integration.blood)
exercises the Blood HAL with simulated register access.

## Boot the test in QEMU

[Install the standalone tools](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#prepare-the-tools)
in the SDK checkout. Keep that shell open and return to the esp-bsp root.

```bash
esp run tests/check esp32s3
esp run tests/check image
```

Look for `WATCHER BSP OK` in QEMU. This checks wheel decoding and boot.
The image test checks packing and rejection of malformed inputs offline.
Neither command opens a serial port.

To replay all 408 panel initialization records on the host and build the
probe with the same data, [prepare the pinned SPD2010 file](docs/watcher-panel.md#optional-startup-input-and-host-replay)
and set `PANEL_SOURCE` to its absolute path. The file supplies data only.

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

Keep QEMU images off hardware. Writing the physical image at offset zero
replaces the bootloader and bypasses the previous OTA flow. Vendor recovery
has not been tested.

## License

[Private terms](LICENSE.md) apply. The proposed license for eligible original
work is `MIT OR Apache-2.0`, pending owner approval. Keep vendor data and
firmware out of source distributions.
