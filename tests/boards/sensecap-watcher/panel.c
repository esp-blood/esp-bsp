#ifdef NDEBUG
#error Panel tests require assertions
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "watcher.h"

// Seeed SenseCAP-Watcher-Firmware 8e37f7c, sensecap-watcher.h and
// sensecap-watcher.c bsp_lcd_pannel_init. Test the HAL call order.
enum op { CLAIM, INIT, ROUTE, PREPARE, STAGE, SEND, REPEAT };
struct call {
    enum op op;
    uint32_t args[6];
};
static struct call script[32];
static int length, pos, fail_at;
#ifdef WATCHER_PANEL_INIT_TEST
static int recording;
#endif

static void expect(struct call call)
{
    assert(length < 32);
    script[length++] = call;
}

static int32_t check(struct call call)
{
#ifdef WATCHER_PANEL_INIT_TEST
    if (recording) {
        expect(call);
        return 0;
    }
#endif
    assert(pos < length && call.op == script[pos].op);
    for (int i = 0; i < 6; i++) assert(call.args[i] == script[pos].args[i]);
    pos++;
    return pos == fail_at ? -7 : 0;
}

static void finish(int32_t rc)
{
    assert(blood_last_trap_code() == 0);
    assert(rc == (fail_at ? -7 : 0));
    assert(pos == (fail_at ? fail_at : length));
    pos = 0;
}

static void invalid(int32_t rc)
{
    assert(blood_last_trap_code() == 0);
    assert(rc == -1 && pos == 0);
}

int32_t panel_claim_output(int32_t pin, int32_t level, int32_t od, int32_t pull)
{
    return check((struct call){CLAIM, {pin, level, od, pull}});
}

int32_t esp32s3_qspi_init(int32_t polls)
{
    return check((struct call){INIT, {polls}});
}

int32_t esp32s3_qspi_route(int32_t clk, int32_t d0, int32_t d1,
                          int32_t d2, int32_t d3, int32_t cs)
{
    return check((struct call){ROUTE, {clk, d0, d1, d2, d3, cs}});
}

int32_t esp32s3_qspi_prepare(int32_t opcode, int32_t address, int32_t count, int32_t quad)
{
    return check((struct call){PREPARE, {opcode, address, count, quad}});
}

int32_t esp32s3_qspi_stage(int32_t index, uint32_t word)
{
    return check((struct call){STAGE, {index, word}});
}

int32_t esp32s3_qspi_send(int32_t polls)
{
    return check((struct call){SEND, {polls}});
}

int32_t esp32s3_qspi_repeat16(int32_t opcode, int32_t address, int32_t word,
                             int32_t count, int32_t polls)
{
    return check((struct call){REPEAT, {opcode, address, word, count, polls}});
}

// espressif/esp_lcd_spd2010 1.0.2, esp_lcd_spd2010.c lines 147–164 and 672–699.
// Build the wire byte stream independently of the driver's packed arguments.
static void command(int cmd, const uint8_t *bytes, int size, int quad, int polls)
{
    expect((struct call){PREPARE, {quad ? 0x32u : 0x02u, cmd << 8, size, quad}});
    for (int i = 0; i < size; i += 4) {
        uint32_t word = 0;
        for (int j = 0; j < 4 && i + j < size; ++j)
            word |= (uint32_t)bytes[i + j] << (j * 8);
        expect((struct call){STAGE, {i / 4, word}});
    }
    expect((struct call){SEND, {polls}});
}

static void window(int x, int y, int width, int height, int polls)
{
    const int right = x + width - 1;
    const int bottom = y + height - 1;
    const uint8_t columns[] = {x >> 8, x, right >> 8, right};
    const uint8_t rows[] = {y >> 8, y, bottom >> 8, bottom};
    length = 0;
    command(0x2a, columns, 4, 0, polls);
    command(0x2b, rows, 4, 0, polls);
}

#ifdef WATCHER_PANEL_INIT_TEST
// Replay all commands against a digest of the pinned 1.0.2 source and
// Watcher reset/init/mirror/on calls. Check framing, delays and short-circuit
// behavior independently of the bytes packed by tools/watcher_panel.py.
static void replay_init(void)
{
    length = pos = fail_at = 0;
    assert(watcher_panel_init_count() == 408);
    invalid(watcher_panel_init_step(-1, 1));
    invalid(watcher_panel_init_step(408, 1));
    invalid(watcher_panel_init_step(INT32_MAX, 1));
    invalid(watcher_panel_init_step(0, 0));
    invalid(watcher_panel_init_step(0, 65536));

    uint32_t digest = 2166136261u;
    for (int i = 0; i < 408; i++) {
        length = 0;
        recording = 1;
        const int delay = watcher_panel_init_step(i, 65535);
        recording = 0;
        assert(blood_last_trap_code() == 0);
        assert(delay == (i == 0 ? 20 : i == 405 ? 120 : 0));
        assert(length >= 2 && script[0].op == PREPARE);
        const uint32_t *args = script[0].args;
        const uint32_t size = args[2];
        assert(args[0] == 2 && !(args[1] & ~0xff00u) && size <= 4 && !args[3]);
        assert(length == (size ? 3 : 2));
        assert(script[length - 1].op == SEND && script[length - 1].args[0] == 65535);
        if (size) assert(script[1].op == STAGE && script[1].args[0] == 0);
        const uint32_t word = size ? script[1].args[1] : 0;
        const uint8_t record[] = {args[1] >> 8, size, delay, word, word >> 8, word >> 16, word >> 24};
        for (size_t n = 0; n < sizeof(record); n++)
            digest = (digest ^ record[n]) * 16777619u;
        for (fail_at = length; fail_at > 0; fail_at--)
            finish(watcher_panel_init_step(i, 65535));
    }
    assert(digest == 0x367a95b8u);
    puts("Watcher SPD2010 startup replay, delay contract and all HAL faults passed");
}
#endif

void panel_tests(void)
{
    length = pos = fail_at = 0;
    invalid(watcher_panel_attach(0));
    invalid(watcher_panel_attach(65536));
    invalid(watcher_panel_fill(0, 0, 8, 5, 0, 1));
    invalid(watcher_panel_fill(0, 0, 0, 1, 0, 1));
    invalid(watcher_panel_fill(0, 0, 1, -1, 0, 1));
    invalid(watcher_panel_fill(0, 0, 1, 1, -1, 1));
    invalid(watcher_panel_fill(0, 0, 1, 1, 65536, 1));
    invalid(watcher_panel_fill(0, 0, 1, 1, 0, 0));
    invalid(watcher_panel_fill(410, 411, 2, 2, 0, 1));
    invalid(watcher_panel_fill(INT32_MAX, 0, 2, 1, 0, 1));
    invalid(watcher_panel_fill(-1, 0, INT32_MAX, INT32_MAX, 0, 1));
    invalid(watcher_panel_span(0, -1, 1, 0, 0, 1));
    invalid(watcher_panel_span(0, 0, 5, 0, 0, 1));
    invalid(watcher_panel_span(0, 0, 0, 0, 0, 1));
    invalid(watcher_panel_span(409, 0, 4, 0, 0, 1));
    invalid(watcher_panel_span(0, 0, 1, 0, 0, 65536));
    invalid(watcher_panel_rect(0, 0, 1, 1, -1, 1));
    invalid(watcher_panel_rect(0, 0, 1, 1, 65536, 1));
    invalid(watcher_panel_rect(0, 0, 1, 1, 0, 65536));
    invalid(watcher_panel_rect(0, 0, 1, 1, 0, 0));
    invalid(watcher_panel_rect(0, 0, 0, 1, 0, 1));
    invalid(watcher_panel_rect(0, 0, 1, INT32_MIN, 0, 1));
    finish(watcher_panel_rect(INT32_MIN, 0, INT32_MAX, 1, 0, 1));
    finish(watcher_panel_rect(0, INT32_MAX, 1, INT32_MAX, 0, 1));
    finish(watcher_panel_rect(-1, -2, 8, 2, 0, 1));
    finish(watcher_panel_rect(412, 0, 1, 1, 0, 1));

    expect((struct call){CLAIM, {45, 1}});
    expect((struct call){CLAIM, {7, 1}});
    int lines[] = {9, 1, 14, 13};
    for (int i = 0; i < 4; ++i) expect((struct call){CLAIM, {lines[i]}});
    expect((struct call){INIT, {65535}});
    expect((struct call){ROUTE, {7, 9, 1, 14, 13, 45}});
    for (fail_at = length; fail_at >= 0; fail_at--) finish(watcher_panel_attach(65535));

    uint8_t colors[64];
    for (int i = 0; i < 32; i++) {
        colors[2*i] = 0xf8;
        colors[2*i + 1] = 0x1f;
    }
    for (int n = 1; n <= 32; ++n) {
        window(412 - n, 411, n, 1, 1);
        command(0x2c, colors, n * 2, 1, 1);
        fail_at = 0;
        finish(watcher_panel_fill(412 - n, 411, n, 1, 0xf81f, 1));
    }
    window(252, 254, 8, 4, 9);
    command(0x2c, colors, 64, 1, 9);
    for (fail_at = length; fail_at >= 0; fail_at--)
        finish(watcher_panel_fill(252, 254, 8, 4, 0xf81f, 9));

    window(0, 0, 11, 3, 9);
    expect((struct call){REPEAT, {0x32, 0x2c00, 0x1ff8, 33, 9}});
    for (fail_at = length; fail_at >= 0; fail_at--)
        finish(watcher_panel_rect(-3, -2, 14, 5, 0xf81f, 9));
    fail_at = 0;
    window(410, 411, 2, 1, 1);
    expect((struct call){REPEAT, {0x32, 0x2c00, 0xffff, 2, 1}});
    finish(watcher_panel_rect(410, 411, INT32_MAX, INT32_MAX, 65535, 1));
    window(0, 0, 412, 412, 65535);
    expect((struct call){REPEAT, {0x32, 0x2c00, 0, 169744, 65535}});
    finish(watcher_panel_rect(-1, -2, INT32_MAX, INT32_MAX, 0, 65535));

    const uint8_t rgbw[] = {0xf8, 0, 0x07, 0xe0, 0, 0x1f, 0xff, 0xff};
    for (int count = 1; count <= 4; ++count) {
        window(0, 0, count, 1, 5);
        command(0x2c, rgbw, count * 2, 1, 5);
        for (fail_at = length; fail_at >= 0; fail_at--)
            finish(watcher_panel_span(0, 0, count, 0x07e0f800, 0xffff001f, 5));
    }
    fail_at = 0;
    puts("Watcher SPI3 pads, SPD2010 windows, RGB565 bytes and HAL faults passed");
#ifdef WATCHER_PANEL_INIT_TEST
    replay_init();
#endif
}
