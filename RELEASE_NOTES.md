# esp-bsp v0.1.0-alpha

**Private draft · Source only · ESP32-S3**

The first native package targets a standard SenseCAP Watcher with
ESP32-S3. It covers the expander, wheel and button, backlight, display,
touch, battery hold, raw ADC samples and audio. Physical image packing
and verification live beside the drivers.

## Migration and limits

Use [sdk.rev](sdk.rev) to select esp-hal and that SDK's `tools.rev` to
select [esp-tools](https://github.com/esp-blood/esp-tools). Host tests,
panel staging and Watcher image checks now run as Blood packages through
`esp run`. Start with `esp run tests/check host`. Run the
[board checks](docs/watcher.md#board-checks) with and without the
[optional panel input](docs/watcher-panel.md#optional-startup-input-and-host-replay).
The source tree omits the vendor table. A display image embeds its records.
The [physical image](docs/watcher-flash.md) is constrained to S3 revision
v0.2 and a 32 MiB flash layout. Offset zero overwrites the bootloader.

The [observations](docs/qualification.md) concern one device of unknown
PCB revision. No Watcher Plus, other PCB, battery calibration, audio quality
or endurance claim is included. Application logic and bench procedures live
in [demos](https://github.com/esp-blood/demos).

## Distribution

See [current terms](LICENSE.md) and [third-party notices](THIRD_PARTY.md).
The proposed dual license for original work is `MIT OR Apache-2.0`.
This draft grants no permission to publish.
