#ifdef NDEBUG
#error Touch tests require assertions
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "watcher.h"

// Seeed SenseCAP-Watcher-Firmware 8e37f7cc, sensecap-watcher.h and
// bsp_touch_indev_init. Address and packets below follow Espressif
// esp-iot-solution 1f855ac0, components/display/lcd_touch/
// esp_lcd_touch_spd2010/{include/esp_lcd_touch_spd2010.h,esp_lcd_touch_spd2010.c}.
// Each script row is a separate write or raw read, in wire byte order.
enum { SDA = 39, SCL = 38, ADDRESS = 0x53, POLLS = 23, FAULT = -4 };
struct packet {
    int length;
    uint8_t data[32];
};
#define TX(...) {-(int)sizeof((uint8_t[]){__VA_ARGS__}), {__VA_ARGS__}}
#define RX(...) {(int)sizeof((uint8_t[]){__VA_ARGS__}), {__VA_ARGS__}}
#define STATUS TX(0x20, 0)
#define FRAME TX(0, 3)
#define DONE TX(0xfc, 2), RX(0, 0, 0, 0, 0, 0x82, 0, 0)
#define CLEAR TX(2, 0, 1, 0)
#define LENGTH(a) (int)(sizeof(a) / sizeof(*(a)))

static struct bus {
    const struct packet *script;
    int length, pos, index, count, fail, init, low;
    uint32_t time, last;
} bus;

static int result(int value)
{
    ++bus.count;
    assert(bus.count < 3000 && (!bus.fail || bus.count <= bus.fail));
    return bus.count == bus.fail ? FAULT : value;
}

int32_t touch_claim(int32_t pin, int32_t initial, int32_t od, int32_t pull)
{
    assert(bus.init < 2 && pin == (bus.init ? SCL : SDA) && initial == 1 && od == 1 && pull == 1);
    ++bus.init;
    return result(0);
}

int32_t touch_line(int32_t pin)
{
    assert(bus.init == 2 || bus.init == 3);
    assert(pin == (bus.init == 2 ? SDA : SCL));
    ++bus.init;
    return result(bus.low != pin);
}

int32_t esp32s3_i2c_enable(void)
{
    assert(bus.init == 4 && !bus.low);
    ++bus.init;
    return result(0);
}

int32_t esp32s3_i2c_init(int32_t xtal, int32_t hz)
{
    assert(bus.init == 5 && xtal == 40000000 && hz == 400000);
    ++bus.init;
    return result(0);
}

int32_t esp32s3_i2c_route_claimed(int32_t scl, int32_t sda)
{
    assert(bus.init == 6 && scl == SCL && sda == SDA);
    ++bus.init;
    return result(0);
}

extern int testing_battery;
int32_t battery_capture(int32_t polls);
uint32_t battery_ticks(void);
extern int testing_recovery;
int32_t recovery_capture(int32_t polls);
uint32_t recovery_ticks(void);
extern int testing_audio;
int32_t audio_capture(int32_t polls);
uint32_t audio_ticks(void);

int32_t esp32s3_timer_capture(int32_t polls)
{
    if (testing_recovery) return recovery_capture(polls);
    if (testing_battery) return battery_capture(polls);
    if (testing_audio) return audio_capture(polls);
    assert(polls == POLLS);
    bus.time += 100;
    return result(0);
}

uint32_t esp32s3_timer_low(void)
{
    if (testing_recovery) return recovery_ticks();
    if (testing_battery) return battery_ticks();
    if (testing_audio) return audio_ticks();
    return bus.time;
}

static const uint8_t *packet(int length)
{
    assert(!bus.index && bus.pos < bus.length);
    const struct packet *p = bus.script + bus.pos++;
    assert(p->length == length && bus.time - bus.last >= 200);
    bus.last = bus.time;
    return p->data;
}

int32_t esp32s3_i2c_write_reg(int32_t address, int32_t reg, int32_t value, int32_t polls)
{
    assert(address == ADDRESS && polls == POLLS);
    const uint8_t *bytes = packet(-2);
    assert(bytes[0] == reg && bytes[1] == value);
    return result(0);
}

int32_t esp32s3_i2c_write_begin(int32_t address, int32_t reg, int32_t count)
{
    assert(address == ADDRESS && count == 3 && !bus.index && bus.pos < bus.length);
    assert(bus.script[bus.pos].length == -4 && bus.script[bus.pos].data[0] == reg);
    bus.index = 1;
    return result(0);
}

int32_t esp32s3_i2c_write_push(uint32_t word, int32_t count)
{
    assert(bus.index == 1 && count == 3);
    for (int i = 0; i < count; ++i)
        assert((uint8_t)(word >> (8 * i)) == bus.script[bus.pos].data[bus.index++]);
    return result(0);
}

int32_t esp32s3_i2c_write_commit(int32_t polls)
{
    assert(bus.index == 4 && polls == POLLS);
    bus.index = 0;
    packet(-4);
    return result(0);
}

int32_t esp32s3_i2c_read_raw(int32_t address, int32_t count, int32_t polls)
{
    assert(address == ADDRESS && count > 0 && count <= 32 && polls == POLLS);
    packet(count);
    bus.index = -count;
    return result(0);
}

int32_t esp32s3_i2c_read_byte(void)
{
    assert(bus.index < 0);
    const struct packet *p = &bus.script[bus.pos - 1];
    return result(p->data[p->length + bus.index++]);
}

static void replay(int init, const struct packet *script, int length, int expected)
{
    int failures = 0;
    for (int fault = 0; fault <= failures; ++fault) {
        bus = (struct bus){.script = script, .length = length, .fail = fault,
                           .time = UINT32_MAX - 120};
        int rc = init ? watcher_touch_init(POLLS) : watcher_touch_read(POLLS);
        assert(!blood_last_trap_code());
        if (fault) {
            assert(rc == FAULT && bus.count == fault);
        } else {
            assert(rc == expected && bus.pos == bus.length);
            if (expected >= 0) {
                assert(!bus.index && bus.time - bus.last >= 200);
                failures = bus.count; // One injected failure at each HAL boundary.
            }
        }
    }
}

#define REPORT(expected, ...) do { \
    const struct packet packets[] = {__VA_ARGS__}; \
    replay(0, packets, LENGTH(packets), expected); \
} while (0)

void touch_tests(void)
{
    const struct packet probe[] = {TX(0x26, 0), {18, {0}}};
    assert(watcher_touch_init(0) == -1 && watcher_touch_init(65536) == -1);
    assert(watcher_touch_read(0) == -1 && watcher_touch_read(65536) == -1);
    assert(!bus.count && !blood_last_trap_code());
    for (int pin = SCL; pin <= SDA; ++pin) {
        bus = (struct bus){.low = pin};
        assert(watcher_touch_init(POLLS) == -8 && !blood_last_trap_code());
    }
    replay(1, probe, LENGTH(probe), 0);

    // BIOS, CPU handoff, running idle, auxiliary report and gesture.
    REPORT(0, STATUS, RX(0, 0x40, 0, 0), CLEAR, TX(4, 0, 1, 0));
    REPORT(0, STATUS, RX(0, 0x20, 0, 0), TX(0x50, 0, 0, 0), TX(0x46, 0, 0, 0), CLEAR);
    REPORT(0, STATUS, RX(0, 8, 0, 0), CLEAR);
    REPORT(0, STATUS, RX(8, 8, 4, 0), CLEAR);
    REPORT(0, STATUS, RX(2, 8, 7, 0), FRAME, RX(0, 0, 0, 0, 0xf6, 0, 3), DONE, CLEAR);

    // Four header bytes followed by six per contact. Check both high
    // nibbles independently, the origin, zero pressure and contact order.
    REPORT(1, STATUS, RX(1, 8, 10, 0), FRAME, RX(1, 2, 3, 4, 0, 0, 0, 0, 1, 0), DONE, CLEAR);
    REPORT(0, STATUS, RX(1, 8, 10, 0), FRAME, RX(0, 0, 0, 0, 0, 1, 1, 0, 0, 3), DONE, CLEAR);
    REPORT(1 + 411 + 512 * 7, STATUS, RX(1, 8, 16, 0), FRAME,
           RX(0, 0, 0, 0, 0, 1, 2, 0, 0, 0, 10, 155, 7, 0x10, 255, 0), DONE, CLEAR);
    REPORT(1 + 6 + 512 * 411, STATUS, RX(1, 8, 16, 0), FRAME,
           RX(0, 0, 0, 0, 3, 6, 155, 1, 50, 0, 4, 7, 9, 0, 60, 0),
           TX(0xfc, 2), RX(0, 0, 32, 0, 0, 0, 0, 0), FRAME, {32, {0}}, DONE, CLEAR);

    // CodeCraft e9305c77, esp_lcd_touch_spd2010.c tp_read_data.
    // This BSP caps both frame and continuation reads at one FIFO.
    REPORT(-8, STATUS, RX(1, 8, 4, 0));
    REPORT(-8, STATUS, RX(1, 8, 33, 0));
    REPORT(-8, STATUS, RX(1, 8, 10, 1));
    REPORT(-8, STATUS, RX(1, 8, 9, 0), FRAME, {9, {0}});
    REPORT(-8, STATUS, RX(1, 8, 10, 0), FRAME, RX(0, 0, 0, 0, 11, 1, 1, 0, 1, 0));
    REPORT(-8, STATUS, RX(1, 8, 10, 0), FRAME, RX(0, 0, 0, 0, 0, 156, 0, 0x10, 1, 0));
    REPORT(-8, STATUS, RX(1, 8, 10, 0), FRAME, RX(0, 0, 0, 0, 0, 0, 156, 1, 1, 0));
    REPORT(-8, STATUS, RX(1, 8, 10, 0), FRAME, {10, {0}}, TX(0xfc, 2), RX(0, 0, 33, 0, 0, 0, 0, 0));
    REPORT(-8, STATUS, RX(1, 8, 10, 0), FRAME, {10, {0}}, TX(0xfc, 2), RX(0, 0, 1, 0, 0, 1, 0, 0));
    struct packet stuck[4 + 16 * 4] = {STATUS, RX(1, 8, 10, 0), FRAME, {10, {0}}};
    for (int i = 4; i < LENGTH(stuck); i += 4) {
        stuck[i] = (struct packet)TX(0xfc, 2);
        stuck[i+1] = (struct packet)RX(0, 0, 1, 0, 0, 0, 0, 0);
        stuck[i+2] = (struct packet)FRAME;
        stuck[i+3] = (struct packet)RX(0);
    }
    replay(0, stuck, LENGTH(stuck), -2);
    puts("Watcher touch passed I2C1 wire replay, input bounds, wait and fault checks");
}
