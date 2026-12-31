/* GPL-3.0-or-later. Packet: header 32, payload, tag 16 (HMAC-SHA256 truncated to 128 bits over header+payload).
   header: magic u16, proto u8, type u8, sender u8, flags u8, payload length u16, seq u32, send time u64, echoed time u64, hold time u32. Little endian */
#include "net.h"
#include <stdlib.h>
#include <string.h>
#define MAGIC 0x5043
#define FL_HEAR_DIRECT 1
#define FL_HAVE_ECHO   2
static void p16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void p32(uint8_t *p, uint32_t v) { p16(p, v); p16(p + 2, v >> 16); }
static void p64(uint8_t *p, uint64_t v) { p32(p, v); p32(p + 4, v >> 32); }
static uint32_t g16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t g32(const uint8_t *p) { return g16(p) | g16(p + 2) << 16; }
static uint64_t g64(const uint8_t *p) { return g32(p) | (uint64_t)g32(p + 4) << 32; }
static int64_t sub(int64_t a, int64_t b) { return (int64_t)((uint64_t)a - (uint64_t)b); }      /* values from the peer: wrap, never overflow */
static const uint8_t *mackey(net *n, int type) { return type == T_HELLO || type == T_REJECT ? n->c.key : n->skey; }

static void emit(net *n, int type, const uint8_t *pl, size_t len, int64_t now, int only_path) {
    uint8_t b[NET_MAXPKT], mac[32];
    if (NET_HDR + len + NET_TAG > sizeof b) return;
    int hear = n->path_rx[PATH_DIRECT] && now - n->path_rx[PATH_DIRECT] < 1000000;
    p16(b, MAGIC); b[2] = NET_PROTO; b[3] = type; b[4] = n->c.player; b[5] = (hear ? FL_HEAR_DIRECT : 0) | (n->echo_at ? FL_HAVE_ECHO : 0); p16(b + 6, len);
    p32(b + 8, ++n->seq); p64(b + 12, now); p64(b + 20, n->echo_t); p32(b + 28, n->echo_at ? (uint32_t)(now - n->echo_at) : 0);
    if (len) memcpy(b + NET_HDR, pl, len);
    hmac_sha256(mackey(n, type), 32, b, NET_HDR + len, mac); memcpy(b + NET_HDR + len, mac, NET_TAG);
    size_t tot = NET_HDR + len + NET_TAG;
    for (int p = 0; p < NPATH; p++) if (n->c.have_path[p] && (only_path < 0 || p == only_path)) {
        n->st.tx_pkt++; n->st.tx_bytes += tot; n->st.tx_path[p]++; n->c.out(n->c.ctx, p, b, tot);
    }
}
/* the direct path is used when the peer says that it hears us there; otherwise the relay, with a probe on the direct path from time to time */
static int pick(net *n, int64_t now) {
    if (!n->c.have_path[PATH_RELAY]) return PATH_DIRECT;
    if (!n->c.have_path[PATH_DIRECT]) return PATH_RELAY;
    int p = n->peer_hears_direct && now - n->peer_hears_at < 1000000 ? PATH_DIRECT : PATH_RELAY;
    if (p != n->cur_path) { n->st.path_switch++; n->cur_path = p; }
    return p;
}
static void sendp(net *n, int type, const uint8_t *pl, size_t len, int64_t now) {
    int p = pick(n, now); emit(n, type, pl, len, now, p);
}
static void end(net *n, int why) { if (n->end == END_NONE) { n->end = why; n->state = S_END; } }

int net_init(net *n, const net_cfg *c, int64_t now) {
    memset(n, 0, sizeof *n); n->c = *c; n->t0 = now; n->last_hello = -(1ll << 60); n->last_rx = now;
    n->cwnd = 32; n->ssthresh = 1e9; n->st.rtt_min = INT64_MAX;
    if (c->player < 1 || c->player > 2 || c->delay < 0 || c->delay > 4 || c->max_predict < 0 || c->max_predict > CORE_SLOTS - 2 || c->hash_every < 1 || c->hash_every > 65535 || !c->out) return -1;
    if (!c->have_path[0] && !c->have_path[1]) return -1;
    n->cur_path = c->have_path[PATH_RELAY] ? PATH_RELAY : PATH_DIRECT;
    return 0;
}
void net_free(net *n) { free(n->rbuf); free(n->got); free(n->csent); n->rbuf = 0; n->got = 0; n->csent = 0; }

/* ---- handshake ---- */
#define HELLO_LEN 86
static void hello(net *n, int64_t now) {
    uint8_t b[HELLO_LEN] = {0}; memcpy(b, n->c.nonce, 8); if (n->have_peer_nonce) memcpy(b + 8, n->peer_nonce, 8);
    memcpy(b + 16, n->c.game, 16); memcpy(b + 32, n->c.rom, 32); b[64] = CORE_IF_VERSION; b[65] = n->c.delay; b[66] = n->c.max_predict; b[67] = n->have_peer_nonce; p16(b + 68, n->c.hash_every); p32(b + 70, n->c.frame_us); for (int i = 0; i < 3; i++) p32(b + 74 + 4 * i, n->c.id[i]);
    emit(n, T_HELLO, b, sizeof b, now, -1); n->last_hello = now;
}
static void derive(const net *n, uint8_t out[32]) {        /* session key = HMAC(match key, "CPSN1" | nonce of player 1 | nonce of player 2) */
    uint8_t m[21]; int h = n->c.player == 1; memcpy(m, "CPSN1", 5); memcpy(m + 5, h ? n->c.nonce : n->peer_nonce, 8); memcpy(m + 13, h ? n->peer_nonce : n->c.nonce, 8);
    hmac_sha256(n->c.key, 32, m, 21, out);
}
static void establish(net *n, int64_t now) {
    if (n->established) return;
    derive(n, n->skey); n->established = 1; n->st.established_at = now; n->snap_t0 = now; n->last_pace = now;
    n->rx_top = 0; memset(n->win, 0, sizeof n->win); if (n->state == S_HELLO) n->state = S_SNAP;
}
static void refuse(net *n, int why, int64_t now) {
    uint8_t b[1] = {why}; if (!n->reject) n->reject = why; for (int i = 0; i < 3; i++) emit(n, T_REJECT, b, 1, now, -1); end(n, END_SETUP);
}
static int on_hello(net *n, const uint8_t *b, size_t len, int64_t now) {
    if (len != HELLO_LEN) return -1;
    if (n->established) { return 0; }
    int why = 0;
    if (b[64] != CORE_IF_VERSION || g32(b + 82) != n->c.id[2]) why = RJ_COREIF; else if (memcmp(b + 16, n->c.game, 16)) why = RJ_GAME; else if (memcmp(b + 32, n->c.rom, 32) || g32(b + 78) != n->c.id[1]) why = RJ_ROM;
    else if (b[65] > 4 || b[66] != n->c.max_predict || (int)g16(b + 68) != n->c.hash_every || (int)g32(b + 70) != n->c.frame_us || g32(b + 74) != n->c.id[0]) why = RJ_OPTIONS;
    memcpy(n->peer_nonce, b, 8); n->have_peer_nonce = 1;
    if (b[67] && !memcmp(b + 8, n->c.nonce, 8)) {         /* the peer has answered to this very run: not a replay */
        if (why) { refuse(n, why, now); return 0; }
        n->peer_delay = b[65]; establish(n, now);
    }
    hello(n, now);                                        /* the echo it needs */
    return 0;
}
/* ---- snapshot ---- */
void net_set_snapshot(net *n, const void *buf, uint32_t len, uint64_t h) {
    n->snap = buf; n->snap_len = len; n->snap_hash = h; sha256(buf, len, n->snap_sha); n->nchunk = (len + NET_CHUNK - 1) / NET_CHUNK;
    n->got = calloc(n->nchunk + 1, 1); n->csent = calloc(n->nchunk + 1, sizeof *n->csent);
}
static void send_info(net *n, int64_t now) { uint8_t b[44]; p32(b, n->snap_len); memcpy(b + 4, n->snap_sha, 32); p64(b + 36, n->snap_hash); sendp(n, T_INFO, b, 44, now); }
static void send_chunk(net *n, uint32_t i, int64_t now) {
    uint8_t b[4 + NET_CHUNK]; uint32_t o = i * NET_CHUNK, l = n->snap_len - o < NET_CHUNK ? n->snap_len - o : NET_CHUNK;
    p32(b, i); memcpy(b + 4, n->snap + o, l); if (n->csent[i]) n->st.resent_chunks++; n->st.sent_chunks++; n->csent[i] = now; sendp(n, T_CHUNK, b, 4 + l, now);
}
static int64_t rtt_or(net *n, int64_t d) { return n->srtt ? n->srtt : d; }
static void pump(net *n, int64_t now) {                    /* host: selective repeat, window grown and cut like TCP, never below 16 chunks per round trip */
    if (!n->snap || n->peer_snap_done) return;
    if (!n->have_info) { if (now - n->last_ctl >= 50000) { n->last_ctl = now; send_info(n, now); } return; }
    int64_t rtt = rtt_or(n, 100000); if (rtt < 1000) rtt = 1000;
    n->tokens += (double)(now - n->last_pace) * n->cwnd * 1.25 / rtt; n->last_pace = now; 
    /* at most 2 chunks each millisecond (18 Mbit/s) and no bursts: on the first match between two real machines 88% of the chunks were lost, sent up to 60 in a row, against 2% of the small packets of the game */
    double cap = 1 + (double)(now - n->last_pump) * 0.002; n->last_pump = now; if (cap > 6) cap = 6; if (n->tokens > cap) n->tokens = cap;
    int inflight = 0, lost = 0; uint32_t end_ = n->base + 256 < n->nchunk ? n->base + 256 : n->nchunk;
    for (uint32_t i = n->base; i < end_; i++) if (!n->got[i] && n->csent[i]) {
        /* lost: something sent a while later has already arrived, or nothing heard for too long */
        if (n->csent[i] + rtt / 4 + 5000 < n->top_acked || now - n->csent[i] > 2 * rtt + 50000) lost++; else inflight++;
    }
    if (lost && now - n->last_cut > rtt) { n->last_cut = now; n->cwnd = n->cwnd * 0.5 > 16 ? n->cwnd * 0.5 : 16; n->ssthresh = n->cwnd; }
    for (uint32_t i = n->base; i < end_ && inflight < n->cwnd && n->tokens >= 1; i++) {
        if (n->got[i]) continue;
        if (n->csent[i] && !(n->csent[i] + rtt / 4 + 5000 < n->top_acked || now - n->csent[i] > 2 * rtt + 50000)) continue;
        send_chunk(n, i, now); n->tokens -= 1; inflight++;
    }
}
static void send_sack(net *n, int64_t now) {               /* guest: status, first missing chunk, bitmap of the 256 chunks from there */
    uint8_t b[37] = {0}; b[0] = n->snap_done ? 2 : n->have_info; p32(b + 1, n->base);
    for (uint32_t i = 0; i < 256 && n->base + i < n->nchunk; i++) if (n->got[n->base + i]) b[5 + i / 8] |= 1 << (i & 7);
    sendp(n, T_SACK, b, 37, now); n->unacked_rx = 0; n->last_sack = now;
}
static int on_sack(net *n, const uint8_t *b, size_t len) {
    if (len != 37 || n->c.player != 1 || !n->snap) return -1;
    uint32_t base = g32(b + 1); if (b[0] > 2 || base > n->nchunk) return -1;
    if (b[0] >= 1) n->have_info = 1;
    if (b[0] == 2) { n->peer_snap_done = 1; return 0; }
    int fresh = 0;
#define ACKD(i) do { uint32_t j = (i); if (!n->got[j]) { if (!n->csent[j]) return -1; n->got[j] = 1; fresh++; if (n->csent[j] > n->top_acked) n->top_acked = n->csent[j]; } } while (0)
    for (uint32_t i = n->base; i < base; i++) ACKD(i);
    for (uint32_t i = 0; i < 256; i++) if (b[5 + i / 8] >> (i & 7) & 1) { if (base + i >= n->nchunk) return -1; ACKD(base + i); }
    if (base > n->base) n->base = base;
    if (n->cwnd < n->ssthresh) n->cwnd += fresh; else n->cwnd += fresh / n->cwnd;
    if (n->cwnd > 256) n->cwnd = 256;
    return 0;
}
static int on_info(net *n, const uint8_t *b, size_t len, int64_t now) {
    if (len != 44 || n->c.player != 2) return -1;
    if (!n->have_info) {
        uint32_t l = g32(b); if (!l || l > NET_MAXSNAP) return -1;
        n->rbuf = malloc(l); n->nchunk = (l + NET_CHUNK - 1) / NET_CHUNK; n->got = calloc(n->nchunk, 1);
        if (!n->rbuf || !n->got) { refuse(n, RJ_SNAPSHOT, now); return 0; }
        n->snap_len = l; memcpy(n->snap_sha, b + 4, 32); n->snap_hash = g64(b + 36); n->have_info = 1;
    }
    send_sack(n, now); return 0;
}
static int on_chunk(net *n, const uint8_t *b, size_t len, int64_t now) {
    if (len < 5 || n->c.player != 2 || !n->have_info) return -1;
    uint32_t i = g32(b); if (i >= n->nchunk) return -1;
    uint32_t o = i * NET_CHUNK, l = n->snap_len - o < NET_CHUNK ? n->snap_len - o : NET_CHUNK; if (len != 4 + l) return -1;
    if (!n->got[i]) {
        memcpy(n->rbuf + o, b + 4, l); n->got[i] = 1; n->nrecv++; while (n->base < n->nchunk && n->got[n->base]) n->base++;
        if (n->nrecv == n->nchunk) {
            uint8_t h[32]; sha256(n->rbuf, n->snap_len, h); if (memcmp(h, n->snap_sha, 32)) { refuse(n, RJ_SNAPSHOT, now); return 0; }
            n->snap_done = 1; n->st.snap_us = now - n->snap_t0;
        }
    }
    if (++n->unacked_rx >= 4 || n->snap_done) send_sack(n, now);
    return 0;
}
const uint8_t *net_snapshot(net *n, uint32_t *len, uint64_t *h) { if (n->snap_done != 1) return 0; n->snap_done = 2; *len = n->snap_len; *h = n->snap_hash; return n->rbuf; }
void net_ready(net *n, int ok) { if (!ok) { n->reject = RJ_LOCAL; n->ready = -1; } else n->ready = 1; }

/* ---- play ---- */
void net_add_local(net *n, core_input_t in) { n->lin[n->lnext % NET_RING] = in; n->lnext++; }
void net_epoch(net *n, int running, int64_t v) { n->running = running; if (running) n->epoch = v; else n->pos_base = v; }
void net_send_data(net *n, int64_t now) {
    if (n->state != S_PLAY && !n->bye_reason) return;
    uint8_t b[33 + 2 * NET_MAXIN]; uint32_t c = n->lnext - n->lack; if (c > NET_MAXIN) c = NET_MAXIN;
    p32(b, n->rnext); p32(b + 4, n->lack); b[8] = c; p32(b + 9, n->have_h ? n->hf_last : 0xffffffffu); p64(b + 13, n->h_last);
    p64(b + 21, n->running ? n->epoch : now - n->pos_base); p32(b + 29, n->lnext);
    for (uint32_t i = 0; i < c; i++) p16(b + 33 + 2 * i, n->lin[(n->lack + i) % NET_RING]);
    sendp(n, T_DATA, b, 33 + 2 * c, now); n->last_data = now;
}
static void hash_check(net *n, uint32_t k) {
    if (n->hl[k].have && n->hr[k].have && n->hl[k].f == n->hr[k].f) {
        if (n->hl[k].h == n->hr[k].h) n->st.hash_ok++; else { n->st.hash_bad++; if (n->end == END_NONE) { n->desync_frame = n->hl[k].f; end(n, END_DESYNC); } }
        n->hl[k].have = n->hr[k].have = 0;
    }
}
static void put_hash(net *n, int remote, uint32_t f, uint64_t h) {
    uint32_t k = f / n->c.hash_every % NET_HASHES;
    if (remote) { if (n->hr[k].have ? n->hr[k].f >= f : 0) return; n->hr[k].f = f; n->hr[k].h = h; n->hr[k].have = 1; }
    else { n->hl[k].f = f; n->hl[k].h = h; n->hl[k].have = 1; }
    hash_check(n, k);
}
void net_add_hash(net *n, uint32_t f, uint64_t h) {
    if (f % n->c.hash_every) return;
    n->hf_last = f; n->h_last = h; n->have_h = 1; put_hash(n, 0, f, h);
}
static uint32_t rh_seen(net *n, uint32_t f) { uint32_t k = f / n->c.hash_every % NET_HASHES; return n->hr[k].f == f && f; }
static int on_data(net *n, const uint8_t *b, size_t len, int newest, int64_t now) {
    if (len < 33 || n->state == S_HELLO || n->state == S_SNAP) return -1;
    uint32_t ack = g32(b), first = g32(b + 4), c = b[8], hf = g32(b + 9); int64_t ep = (int64_t)g64(b + 21);
    if (c > NET_MAXIN || len != 33 + 2 * c) return -1;
    if (ack > n->lnext || first > n->rnext || first + c < first) return -1;      /* acknowledges frames we never sent, or leaves a hole */
    if (n->state == S_READY && n->c.player == 2 && !n->have_start) { n->have_start = 1; n->start_at = now; }     /* every START was lost, the host is already playing */
    if (ack > n->lack) n->lack = ack;
    for (uint32_t i = 0; i < c; i++) {
        uint32_t f = first + i; core_input_t v = g16(b + 33 + 2 * i) & 0xfff;
        if (f < n->rnext) { if (n->rnext - f <= NET_RING / 2 && n->rin[f % NET_RING] != v) n->st.input_conflict++; continue; }     /* the first value counts */
        if (f >= n->lnext + 64) return -1;                 /* impossible: the peer cannot be that far ahead of us */
        n->rin[f % NET_RING] = v; n->rnext++;
    }
    if (newest) { n->peer_epoch = ep; n->have_peer_epoch = 1; }
    if (hf != 0xffffffffu && hf % n->c.hash_every == 0 && !rh_seen(n, hf) && hf < n->rnext + 64) put_hash(n, 1, hf, g64(b + 13));
    return 0;
}
int64_t net_skew(net *n, int64_t now, int64_t my_epoch) {
    (void)now; if (!n->have_peer_epoch || !n->have_clock) return 0;
    return sub(sub(n->peer_epoch, n->offset), my_epoch);           /* the side whose frame 0 "began" earlier is ahead */
}
/* ---- end ---- */
static void send_bye(net *n, int64_t now) { uint8_t b[19]; b[0] = n->bye_reason; b[1] = n->peer_bye; b[18] = n->have_fin; p32(b + 2, n->bye_frames); p32(b + 6, n->desync_frame); p64(b + 10, n->fin); sendp(n, T_BYE, b, 19, now); n->bye_sent++; n->last_bye = now; }
static void fin_check(net *n) {
    if (!n->have_fin || !n->have_peer_fin || n->bye_frames != n->peer_bye_frames || n->end != END_NONE) return;
    if (n->fin == n->peer_fin) n->st.hash_ok++; else { n->st.hash_bad++; n->desync_frame = n->bye_frames; end(n, END_DESYNC); }
    n->have_fin = 2; n->have_peer_fin = 0;
}
void net_final(net *n, uint32_t frames, uint64_t h) { n->bye_frames = frames; n->fin = h; n->have_fin = 1; fin_check(n); }
void net_finish(net *n, int reason, uint32_t frames, int64_t now) { if (n->bye_reason) return; n->bye_reason = reason; n->bye_frames = frames; n->bye_at = now; if (n->established) send_bye(n, now); }
int net_closed(net *n, int64_t now) {
    if (!n->established || n->end == END_LOST) return 1;
    int64_t t = now - n->bye_at; int64_t linger = 2 * rtt_or(n, 100000) + 100000;
    if (n->peer_bye >= 2 && t > 30000) return 1;           /* it has heard our farewell */
    if (n->peer_bye && t > linger) return 1;
    return t > 2000000;
}
static int on_bye(net *n, const uint8_t *b, size_t len) {
    if (len != 19 || b[0] < END_FINISHED || b[0] > END_SETUP) return -1;
    n->peer_bye = b[1] ? 2 : n->peer_bye ? n->peer_bye : 1; n->peer_bye_reason = b[0]; n->peer_bye_frames = g32(b + 2);
    if (b[0] == END_FINISHED && b[18] && n->have_fin != 2) { n->have_peer_fin = 1; n->peer_fin = g64(b + 10); fin_check(n); }
    if (b[0] == END_DESYNC && !n->desync_frame) n->desync_frame = g32(b + 6);
    if (n->state != S_END && b[0] != END_FINISHED) end(n, b[0] == END_DESYNC ? END_DESYNC : b[0] == END_SETUP ? END_SETUP : END_QUIT);
    return 0;
}
/* ---- in and out ---- */
static int fresh_seq(net *n, uint32_t s) {                 /* sliding window, as in RFC 4303 app. A2 */
    if (!s) return 0;
    if (s > n->rx_top) { uint32_t d = s - n->rx_top; if (d >= NET_WINBITS) memset(n->win, 0, sizeof n->win); else for (uint32_t i = n->rx_top + 1; i != s + 1; i++) n->win[i / 64 % (NET_WINBITS / 64)] &= ~(1ull << (i & 63)); n->rx_top = s; }
    else if (n->rx_top - s >= NET_WINBITS) return 0;
    uint64_t *w = &n->win[s / 64 % (NET_WINBITS / 64)], m = 1ull << (s & 63); if (*w & m) return 0;
    *w |= m; return 1;
}
static void clock_sample(net *n, int64_t t1, int64_t hold, int64_t t3, int64_t t4) {
    int64_t rtt = sub(sub(t4, t1), hold); if (rtt < 0 || rtt > 60000000 || hold < 0) return;
    n->srtt = n->srtt ? n->srtt + (rtt - n->srtt) / 8 : rtt; n->st.rtt_sum += rtt; n->st.rtt_n++; if (rtt < n->st.rtt_min) n->st.rtt_min = rtt; if (rtt > n->st.rtt_max) n->st.rtt_max = rtt;
    if (n->state == S_READY && n->peer_ready == 1) n->nready++;
    int k = n->nclk++ % NET_CLK; n->clk[k].at = t4; n->clk[k].rtt = rtt; n->clk[k].off = sub(t3, t4) + rtt / 2;                 /* = ((t2 - t1) + (t3 - t4)) / 2 with t2 = t3 - hold */
    /* the exchange with the shortest round trip among the recent ones suffers the least from jitter (as NTP does) */
    int64_t best = INT64_MAX; for (int i = 0; i < NET_CLK && i < n->nclk; i++) if (t4 - n->clk[i].at < 5000000 && n->clk[i].rtt <= best) { best = n->clk[i].rtt; n->offset = n->clk[i].off; }
    n->have_clock = 1;
}
/* input delay for this line: what 95% of the packets need, plus 3 ms, in frames. Only samples taken when the state has already arrived: before, the line is full */
#define AUTO_N 50
static int cmp64(const void *a, const void *b) { int64_t x = *(const int64_t *)a, y = *(const int64_t *)b; return (x > y) - (x < y); }
static int auto_delay(net *n) {
    int64_t v[NET_CLK]; int k = n->nready < n->nclk ? n->nready : n->nclk; if (k > NET_CLK) k = NET_CLK; if (k < 1) return 2;
    for (int i = 0; i < k; i++) v[i] = n->clk[(n->nclk - 1 - i) % NET_CLK].rtt;
    qsort(v, k, sizeof v[0], cmp64); n->slow_rtt = v[(k * 95 - 1) / 100]; int64_t f = n->c.frame_us, d = (n->slow_rtt / 2 + 3000 + f - 1) / f; return d < 1 ? 1 : d > 4 ? 4 : (int)d;
}
int net_packet(net *n, int path, const uint8_t *p, size_t len, int64_t now) {
    if (len < NET_HDR + NET_TAG || len > NET_MAXPKT || path < 0 || path >= NPATH) { n->st.bad_len++; return 0; }
    if (g16(p) != MAGIC || p[4] != 3 - n->c.player || p[3] < 1 || p[3] >= NTYPE || g16(p + 6) != len - NET_HDR - NET_TAG) { n->st.bad_hdr++; return 0; }
    int type = p[3], plain = type == T_HELLO || type == T_REJECT;
    if (!plain && !n->established) {                       /* the peer may already use the session key: a valid tag proves it knows our nonce */
        if (!n->have_peer_nonce || n->state != S_HELLO) { n->st.bad_hdr++; return 0; }
    }
    uint8_t mac[32], sk[32];
    if (plain) memcpy(sk, n->c.key, 32); else if (n->established) memcpy(sk, n->skey, 32); else derive(n, sk);
    hmac_sha256(sk, 32, p, len - NET_TAG, mac);
    if (!ct_equal(mac, p + len - NET_TAG, NET_TAG)) { n->st.bad_tag++; return 0; }
    const uint8_t *b = p + NET_HDR; size_t l = len - NET_HDR - NET_TAG;
    if (plain) {
        if (p[2] != NET_PROTO) { if (n->state == S_HELLO) refuse(n, RJ_PROTO, now); return 0; }
        if (n->established && type == T_REJECT) return 0;  /* old key: could be a replay */
    } else {
        if (p[2] != NET_PROTO) { n->st.bad_hdr++; return 0; }
        if (!n->established) establish(n, now);
        if (!fresh_seq(n, g32(p + 8))) { n->st.replay++; return 0; }
        n->peer_uses_skey = 1;
    }
    n->st.rx_pkt++; n->st.rx_bytes += len; n->st.rx_path[path]++; n->st.rx_type[type]++; n->last_rx = now; n->path_rx[path] = now;
    if (!plain) {
        if (p[5] & FL_HEAR_DIRECT) { n->peer_hears_direct = 1; n->peer_hears_at = now; } else n->peer_hears_direct = 0;
        int64_t t3 = (int64_t)g64(p + 12); if (p[5] & FL_HAVE_ECHO) clock_sample(n, (int64_t)g64(p + 20), g32(p + 28), t3, now);
        if (t3 > n->echo_t || !n->echo_at) { n->echo_t = t3; n->echo_at = now; }
    }
    int r = -1;
    switch (type) {
        case T_HELLO: r = on_hello(n, b, l, now); break;
        case T_REJECT: if (l == 1 && n->state == S_HELLO) { n->remote_reject = 1; n->reject = b[0]; end(n, END_SETUP); r = 0; } break;
        case T_INFO: r = on_info(n, b, l, now); break;
        case T_CHUNK: r = on_chunk(n, b, l, now); break;
        case T_SACK: r = on_sack(n, b, l); break;
        case T_READY: if (l == 1) { n->peer_ready = b[0] ? 1 : -1; r = 0; if (!b[0]) { n->remote_reject = 1; n->reject = RJ_LOCAL; end(n, END_SETUP); } } break;
        case T_START: if (l == 9 && n->c.player == 2 && b[8] >= 1 && b[8] <= 4) { r = 0; if (n->have_clock && !n->have_start && !n->c.delay) n->auto_delay = n->c.delay = b[8]; if (n->have_clock && !n->have_start) { n->start_at = sub(g64(b), n->offset); if (sub(n->start_at, now) > 5000000 || sub(n->start_at, now) < 0) n->start_at = now; n->have_start = 1; } } break;
        case T_DATA: r = on_data(n, b, l, g32(p + 8) == n->rx_top, now); break;
        case T_BYE: r = on_bye(n, b, l); break;
    }
    if (r < 0) n->st.malformed++;
    return 1;
}
void net_tick(net *n, int64_t now) {
    if (n->state == S_END && !n->bye_reason) return;
    if (n->bye_reason) {                                   /* leaving: repeat the farewell and, for a peer still catching up, the last inputs */
        if (n->established && now - n->last_bye >= 30000) { if (n->bye_reason == END_FINISHED && !n->peer_bye) net_send_data(n, now); send_bye(n, now); }
        return;
    }
    if (now - n->last_rx > n->c.peer_timeout && n->established) { end(n, END_LOST); return; }
    if (n->state < S_PLAY && now - n->t0 > n->c.setup_timeout) { end(n, END_LOST); return; }
    if (n->ready < 0) { uint8_t b[1] = {0}; if (n->established) for (int i = 0; i < 3; i++) sendp(n, T_READY, b, 1, now); end(n, END_SETUP); return; }
    if (!n->peer_uses_skey && now - n->last_hello >= 100000) hello(n, now);
    if (!n->established) return;
    if (n->state == S_SNAP) {
        if (n->c.player == 1) pump(n, now);
        else if (now - n->last_sack >= 20000 && (n->unacked_rx || now - n->last_sack >= 50000)) send_sack(n, now);
        if (n->ready && (n->c.player == 2 || n->peer_snap_done)) n->state = S_READY;
    }
    if (n->state == S_READY && now - n->last_ctl >= 20000) {
        uint8_t b[8] = {1}; n->last_ctl = now; sendp(n, T_READY, b, 1, now); if (n->c.player == 2) send_sack(n, now);
        if (n->c.player == 1 && n->peer_ready == 1 && n->have_clock) {
            if (!n->ready_at) n->ready_at = now;
            int slow = now - n->ready_at > 5000000;         /* a line that loses nearly everything: go with what there is */
            if (!n->c.delay && (n->nready >= AUTO_N || slow)) n->auto_delay = n->c.delay = auto_delay(n);
            if (!n->have_start && n->c.delay) { n->have_start = 1; n->start_at = now + rtt_or(n, 100000) + 50000 + n->c.lead; }
        }
    }
    if (n->state == S_READY && n->have_start) {
        if (n->c.player == 1 && now - n->last_data >= 10000) { uint8_t b[9]; p64(b, n->start_at); b[8] = n->c.delay; sendp(n, T_START, b, 9, now); n->last_data = now; }
        if (now >= n->start_at) { n->state = S_PLAY; n->st.started_at = now; n->pos_base = 0; n->running = 0; n->last_ctl = 0; }
    }
    if (n->state == S_PLAY && now - n->last_data >= n->c.frame_us + 2000) net_send_data(n, now);
    /* probe the direct path while the relay is in use */
    if (n->c.have_path[0] && n->c.have_path[1] && pick(n, now) == PATH_RELAY && now - n->last_hello >= 200000) { n->last_hello = now; uint8_t b[1] = {1}; emit(n, T_READY, b, 1, now, PATH_DIRECT); }
    /* and keep the relay warm while the direct path is in use */
    if (n->c.have_path[0] && n->c.have_path[1] && n->cur_path == PATH_DIRECT && now - n->last_hello >= 1000000) { n->last_hello = now; uint8_t b[1] = {1}; emit(n, T_READY, b, 1, now, PATH_RELAY); }
}
