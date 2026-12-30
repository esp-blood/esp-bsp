# Watcher microphone level

The [Watcher driver](../boards/sensecap-watcher/mic.blood) provides one explicit level measurement.
`watcher_mic_level(src, scratch, polls)` returns the peak-to-peak span of
the right I2S slot in signed 16-bit sample units. Valid results range
from 0 to 65,535. A constant signal returns 0. This number has no
sound pressure calibration. A changing level alone cannot prove that
the microphone responds to sound.

## Board and resource ownership

The [Seeed board package](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/sensecap-watcher.c)
uses the right slot. The [schematic](https://github.com/Seeed-Studio/OSHW-SenseCAP-Watcher/blob/3ca69aefa8441f57d38993a39df714048633d032/Hardware/SenseCAP_Watcher_v1.0_SCH.pdf#page=8)
connects U11 to the right input of U13 and the DAC reference to its left input.
The driver accepts only the ES7243E at 7-bit I2C address `0x14`.
It checks both chip ID bytes before any write.
It leaves the ES7243 variant at `0x13` untouched.

- The caller reserves I2C0, I2S0, the shared MCLK, both directions of
  GDMA channel 0 and all audio pins. GPIO15 and GPIO16 must be free
  from the optional 32 kHz crystal.
- The [board bus](watcher.md) and the [I2S transmitter](https://github.com/esp-blood/esp-hal/blob/main/docs/i2s.md) must
  already be ready. TX uses GPIO10, GPIO11, GPIO12 and GPIO16 for
  MCLK, BCLK, WS and data. The driver claims GPIO15 for input.
- The caller owns the speaker and power amplifier. A silent measurement
  requires a disabled amplifier and zero-filled TX samples.
- `src` and `scratch` are unsigned addresses of separate four-byte-aligned
  4,092-byte allocations in internal DMA DRAM. The valid address range is
  `[0x3fc88000, 0x3fd00000)`. The caller must prove ownership and exclude
  stack, code and other aliases. Zero the scratch area before first use.
- The poll budget ranges from 1 to 65,535 iterations per wait.
  Use 65,535 for an initial test.

## Measurement

The driver configures the ES7243E for 16-bit Philips I2S with 27 dB
microphone gain and a muted left channel. The
[HAL](https://github.com/esp-blood/esp-hal/blob/main/esp-hal/esp32s3/i2s_level.blood) entry
`esp32s3_i2s_level(din, src, scratch, polls)` shares TX clocks with RX.
It transmits 1,017 stereo frames and requests 896 stereo frames from RX.
At 16 kHz it skips the first 24 ms and measures the next 32 ms.
It checks both completion events, descriptor addresses, ownership
writebacks, the RX byte count and TX idle. As in
[esp-hal's RX completion check](https://github.com/esp-rs/esp-hal/blob/2332dba50b78db7cb5c64eeecbde4b3560f188e5/esp-hal/src/i2s/master/mod.rs#L502-L508),
EOF on the final RX descriptor completes the read independently of
the RX_DONE interrupt. Either hung flag still fails the transfer.

The first 4,068 bytes of scratch hold the transient samples. The final
24 bytes hold two DMA descriptors. The driver clears the sample area
after both DMA links park, including after a confirmed abort.
It exports only the aggregate span. The BSP attempts to mute, power down
and reset the ADC after every setup attempt. The caller retains the TX
clock and pad configuration. Release MCLK after the final successful
measurement if no other audio operation needs the clock.

## Failures

| Code | Meaning |
| --- | --- |
| `-1` | Invalid argument or overlapping allocations |
| `-2` | Timeout during synchronization or transfer |
| `-3` | A resource is busy or a prerequisite is missing |
| `-4` | I2C failure, DMA fault, hung transfer or incorrect writeback |
| `-5` | Stop unconfirmed. DMA may still own scratch. |
| `-8` | Codec identity or format mismatch |
| `-9` | ADC shutdown could not be confirmed |

The BSP also propagates [I2C0](https://github.com/esp-blood/esp-hal/blob/main/docs/i2c.md) and GPIO errors.
On a failed measurement, keep both buffers reserved until recovery.
If DMA did not stop, reset the platform before clearing scratch or
reusing any resource. Treat scratch as sensitive throughout recovery.
A failed shutdown requires a new board initialization.

## Sources and checks

- [Everest ES7243E rev 2.0](https://atta.szlcsc.com/upload/public/pdf/source/20220829/AC9E977E0AB69F122B57BF1882841BDE.pdf#page=13),
  pages 13 through 26, defines the clock, serial format, gain and chip ID fields.
  [Espressif's ES7243E driver](https://github.com/espressif/esp-adf/blob/2dce88aad2920cf919a9df0486b9e6d300ea6856/components/esp_codec_dev/device/es7243e/es7243e.c)
  provides the analog trim reference.
- [ESP32-S3 TRM v1.8](https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf)
  chapters 3 and 28 describe GDMA and full-duplex I2S.
  [esp-hal v2](https://github.com/esp-rs/esp-hal/blob/2332dba50b78db7cb5c64eeecbde4b3560f188e5/esp-hal/src/i2s/master/low_level/v2.rs)
  provides the RX frame reference.
- From the SDK root, `./tests/check-hal.sh host` checks the [DMA simulation](https://github.com/esp-blood/esp-hal/blob/main/tests/hal/i2s_level.c)
  with synthetic samples and fault injection.
- From the esp-bsp root, `python3 tests/check-watcher-bsp.py host` checks the
  [codec simulation](../tests/boards/sensecap-watcher/mic.c).
  See [RAM test results](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#memory-microphone-and-scheduler) for the physical observations.
