#ifdef NDEBUG
#error Speaker tests require assertions
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "watcher.h"

// Seeed Watcher schematic 3ca69aef, U14, U12, U19. ES8311 rev 10.0 §8.
enum { DAC = 0x18, EXP = 0x21, PA = 16, POLLS = 127, IO_ERROR = -4 };
enum { SRC = 0x3fcb0000, LENGTH = 4080, DESC = SRC + 4096 };
static struct {
    uint8_t reg[256], latch, dir;
    int count, fault, drop, dma, clock, route, pins, tx, enabled, stuck, released;
    int tx_error, lost_shutdown, blocks, fail_at;
    uint32_t time, start;
} audio;

static int reply(int result)
{
    assert(++audio.count < 1000);
    return audio.fault == audio.count ? IO_ERROR : result;
}

int32_t audio_capture(int32_t polls)
{
    assert(polls == POLLS);
    if (!audio.stuck) audio.time += 1000;
    return reply(0);
}

uint32_t audio_ticks(void) { return audio.time; }

int32_t audio_read(int32_t addr, int32_t index, int32_t polls)
{
    assert(polls == POLLS && index >= 0 && index <= 255);
    if (addr == DAC) return reply(audio.reg[index]);
    assert(addr == EXP && (index == 3 || index == 7));
    return reply(index == 3 ? audio.latch : audio.dir);
}

int32_t audio_write(int32_t addr, int32_t index, int32_t value, int32_t polls)
{
    assert(polls == POLLS && value >= 0 && value < 256);
    if (addr == DAC) {
        assert(index >= 0 && index <= 0x45 && audio.route);
        assert(audio.reg[0xfd] == 0x83 && audio.reg[0xfe] == 0x11);
        if (index != audio.drop) audio.reg[index] = value;
    } else {
        assert(addr == EXP);
        if (index == 7) {
            assert(!(audio.latch & PA) && value == (audio.dir & ~PA));
            audio.dir = value;
        } else {
            assert(index == 3 && !((value ^ audio.latch) & ~PA));
            if (value & PA) {
                assert(!(audio.dir & PA) && audio.route);
                assert(audio.reg[0x31] == 0x60 && audio.reg[0x32] == 0x8f);
                assert(audio.reg[9] == 0x0c && audio.reg[0x12] == 0);
                assert(!(audio.reg[0x44] & 0x80));
                audio.start = audio.time;
                ++audio.enabled;
            }
            if (audio.lost_shutdown && audio.enabled && !(value & PA)) {
                audio.lost_shutdown = 0;
                return IO_ERROR;
            }
            if (audio.drop != 0x103) audio.latch = value;
        }
    }
    // A transfer error can follow a successful write to either chip.
    return reply(0);
}

int32_t esp32s3_dma_enable(void)
{
    assert(!(audio.latch & PA) && !(audio.dir & PA));
    audio.dma = 1;
    return reply(0);
}

int32_t esp32s3_i2s_init(int32_t polls)
{
    assert(audio.dma && polls == POLLS);
    audio.clock = 1;
    return reply(0);
}

int32_t audio_claim(int32_t pin, int32_t initial, int32_t od, int32_t pull)
{
    assert(!initial && !od && !pull && pin >= 0 && pin < 20);
    if (audio.route) {
        assert(pin == 10 && !(audio.latch & PA));
        assert(audio.reg[0] == 0x1f && audio.reg[1] == 0);
        audio.released = 1;
    }
    audio.pins |= 1 << pin;
    return reply(0);
}

int32_t esp32s3_i2s_route(int32_t mclk, int32_t bclk, int32_t ws, int32_t dout)
{
    assert(audio.clock && mclk == 10 && bclk == 11 && ws == 12 && dout == 16);
    assert(audio.pins == ((1 << 10) | (1 << 11) | (1 << 12) | (1 << 16)));
    audio.route = 1;
    return reply(0);
}

int32_t esp32s3_i2s_write(uint32_t src, uint32_t size, uint32_t desc, int32_t polls)
{
    assert(src == SRC + (uint32_t)audio.tx * LENGTH && size == LENGTH && polls == POLLS);
    assert(desc == (audio.blocks > 1 ? SRC + 32768 : DESC));
    assert(audio.enabled && audio.latch & PA && audio.time - audio.start >= 10000);
    assert(!audio.reg[0x31] && audio.reg[0x32] == 0x8f);
    assert(audio.reg[0] == 0x80 && audio.reg[4] == 0x20 && audio.reg[7] & 0x10);
    assert(++audio.tx <= audio.blocks);
    if (audio.tx == audio.fail_at) return -2;
    return reply(audio.tx_error);
}

static void prepare(int failure)
{
    memset(&audio, 0, sizeof audio);
    audio.blocks = 1;
    audio.time = UINT32_MAX - 2000;
    audio.latch = 0x96;
    audio.dir = 0xfd;
    audio.reg[0xfd] = 0x83;
    audio.reg[0xfe] = 0x11;
    audio.reg[0x32] = 0xff;
    audio.reg[0x12] = 2;
    audio.fault = failure;
    audio.drop = -1;
}

static int play(void)
{
    int status = watcher_speaker_play(SRC, LENGTH, DESC, POLLS);
    assert(!blood_last_trap_code());
    assert((audio.latch & ~PA) == 0x86 && (audio.dir & ~PA) == 0xed);
    if (audio.enabled) assert(!(audio.latch & PA));
    return status;
}

void audio_tests(void)
{
    prepare(0);
    assert(watcher_speaker_play(SRC, LENGTH, DESC, 0) == -1);
    assert(watcher_speaker_play(SRC, LENGTH, DESC, 65536) == -1);
    assert(watcher_speaker_play(SRC, LENGTH, SRC + 4, POLLS) == -1);
    assert(watcher_speaker_play(SRC + 1, LENGTH, DESC, POLLS) == -1);
    assert(watcher_speaker_play(SRC, 4096, DESC, POLLS) == -1);
    assert(watcher_speaker_play(SRC, 0, DESC, POLLS) == -1);
    assert(watcher_speaker_play(UINT32_MAX - 3, LENGTH, DESC, POLLS) == -1);
    assert(!audio.count);
    assert(!play() && audio.tx == 1 && audio.enabled == 1 && audio.released);
    assert(audio.reg[0x31] == 0x60 && audio.reg[0x12] == 2);
    int total = audio.count;
    for (int i = 1; i <= total; ++i) {
        prepare(i);
        assert(play() < 0);
    }
    for (int id = 0xfd; id <= 0xfe; ++id) {
        prepare(0);
        audio.reg[id] ^= 1;
        assert(play() == -8 && !audio.enabled);
    }
    int drops[] = {0x103, 0x31, 0x32, 9, 0x12};
    for (int i = 0; i < 5; ++i) {
        prepare(0);
        audio.drop = drops[i];
        assert(play() < 0 && !audio.enabled);
    }
    prepare(0);
    audio.tx_error = -5;
    assert(play() == -5 && audio.tx && !audio.released);
    prepare(0);
    audio.lost_shutdown = 1;
    assert(play() == -10 && audio.tx && !audio.lost_shutdown);
    prepare(0);
    audio.stuck = 1;
    assert(play() == -2 && !audio.enabled);
    prepare(0);
    assert(watcher_speaker_sequence(SRC, 0, DESC, POLLS) == -1);
    assert(watcher_speaker_sequence(SRC, 9, DESC, POLLS) == -1);
    assert(watcher_speaker_sequence(SRC, 2, DESC, POLLS) == -1);
    assert(watcher_speaker_sequence(0x3fcff000, 2, DESC, POLLS) == -1);
    assert(!audio.count);
    for (int failure = 0; failure <= 8; ++failure) {
        prepare(0);
        audio.blocks = 8;
        audio.fail_at = failure;
        int value = watcher_speaker_sequence(SRC, 8, SRC + 32768, POLLS);
        assert(value == (failure ? -2 : 0));
        assert(audio.tx == (failure ? failure : 8));
        assert(audio.enabled == 1 && audio.released && !(audio.latch & PA));
        assert(audio.reg[0x31] == 0x60);
    }
    puts("Watcher speaker identity, interlocks, DMA, mute and fault shutdown passed");
}
