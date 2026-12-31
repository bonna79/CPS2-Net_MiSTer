/* The opponent holds the match key, so the fuzzer signs its packets correctly: everything behind the tag check is reached.
   The input is a list of records: op, length, bytes. Also raw packets without a valid tag, lost time, local activity. GPL-3.0-or-later */
#include "../src/net.c"
#include <assert.h>
static uint8_t last[NET_MAXPKT]; static size_t lastn;
static void out(void *c, int path, const uint8_t *p, size_t n) { (void)c; (void)path; assert(n <= NET_MAXPKT); memcpy(last, p, n); lastn = n; }
static uint32_t pseq; 
static void feed(net *n, int type, int proto, int flags, int path, const uint8_t *b, size_t l, int64_t now) {
    uint8_t *k = malloc(NET_HDR + l + NET_TAG), mac[32];        /* exact size: ASan sees any overread */
    memset(k, 0, NET_HDR); p16(k, MAGIC); k[2] = proto; k[3] = type; k[4] = 3 - n->c.player; k[5] = flags; p16(k + 6, l); p32(k + 8, ++pseq); p64(k + 12, now + 777); p64(k + 20, now - 30000); p32(k + 28, 100); memcpy(k + NET_HDR, b, l);
    if (flags & 0x80 && l >= 16) memcpy(k + 12, b, 16);          /* hostile times */
    uint8_t sk[32]; if (type == T_HELLO || type == T_REJECT) memcpy(sk, n->c.key, 32); else if (n->established) memcpy(sk, n->skey, 32); else derive(n, sk);
    hmac_sha256(sk, 32, k, NET_HDR + l, mac); memcpy(k + NET_HDR + l, mac, NET_TAG); net_packet(n, path, k, NET_HDR + l + NET_TAG, now); free(k);
}
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t len) {
    if (len < 4) return 0;
    static net n; net_cfg c = {0}; int64_t now = 1000000; pseq = 0; c.player = 1 + (d[0] & 1); c.delay = 1 + (d[0] >> 1 & 3); c.max_predict = 6; c.hash_every = 30; c.frame_us = 16768; c.have_path[0] = 1; c.have_path[1] = d[0] >> 3 & 1; c.peer_timeout = 5000000; c.setup_timeout = 30000000; c.out = out; memcpy(c.game, "ssf2xj", 6);
    if (net_init(&n, &c, now)) return 0;
    static uint8_t snap[5000]; if (c.player == 1) { net_set_snapshot(&n, snap, sizeof snap, 1); net_ready(&n, 1); }
    if (d[0] & 16) {                                       /* half of the runs start from an established session, some already playing */
        memcpy(n.peer_nonce, "12345678", 8); n.have_peer_nonce = 1; establish(&n, now); if (d[0] & 32) { n.state = S_PLAY; n.have_info = c.player == 1; n.ready = 1; for (int i = 0; i < c.delay; i++) net_add_local(&n, 0); }
    }
    size_t o = 1;
    while (o + 3 <= len) {
        int op = d[o]; size_t l = d[o + 1] | (d[o + 2] & 3) << 8 | (size_t)(d[o + 2] >> 2 & 1) << 10; int fl = d[o + 2] >> 3; o += 3; if (l > len - o) l = len - o; if (l > NET_MAXPKT - NET_HDR - NET_TAG) l = NET_MAXPKT - NET_HDR - NET_TAG;
        const uint8_t *b = d + o; o += l;
        if (op < 200) feed(&n, op % NTYPE, op / NTYPE % 16 == 15 ? 2 : NET_PROTO, (fl & 3) | (fl & 4 ? 0x80 : 0), fl >> 3 & 1, b, l, now);
        else if (op < 210) { uint8_t *k = malloc(l + 1); memcpy(k, b, l); net_packet(&n, fl & 1, k, l, now); free(k); }
        else if (op < 220 && lastn) { uint8_t k[NET_MAXPKT]; memcpy(k, last, lastn); net_packet(&n, 0, k, lastn, now); }         /* our own packet reflected */
        else if (op < 235) { if (n.lnext - n.lack < 100) { net_add_local(&n, op); net_send_data(&n, now); } }
        else if (op < 240) net_add_hash(&n, 30u * l, op);
        else if (op < 242) { net_final(&n, l, op); net_finish(&n, END_FINISHED, l, now); }
        else now += (int64_t)l * 1000;
        uint32_t sl; uint64_t sh; if (net_snapshot(&n, &sl, &sh)) net_ready(&n, op & 1);
        net_tick(&n, now); (void)net_skew(&n, now, 5); (void)net_closed(&n, now);
        assert(n.lack <= n.lnext && n.base <= n.nchunk && (n.established || n.rnext == 0) && n.rnext <= n.lnext + 64);
    }
    net_free(&n); return 0;
}
