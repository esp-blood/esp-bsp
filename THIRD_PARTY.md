# SenseCAP Watcher references

The [Seeed firmware](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/tree/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher)
and [schematic](https://github.com/Seeed-Studio/OSHW-SenseCAP-Watcher/blob/3ca69aefa8441f57d38993a39df714048633d032/Hardware/SenseCAP_Watcher_v1.0_SCH.pdf)
document board wiring, power and audio routing. The firmware repository
carries an [Apache-2.0 license](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/LICENSE).
The schematic is an external hardware reference.

## Touch and audio

- The [CodeCraft SPD2010 touch driver](https://github.com/Links17/codecraft-ai-hardware/blob/e9305c779f520c05e86f51ff16dcbaf0073dd83d/platforms/esp-idf/components/esp_lcd_touch_spd2010/esp_lcd_touch_spd2010.c)
  records the Espressif 0.0.1 protocol. Copyright 2023 Espressif Systems
  (Shanghai) CO LTD. CodeCraft AI Hardware contributors modified the
  driver in 2026 to check frame lengths and use native IDF transactions.
  The Blood implementation uses bounded reads and its own I2C transport.
  See the [CodeCraft notices](https://github.com/Links17/codecraft-ai-hardware/blob/e9305c779f520c05e86f51ff16dcbaf0073dd83d/NOTICE).
- Espressif's [ES8311](https://github.com/espressif/esp-adf/blob/2dce88aad2920cf919a9df0486b9e6d300ea6856/components/esp_codec_dev/device/es8311/es8311.c)
  and [ES7243E](https://github.com/espressif/esp-adf/blob/2dce88aad2920cf919a9df0486b9e6d300ea6856/components/esp_codec_dev/device/es7243e/es7243e.c)
  drivers document clock settings, gain and trim. Copyright 2023
  Espressif Systems (Shanghai) CO LTD. The Blood implementation
  selects fixed settings and checks the codec identity and shutdown
  state on the board bus.

These touch and audio references carry [Apache-2.0](LICENSE-APACHE)
notices. The native build excludes the referenced C drivers.

## Optional SPD2010 panel data

The native display build reads
[esp_lcd_spd2010.c 1.0.2](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/esp_lcd_spd2010.c)
from a user-supplied local file. Copyright 2023 Espressif Systems
(Shanghai) CO LTD, [Apache-2.0](LICENSE-APACHE).

The generator repacks the initialization commands into 408 indexed
Blood records for RGB565. Neither the vendor file nor the generated
table ships in the source tree. The resulting display firmware does
contain the 2,856-byte stream. Include this attribution, the change
description, the [component license](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd/esp_lcd_spd2010/license.txt)
and applicable notices with any distribution containing that data.

## Build tools and firmware

The [Blood host compiler](https://github.com/anomalyco/blood/releases/tag/v0.0.27)
and [experimental target compiler](https://github.com/mutatrum/blood/tree/8521d2dbd97fa33a1e9e7880b8ab32edcc11819b)
are external inputs. Both carry the MIT notice of Anomaly, copyright
2026. Keep each tool's own license, third-party notices and Unicode
terms with any redistribution of that tool.

This source package excludes prebuilt tools, ROM files and firmware.
For a binary distribution, check the actual linked objects and embedded
data, including any compiler runtime, standard library and vendor code.
Keep the applicable license texts, modification notices and attribution.
