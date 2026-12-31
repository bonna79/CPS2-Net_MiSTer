/* GPL-3.0-or-later */
#include "platform.h"
#include <time.h>
#include <errno.h>
#include <string.h>
void (*g_after_post)(void);
double g_scale = 1, g_ppm = 0; int64_t g_clock_off = 0; static int64_t t_zero;
int64_t real_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ll + t.tv_nsec; }
static double rate(void) { return (1 + g_ppm * 1e-6) / (1000 * g_scale); }
int64_t now_us(void) { if (!t_zero) t_zero = real_ns(); return g_clock_off + (int64_t)((real_ns() - t_zero) * rate()); }
void sleep_until(int64_t v) {
    int64_t t = t_zero + (int64_t)((v - g_clock_off) / rate()) + 1; struct timespec ts = {t / 1000000000, t % 1000000000};
    if (t <= real_ns()) return;
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, 0) == EINTR) ;
}
static uint32_t rnd(bot *b) { b->s ^= b->s << 13; b->s ^= b->s >> 7; b->s ^= b->s << 17; return b->s >> 32; }
static double u01(bot *b) { return rnd(b) / 4294967296.0; }
void bot_init(bot *b, uint64_t seed, double r) { memset(b, 0, sizeof *b); b->s = seed * 0x9e3779b97f4a7c15ull + 0x1234567; b->rate = r; for (int i = 0; i < 8; i++) rnd(b); }
/* direction held 12 frames on average, each of the 6 buttons pressed 0.6 times per second for 3 to 6 frames; "rate" multiplies both frequencies */
core_input_t bot_next(bot *b) {
    static const uint8_t dir[10] = {0, 1, 2, 1, 2, 4, 5, 6, 8, 0};      /* bit 0 right, 1 left, 2 down, 3 up */
    if (u01(b) < b->rate / 12) b->cur = (b->cur & ~15) | dir[rnd(b) % 10];
    for (int i = 0; i < 6; i++) { if (b->left[i]) { if (!--b->left[i]) b->cur &= ~(16 << i); } else if (u01(b) < b->rate * 0.01) { b->cur |= 16 << i; b->left[i] = 3 + rnd(b) % 4; } }
    return b->cur;
}
