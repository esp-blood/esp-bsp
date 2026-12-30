# Watcher I²C0 bus recovery

Call `watcher_bus_recover(polls)` only after taking exclusive ownership of a
quiescent I²C0 bus. One use case is `watcher_bus_init()` returning −8 after
the ESP32-S3 reset during a read while the expander remained powered.
A low line alone cannot identify the cause. Rule out another controller and
check the [board requirements](watcher.md#bus-and-button) before attempting
recovery. GPIO47 and GPIO48 need external pull-ups. Start TIMG1/T1 with
the APB clock divided by 80 and keep it running at no more than 1 MHz.

The [driver](../boards/sensecap-watcher/recovery.blood) follows
[NXP UM10204 rev. 7.0](https://www.nxp.com/docs/en/user-guide/UM10204.pdf#page=19)
sections 3.1.4 and 3.1.16 and table 11. It releases both lines in open-drain
mode. If SCL stays low, it stops without issuing clock pulses. If SDA is low
with SCL high, it sends up to nine recovery pulses, waiting for the actual
clock level on each release. Once SDA rises, the driver pulls SCL low,
then SDA low, releases SCL and waits before releasing SDA to generate STOP.
It waits at least five microseconds per low, high and bus-free interval.
A bus that starts idle skips the pulses and STOP. In either successful
case the driver calls `watcher_bus_init()` to reattach I²C0 at 400 kHz.

Pass 1–65535 for `polls`. Each clock wait and timer capture has a bounded
poll count. Zero as a return value means the controller is ready. An
invalid argument returns −1. A stalled timer can return −2. A held line
returns −8. Other HAL failures propagate. Stop after an error and check
the board before trying again. The routine performs no addressed transfer
or automatic device reset. Recovery clocks can advance an interrupted
operation. Recheck affected outputs before retrying any previous write.

The [host test](../tests/boards/sensecap-watcher/recovery.c) checks releases
at all nine pulse positions, idle and held lines, STOP ordering, timer wrap,
stall and capture failures. Run `python3 tests/check-watcher-bsp.py host`.
Only measurements with the intended board and power arrangement establish
electrical timing and observed recovery.
