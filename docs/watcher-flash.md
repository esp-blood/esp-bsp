# Pack a Watcher ROM image offline

Use this opt-in profile only for the standard SenseCAP Watcher unit identified in
the 2026-12-30 bench check. Its ESP32-S3 silicon is v0.2 and its flash is
32 MiB. The PCB revision remains unknown. Keep the [4 MiB QEMU fixture](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md)
off devices.

## Build and check the file

Prepare the [standalone tools](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#prepare-the-tools) with esptool
5.7.0. Set `WATCHER_ELF` to the unstripped board application linked with
[esp-rt](https://github.com/esp-blood/esp-hal/blob/main/docs/rt.md) and already tested in RAM. Run these offline commands from the
esp-bsp root with a sibling SDK checkout containing the [pinned commit](../sdk.rev).
Set `ESP_BLOOD_ROOT` if the SDK is elsewhere. The [packer](../tools/pack_watcher.py)
requires a new output path. The [native builder](https://github.com/esp-blood/demos/blob/main/docs/native.md#build) already
packs and verifies its output.

```bash
out="$(mktemp -d)"
python3 tools/pack_watcher.py pack "$WATCHER_ELF" "$out/watcher.bin"
python3 tools/pack_watcher.py verify "$WATCHER_ELF" "$out/watcher.bin"
esptool --chip esp32s3 image-info "$out/watcher.bin"
python3 tests/check-watcher-image.py
```

The verifier checks the [linker layout](https://github.com/esp-blood/esp-hal/blob/main/esp-rt/esp32s3/ram.ld), entry point,
two RAM segments, initialized bytes, padding, XOR checksum and SHA-256 digest.
The SDK's standalone CLI accepts only the QEMU profile. Use the esp-bsp
verifier above for the physical image.
The test builds temporary fixtures solely for validation.

## Boot contract

At offset zero the ROM loads code and data directly into internal RAM. This
replaces the existing bootloader and bypasses the IDF partition and OTA flow.
The Watcher profile requires the entire file to fit below `0x8000` as a conservative
size limit.
This guard makes no assumption about the unit's previous partition layout.

The [ROM image format](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html)
encodes DIO in byte 2 (`0x02`) and 32 MiB with a conservative 40 MHz request in
byte 3 (`0x50`). These are header settings. Actual flash timing requires a
separate measurement. The ROM reads WP and drive fields in the extended header.
Keep esptool's WP value `0xee` and zero drive fields. Check chip ID 9, legacy
minimum 0 and both full revision fields equal to 2 against the
[header definition](https://github.com/espressif/esp-idf/blob/v6.0.2/components/bootloader_support/include/esp_app_format.h).
Confirm silicon independently before use. The digest detects corruption and
provides no signature.

## Device handoff

Record the source and file hash. Require separate write authorization, confirmed
board identity and port, and a tested ROM download recovery path. Exclude
secure boot and encrypted flash. Preserve the verified header during transfer
and check the affected erase sectors. Avoid a full erase. Recovery requires a
known-good boot image for this unit. Compare readback against the packed bytes,
then record reset boot and power-off boot separately. A cold boot requires
removing all sources of power, including battery power. File checks alone
cannot establish either boot result.
