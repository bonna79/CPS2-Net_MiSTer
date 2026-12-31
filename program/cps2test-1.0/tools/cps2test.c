/* cps2test: first test of the save engine on one real MiSTer, no network. GPL-3.0-or-later
   cps2test clear                  : wipes the mailbox header, so that an old one can not be mistaken for a new core
   cps2test run [seconds] [depth]  : plays normally with the local pad through the mailbox and, every half second, goes back <depth> frames and runs them
                                     again with the same inputs. The state must be the same bit by bit. The core then goes back to running free. */
#include "../src/platform.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
static volatile sig_atomic_t stop; static void on_sig(int s) { (void)s; stop = 1; }
typedef struct { const char *name; long n; double sum, min, max; } tm_;
static void add(tm_ *t, int64_t ns) { double u = ns / 1000.0; if (!t->n || u < t->min) t->min = u; if (!t->n || u > t->max) t->max = u; t->sum += u; t->n++; }
static void show(tm_ *t) { if (t->n) printf("%-34s n %6ld  mean %9.1f  min %9.1f  max %9.1f us\n", t->name, t->n, t->sum / t->n, t->min, t->max); }
int main(int c, char **v) {
    const char *dev = getenv("CPSNET_DDR_DEV") ? getenv("CPSNET_DDR_DEV") : "/dev/mem"; uint64_t base = getenv("CPSNET_DDR_BASE") ? strtoull(getenv("CPSNET_DDR_BASE"), 0, 0) : 0x3E000000;
    if (getenv("CPSNET_SCALE")) g_scale = atof(getenv("CPSNET_SCALE"));
    setvbuf(stdout, 0, _IOLBF, 0); signal(SIGINT, on_sig); signal(SIGTERM, on_sig);
    if (c == 2 && !strcmp(v[1], "clear")) {
        int fd = open(dev, O_RDWR | O_SYNC); if (fd < 0) { perror(dev); return 4; }
        volatile uint32_t *w = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)base); if (w == MAP_FAILED) { perror("mmap"); return 4; }
        for (int i = 0; i < 32; i++) w[i] = 0;
        printf("mailbox cleared\n"); return 0;
    }
    if (c < 2 || strcmp(v[1], "run")) { fprintf(stderr, "cps2test clear | cps2test run [seconds] [depth 1-6]\n"); return 1; }
    long frames = (long)((c > 2 ? atof(v[2]) : 60) * 1e6 / FRAME_US); int D = c > 3 ? atoi(v[3]) : 3, every = getenv("TEST_EVERY") ? atoi(getenv("TEST_EVERY")) : 30; if (frames < 1 || D < 1 || D > 6 || every < D) return 1;
    backend B; if (mbox_open(&B, dev, base)) { printf("RESULT: NOT STARTED, no answer from the core\n"); return 4; }
    core_ops *o = &B.ops; printf("core found. DIP %08x, ROM CRC-32 %08x, build %08x\n", B.id[0], B.id[1], B.id[2]);
    tm_ ts = {.name = "save, seen by the ARM"}, tl = {.name = "load, seen by the ARM"}, tr = {.name = "one frame, seen by the ARM"}, tb = {.name = "whole rollback"};
    core_input_t in[8] = {0}, seen = 0; long bad = 0, tests = 0; int fault = getenv("TEST_FAULT") != 0;  /* fault: one replay gets a wrong input, the test must see it */ uint64_t h1, h2; int err = 0; int64_t t;
    /* first order: the core is still running free, it stops at the next frame */
    if (o->save(o->ctx, 7)) err = 1;
    for (long f = 0; f < frames && !stop && !err; ) {
        int test = f % every == every - D;                    /* the last D frames of every group are run twice */
        if (test) { t = real_ns(); err |= o->save(o->ctx, 0); add(&ts, real_ns() - t); }
        int n = test ? D : 1;
        for (int i = 0; i < n && !err; i++, f++) { err |= B.local_input(o->ctx, &in[i]); seen |= in[i]; t = real_ns(); err |= o->run_frame(o->ctx, in[i], 0, 0); add(&tr, real_ns() - t); }
        if (!test || err) continue;
        err |= o->save(o->ctx, 1) || o->state_hash(o->ctx, 1, &h1);
        int64_t t0 = t = real_ns(); err |= o->load(o->ctx, 0); add(&tl, real_ns() - t);
        for (int i = 0; i < n && !err; i++) err |= o->run_frame(o->ctx, in[i] ^ (fault && tests == 3 && i == 0), 0, 1);
        add(&tb, real_ns() - t0);
        err |= o->save(o->ctx, 2) || o->state_hash(o->ctx, 2, &h2); if (err) break;
        tests++; if (h1 != h2) { bad++; if (bad <= 10) printf("frame %ld: DIFFERENT state after going back %d frames: %016llx, first time %016llx\n", f, D, (unsigned long long)h2, (unsigned long long)h1); }
    }
    B.close(o->ctx);                                          /* the core runs free again */
    printf("frames %ld, rollbacks of %d frames %ld, different %ld, pad bits seen %03x\n", tr.n, D, tests, bad, seen); show(&ts); show(&tl); show(&tr); show(&tb);
    printf("RESULT: %s\n", err ? "STOPPED, see the error above" : bad ? "FAILED, states differ" : tests ? "PASSED" : "NOTHING TESTED"); return err ? 4 : bad ? 3 : tests ? 0 : 1;
}
