/* cps2opennet: plays one match described by the JSON file of SPEC.md. GPL-3.0-or-later
   Everything that is not in SPEC.md comes from CPSNET_* environment variables and exists for the tests (list in REPORT.md). */
#define _GNU_SOURCE
#include "platform.h"
#include "rb.h"
#include "setup.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static net N; static rb R; static setup S; static backend B;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv, hcv, hdone;
static int sock = -1, stop_rx; static volatile sig_atomic_t g_stop; static struct sockaddr_in peer, relay; static int64_t peer_ok; static uint64_t roams, stray, send_err;
static FILE *f_hash, *f_inp, *f_run;
static void on_sig(int s) { (void)s; g_stop = 1; }
static const char *env(const char *k, const char *d) { const char *v = getenv(k); return v && *v ? v : d; }
static double envd(const char *k, double d) { const char *v = getenv(k); return v && *v ? atof(v) : d; }

static void out(void *c, int path, const uint8_t *p, size_t n) {
    (void)c; uint8_t b[16 + NET_MAXPKT]; ssize_t r;
    if (path == PATH_RELAY) { memcpy(b, S.token, 16); memcpy(b + 16, p, n); r = sendto(sock, b, n + 16, 0, (void *)&relay, sizeof relay); }
    else r = sendto(sock, p, n, 0, (void *)&peer, sizeof peer);
    if (r < 0) send_err++;                                 /* like a lost packet: repeated anyway */
}
static int same(const struct sockaddr_in *a, const struct sockaddr_in *b) { return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port; }
static void timed_wait(pthread_cond_t *c, int64_t virt) { /* at most until the virtual time virt */
    int64_t d = (int64_t)((virt - now_us()) * 1000 * g_scale); if (d <= 0) return; if (d > 1000000000) d = 1000000000;
    int64_t t = real_ns() + d; struct timespec ts = {t / 1000000000, t % 1000000000}; pthread_cond_timedwait(c, &mu, &ts);
}
static void *rx_main(void *a) {
    (void)a; uint8_t b[2048];
    while (!__atomic_load_n(&stop_rx, __ATOMIC_RELAXED)) {
        struct pollfd p = {sock, POLLIN, 0}; poll(&p, 1, N.state < S_READY ? 1 : 2);
        pthread_mutex_lock(&mu); int got = 0;
        for (int i = 0; i < 256; i++) {
            struct sockaddr_in from; socklen_t fl = sizeof from; ssize_t n = recvfrom(sock, b, sizeof b, MSG_DONTWAIT, (void *)&from, &fl); if (n < 0) break;
            int64_t t = now_us(); uint8_t *q = b; int path = PATH_DIRECT;
            if (S.have_relay && same(&from, &relay)) { if (n < 16 || memcmp(b, S.token, 16)) { stray++; continue; } q += 16; n -= 16; path = PATH_RELAY; }
            else if (!S.have_peer) { stray++; continue; }
            if (!net_packet(&N, path, q, n, t)) continue;
            got = 1;
            if (path == PATH_DIRECT) { if (same(&from, &peer)) peer_ok = t; else if (t - peer_ok > 500000) { peer = from; peer_ok = t; roams++; } }   /* a NAT changed its port: follow authenticated packets */
        }
        net_tick(&N, now_us()); if (got || N.end) pthread_cond_signal(&cv);
        pthread_mutex_unlock(&mu);
    }
    return 0;
}
/* hashes are computed beside the running core: the slot of a confirmed frame stays valid for at least two more frames */
static struct { uint32_t f[CORE_SLOTS + 1]; int n, stop, err; } hq;
static void *hash_main(void *a) {
    struct sched_param sp = {.sched_priority = 10}; if (sched_getscheduler(0) == SCHED_FIFO) pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);   /* long work: it must give way to the frames and to the network */
    (void)a; pthread_mutex_lock(&mu);
    for (;;) {
        while (!hq.n && !hq.stop) pthread_cond_wait(&hcv, &mu);
        if (!hq.n) break;
        uint32_t f = hq.f[0]; uint64_t h; pthread_mutex_unlock(&mu); int e = B.ops.state_hash(B.ops.ctx, f % CORE_SLOTS, &h); pthread_mutex_lock(&mu);
        if (e) hq.err = 1; else { net_add_hash(&N, f, h); if (f_hash) fprintf(f_hash, "%u %016llx\n", f, (unsigned long long)h); }
        memmove(hq.f, hq.f + 1, sizeof hq.f[0] * --hq.n); pthread_cond_broadcast(&hdone);
    }
    pthread_mutex_unlock(&mu); return 0;
}
static void hash_put(uint32_t f) { while (hq.n > CORE_SLOTS) pthread_cond_wait(&hdone, &mu); hq.f[hq.n++] = f; pthread_cond_signal(&hcv); }
static void hash_slot_free(int slot) { for (;;) { int busy = 0; for (int i = 0; i < hq.n; i++) busy |= (int)(hq.f[i] % CORE_SLOTS) == slot; if (!busy) return; pthread_cond_wait(&hdone, &mu); } }
static void hash_drain(void) { while (hq.n) pthread_cond_wait(&hdone, &mu); }

/* where the time between two new frames goes, 0.1 ms steps */
#define HB 5000
static uint32_t hist[HB + 1]; static uint64_t nhist; static int64_t hmax;
static void hadd(int64_t us) { if (us > hmax) hmax = us; int64_t k = us / 100; hist[k > HB ? HB : k < 0 ? 0 : k]++; nhist++; }
static double pct(double p) { uint64_t want = (uint64_t)(p * nhist), a = 0; for (int i = 0; i <= HB; i++) { a += hist[i]; if (a > want) return i / 10.0; } return HB / 10.0; }

static bot BOT; static int in_mode; static FILE *in_file;
static core_input_t local_input(void) {
    core_input_t v = 0; if (in_mode == 1) return bot_next(&BOT);
    if (in_mode == 2) { unsigned x; if (fscanf(in_file, "%x", &x) == 1) v = x; return v & 0xfff; }
    if (B.local_input) B.local_input(B.ops.ctx, &v);
    return v;
}
static int flip_bit(int slot) {                            /* negative control: one wrong bit in the running core */
    static uint8_t buf[1 << 20]; long n = B.ops.export_state(B.ops.ctx, slot, buf, sizeof buf); if (n < 0) return -1; 
    buf[n / 2] ^= 1; return B.ops.import_state(B.ops.ctx, slot, buf, n) || B.ops.load(B.ops.ctx, slot);
}
static int write_result(const char *json, uint32_t frames, const char *reason, int desync) {
    char p[4096], t[4200]; if (snprintf(p, sizeof p, "%s.result", json) >= (int)sizeof p) return -1; snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "w"); if (!f) { perror(t); return -1; }
    fputs("{\"match_id\":\"", f); for (const unsigned char *c = (void *)S.match_id; *c; c++) if (*c == '"' || *c == '\\') fprintf(f, "\\%c", *c); else if (*c < 0x20 || *c == 0x7f) fprintf(f, "\\u%04x", *c); else fputc(*c, f);
    fprintf(f, "\",\"frames\":%u,\"reason\":\"%s\",\"desync\":%s,\"winner\":0}\n", frames, reason, desync ? "true" : "false");
    if (fflush(f) || fsync(fileno(f))) { fclose(f); return -1; }
    fclose(f); return rename(t, p);
}
static char shown[2][32];
/* on the picture, only while the core is stopped; called without the mutex */
static void notice(const char *a, const char *b) { if (!B.notice || (!strcmp(a, shown[0]) && !strcmp(b, shown[1]))) return; snprintf(shown[0], 32, "%s", a); snprintf(shown[1], 32, "%s", b); B.notice(B.ops.ctx, a, b); }
/* The other player has left and this is player 2: given back to its own pins, the core would take this pad as player 1's and the character of who stayed would
   stand still against the computer. So a process of its own keeps playing with the pad on player 2's side, until the core goes away or somebody stops it.
   The match itself ends here: its result is written at once. Called with no other thread alive. 1: the core now belongs to the new process */
static int play_alone(void) {
    fflush(0); pid_t p = fork(); if (p < 0) { perror("fork"); return 0; } if (p) return 1;
    setsid(); int z = open("/dev/null", O_RDWR); if (z >= 0) { dup2(z, 0); dup2(z, 1); dup2(z, 2); if (z > 2) close(z); }
    g_after_post = 0; if (sock >= 0) close(sock);
    while (!g_stop) { core_input_t v = local_input(); if (B.ops.run_frame(B.ops.ctx, 0, v, 0)) _exit(0); }     /* core gone: nothing more to say to it */
    B.close(B.ops.ctx); _exit(0);
}
static int send_due; static int64_t t_done, gap_us, core_us; static uint64_t ngap, ncore;
static void after_post_locked(void) { if (send_due) { send_due = 0; net_send_data(&N, now_us()); } }
static void after_post(void) { pthread_mutex_lock(&mu); after_post_locked(); pthread_mutex_unlock(&mu); }
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s match.json\n", argv[0]); return 4; }
    const char *err = 0, *reason = "bad_setup"; int code = 4, opened = 0, alone = 0; pthread_t rx, ht; int threads = 0; uint8_t *snap = 0;
    char *txt = calloc(1, 65537); FILE *jf = fopen(argv[1], "rb"); size_t len = jf ? fread(txt, 1, 65537, jf) : 0; if (jf) fclose(jf);
    if (!jf) { perror(argv[1]); free(txt); return 4; }
    if (len > 65536) err = "file too large"; else setup_parse(txt, len, &S, &err);
    memset(txt, 0, 65537); free(txt); if (err) { fprintf(stderr, "%s: %s\n", argv[1], err); goto done; }
    /* Main_MiSTer sits on CPU 1, never sleeps and has nice -15. What is started from its Scripts menu inherits CPU 1 and gets what is left there:
       go to CPU 0, and in front of the ordinary programs. This program sleeps nearly all the time */
    const char *cp = getenv("CPSNET_CPU"); int cpu = cp ? atoi(cp) : sysconf(_SC_NPROCESSORS_CONF) == 2 ? 0 : -1;
    if (cpu >= 0) { cpu_set_t cs; CPU_ZERO(&cs); CPU_SET(cpu, &cs); if (sched_setaffinity(0, sizeof cs, &cs)) perror("affinity"); struct sched_param sp = {.sched_priority = 40}; if (sched_setscheduler(0, SCHED_FIFO, &sp)) perror("priority"); }
    prctl(PR_SET_TIMERSLACK, 1000, 0, 0, 0);                /* default 50 us late on every sleep: matters once per frame */
    signal(SIGPIPE, SIG_IGN); struct sigaction sa = {0}; sa.sa_handler = on_sig; sigaction(SIGTERM, &sa, 0); sigaction(SIGINT, &sa, 0);
    g_scale = envd("CPSNET_SCALE", 1); g_clock_off = (int64_t)envd("CPSNET_CLOCK_OFF", 0); g_ppm = envd("CPSNET_CLOCK_PPM", 0); now_us();
    pthread_condattr_t ca; pthread_condattr_init(&ca); pthread_condattr_setclock(&ca, CLOCK_MONOTONIC); pthread_cond_init(&cv, &ca); pthread_cond_init(&hcv, 0); pthread_cond_init(&hdone, 0);
    const char *lg = getenv("CPSNET_LOG"); char p[4096];
    if (lg) { snprintf(p, sizeof p, "%s.hash", lg); f_hash = fopen(p, "w"); snprintf(p, sizeof p, "%s.inp", lg); f_inp = fopen(p, "w"); snprintf(p, sizeof p, "%s.run", lg); f_run = fopen(p, "w"); if (!f_hash || !f_inp || !f_run) { perror(p); goto done; } }
    const char *be = env("CPSNET_BACKEND", "mbox"); double fus = envd("CPSNET_FRAME_US", FRAME_US), sus = envd("CPSNET_SAVE_US", 0), lus = envd("CPSNET_LOAD_US", 0);
    if (!strcmp(be, "mock")) opened = !mock_open(&B, S.player, fus * (1 + envd("CPSNET_CORE_PPM", 0) * 1e-6), sus, lus);
    else if (!strcmp(be, "mbox")) { const char *base = env("CPSNET_DDR_BASE", "0x3E000000"); opened = !mbox_open(&B, env("CPSNET_DDR_DEV", "/dev/mem"), strtoull(base, 0, 0)); }
#ifdef WITH_REAL
    else if (!strcmp(be, "real")) opened = !real_open(&B, S.player);
#endif
    if (!opened) { fprintf(stderr, "back end %s not available\n", be); reason = "core_error"; goto done; }
    const char *in = env("CPSNET_INPUT", ""); if (!strncmp(in, "seed:", 5)) { in_mode = 1; bot_init(&BOT, strtoull(in + 5, 0, 0), envd("CPSNET_INPUT_RATE", 1)); } else if (!strncmp(in, "file:", 5)) { in_mode = 2; in_file = fopen(in + 5, "r"); if (!in_file) { perror(in + 5); goto done; } }

    if (!in_mode && !B.local_input) fprintf(stderr, "WARNING: no source for the local player's inputs: neutral inputs will be sent (see REPORT.md)\n");
    net_cfg c = {0}; c.player = S.player; memcpy(c.key, S.key, 32); memcpy(c.rom, S.rom, 32); memcpy(c.id, B.id, sizeof c.id); memcpy(c.game, S.game, 16); c.delay = S.delay; c.max_predict = envd("CPSNET_PREDICT", 6); c.hash_every = envd("CPSNET_HASH_EVERY", 30); c.frame_us = FRAME_US;
    c.have_path[PATH_DIRECT] = S.have_peer; c.have_path[PATH_RELAY] = S.have_relay; c.peer_timeout = envd("CPSNET_TIMEOUT_MS", 5000) * 1000; c.setup_timeout = envd("CPSNET_SETUP_MS", 30000) * 1000; c.lead = envd("CPSNET_LEAD_MS", B.notice ? 3000 : 0) * 1000; c.out = out;
    if (getrandom(c.nonce, 8, 0) != 8) { perror("getrandom"); goto done; }
    sock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0); struct sockaddr_in me = {0}; me.sin_family = AF_INET; me.sin_addr.s_addr = INADDR_ANY; me.sin_port = htons(S.local_port); int z = 1 << 19; peer.sin_family = relay.sin_family = AF_INET; peer.sin_port = htons(S.peer_port); relay.sin_port = htons(S.relay_port);
    if ((S.have_peer && inet_pton(AF_INET, S.peer_ip, &peer.sin_addr) != 1) || (S.have_relay && inet_pton(AF_INET, S.relay_ip, &relay.sin_addr) != 1)) { fprintf(stderr, "bad IPv4 address\n"); goto done; }
    if (sock < 0 || bind(sock, (void *)&me, sizeof me)) { perror("bind"); goto done; }
    setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &z, sizeof z); setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &z, sizeof z);
    /* no voice mark (DSCP EF): it was not the cause of the losses between the first two real MiSTers (same hardware address, see menu.c), and nothing shows that it helps */
    if (net_init(&N, &c, now_us())) { fprintf(stderr, "bad options\n"); goto done; }
    uint32_t limit = envd("CPSNET_LIMIT", 0); core_ops *o = &B.ops; int fatal = 0;
    if (S.player == 1) {                                   /* the host's state is the start of the match */
        uint64_t h; long max = NET_MAXSNAP, n; snap = malloc(max); if (!snap || o->save(o->ctx, 0) || o->state_hash(o->ctx, 0, &h) || (n = o->export_state(o->ctx, 0, snap, max)) <= 0 || o->load(o->ctx, 0)) { fprintf(stderr, "snapshot not saved\n"); reason = "core_error"; goto done; }
        net_set_snapshot(&N, snap, n, h); net_ready(&N, 1);
    }
    if (S.player == 2 && B.notice && o->save(o->ctx, 0)) { reason = "core_error"; goto done; }      /* stops this core too: both screens say what is going on */
    notice("IN ATTESA", "DELL'ALTRO GIOCATORE");
    if (B.posts_first) g_after_post = after_post;
    pthread_create(&rx, 0, rx_main, 0); pthread_create(&ht, 0, hash_main, 0); threads = 1;
    pthread_mutex_lock(&mu);
    while (!N.end && N.state != S_PLAY && !g_stop) {
        uint32_t l; uint64_t want, h = 0; const uint8_t *b = net_snapshot(&N, &l, &want);
        if (b) { pthread_mutex_unlock(&mu); int bad = o->import_state(o->ctx, 0, b, l) || o->state_hash(o->ctx, 0, &h) || h != want || o->load(o->ctx, 0); pthread_mutex_lock(&mu); if (bad) fprintf(stderr, "snapshot refused\n"); net_ready(&N, !bad); }
        const char *l1 = 0, *l2 = 0; static const char *D[] = {"1", "2", "3"}; int64_t left = N.start_at - now_us();
        if (N.state == S_SNAP || (N.state == S_READY && !N.have_start)) { l1 = "COLLEGATI"; l2 = "PREPARO LA PARTITA"; }
        else if (N.state == S_READY && left > 0) { int k = left / 1000000; l1 = "SINCRONIZZATI"; l2 = D[k > 2 ? 2 : k]; }     /* player 2 has loaded player 1's state and its sum is right */
        if (l1 && B.notice) { pthread_mutex_unlock(&mu); notice(l1, l2); pthread_mutex_lock(&mu); }
        timed_wait(&cv, now_us() + 5000);
    }
    if (N.auto_delay) fprintf(stderr, "input delay chosen: %d frames (slow round trip %.1f ms, best %.1f ms)\n", N.auto_delay, N.slow_rtt / 1000.0, N.st.rtt_n ? N.st.rtt_min / 1000.0 : 0.0);
    rb_init(&R, o, &N, limit); R.hash_all = envd("CPSNET_HASH_ALL", 0); R.save_policy = !strcmp(env("CPSNET_SAVE", "predicted"), "every") ? SAVE_EVERY : SAVE_PREDICTED;
    const char *ft = env("CPSNET_FAULT", ""); int64_t fv = strchr(ft, ':') ? atoll(strchr(ft, ':') + 1) : -1; if (!strncmp(ft, "flip:", 5)) R.f_flip = fv; if (!strncmp(ft, "skiprb:", 7)) R.f_skip = fv; if (!strncmp(ft, "altinput:", 9)) R.f_alt = fv;
    double band = envd("CPSNET_SKEW_BAND_US", 2000), gain = envd("CPSNET_SKEW_GAIN", 0.1), cap = envd("CPSNET_SKEW_CAP_US", 16768);
    int64_t t_start = now_us(), t_new = 0, stall0 = 0, stall_us = 0, wait_us = 0, wait_left = -1, skew_max = 0, skew_sum = 0, skew_n = 0; uint64_t stalls = 0, waits = 0; uint32_t inp_done = 0; int done = 0; struct rusage ru0, ru1; getrusage(RUSAGE_SELF, &ru0); uint64_t play_tx0 = N.st.tx_bytes, play_rx0 = N.st.rx_bytes, play_txp0 = N.st.tx_pkt;
    while (N.state == S_PLAY && !N.end && !g_stop && !hq.err) {
        int64_t f = rb_check(&R), t = now_us();
        if (f >= 0) {
            int s = f % CORE_SLOTS; if (!R.slot_ok[s] || R.slot_frame[s] != f) { fprintf(stderr, "internal error: state %lld is not in its slot\n", (long long)f); fatal = 1; break; }
            net_epoch(&N, 0, (int64_t)R.cur * FRAME_US); net_send_data(&N, t); pthread_mutex_unlock(&mu); int e = o->load(o->ctx, s); pthread_mutex_lock(&mu); if (e) { fatal = 1; break; }
            wait_left = -1; continue;
        }
        for (; f_inp && inp_done < R.verified; inp_done++) { core_input_t a = N.lin[inp_done % NET_RING], b = R.used[inp_done % NET_RING]; fprintf(f_inp, "%u %03x %03x\n", inp_done, S.player == 1 ? a : b, S.player == 1 ? b : a); }
        uint32_t hf; while (rb_hash_due(&R, &hf)) hash_put(hf);
        int st = rb_can_run(&R);
        if (st == RB_DONE) { done = 1; break; }
        if (st == RB_STALL) { if (!stall0) { stall0 = t; stalls++; } timed_wait(&cv, t + 20000); continue; }
        if (stall0) { stall_us += t - stall0; stall0 = 0; }
        if (wait_left != 0) {                              /* ahead of the other player: give the time back, a bounded amount per frame */
            int64_t sk = net_skew(&N, t, t - (int64_t)R.cur * FRAME_US);
            if (wait_left < 0) { skew_n++; skew_sum += sk < 0 ? -sk : sk; if (sk > skew_max) skew_max = sk; int64_t w = sk > band ? (int64_t)(sk * gain) : 0; wait_left = w > cap ? cap : w; if (wait_left) waits++; }
            if (sk <= band / 2) wait_left = 0;
            if (wait_left > 0) { timed_wait(&cv, t + wait_left); int64_t d = now_us() - t; wait_us += d; wait_left = wait_left > d ? wait_left - d : 0; continue; }
        }
        if (rb_must_save(&R)) { int s = R.cur % CORE_SLOTS; hash_slot_free(s); pthread_mutex_unlock(&mu); int e = o->save(o->ctx, s); if (!e && R.cur == R.f_flip) { e = flip_bit(s); R.f_flip = -1; } pthread_mutex_lock(&mu); if (e) { fatal = 1; break; } continue; }
        if (rb_needs_local(&R)) net_add_local(&N, local_input());
        core_input_t p1, p2; int hid; uint32_t cur = R.cur; rb_inputs(&R, &p1, &p2, &hid); t = now_us();
        net_epoch(&N, 1, t - (int64_t)cur * FRAME_US); send_due = !hid;
        if (!B.posts_first) after_post_locked();              /* only the mailbox can send while the core works */
        pthread_mutex_unlock(&mu); int64_t tp = now_us(); if (t_done) { gap_us += tp - t_done; ngap++; }
        int e = o->run_frame(o->ctx, p1, p2, hid); t_done = now_us(); core_us += t_done - tp; ncore++;
        if (f_run && B.last_run) { char q[256]; B.last_run(o->ctx, q, sizeof q); fprintf(f_run, "%u hidden %d %s\n", cur, hid, q); fflush(f_run); }
        pthread_mutex_lock(&mu); if (e) { fatal = 1; break; }
        t = now_us(); net_epoch(&N, 0, (int64_t)R.cur * FRAME_US); wait_left = -1; if (!hid) { if (t_new) hadd(t - t_new); t_new = t; }
    }
    int64_t t_end = now_us(); getrusage(RUSAGE_SELF, &ru1); uint64_t play_tx = N.st.tx_bytes - play_tx0, play_rx = N.st.rx_bytes - play_rx0, play_txp = N.st.tx_pkt - play_txp0; double secs = (t_end - t_start) * 1e-6;
    if (done) {                                            /* the final state is compared too */
        hash_drain(); int s = R.cur % CORE_SLOTS; if (!R.slot_ok[s] || R.slot_frame[s] != R.cur) { R.slot_ok[s] = 1; R.slot_frame[s] = R.cur; pthread_mutex_unlock(&mu); if (o->save(o->ctx, s)) fatal = 1; pthread_mutex_lock(&mu); }
        uint32_t hf; while (rb_hash_due(&R, &hf)) hash_put(hf);
        uint64_t h; if (fatal || o->state_hash(o->ctx, s, &h)) fatal = 1; else net_final(&N, R.cur, h);
    }
    hash_drain();
    if (fatal || hq.err) { reason = "core_error"; code = 4; net_finish(&N, END_SETUP, R.verified, now_us()); }
    else if (N.end == END_DESYNC) { reason = "desync"; code = 3; net_finish(&N, END_DESYNC, R.verified, now_us()); }
    else if (N.end == END_LOST) { reason = N.established ? "peer_lost" : "no_connection"; code = 2; }
    else if (N.end == END_SETUP) { static const char *w[] = {"bad_setup", "protocol_mismatch", "core_mismatch", "game_mismatch", "rom_mismatch", "options_mismatch", "player_mismatch", "snapshot_refused", "snapshot_refused"}; reason = N.reject >= 0 && N.reject < 9 ? w[N.reject] : "bad_setup"; if (N.peer_bye) reason = "peer_core_error"; code = 4; }
    else if (N.end == END_QUIT) { reason = "peer_quit"; code = 0; net_finish(&N, END_QUIT, R.verified, now_us()); }
    else if (g_stop) { reason = "quit"; code = 0; net_finish(&N, END_QUIT, R.verified, now_us()); }
    else { reason = "finished"; code = 0; net_finish(&N, END_FINISHED, R.verified, now_us()); }
    const char *w1 = 0, *w2 = 0;                           /* not after core_error: the core is no longer there */
    if (!strcmp(reason, "peer_lost")) { w1 = "COLLEGAMENTO PERSO"; w2 = "PARTITA FINITA"; } else if (!strcmp(reason, "desync")) { w1 = "SINCRONIA PERSA"; w2 = "PARTITA FERMATA"; }
    else if (!strcmp(reason, "no_connection")) { w1 = "ALTRO GIOCATORE"; w2 = "NON TROVATO"; } else if (!strcmp(reason, "peer_core_error") || !strcmp(reason, "peer_quit")) { w1 = "L'ALTRO GIOCATORE"; w2 = "E' USCITO"; }
    else if (strstr(reason, "mismatch")) { w1 = "FILE DIVERSI"; w2 = "COPIA LO STESSO PACCHETTO"; } else if (code == 4 && strcmp(reason, "core_error")) { w1 = "PARTITA NON AVVIATA"; w2 = "RIPROVA"; }
    int64_t t_said = now_us(); int said = w1 && B.notice && !g_stop && !fatal; if (said) { pthread_mutex_unlock(&mu); notice(w1, w2); pthread_mutex_lock(&mu); }
    while (N.bye_reason && !net_closed(&N, now_us())) { pthread_mutex_unlock(&mu); int64_t n = (int64_t)(5e6 * g_scale); if (n > 50000000) n = 50000000; struct timespec t = {0, n}; nanosleep(&t, 0); pthread_mutex_lock(&mu); }
    alone = said && S.player == 2 && R.cur && (!strcmp(reason, "peer_lost") || !strcmp(reason, "peer_core_error") || !strcmp(reason, "peer_quit"));
    if (said) __atomic_store_n(&stop_rx, 1, __ATOMIC_RELAXED);      /* over: do not answer to anybody while the notice is shown */
    while (said && !g_stop && now_us() - t_said < envd("CPSNET_SAY_MS", 5000) * 1000) { pthread_mutex_unlock(&mu); usleep(20000); pthread_mutex_lock(&mu); }
    if (code == 0 && N.end == END_DESYNC) { reason = "desync"; code = 3; }        /* seen in the very last hashes */
    if (getenv("CPSNET_STATS")) {
        FILE *f = fopen(getenv("CPSNET_STATS"), "w"); if (f) {
            fprintf(f, "{\"player\":%d,\"code\":%d,\"reason\":\"%s\",\"frames\":%u,\"seconds\":%.3f,\"steps\":%llu,\"new_frames\":%llu,\"hidden\":%llu,\"predicted\":%llu,\"rollbacks\":%llu,\"depth\":[", S.player, code, reason, R.verified, secs, (unsigned long long)R.st.steps, (unsigned long long)R.st.new_frames, (unsigned long long)R.st.hidden, (unsigned long long)R.st.predicted, (unsigned long long)R.st.rollbacks);
            for (int i = 0; i <= CORE_SLOTS; i++) fprintf(f, "%s%llu", i ? "," : "", (unsigned long long)R.st.depth[i]);
            fprintf(f, "],\"saves\":%llu,\"stalls\":%llu,\"stall_ms\":%.1f,\"sync_waits\":%llu,\"sync_wait_ms\":%.1f,\"skew_abs_avg_us\":%.0f,\"skew_max_us\":%lld", (unsigned long long)R.st.saves, (unsigned long long)stalls, stall_us / 1000.0, (unsigned long long)waits, wait_us / 1000.0, skew_n ? (double)skew_sum / skew_n : 0, (long long)skew_max);
            fprintf(f, ",\"interval_ms\":{\"p50\":%.1f,\"p90\":%.1f,\"p99\":%.1f,\"p999\":%.1f,\"max\":%.1f}", pct(.5), pct(.9), pct(.99), pct(.999), hmax / 1000.0);
            net_stats *n = &N.st; fprintf(f, ",\"play_tx_bytes\":%llu,\"play_rx_bytes\":%llu,\"play_tx_packets\":%llu,\"tx_packets\":%llu,\"tx_bytes\":%llu,\"rx_packets\":%llu,\"rx_bytes\":%llu", (unsigned long long)play_tx, (unsigned long long)play_rx, (unsigned long long)play_txp, (unsigned long long)n->tx_pkt, (unsigned long long)n->tx_bytes, (unsigned long long)n->rx_pkt, (unsigned long long)n->rx_bytes);
            fprintf(f, ",\"bad_len\":%llu,\"bad_hdr\":%llu,\"bad_tag\":%llu,\"replay\":%llu,\"malformed\":%llu,\"conflict\":%llu,\"stray\":%llu,\"send_errors\":%llu,\"roams\":%llu", (unsigned long long)n->bad_len, (unsigned long long)n->bad_hdr, (unsigned long long)n->bad_tag, (unsigned long long)n->replay, (unsigned long long)n->malformed, (unsigned long long)n->input_conflict, (unsigned long long)stray, (unsigned long long)send_err, (unsigned long long)roams);
            fprintf(f, ",\"hash_ok\":%llu,\"hash_bad\":%llu,\"desync_frame\":%u,\"delay\":%d,\"rtt_ms\":{\"min\":%.2f,\"avg\":%.2f,\"max\":%.2f},\"clock_offset_us\":%lld", (unsigned long long)n->hash_ok, (unsigned long long)n->hash_bad, N.desync_frame, N.c.delay, n->rtt_n ? n->rtt_min / 1000.0 : 0, n->rtt_n ? n->rtt_sum / 1000.0 / n->rtt_n : 0, n->rtt_max / 1000.0, (long long)N.offset);
            fprintf(f, ",\"snapshot_bytes\":%u,\"snapshot_ms\":%.1f,\"sent_chunks\":%llu,\"resent_chunks\":%llu,\"tx_direct\":%llu,\"tx_relay\":%llu,\"rx_direct\":%llu,\"rx_relay\":%llu,\"path_switches\":%llu", N.snap_len, n->snap_us / 1000.0, (unsigned long long)n->sent_chunks, (unsigned long long)n->resent_chunks, (unsigned long long)n->tx_path[0], (unsigned long long)n->tx_path[1], (unsigned long long)n->rx_path[0], (unsigned long long)n->rx_path[1], (unsigned long long)n->path_switch);
            fprintf(f, ",\"core_ms\":%.3f,\"between_ms\":%.3f", ncore ? core_us / 1000.0 / ncore : 0, ngap ? gap_us / 1000.0 / ngap : 0);
            fprintf(f, ",\"cpu_s\":%.3f}\n", ru1.ru_utime.tv_sec - ru0.ru_utime.tv_sec + ru1.ru_stime.tv_sec - ru0.ru_stime.tv_sec + (ru1.ru_utime.tv_usec - ru0.ru_utime.tv_usec + ru1.ru_stime.tv_usec - ru0.ru_stime.tv_usec) * 1e-6); fclose(f);
        }
    }
    pthread_mutex_unlock(&mu);
done:
    if (threads) { __atomic_store_n(&stop_rx, 1, __ATOMIC_RELAXED); pthread_join(rx, 0); pthread_mutex_lock(&mu); hq.stop = 1; pthread_cond_signal(&hcv); pthread_mutex_unlock(&mu); pthread_join(ht, 0); }
    if (f_hash) fclose(f_hash);
    if (f_inp) fclose(f_inp);
    if (f_run) fclose(f_run);
    uint32_t fr = R.verified; if (write_result(argv[1], fr, reason, code == 3)) { fprintf(stderr, "result file not written\n"); if (!code) code = 4; }
    if (alone && !g_stop && play_alone()) { opened = 0; fprintf(stderr, "the other player has left: player 2 goes on alone\n"); }
    if (opened && B.close) B.close(B.ops.ctx);
    if (sock >= 0) close(sock);
    if (threads) net_free(&N);
    free(snap); fprintf(stderr, "player %d: %s, %u frames, exit code %d\n", S.player, reason, fr, code); return code;
}
