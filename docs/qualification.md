# Watcher evidence and qualification

## Source preview

The v0.1.0-alpha scope is experimental source for one standard Watcher
configuration on ESP32-S3 CPU0. Its PCB revision is unknown. Keep the
repositories private until the owner explicitly approves publication.
Exclude vendor tables, generated packages, device logs and firmware images.

- Run the [board checks](watcher.md#board-checks) against [sdk.rev](../sdk.rev).
  Record which checks ran with the optional [panel data](watcher-panel.md#optional-startup-input-and-host-replay).
- Follow the [demo build](https://github.com/esp-blood/demos/blob/main/docs/native.md#build)
  with the same SDK pin and the demo's pinned BSP. Check the [ROM image](watcher-flash.md)
  offline. Compare any rebuilt image with the [historical image](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#reproduce-the-image)
  before attributing a hardware observation to it.
- Record supported configurations and recovery limits in the release notes.
  Review [source attribution and licenses](licensing.md) before distribution.

Long-duration testing is outside this preview. The operator ended the
[UART run](https://github.com/esp-blood/demos/blob/main/docs/watcher-validation.md#source-preview-assessment)
voluntarily. Its last check covered 148 heartbeats over 587.986 seconds.
There is no full-day result.

## Historical evidence

These measurements predate the separate BSP repository. The listed commits
identify the original sources. No new physical test is implied by the move.

| Record | Scope | Limits |
| --- | --- | --- |
| [Native demo at f217f0c](https://github.com/esp-blood/demos/blob/3d6bbf34eb03aa5d06311b11f387ee7437bec96d/docs/watcher-validation.md) | SDK `02b4f2a`, 29,888-byte image, identical rebuild and Flash readback, battery operation, indicator, one observed cold start, touch and audible cue | One unit with unknown PCB revision. Count cold starts separately from EN resets. Playback can block short inputs. |
| [RAM probes](https://github.com/esp-blood/demos/blob/3d6bbf34eb03aa5d06311b11f387ee7437bec96d/docs/watcher-validation.md#memory-microphone-and-scheduler) | Full 8 MiB two-pattern test, twelve level windows with buffer clearing and shutdown, 10,000 steps per cooperative task, arena recovery | Separate ELFs. These checks cover neither calibrated microphone sensitivity nor independent task stacks. |
| [Graphics timings](https://github.com/esp-blood/demos/blob/3d6bbf34eb03aa5d06311b11f387ee7437bec96d/docs/watcher-validation.md#display-benchmark) | Three runs of the same artwork and slider. Median home draw fell from 608,104 to 15,463 ticks. | No end-to-end input latency or display refresh measurement. |
| [Native demo at 21a74e2](https://github.com/esp-blood/demos/blob/21a74e2c387b9dd0803c703dd3aa6841a478af39/docs/native.md#bench-record) | Direct ROM boot, display, wheel, press and touch on one Watcher | PCB revision unknown. The display image has one observed power cycle. The touch image has operator feedback and separate reset logs. |
| [Control pair at 21a74e2](https://github.com/esp-blood/demos/blob/21a74e2c387b9dd0803c703dd3aa6841a478af39/docs/verification.md) | Earlier C and Blood builds with ESP-IDF, host behavior and image sizes | The host call counts and static TLS sizes leave on-device isolation and stack margins open. |
| [Standalone checks](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#native-packages) | Emulated startup and cooperative scheduling | The scheduler uses a [shared CPU0 stack](https://github.com/esp-blood/esp-hal/blob/main/docs/esp-rtos.md). Two runnable entries alone cannot establish task isolation. |

These records cover different images. Keep their results separate when
testing a new candidate. The native image uses the [Watcher boot profile](watcher-flash.md).
The comparison pair has its own bootloader and partition table. Never use
the 4 MiB emulator image on the board.

## Hardware qualification

The following targets are proposals for future revision-specific reliability
claims. They are outside the source preview.

Start each record with the SDK, BSP and demo commits and their pins.
For comparisons, include the ESP-IDF adapter revision. Record tool versions,
build options, lock digests, ELF and image SHA-256, board revision,
power source, procedure and UTC interval. Mark unknowns explicitly. Keep
device identifiers, raw logs and recovery images local.

| Proposed target | Evidence to collect |
| --- | --- |
| Reproduction and recovery | Rebuild the reviewed inputs in clean checkouts. Inspect the native ELF and image together. Inspect both control builds separately. Record offsets, readback and the observed recovery path for the tested board. |
| 100 cold boots | Count each confirmed power loss and subsequent autonomous boot of the candidate. Record failed attempts. Exclude EN resets, host loads and USB disconnects that leave the battery powering the board. |
| 24-hour stability | Record uninterrupted elapsed time, reset reasons, watchdog events and comparable memory samples under repeated load. Explain static allocations and measure live stack margins. Flag capture gaps. A heartbeat alone only demonstrates liveness at the sample time. |
| Two tasks and at least 10,000 calls | Record per-task counts, independent state, failures and recovery on the device. Exercise physical inputs and display together under bus contention. Repeat after an ABI change. |
| Matched C comparison | Use the same workload and clock basis. Report flash, RAM, task margins and input latency. Keep differences in boot path, rendering and scheduling explicit. |

For feature claims, record the stimulus and observable result separately.
A charger flag does not measure state of charge. A PSRAM ID identifies
the device, while readback checks only the locations tested. Compare
identical rendered pixels and elapsed time for graphics. Distinguish
completed audio transfers from audible playback and microphone response.
