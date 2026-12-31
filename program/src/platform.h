/* Clock shared by the match program and its back ends. GPL-3.0-or-later
   Virtual time: scale S makes one virtual second last S real seconds, so that a core simulated hundreds of times slower than the
   hardware still sees one frame = 16.8 ms. On the console S = 1 and virtual = real. */
#pragma once
#include <stdint.h>
#include "core_if.h"
#define CLK96 96                          /* clk96 cycles per us */
#define FRAME_CYCLES 1609728
#define FRAME_US 16768                    /* 1609728 / 96 */
int64_t now_us(void);                     /* virtual us, with the offset and drift given for the tests */
int64_t real_ns(void);
void sleep_until(int64_t virtual_us);
extern void (*g_after_post)(void); extern double g_scale, g_ppm; extern int64_t g_clock_off;
typedef struct backend { core_ops ops; void (*last_run)(void *ctx, char *txt, int max); int (*local_input)(void *ctx, core_input_t *in); void (*notice)(void *ctx, const char *line1, const char *line2); /* two lines on the picture, only while the core is stopped */ int posts_first; /* run_frame calls g_after_post once the core is working */ uint32_t id[3]; /* of the running machine, compared before the match: DIP switches, CRC of the ROM file, build of the core */ void (*close)(void *ctx); } backend;
int mock_open(backend *b, int player, int64_t frame_us, int64_t save_us, int64_t load_us);
/* the checksum that the FPGA keeps in words 12-15: of the 64-bit words of a state, len a multiple of 8 */
void state_sum(const void *buf, long len, uint32_t s[4]); uint64_t sum_hash(const uint32_t s[4]);
int mbox_open(backend *b, const char *dev, uint64_t base);
#ifdef WITH_REAL
#ifdef __cplusplus
extern "C"
#endif
int real_open(backend *b, int player);
#endif
/* synthetic players, for tests: call number k gives the input for frame k + delay */
typedef struct { uint64_t s; core_input_t cur; int left[6]; double rate; } bot;
void bot_init(bot *b, uint64_t seed, double rate);
core_input_t bot_next(bot *b);
