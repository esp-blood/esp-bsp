#ifdef NDEBUG
#error Recovery checks require assertions
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "watcher.h"

// Seeed sensecap-watcher.h 8e37f7cc, BSP_GENERAL_I2C_*.
// NXP UM10204 rev. 7.0 §3.1.16 and table 11 for bus clear and timing.
enum { SDA = 47, SCL = 48, POLLS = 23 };
int testing_recovery;
static struct bus_lines {
    int sda, scl, release_at, held_clock, pulses, stops, claims, writes;
    int fail_at, captures, freeze, stretching, routed;
    uint32_t time, edge, idle;
} line;

static void begin(int release_at)
{
    line = (struct bus_lines){.sda = 1, .scl = 1, .release_at = release_at,
                         .held_clock = -1, .time = UINT32_MAX - 3, .edge = UINT32_MAX - 3};
}

int32_t recovery_claim(int32_t pin, int32_t initial, int32_t od, int32_t pull)
{
    assert(initial == 1 && od == 1 && pull == 0);
    assert(pin == ((line.claims & 1) ? SCL : SDA));
    assert(++line.claims <= 4);
    if (line.claims > 2) {
        assert(line.sda && line.scl);
        assert(line.pulses == line.release_at);
        if (line.pulses) assert(line.stops == 1 && line.time - line.idle >= 6);
    }
    return 0;
}

int32_t recovery_read(int32_t pin)
{
    assert(pin == SCL || pin == SDA);
    if (pin == SDA) return line.sda && line.pulses >= line.release_at;
    if (!line.scl || line.held_clock == line.pulses) return 0;
    if (line.stretching > 0) {
        --line.stretching;
        return 0;
    }
    return 1;
}

int32_t esp32s3_gpio_write(int32_t pin, int32_t value)
{
    assert(testing_recovery && line.claims == 2);
    assert(value == 0 || value == 1);
    ++line.writes;
    if (pin == SCL) {
        if (line.scl == value) return 0;
        if (!line.freeze && line.fail_at == 0) assert(line.time - line.edge >= 6);
        if (!value) assert(line.held_clock != line.pulses && line.sda);
        else if (line.sda) assert(++line.pulses <= 9);
        line.scl = value;
        line.edge = line.time;
    } else {
        assert(pin == SDA);
        if (line.sda == value) return 0;
        if (value) {
            assert(line.scl);
            if (!line.fail_at) assert(line.time - line.edge >= 6);
            line.idle = line.time;
            ++line.stops;
        } else {
            // SDA must never fall with a high clock (START).
            assert(!line.scl && line.pulses == line.release_at && line.pulses > 0);
        }
        line.sda = value;
    }
    return 0;
}

int32_t recovery_capture(int32_t polls)
{
    assert(polls == POLLS);
    if (!line.freeze) ++line.time;
    return ++line.captures == line.fail_at ? -4 : 0;
}

uint32_t recovery_ticks(void) { return line.time; }

int32_t recovery_route(int stage)
{
    assert(line.claims == 4 && line.sda && line.scl);
    assert(++line.routed == stage);
    return 0;
}

static void check(int expected)
{
    assert(watcher_bus_recover(POLLS) == expected);
    assert(blood_last_trap_code() == 0);
    assert(line.scl && line.sda);
    assert(line.routed == (expected == 0 ? 3 : 0));
}

void recovery_tests(void)
{
    testing_recovery = 1;
    begin(0);
    assert(watcher_bus_recover(0) == -1 && watcher_bus_recover(65536) == -1);
    assert(!line.claims);
    check(0);
    assert(!line.writes && !line.stops);
    for (int i = 1; i <= 9; ++i) {
        begin(i);
        line.stretching = 2;
        check(0);
        assert(line.pulses == i && line.stops == 1);
    }
    begin(10);
    check(-8);
    assert(line.pulses == 9 && !line.stops);
    begin(1);
    line.held_clock = 0;
    check(-8);
    assert(!line.writes);
    begin(5);
    line.held_clock = 3;
    check(-8);
    assert(line.pulses == 3 && !line.stops);
    begin(3);
    line.freeze = 1;
    check(-2);
    assert(!line.writes && line.captures == POLLS + 1);
    begin(1);
    check(0);
    int count = line.captures;
    for (int i = 1; i <= count; ++i) {
        begin(1);
        line.fail_at = i;
        check(-4);
    }
    testing_recovery = 0;
    puts("Watcher I2C0 idle, held lines, 1-9 clocks, STOP and timer failures passed");
}
