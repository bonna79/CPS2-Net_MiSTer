// SPDX-License-Identifier: GPL-3.0-or-later
/* Plays the FPGA of SPEC.md's mailbox through a shared file, with the mock core inside. fakefpga <file> <player> <save us> <load us> <seconds of life> [seed: a synthetic player whose inputs appear in word 16] */
#include "../src/platform.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
static volatile sig_atomic_t stop; static void sig(int s) { (void)s; stop = 1; }
int main(int c, char **v) {
    if (c < 6) return 2;
    signal(SIGTERM, sig); backend B; if (mock_open(&B, atoi(v[2]), FRAME_US, 0, 0)) return 1; now_us();
    int64_t sus = atoll(v[3]), lus = atoll(v[4]), end = now_us() + atoll(v[5]) * 1000000; static uint8_t buf[1 << 20];
    long size = B.ops.export_state(B.ops.ctx, 0, buf, sizeof buf); uint32_t stride = 0x60000; size_t len = 0x10000 + (size_t)stride * CORE_SLOTS;
    int fd = open(v[1], O_RDWR | O_CREAT | O_TRUNC, 0600); if (fd < 0 || ftruncate(fd, 0x980000 /* up to the end of the three pictures */)) { perror(v[1]); return 1; }
    volatile uint32_t *w = mmap(0, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); if (w == MAP_FAILED) return 1;
    w[1] = 1; w[2] = size; w[3] = stride; w[17] = getenv("FAKE_DIP") ? 1 : 0xffffffff; w[18] = getenv("FAKE_CRC") ? atoi(getenv("FAKE_CRC")) : 0x1234; w[19] = getenv("FAKE_OLD") ? 0 : getenv("FAKE_BUILD") ? 0xABCE : 0xABCD; w[4] = w[8] = 0; __sync_synchronize(); w[0] = 0x4E535043; uint32_t frames = 0; bot j; int hasj = c > 6; if (hasj) bot_init(&j, atoi(v[6]), 1); unsigned long n[5] = {0}; int bad = 0;
    while (!stop && now_us() < end) {
        uint32_t s = w[4]; if (s == w[8]) { struct timespec t = {0, 20000}; nanosleep(&t, 0); continue; }
        __sync_synchronize(); uint32_t cm = w[5], in = w[6], op = cm & 255, slot = cm >> 8 & 255, r = 0; volatile uint8_t *st = (volatile uint8_t *)w + 0x10000 + (size_t)slot * stride; int64_t t = now_us(), cost = 0;
        if (slot >= CORE_SLOTS || !op || op > 4 || s != w[8] + 1) { r = 1; bad++; }
        else { n[op]++;
            if (op == 1) { B.ops.save(B.ops.ctx, slot); B.ops.export_state(B.ops.ctx, slot, buf, sizeof buf); memcpy((void *)st, buf, size); cost = sus; }
            else if (op == 2) { memcpy(buf, (void *)st, size); B.ops.import_state(B.ops.ctx, slot, buf, size); B.ops.load(B.ops.ctx, slot); cost = lus; }
            else if (op == 3) { B.ops.run_frame(B.ops.ctx, in & 0xffff, in >> 16, cm >> 16 & 1); w[10] = ++frames; if (hasj) w[16] = bot_next(&j); }
            if (op == 1 || op == 2) { uint32_t q[4]; if (getenv("FAKE_DAMAGE") && n[1] > 50 && op == 2) buf[100] ^= 1; state_sum(buf, size, q); for (int i = 0; i < 4; i++) w[12 + i] = q[i]; }
            if (cost) sleep_until(t + cost);
            if (op == 1 || op == 2) w[11] = (now_us() - t) * CLK96; }
        w[9] = r; __sync_synchronize(); w[8] = s;
        if (op == 4 && !r) break;
    }
    fprintf(stderr, "fakefpga: save %lu load %lu run %lu release %lu bad %d\n", n[1], n[2], n[3], n[4], bad); return bad != 0;
}
