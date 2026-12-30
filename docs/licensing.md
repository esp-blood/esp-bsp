# Source and distribution review

[Private terms](../LICENSE.md) remain in effect for this candidate.
The proposed choice for original work follows
[esp-rs/esp-hal](https://github.com/esp-rs/esp-hal/blob/2332dba50b78db7cb5c64eeecbde4b3560f188e5/esp-hal/Cargo.toml).
Both [MIT](../LICENSE-MIT) and [Apache-2.0](../LICENSE-APACHE) texts are staged.
Use the [source inventory](../THIRD_PARTY.md) for third-party inputs.
Check authorship, rights, change notices and any additional terms before
the owner approves a public grant. Exclude unresolved material. Review
history separately from a clean source archive. Binary distribution needs
a separate review of tool runtimes, linked objects and embedded data.

## Inspect the panel data in a native image

The [panel generator](../tools/panel/stream.blood) repacks the commands from
`esp_lcd_spd2010.c` 1.0.2 into 408 indexed records for Watcher RGB565.
The two [historical image pairs](https://github.com/esp-blood/demos/blob/21a74e2c387b9dd0803c703dd3aa6841a478af39/docs/native.md#bench-record)
each contain one copy of the 2,856-byte stream in both ELF and BIN.

Set `PANEL_SOURCE` to the [pinned source](watcher-panel.md#optional-startup-input-and-host-replay).
Set `out` to the directory containing the new native image pair.
Run from the BSP revision used by the demo with the
[Blood host compiler and esp launcher](watcher.md#board-checks).

```bash
esp run tools/board verify "$out/watcher.elf" "$out/watcher.bin" &&
esp run tools/panel check "$PANEL_SOURCE" "$out/watcher.elf" "$out/watcher.bin" &&
shasum -a 256 "$out/watcher.elf" "$out/watcher.bin"
```

The [board verifier](watcher-flash.md) checks the BIN against its ELF.
The panel check verifies the source and stream hashes and requires exactly
one copy of the stream in each file. The expected stream SHA-256 is
`dd5a045bba28dd8ab74ac55b347c68053f0895b0bbe29e3a6362b04b9daa6f47`.
Record both file hashes. These checks cannot identify other third-party
code or data in the image.

For a distribution that includes the stream, retain the attribution
`2023 Espressif Systems (Shanghai) CO LTD` and the generator's change note.
Include the [component license](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/license.txt).
The 1.0.2 component package has no separate `NOTICE` file. Its `license.txt`
has SHA-256 `cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30`.
Check applicable upstream notices under
[Apache-2.0 section 4](https://www.apache.org/licenses/LICENSE-2.0)
for every distribution.
