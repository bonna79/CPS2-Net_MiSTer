// SPDX-License-Identifier: GPL-3.0-or-later
/* offline <backend mock|real> <frames> <delay> <seed1> <seed2> <rate> <output prefix> : one machine, no network, no rollback, no saved-state reload
   except the initial snapshot. The inputs are generated again from the seeds, not read from the match logs. */
#include "../src/platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v) {
    if (c != 8) return 2;
    backend B; int bad = !strcmp(v[1], "mock") ? mock_open(&B, 1, 0, 0, 0) : 
#ifdef WITH_REAL
        real_open(&B, 1);
#else
        -1;
#endif
    if (bad) return 1;
    g_scale = 1e-6;                                        /* do not wait for the virtual slot of a frame */
    int n = atoi(v[2]), d = atoi(v[3]); bot b1, b2; bot_init(&b1, strtoull(v[4], 0, 0), atof(v[6])); bot_init(&b2, strtoull(v[5], 0, 0), atof(v[6]));
    char p[4096]; snprintf(p, sizeof p, "%s.hash", v[7]); FILE *h = fopen(p, "w"); snprintf(p, sizeof p, "%s.inp", v[7]); FILE *i = fopen(p, "w"); snprintf(p, sizeof p, "%s.run", v[7]); FILE *r = fopen(p, "w"); if (!h || !i || !r) return 1;
    FILE *ij = getenv("OFFLINE_INP") ? fopen(getenv("OFFLINE_INP"), "r") : 0;      /* inputs of real pads: from the log of a match */
    core_ops *o = &B.ops; uint64_t x; if (o->save(o->ctx, 0) || o->load(o->ctx, 0)) return 1;
    core_input_t q1[8] = {0}, q2[8] = {0};
    for (int f = 0; f <= n; f++) {
        if (o->save(o->ctx, 0) || o->state_hash(o->ctx, 0, &x)) return 1;
        if (getenv("OFFLINE_HASH32")) {                    /* the mailbox back end hashes 32-bit words */
            static uint32_t w[1 << 18]; long z = o->export_state(o->ctx, 0, w, sizeof w) / 4; uint32_t q[4]; state_sum(w, z * 4, q); x = sum_hash(q); }
        fprintf(h, "%d %016llx\n", f, (unsigned long long)x); fflush(h); if (f == n) break;
        q1[(f + d) & 7] = bot_next(&b1); q2[(f + d) & 7] = bot_next(&b2); core_input_t a = q1[f & 7], b = q2[f & 7]; if (f < d) a = b = 0;
        if (ij) { unsigned k, u, w; if (fscanf(ij, "%u %x %x", &k, &u, &w) != 3 || k != (unsigned)f) return 1; a = u; b = w; }
        fprintf(i, "%d %03x %03x\n", f, a, b); if (o->run_frame(o->ctx, a, b, 0)) return 1;
        if (B.last_run) { char t[256]; B.last_run(o->ctx, t, sizeof t); fprintf(r, "%d hidden 0 %s\n", f, t); fflush(r); }
    }
    fclose(h); fclose(i); fclose(r); B.close(o->ctx); return 0;
}
