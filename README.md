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

On Apple Silicon macOS, use Bash, Git, Python 3.12, a C compiler and
[Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/main/docs/build.md#prepare-a-clean-cache).
With access to both private repositories, clone them side by side.

```bash
git clone https://github.com/esp-blood/esp-hal.git
git clone https://github.com/esp-blood/esp-bsp.git
cd esp-bsp
export ESP_BLOOD_ROOT="$PWD/../esp-hal"
python3 tests/check-watcher-bsp.py host
```

The runner exports the [pinned SDK commit](sdk.rev) from the local clone.
Point `ESP_BLOOD_ROOT` at your SDK if it lives elsewhere. The host tests
simulate peripherals and inject bus faults. The [integration check](tests/boards/sensecap-watcher/integration.c)
also exercises the Blood HAL with simulated register access.

## Boot the test in QEMU

[Install the standalone tools](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#prepare-the-tools)
in the SDK checkout. Keep that shell open and return to the esp-bsp root.

```bash
python3 tests/check-watcher-bsp.py esp32s3
python3 tests/check-watcher-image.py
```

Look for `WATCHER BSP OK` in QEMU. This checks wheel decoding and boot.
The image test checks packing and rejection of malformed inputs offline.
Neither command opens a serial port.

To exercise all 408 panel initialization records, [prepare the pinned SPD2010 file](docs/watcher-panel.md#optional-startup-input-and-host-replay)
and set `PANEL_SOURCE` to its absolute path. The file supplies data only.

```bash
python3 tests/check-watcher-bsp.py host --panel-source "$PANEL_SOURCE"
python3 tests/check-watcher-bsp.py esp32s3 --panel-source "$PANEL_SOURCE"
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
