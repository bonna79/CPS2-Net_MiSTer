/* Stand-in for the CPS2 core: 350208-byte state (the real one packs to about 342 KB), every frame rewrites 64 KB of it at places that depend on
   the state itself and on both inputs, so that one wrong input bit or one wrong state bit never heals. GPL-3.0-or-later */
#include "platform.h"
#include <stdlib.h>
#include <string.h>
#define WORDS 43776
typedef struct { uint64_t w[WORDS]; } mstate;
typedef struct { mstate live, slot[CORE_SLOTS]; int64_t fus, sus, lus; } mock;
static uint64_t mix(uint64_t x) { x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull; x ^= x >> 27; x *= 0x94d049bb133111ebull; return x ^ x >> 31; }
void mock_frame(uint64_t *w, core_input_t p1, core_input_t p2) {
    uint64_t a = mix(w[0] ^ ((uint64_t)p1 << 32 | p2)); w[1]++;
    for (int i = 0; i < 8192; i++) { a = mix(a + w[2 + (a >> 20) % (WORDS - 2)]); w[2 + a % (WORDS - 2)] ^= a; }
    w[0] = a;
}
static void done_at(int64_t t0, int64_t cost) { if (cost) sleep_until(t0 + cost); }
static int m_save(void *c, int s) { mock *m = c; int64_t t = now_us(); m->slot[s] = m->live; done_at(t, m->sus); return 0; }
static int m_load(void *c, int s) { mock *m = c; int64_t t = now_us(); m->live = m->slot[s]; done_at(t, m->lus); return 0; }
static int m_run(void *c, core_input_t a, core_input_t b, int hidden) { (void)hidden; mock *m = c; int64_t t = now_us(); mock_frame(m->live.w, a, b); done_at(t, m->fus); return 0; }
static int m_hash(void *c, int s, uint64_t *h) { mock *m = c; uint64_t x = 1469598103934665603ull; for (int i = 0; i < WORDS; i++) { x ^= m->slot[s].w[i]; x *= 1099511628211ull; x ^= x >> 29; } *h = x; return 0; }
static long m_exp(void *c, int s, void *b, long max) { mock *m = c; if (max < (long)sizeof(mstate)) return -1; memcpy(b, &m->slot[s], sizeof(mstate)); return sizeof(mstate); }
static int m_imp(void *c, int s, const void *b, long l) { mock *m = c; if (l != sizeof(mstate)) return -1; memcpy(&m->slot[s], b, l); return 0; }
static void m_close(void *c) { free(c); }
int mock_open(backend *b, int player, int64_t f, int64_t s, int64_t l) {
    mock *m = calloc(1, sizeof *m); if (!m) return -1; m->fus = f; m->sus = s; m->lus = l;
    for (int i = 0; i < WORDS; i++) m->live.w[i] = mix(i + 1000000ull * player);      /* every machine starts with different contents */
    memset(b, 0, sizeof *b); b->ops = (core_ops){m, m_save, m_load, m_run, m_hash, m_exp, m_imp}; b->close = m_close; return 0;
}
