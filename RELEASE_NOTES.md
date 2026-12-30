# esp-bsp v0.1.0-alpha

**Source only · SenseCAP Watcher · ESP32-S3**

This first Blood board support package runs without ESP-IDF. It includes
[drivers](boards/sensecap-watcher) for the I²C expander, wheel, button,
backlight, SPD2010 display and touch, battery hold, raw ADC samples and
audio. The [Watcher demo](https://github.com/esp-blood/demos) shows how
to use them together.

## Run the checks

Follow the [host setup](README.md#test-the-drivers-without-a-board)
for Blood 0.0.27. Use [sdk.rev](sdk.rev) to select esp-hal and that SDK's
`tools.rev` to select [esp-tools](https://github.com/esp-blood/esp-tools).
Host tests, panel staging and image checks run through `esp run`.

Start with `esp run tests/check host`. Repeat the
[host and QEMU checks](docs/watcher.md#board-checks) with and without
the [optional SPD2010 input](docs/watcher-panel.md#optional-startup-input-and-host-replay).
The repository excludes the vendor table. A display build embeds its
[408 startup records](docs/licensing.md).

## Hardware evidence and limits

On one standard Watcher, the [operator](https://github.com/esp-blood/demos/blob/v0.1.0-alpha/docs/watcher-validation.md#operator-check-after-the-tool-migration)
confirmed the display, wheel and slider adjustments, the 50% brightness
reset and the two-note chime. The PCB revision is unknown. The
[bench record](docs/qualification.md) leaves Watcher Plus, other PCB
revisions, battery calibration, audio quality and endurance unverified.

Keep QEMU images off hardware. The [physical image profile](docs/watcher-flash.md)
targets ESP32-S3 silicon v0.2 with 32 MiB flash. Writing at offset zero
replaces the bootloader and bypasses the previous OTA flow. Vendor
recovery is untested. This release contains no firmware images.

## License

Original source is available under [MIT OR Apache-2.0](LICENSE.md).
See [third-party notices](THIRD_PARTY.md) for separate terms.
