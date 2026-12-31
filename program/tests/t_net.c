/* The session alone, two ends in memory with a virtual clock: authentication, replay, reflection, wrong key, clock offset. GPL-3.0-or-later */
#include "../src/net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { uint8_t b[NET_MAXPKT]; size_t n; int64_t at; int to, path; } pk;
static pk *q; static int qn, qc; static int64_t T; static int dly = 20000; static net E[2]; static const int64_t off[2] = {0, 123456789012ll}; static int bad, tests;
static void out(void *c, int path, const uint8_t *p, size_t n) { if (qn == qc) q = realloc(q, (qc = 2 * qc + 1024) * sizeof *q); pk *k = &q[qn++]; memcpy(k->b, p, n); k->n = n; k->at = T + dly; k->to = !*(int *)c; k->path = path; }
static void ok(const char *w, int c) { tests++; bad += !c; printf("%-86s %s\n", w, c ? "ok" : "WRONG"); }
static int id[2] = {0, 1}; static uint8_t snap[350208]; static int head;
static void start(int k, int keydiff, int romdiff, uint64_t nonce) {
    net_cfg c = {0}; c.player = k + 1; memset(c.key, 7, 32); if (keydiff) c.key[31] ^= 1; if (romdiff) c.rom[0] = 1; memcpy(c.nonce, &nonce, 8); strcpy(c.game, "ssf2xj"); c.delay = 2; c.max_predict = 6; c.hash_every = 30; c.frame_us = 16768; c.have_path[0] = 1; c.peer_timeout = 5000000; c.setup_timeout = 10000000; c.out = out; c.ctx = &id[k];
    net_free(&E[k]); if (net_init(&E[k], &c, T + off[k])) abort(); if (!k) { net_set_snapshot(&E[0], snap, sizeof snap, 42); net_ready(&E[0], 1); }
}
static void run(int64_t us) {
    for (int64_t e = T + us; T < e; T += 1000) {
        for (; head < qn && q[head].at <= T; head++) { pk k = q[head]; net_packet(&E[k.to], k.path, k.b, k.n, T + off[k.to]); }
        for (int k = 0; k < 2; k++) net_tick(&E[k], T + off[k]);
        uint32_t l; uint64_t h; const uint8_t *b = E[1].state ? net_snapshot(&E[1], &l, &h) : 0; if (b) net_ready(&E[1], l == sizeof snap && !memcmp(b, snap, l) && h == 42);
    }
}
int main(void) {
    for (size_t i = 0; i < sizeof snap; i++) snap[i] = rand();
    start(0, 0, 0, 1); start(1, 0, 0, 2); run(5000000); ok("both ends reach the match, snapshot intact", E[0].state == S_PLAY && E[1].state == S_PLAY);
    ok("start instants agree within 1 ms with clocks 34 hours apart", llabs(E[0].st.started_at - (E[1].st.started_at - off[1])) <= 1000); ok("clock offset measured within 100 us", llabs(E[0].offset - off[1]) < 100 && llabs(E[1].offset + off[1]) < 100);
    core_input_t v[2]; for (int i = 0; i < 40; i++) { for (int k = 0; k < 2; k++) { v[k] = (i * 37 + k) & 0x3ff; net_add_local(&E[k], v[k]); net_send_data(&E[k], T + off[k]); } run(16000); } run(100000);
    int same = E[0].rnext == 40 && E[1].rnext == 40; for (int i = 0; i < 40; i++) same &= E[0].rin[i] == ((i * 37 + 1) & 0x3ff) && E[1].rin[i] == ((i * 37) & 0x3ff); ok("40 inputs arrive in order on both sides", same);
    /* every packet of the session sent once more */
    int n = qn, acc = 0, sess = 0; for (int i = 0; i < n; i++) if (i < head) { pk k = q[i]; if (k.b[3] == T_HELLO || k.b[3] == T_REJECT) continue; sess++; acc += net_packet(&E[k.to], 0, k.b, k.n, T + off[k.to]); }
    printf("  %d session packets sent again\n", sess); ok("replayed packets accepted: 0", acc == 0 && sess > 400);
    /* reflection and every single-bit error of one DATA packet */
    net_send_data(&E[0], T); pk d = q[qn - 1]; qn--; ok("a packet sent back to its author is refused", net_packet(&E[0], 0, d.b, d.n, T) == 0);
    acc = 0; for (size_t i = 0; i < d.n * 8; i++) { pk x = d; x.b[i / 8] ^= 1 << (i & 7); acc += net_packet(&E[1], 0, x.b, x.n, T + off[1]); } printf("  %zu one-bit errors tried\n", d.n * 8); ok("packets with one wrong bit accepted: 0", acc == 0);
    acc = 0; for (size_t i = 0; i < d.n; i++) acc += net_packet(&E[1], 0, d.b, i, T + off[1]); ok("truncated packets accepted: 0", acc == 0); ok("the intact packet is then accepted", net_packet(&E[1], 0, d.b, d.n, T + off[1]) == 1);
    /* a recorded session replayed against a new run with the same key */
    pk *old = malloc(n * sizeof *old); memcpy(old, q, n * sizeof *old); head = qn; start(1, 0, 0, 3); acc = 0; for (int i = 0; i < n; i++) if (old[i].to == 1) { net_packet(&E[1], 0, old[i].b, old[i].n, T + off[1]); }
    ok("an old recorded session does not open a new one", !E[1].established && E[1].state == S_HELLO); start(0, 0, 0, 4); run(5000000); ok("and the real peer still connects afterwards", E[0].state == S_PLAY && E[1].state == S_PLAY);
    head = qn; start(0, 0, 0, 5); start(1, 1, 0, 6); run(11000000); ok("different keys: no session, both give up", !E[0].established && !E[1].established && E[0].end == END_LOST && E[1].end == END_LOST && E[1].st.bad_tag > 0);
    head = qn; start(0, 0, 0, 7); start(1, 0, 1, 8); run(2000000); ok("different ROMs: both refuse", E[0].end == END_SETUP && E[1].end == END_SETUP && E[0].reject == RJ_ROM && E[1].reject == RJ_ROM);
    net_free(&E[0]); net_free(&E[1]); free(q); free(old); printf("%d checks, %d wrong\n", tests, bad); return bad != 0;
}
