#ifdef NDEBUG
#error Battery tests require assertions
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "watcher.h"

// Seeed schematic 3ca69aef, sheets 4 and 10, U19, U3, Q20, Q17/Q18.
// PCA9535 SCPS129K Table 8-3. The caller owns the entire I2C0 transaction.
enum { BUDGET = 65535, HOLD = 4, DIVIDER = 128 };
static int reg[8], mask, writes, fail_write, reject_write, fail_adc, sample, conversions;
static uint32_t clock_low, increment;

int32_t battery_read(int32_t addr, int32_t index, int32_t polls)
{
    assert(addr == 0x21 && index >= 0 && index < 8 && polls == BUDGET);
    return reg[index];
}

int32_t battery_write(int32_t addr, int32_t index, int32_t value, int32_t polls)
{
    assert(addr == 0x21 && polls == BUDGET && (index == 3 || index == 7));
    assert((reg[index] ^ value) == mask);
    if (++writes != reject_write) reg[index] = value;
    return writes == fail_write ? -4 : 0;
}

int32_t battery_capture(int32_t polls)
{
    assert(polls == BUDGET);
    clock_low += increment;
    return 0;
}

uint32_t battery_ticks(void) { return clock_low; }

int32_t esp32s3_adc_init(void) { return fail_adc == 1 ? -3 : 0; }

int32_t esp32s3_adc_pad(int32_t channel)
{
    assert(channel == 2);
    return fail_adc == 2 ? -4 : 0;
}

int32_t esp32s3_adc_read(int32_t channel, int32_t atten, int32_t polls)
{
    assert(channel == 2 && atten == 3 && polls == BUDGET);
    assert((reg[3] & DIVIDER) && !(reg[7] & DIVIDER));
    assert(clock_low - (UINT32_MAX - 20000u) >= 50000);
    ++conversions;
    return fail_adc == 3 ? -2 : sample;
}

static void prepare(int latch, int direction)
{
    reg[3] = latch;
    reg[7] = direction;
    writes = reject_write = fail_write = fail_adc = conversions = 0;
    clock_low = UINT32_MAX - 20000u;
    increment = 10000;
}

void battery_tests(void)
{
    assert(watcher_battery_status(0) == -1);
    assert(watcher_battery_hold(2, BUDGET) == -1);
    assert(watcher_battery_hold(0, 0) == -1);
    assert(watcher_battery_raw(65536) == -1);
    prepare(0xaa, 0xfd);
    reg[6] = 0xff;
    for (int n = 0; n < 16; ++n) {
        reg[0] = n & 7;
        reg[1] = (n & 8) << 2;
        int expected = (n & 8) | ((n & 1) ? 0 : 2) | ((n & 2) ? 0 : 4) | ((n & 4) ? 0 : 1);
        for (int inv = 0; inv <= 255; inv += 255) {
            reg[4] = reg[5] = inv;
            assert(watcher_battery_status(BUDGET) == (expected ^ (inv & 15)));
        }
    }
    reg[6] &= ~4;
    assert(watcher_battery_status(BUDGET) == -8);
    reg[6] = 0xff;
    reg[7] &= ~32;
    assert(watcher_battery_status(BUDGET) == -8);
    assert(!writes);
    mask = HOLD;
    for (int enable = 0; enable < 2; ++enable) {
        prepare(enable ? 0x82 : 0x86, 0xfd);
        assert(watcher_battery_hold(enable, BUDGET) == 0);
        assert(reg[3] == (0x82 | (enable << 2)) && reg[7] == 0xf9);
        assert(watcher_battery_hold(enable, BUDGET) == 0 && writes == 2);
    }
    prepare(0x82, 0xfd);
    reject_write = 1;
    assert(watcher_battery_hold(1, BUDGET) == -8 && writes == 1);
    mask = DIVIDER;
    for (int n = 0; n < 4; ++n) {
        int latch = 6 | ((n & 1) << 7), direction = 0x79 | ((n & 2) << 6);
        prepare(latch, direction);
        sample = (n & 1) ? 4095 : 0;
        assert(watcher_battery_raw(BUDGET) == sample && conversions == 1);
        assert(reg[3] == latch && reg[7] == direction);
    }
    for (int step = 1; step <= 3; ++step) {
        prepare(6, 0xf9);
        fail_adc = step;
        assert(watcher_battery_raw(BUDGET) == (step == 1 ? -3 : step == 2 ? -4 : -2));
        assert(reg[3] == 6 && reg[7] == 0xf9);
    }
    prepare(6, 0xf9);
    increment = 0;
    assert(watcher_battery_raw(BUDGET) == -2 && !conversions);
    assert(reg[3] == 6 && reg[7] == 0xf9);
    for (int step = 1; step <= 4; ++step) {
        prepare(6, 0xf9);
        fail_write = step;
        assert(watcher_battery_raw(BUDGET) == -9 && writes == step);
        assert(conversions == (step > 2));
    }
    assert(blood_last_trap_code() == 0);
    puts("Watcher battery inputs, explicit hold and ADC divider restoration passed");
}
