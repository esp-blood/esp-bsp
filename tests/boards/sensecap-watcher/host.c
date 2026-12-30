#ifdef NDEBUG
#error Watcher tests require assertions
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "watcher.h"

extern int testing_recovery;
void recovery_tests(void);
int32_t recovery_claim(int32_t, int32_t, int32_t, int32_t);
int32_t recovery_read(int32_t);
int32_t recovery_route(int);
int testing_battery;
void battery_tests(void);
int32_t battery_read(int32_t, int32_t, int32_t);
int32_t battery_write(int32_t, int32_t, int32_t, int32_t);
int testing_audio;
void audio_tests(void);
int32_t audio_read(int32_t, int32_t, int32_t);
int32_t audio_write(int32_t, int32_t, int32_t, int32_t);
int32_t audio_claim(int32_t, int32_t, int32_t, int32_t);
void touch_tests(void);
void mic_tests(void);
int32_t mic_claim(int32_t);
int32_t mic_read(int32_t, int32_t);
int32_t mic_write(int32_t, int32_t, int32_t);
int32_t touch_claim(int32_t pin, int32_t initial, int32_t od, int32_t pull);
int32_t touch_line(int32_t pin);

#ifdef WATCHER_PANEL_TEST
void panel_tests(void);
int32_t panel_claim_output(int32_t, int32_t, int32_t, int32_t);
static int testing_panel;
#endif

// Seeed-Studio/SenseCAP-Watcher-Firmware 8e37f7cc, components/sensecap-watcher/
// {include/sensecap-watcher.h,sensecap-watcher.c}. TI PCA9535 SCPS129K, Table 8-3.
enum { SDA = 47, SCL = 48, EXP = 0x21, KNOB_A = 41, KNOB_B = 42, LIGHT = 8 };
// The touch bus uses separate SDA and SCL pads on I2C1.
enum { TOUCH_SDA = 39, TOUCH_SCL = 38 };
enum { BUDGET = 23, ERROR = -4 };
static int registers[8], writes, clock_low, data_low, mismatch;
static int phases[3], sample, channel, duty, calls, fail_at;

static void reset(int failure)
{
    calls = writes = channel = sample = clock_low = data_low = 0;
    duty = -1;
    fail_at = failure;
    mismatch = -1;
}

static int32_t reply(int value)
{
    assert(++calls <= fail_at || fail_at == 0);
    return calls == fail_at ? ERROR : value;
}

int32_t esp32s3_gpio_claim_output(int32_t pin, int32_t initial, int32_t od, int32_t pull)
{
    if (testing_recovery) return recovery_claim(pin, initial, od, pull);
#ifdef WATCHER_PANEL_TEST
    if (testing_panel) return panel_claim_output(pin, initial, od, pull);
#endif
    if (testing_audio) return audio_claim(pin, initial, od, pull);
    if (pin == TOUCH_SDA || pin == TOUCH_SCL) return touch_claim(pin, initial, od, pull);
    if (pin == LIGHT) {
        assert(calls == 1 && !initial && !od && !pull);
    } else {
        assert(calls < 2 && pin == (calls ? SCL : SDA));
        assert(initial == 1 && od == 1 && !pull);
    }
    return reply(0);
}

int32_t esp32s3_gpio_claim_input(int32_t pin, int32_t pull)
{
    if (pin == 15) return mic_claim(pull);
    assert(calls < 2 && pin == (calls ? KNOB_B : KNOB_A) && !pull);
    return reply(0);
}

int32_t esp32s3_gpio_read(int32_t pin)
{
    if (testing_recovery) return recovery_read(pin);
    if (pin == TOUCH_SDA || pin == TOUCH_SCL) return touch_line(pin);
    if (pin == SCL || pin == SDA) {
        assert(calls >= 2 && calls <= 3);
        return reply(pin == SDA ? !data_low : !clock_low);
    }
    assert(sample < 3 && pin == (sample == 1 ? KNOB_B : KNOB_A));
    return reply(phases[sample++]);
}

int32_t esp32s3_i2c0_enable(void)
{
    if (testing_recovery) return recovery_route(1);
    assert(calls == 4);
    return reply(0);
}

int32_t esp32s3_i2c0_init(int32_t xtal, int32_t hz)
{
    if (testing_recovery) { assert(xtal == 40000000 && hz == 400000); return recovery_route(2); }
    assert(calls == 5 && xtal == 40000000 && hz == 400000);
    return reply(0);
}

int32_t esp32s3_i2c0_route(int32_t scl, int32_t sda)
{
    if (testing_recovery) { assert(scl == SCL && sda == SDA); return recovery_route(3); }
    assert(calls == 6 && scl == SCL && sda == SDA);
    return reply(0);
}

int32_t esp32s3_i2c0_read_reg(int32_t addr, int32_t reg, int32_t polls)
{
    assert(!testing_recovery);
    if (testing_battery) return battery_read(addr, reg, polls);
    if (testing_audio) return audio_read(addr, reg, polls);
    if (addr == 0x14) return mic_read(reg, polls);
    assert(addr == EXP && reg >= 0 && reg < 8 && polls == BUDGET);
    // Simulate readback changing after a successful write.
    return reply(registers[reg] ^ (writes && reg == mismatch ? 1 : 0));
}

int32_t esp32s3_i2c0_write_reg(int32_t addr, int32_t reg, int32_t value, int32_t polls)
{
    assert(!testing_recovery);
    if (testing_battery) return battery_write(addr, reg, value, polls);
    if (testing_audio) return audio_write(addr, reg, value, polls);
    if (addr == 0x14) return mic_write(reg, value, polls);
    assert(addr == EXP && polls == BUDGET && (reg == 3 || reg == 7));
    if (reg == 7) assert((registers[3] & 2) && value == (registers[7] & ~2));
    if (reg == 3) assert(value == (registers[3] | 2));
    ++writes;
    // A transfer error can follow a write that reached the device.
    registers[reg] = value;
    return reply(0);
}

int32_t esp32s3_pwm_channel_start(int32_t ch, int32_t timer, int32_t hz, int32_t level)
{
    assert(calls == 0 && ch == 1 && timer == 1 && hz == 5000 && level == 0);
    channel = ch;
    return reply(0);
}

int32_t esp32s3_pwm_channel_stop(int32_t ch, int32_t timer)
{
    assert(fail_at >= 2 && calls == fail_at && channel == 1 && ch == 1 && timer == 1);
    channel = 0;
    return 0;
}

int32_t esp32s3_pwm_channel_route(int32_t ch, int32_t timer, int32_t pin)
{
    assert(calls == 2 && channel == 1 && ch == 1 && timer == 1 && pin == LIGHT);
    return reply(0);
}

int32_t esp32s3_pwm_channel_duty(int32_t ch, int32_t timer, int32_t level)
{
    assert(ch == 1 && timer == 1);
    duty = level;
    return reply(0);
}

static void check(int32_t actual, int expected)
{
    assert(blood_last_trap_code() == 0);
    assert(actual == expected);
    if (fail_at) assert(calls == fail_at);
}

static void inputs(void)
{
    for (int f = 0; f <= 7; ++f) {
        reset(f);
        check(watcher_bus_init(), f ? ERROR : 0);
        assert(!writes && (f || calls == 7));
    }
    reset(0);
    data_low = 1;
    check(watcher_bus_init(), -8);
    reset(0);
    clock_low = 1;
    check(watcher_bus_init(), -8);
    registers[6] = 0xff;
    for (int i = 0; i < 256; ++i) {
        registers[0] = i;
        for (int p = 0; p <= 255; p += 255) {
            registers[4] = p;
            reset(0);
            check(watcher_button(BUDGET), ((p ^ i) & 8) ? 0 : 1);
            assert(calls == 3 && !writes);
        }
    }
    for (int f = 1; f <= 3; ++f) {
        reset(f);
        check(watcher_button(BUDGET), ERROR);
    }
    registers[6] = 0xf7;
    reset(0);
    check(watcher_button(BUDGET), -8);
    assert(calls == 1 && !writes);
}

static void lcd_power(void)
{
    reset(0);
    check(watcher_button(0), -1);
    check(watcher_button(65536), -1);
    check(watcher_lcd_power_on(0), -1);
    check(watcher_lcd_power_on(65536), -1);
    assert(!calls);
    for (int i = 0; i < 256; ++i) {
        for (int j = 0; j < 256; ++j) {
            registers[3] = i;
            registers[7] = j;
            reset(0);
            check(watcher_lcd_power_on(BUDGET), 0);
            assert(registers[3] == (i | 2) && registers[7] == (j & ~2));
            assert(writes == !(i & 2) + !!(j & 2));
        }
    }
    for (int reg = 3; reg <= 7; reg += 4) {
        registers[3] = 0x55;
        registers[7] = 0xaa;
        reset(0);
        mismatch = reg;
        check(watcher_lcd_power_on(BUDGET), -8);
        assert(writes == (reg == 3 ? 1 : 2));
        assert(calls == (reg == 3 ? 4 : 6));
    }
    for (int f = 1; f <= 6; ++f) {
        registers[3] = 0x55;
        registers[7] = 0xaa;
        reset(f);
        check(watcher_lcd_power_on(BUDGET), ERROR);
        reset(0);
        check(watcher_lcd_power_on(BUDGET), 0);
        assert(registers[3] == 0x57 && registers[7] == 0xa8);
    }
}

static void wheel(void)
{
    for (int f = 0; f <= 2; ++f) {
        reset(f);
        check(watcher_wheel_init(), f ? ERROR : 0);
        assert(f || calls == 2);
    }
    for (int state = 0; state <= 3; ++state) {
        phases[0] = phases[2] = state >> 1;
        phases[1] = state & 1;
        for (int f = 0; f <= 3; ++f) {
            reset(f);
            check(watcher_wheel_read(), f ? ERROR : state);
        }
        phases[2] ^= 1;
        reset(0);
        check(watcher_wheel_read(), -8);
    }
    // CodeCraft e9305c77 bsp_knob.c. PCNT sign by previous and next AB levels.
    static const int delta[4][4] = {
        {0, -1, 1, -3}, {1, 0, -3, -1}, {-1, -3, 0, 1}, {-3, 1, -1, 0}
    };
    reset(0);
    for (int a = -1; a <= 4; ++a)
        for (int b = -1; b <= 4; ++b)
            check(watcher_wheel_step(a, b), a < 0 || b < 0 || a > 3 || b > 3 ? -2 : delta[a][b]);
    assert(!calls);
}

static void backlight(void)
{
    for (int f = 0; f <= 3; ++f) {
        reset(f);
        check(watcher_backlight_init(), f ? ERROR : 0);
        assert(f || calls == 3);
        if (f >= 2) assert(channel == 0);
    }
    for (int i = -1; i <= 101; ++i) {
        reset(0);
        check(watcher_backlight_set(i), 0);
        assert(calls == 1 && duty == (i < 0 ? 0 : i > 100 ? 1024 : i * 1024 / 100));
    }
    reset(1);
    check(watcher_backlight_set(50), ERROR);
}

int main(void)
{
    inputs();
    lcd_power();
    wheel();
    backlight();
    touch_tests();
    mic_tests();
    recovery_tests();
    testing_battery = 1;
    battery_tests();
    testing_battery = 0;
    testing_audio = 1;
    audio_tests();
    testing_audio = 0;
#ifdef WATCHER_PANEL_TEST
    testing_panel = 1;
    panel_tests();
    testing_panel = 0;
#endif
    puts("Watcher BSP bus, button, LCD power preservation, wheel and LEDC checks passed");
}
