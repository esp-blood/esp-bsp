#ifdef NDEBUG
#error Microphone tests require assertions
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "watcher.h"

// Seeed 8e37f7cc sensecap-watcher.h and ES7243E rev 2.0 pp. 13–26.
enum { ADDR = 0x14, SRC = 0x3fcb0000, BUF = 0x3fcb2000, POLLS = 150 };
static int regs[256], nreads, nwrites, calls, claimed, fault, dma, mismatch;

static void reset(void)
{
    memset(regs, 0, sizeof regs);
    nreads = nwrites = calls = claimed = fault = dma = mismatch = 0;
    regs[0xfd] = 0x7a;
    regs[0xfe] = 0x43;
    regs[0x16] = 255;
    regs[0x0b] = 0xc0;
}

int32_t mic_claim(int32_t pull)
{
    assert(!pull && !claimed++);
    return 0;
}

int32_t mic_read(int32_t reg, int32_t polls)
{
    assert(reg >= 0 && reg < 256 && polls == POLLS);
    ++nreads;
    if (++calls == fault) return -6;
    return regs[reg] ^ (mismatch && reg == 0x0b ? 1 : 0);
}

int32_t mic_write(int32_t reg, int32_t value, int32_t polls)
{
    assert(nreads >= 2 && claimed && reg >= 0 && reg < 0xfd && polls == POLLS);
    assert(value >= 0 && value <= 255);
    ++nwrites;
    regs[reg] = value;
    return ++calls == fault ? -6 : 0;
}

int32_t esp32s3_i2s_level(int32_t din, uint32_t src, uint32_t scratch, int32_t polls)
{
    assert(claimed && din == 15 && src == SRC && scratch == BUF && polls == POLLS);
    assert(regs[0] == 0x80 && regs[1] == 0x3a && regs[0x0b] == 0x8c);
    assert(regs[0x16] == 0 && regs[0x21] == 0x19);
    assert(!dma++);
    return ++calls == fault ? -5 : 857;
}

static void stopped(void)
{
    assert((regs[0x0b] & 0xc0) == 0xc0 && regs[0x16] == 255);
    assert(regs[0] == 0x1e && !regs[1] && !regs[0x17]);
}

void mic_tests(void)
{
    reset();
    assert(watcher_mic_level(SRC, BUF, 0) == -1);
    assert(watcher_mic_level(SRC, BUF, 65536) == -1);
    assert(watcher_mic_level(SRC, SRC + 4088, POLLS) == -1);
    assert(watcher_mic_level(0x3fcffffc, BUF, POLLS) == -1);
    assert(watcher_mic_level(SRC, BUF + 1, POLLS) == -1);
    assert(!calls && !claimed);
    regs[0xfd] ^= 1;
    assert(watcher_mic_level(SRC, BUF, POLLS) == -8 && !nwrites && !claimed);
    reset();
    regs[0xfe] ^= 1;
    assert(watcher_mic_level(SRC, BUF, POLLS) == -8 && !nwrites && !claimed);
    reset();
    assert(watcher_mic_level(SRC, BUF, POLLS) == 857 && dma == 1);
    stopped();
    int total = calls;
    for (int i = 1; i <= total; ++i) {
        reset();
        fault = i;
        int rc = watcher_mic_level(SRC, BUF, POLLS);
        assert(rc < 0 && !blood_last_trap_code());
        if (i <= 2) assert(!nwrites && !claimed);
        else if (!dma || rc == -5) stopped();
    }
    reset();
    mismatch = 1;
    assert(watcher_mic_level(SRC, BUF, POLLS) < 0 && !dma);
    stopped();
    puts("ES7243E ID, right slot, fault injection and shutdown passed");
}
