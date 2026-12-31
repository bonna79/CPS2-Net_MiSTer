/* Mailbox in DDR3, SPEC.md. Untested on hardware: only against tools/fakefpga. GPL-3.0-or-later */
#include "platform.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "picture.h"
#include <time.h>
#include <unistd.h>
typedef struct { volatile uint32_t *pic; volatile uint32_t *w; size_t len; uint32_t size, stride, seq; int fd; uint32_t cs[CORE_SLOTS][4]; } mbox;
void state_sum(const void *buf, long len, uint32_t s[4]) { const char *p = buf; memset(s, 0, 16); for (long i = 0; i + 8 <= len; i += 8) { uint32_t v[2]; memcpy(v, p + i, 8); s[2] += s[0]; s[3] += s[1]; s[0] += v[0]; s[1] += v[1]; } }
uint64_t sum_hash(const uint32_t s[4]) { uint64_t x = 1469598103934665603ull; for (int i = 0; i < 4; i++) { x ^= s[i]; x *= 1099511628211ull; x ^= x >> 29; } return x; }
#define STATES 0x10000
#define BARRIER() __sync_synchronize()
static int cmd(mbox *m, uint32_t c, uint32_t in) {
    m->w[5] = c; m->w[6] = in; BARRIER(); m->w[4] = ++m->seq; BARRIER();
    int64_t t0 = real_ns();
    if ((c & 255) == 3) {                                    /* the core is already working: now there is time to send this frame's input */
        if (g_after_post) g_after_post();
        int64_t left = 15500000 - (real_ns() - t0); struct timespec t = {0, left}; if (left > 0) nanosleep(&t, 0);
    }        /* a frame takes 16.77 ms: do not poll all the time */
    while (m->w[8] != m->seq) { int64_t d = real_ns() - t0; if (d > 500000000 * g_scale) { fprintf(stderr, "mailbox: command %x not completed in 500 ms\n", c); return -1; } if (d > 20000) { struct timespec t = {0, 20000}; nanosleep(&t, 0); } }
    BARRIER(); int r = m->w[9]; if (r) fprintf(stderr, "mailbox: command %x result %d\n", c, r); return r;
}
/* the FPGA sums every state that it saves or loads: the ARM does not have to read hundreds of KB of uncached memory */
static int x_save(void *c, int s) { mbox *m = c; int r = cmd(m, 1 | s << 8, 0); for (int i = 0; i < 4; i++) m->cs[s][i] = m->w[12 + i]; return r; }
static int x_load(void *c, int s) { mbox *m = c; int r = cmd(m, 2 | s << 8, 0); for (int i = 0; i < 4 && !r; i++) if (m->cs[s][i] != m->w[12 + i]) { fprintf(stderr, "mailbox: state %d damaged in DDR3\n", s); r = -1; } return r; }
static int x_run(void *c, core_input_t a, core_input_t b, int h) { return cmd(c, 3 | (h ? 1 << 16 : 0), (uint32_t)b << 16 | a); }
/* /dev/mem opened with O_SYNC is device memory on ARM: only aligned accesses, so no memcpy */
static volatile uint32_t *slot(mbox *m, int s) { return m->w + (STATES + (size_t)s * m->stride) / 4; }
static int x_hash(void *c, int s, uint64_t *h) { *h = sum_hash(((mbox *)c)->cs[s]); return 0; }
static long x_exp(void *c, int s, void *b, long max) { mbox *m = c; if (max < (long)m->size) return -1; volatile uint32_t *p = slot(m, s); for (uint32_t i = 0; i < m->size / 4; i++) { uint32_t v = p[i]; memcpy((char *)b + 4 * i, &v, 4); } return m->size; }
static int x_imp(void *c, int s, const void *b, long l) { mbox *m = c; if (l != (long)m->size) return -1; volatile uint32_t *p = slot(m, s); for (uint32_t i = 0; i < m->size / 4; i++) { uint32_t v; memcpy(&v, (const char *)b + 4 * i, 4); p[i] = v; } BARRIER(); state_sum(b, l, m->cs[s]); return 0; }
/* in net mode the core only sees the mailbox: the FPGA keeps what the local player presses in word 16, active high */
static int x_local(void *c, core_input_t *in) { mbox *m = c; *in = m->w[16] & 0xfff; return 0; }
/* The picture of a net game is read all the time from three buffers of 512 KB, 384x224 pixels in lines of 512 words 0x00RRGGBB (rtl/ss_vid.v).
   While the core is stopped the last picture stays there: writing in it puts a notice on every output. The next frame of the game covers it */
#define PICTURE 0x800000
#define PIC_LEN 0x180000
static void x_notice(void *c, const char *a, const char *b) { mbox *m = c; for (int n = 0; n < 3; n++) draw_notice(m->pic + n * 0x20000, a, b); BARRIER(); }
static void x_close(void *c) { mbox *m = c; if (m->pic) munmap((void *)m->pic, PIC_LEN); cmd(m, 4, 0); munmap((void *)m->w, m->len); close(m->fd); free(m); }
int mbox_open(backend *b, const char *dev, uint64_t base) {
    mbox *m = calloc(1, sizeof *m); if (!m) return -1;
    m->fd = open(dev, O_RDWR | O_SYNC); if (m->fd < 0) { perror(dev); free(m); return -1; }
    volatile uint32_t *h = mmap(0, STATES, PROT_READ | PROT_WRITE, MAP_SHARED, m->fd, (off_t)base); if (h == MAP_FAILED) { perror("mmap"); goto bad; }
    int ok = 0; for (int i = 0; i < 1000 && !ok; i++) { if (h[0] == 0x4E535043) ok = 1; else usleep(1000); }
    BARRIER(); m->size = h[2]; m->stride = h[3]; m->seq = h[8]; uint32_t ver = h[1]; munmap((void *)h, STATES);
    if (!ok || ver != 1 || m->size < 4 || m->size % 4 || m->stride % 4 || m->size % 8 || m->stride < m->size || m->stride > (16u << 20)) { fprintf(stderr, "mailbox: not ready or bad header (version %u, size %u, stride %u)\n", ver, m->size, m->stride); goto bad; }
    m->len = STATES + (size_t)m->stride * CORE_SLOTS; m->w = mmap(0, m->len, PROT_READ | PROT_WRITE, MAP_SHARED, m->fd, (off_t)base); if (m->w == MAP_FAILED) { perror("mmap"); goto bad; }
    memset(b, 0, sizeof *b); b->ops = (core_ops){m, x_save, x_load, x_run, x_hash, x_exp, x_imp}; b->close = x_close; b->local_input = x_local;
    struct stat st; if (!fstat(m->fd, &st) && (S_ISCHR(st.st_mode) || st.st_size >= (off_t)base + PICTURE + PIC_LEN)) { m->pic = mmap(0, PIC_LEN, PROT_READ | PROT_WRITE, MAP_SHARED, m->fd, (off_t)base + PICTURE); if (m->pic == MAP_FAILED) m->pic = 0; else b->notice = x_notice; } b->posts_first = 1;
    for (int i = 0; i < 3; i++) b->id[i] = m->w[17 + i];
    if (!b->id[2]) { fprintf(stderr, "mailbox: this core is too old, it does not report pads, ROM and build\n"); munmap((void *)m->w, m->len); goto bad; }
    return 0;
bad: close(m->fd); free(m); return -1;
}
