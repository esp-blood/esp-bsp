# SenseCAP Watcher speaker playback

The [Blood speaker driver](../boards/sensecap-watcher/audio.blood) sends
one short PCM buffer or a bounded block sequence to the ES8311. The application owns the samples.
This profile leaves no stream running and does not sample a microphone.

## Call contract

Call `watcher_speaker_play(src, size, desc, polls)` after
[setting up the board bus](watcher.md#bus-and-button) and TIMG1/T1.
Set the timer divider to 80 with an APB clock no faster than 80 MHz.
Reserve the timer capture register, I2C0, the entire expander, I2S0,
GDMA OUT0, GPIO10–12 and GPIO16 for the call. Release the optional
32 kHz crystal pads before using GPIO16. Playback resets I2S0, including RX.

Supply `src`, `size` and `desc` as unsigned 32-bit values. Follow the
[I2S DMA ownership contract](https://github.com/esp-blood/esp-hal/blob/main/docs/i2s.md#call-sequence). Use separate,
four-byte-aligned allocations in internal DMA RAM. Reserve a zeroed
12-byte descriptor at `desc`. At `src`, provide 4 to 4092 bytes in whole
four-byte frames. Each frame contains two signed 16-bit little-endian
samples, left then right, at 16 kHz. The DAC takes the left sample.
Start and end with silence. Use a gradual envelope at low amplitude.
The driver fixes digital attenuation at 24 dB. Speaker level also depends
on the amplifier and the board.

For a longer cue use `watcher_speaker_sequence(src, count, desc, polls)`.
Supply 1–8 contiguous 4,080-byte blocks. At the configured rate each
holds 1,020 stereo frames, or 63.75 ms. The driver checks the whole
region against the descriptor and internal DRAM limits. It starts the
codec once and stops on the first transfer error. A descriptor is reused
only after the previous transfer succeeds. Leave room for brief clock
gaps between blocks. Playback blocks the caller. Keep intervals short
where the same loop polls other peripherals.

Use a signed 32-bit poll budget of 1–65535 per wait. Allow time for
the transfer and three settling intervals. The requested margins are
5000 timer ticks after reset, 20000 for analog startup and 10000
for amplifier startup. These are conservative software delays. Their
elapsed time depends on the timer clock.

## Power and errors

The driver drives P1.4 low before identifying the ES8311 at seven-bit
address `0x18`. It checks both ID bytes and reads each setting back.
It enables P1.4 with the DAC muted and checks the gain before unmuting.
After transfer it requests mute, drives P1.4 low, puts the DAC into
standby and disconnects MCLK from GPIO10. The I2S0 clock and other
pad routes remain configured. Keep external audio users idle.

| Signed result | Meaning |
| --- | --- |
| 0 | The transfer and shutdown completed. Audible output needs a listener or independent measurement. |
| −1 | Invalid budget, length, alignment or DMA region. |
| −8 | Unexpected codec ID or register readback. |
| −10 | Mute, amplifier disable, DAC standby or clock release failed after playback was armed. |
| Other negative values | An [I2C](https://github.com/esp-blood/esp-hal/blob/main/docs/i2c.md), GPIO, timer, [DMA](https://github.com/esp-blood/esp-hal/blob/main/docs/dma.md) or [I2S](https://github.com/esp-blood/esp-hal/blob/main/docs/i2s.md) operation failed. |

On error, stop playback. Keep the descriptor and payload reserved
until a platform reset or confirmed DMA idle and CPU ownership.
A bus failure can leave the amplifier or DAC active. Recover the bus,
then check the P1.4 latch and direction before using the speaker again.
Resetting CPU0 alone need not reset the expander.

## On-device check

The [native application](https://github.com/esp-blood/demos/blob/main/docs/native.md#what-to-try) plays two notes at startup
and on a new contact inside the red drop. The [bench record](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#on-the-board)
separates the operator's observations from I2S transfer status.
An independent [amplifier check](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#memory-microphone-and-scheduler)
used a fixed stimulus and the two input slots. The DAC reference uses
the left slot and the microphone uses the right. This was a relative
test without a calibrated sound-level meter.

## References

- The [Watcher schematic](https://github.com/Seeed-Studio/OSHW-SenseCAP-Watcher/blob/3ca69aefa8441f57d38993a39df714048633d032/Hardware/SenseCAP_Watcher_v1.0_SCH.pdf)
  shows U14 at `0x18`, U12 on EXP_PA_EN and U19 P1.4.
  The [Seeed pin definitions](https://github.com/Seeed-Studio/SenseCAP-Watcher-Firmware/blob/8e37f7ccd3d836bb99f483e0f6e74e8252406644/components/sensecap-watcher/include/sensecap-watcher.h)
  give the I2S routing and the vendor's eight-bit write address `0x30`.
- The ES8311 datasheet, revision 10.0, section 8 defines the register
  fields and identity. Espressif's [ES8311 driver](https://github.com/espressif/esp-adf/blob/2dce88aad2920cf919a9df0486b9e6d300ea6856/components/esp_codec_dev/device/es8311/es8311.c)
  provides the 4.096 MHz and 16 kHz clock coefficients and volume scale.
  No vendor object is linked into the speaker driver.
- `python3 tests/check-watcher-bsp.py host` runs the
  [speaker interlock checks](../tests/boards/sensecap-watcher/audio.c).
  They simulate timer wrap, frozen time, mismatched identity, dropped
  writes, faults at each of eight transfers and shutdown failures.
