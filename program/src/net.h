/* Session between two consoles: handshake, snapshot transfer, inputs, clock, hashes, end of match.
   Pure state machine: no sockets, no threads, no clock of its own. The caller gives it packets and the time in us and sends what it emits.
   GPL-3.0-or-later */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core_if.h"
#include "crypto.h"
#define NET_PROTO    4
#define NET_MAXPKT   1200          /* largest datagram without the 16-byte relay token */
#define NET_CHUNK    1024
#define NET_HDR      32
#define NET_TAG      16
#define NET_RING     256           /* frames of input history */
#define NET_MAXIN    40            /* inputs in one packet */
#define NET_MAXSNAP  (16u << 20)
#define NET_WINBITS  1024          /* anti-replay window */
#define NET_HASHES   32
#define NET_CLK      256
enum { PATH_DIRECT, PATH_RELAY, NPATH };
enum { T_HELLO = 1, T_REJECT, T_INFO, T_CHUNK, T_SACK, T_READY, T_START, T_DATA, T_BYE, NTYPE };
enum { S_HELLO, S_SNAP, S_READY, S_PLAY, S_END };
enum { END_NONE, END_FINISHED, END_QUIT, END_LOST, END_DESYNC, END_SETUP };       /* why the session ended */
enum { RJ_NONE, RJ_PROTO, RJ_COREIF, RJ_GAME, RJ_ROM, RJ_OPTIONS, RJ_PLAYER, RJ_SNAPSHOT, RJ_LOCAL };
typedef struct {
    int player;                    /* 1 (host, sends the snapshot) or 2 */
    uint8_t key[32], rom[32], nonce[8]; uint32_t id[3];                  /* platform.h, backend.id: must be equal on both sides */
    char game[16];
    int delay, max_predict;        /* delay 0: measured before the first frame by the host, for both.  max_predict and hash_every must match on both sides, delay may differ */
    int hash_every;                /* frames between two exchanged hashes */
    int frame_us;
    int have_path[NPATH];
    int64_t peer_timeout, setup_timeout, lead;   /* lead: time for the countdown before the first frame, chosen by player 1 */
    void (*out)(void *ctx, int path, const uint8_t *p, size_t n);
    void *ctx;
} net_cfg;
typedef struct {
    uint64_t tx_pkt, tx_bytes, rx_pkt, rx_bytes, bad_len, bad_hdr, bad_tag, replay, malformed, tx_path[NPATH], rx_path[NPATH], path_switch;
    uint64_t input_conflict, hash_ok, hash_bad, resent_chunks, sent_chunks, rx_type[NTYPE];
    int64_t rtt_min, rtt_max, rtt_sum, rtt_n, snap_us, established_at, started_at;
} net_stats;
typedef struct net {
    net_cfg c; net_stats st;
    int state, end, reject, remote_reject;
    uint8_t peer_nonce[8], skey[32]; int have_peer_nonce, established, peer_uses_skey;
    uint32_t seq, rx_top; uint64_t win[NET_WINBITS / 64];
    int64_t t0, last_rx, last_hello, last_data, last_ctl;
    int64_t echo_t, echo_at;                                   /* peer's last send time and when we received it */
    int peer_delay; int64_t last_pump;
    int64_t ready_at; int nready;  /* since when both exchange packets with nothing else on the line, and samples of the round trip taken since then */
    int auto_delay; int64_t slow_rtt;
    /* clock */
    struct { int64_t at, rtt, off; } clk[NET_CLK]; int nclk; int64_t srtt, offset; int have_clock;    /* offset = peer clock - my clock */
    /* paths */
    int64_t path_rx[NPATH]; int peer_hears_direct; int64_t peer_hears_at; int cur_path;
    /* snapshot */
    const uint8_t *snap; uint8_t *rbuf; uint32_t snap_len; uint8_t snap_sha[32]; uint64_t snap_hash; int have_info, snap_done, snap_fail;
    uint32_t nchunk, base, nrecv; uint8_t *got; int64_t *csent; int64_t top_acked; double cwnd, ssthresh, tokens; int64_t last_cut, last_pace, last_sack; int unacked_rx, peer_snap_done;
    int64_t snap_t0;
    int ready, peer_ready; int64_t start_at; int have_start;
    /* inputs. local: frames [lack, lnext) not yet acknowledged; remote: all frames < rnext known */
    core_input_t lin[NET_RING], rin[NET_RING]; uint32_t lnext, lack, rnext;
    int64_t epoch; int running; int64_t pos_base;              /* see net_epoch() */
    int64_t peer_epoch; int have_peer_epoch;
    /* hashes: ring by (frame/hash_every) */
    struct { uint32_t f; uint64_t h; int have; } hl[NET_HASHES], hr[NET_HASHES]; uint32_t hf_last; uint64_t h_last; int have_h;
    uint32_t desync_frame;
    /* end */
    int bye_reason, bye_sent; uint32_t bye_frames; int64_t bye_at, last_bye; int peer_bye, peer_bye_reason; int have_fin, have_peer_fin; uint64_t fin, peer_fin; uint32_t peer_bye_frames;
} net;
int  net_init(net *n, const net_cfg *c, int64_t now);         /* 0 = ok */
void net_free(net *n);
int  net_packet(net *n, int path, const uint8_t *p, size_t len, int64_t now);   /* 1 = authenticated and fresh, 0 = dropped */
void net_tick(net *n, int64_t now);                            /* call every few ms */
void net_set_snapshot(net *n, const void *buf, uint32_t len, uint64_t state_hash);     /* host, before the first tick. The buffer must stay valid */
const uint8_t *net_snapshot(net *n, uint32_t *len, uint64_t *state_hash);              /* guest: non-NULL once, complete and with the right SHA-256 */
void net_ready(net *n, int ok);                                /* snapshot loaded (ok) or refused */
void net_add_local(net *n, core_input_t in);                   /* input for frame lnext */
void net_send_data(net *n, int64_t now);
void net_epoch(net *n, int running, int64_t epoch_or_pos);     /* running: epoch = time at which frame 0 would have begun; stopped: epoch keeps growing, pos = frames already run, in us */
int64_t net_skew(net *n, int64_t now, int64_t my_epoch);       /* >0: this side is ahead of the other, by us */
void net_add_hash(net *n, uint32_t frame, uint64_t h);
void net_final(net *n, uint32_t frames, uint64_t h);          /* before net_finish: hash of the last state, compared even when its frame is not a multiple of hash_every */
void net_finish(net *n, int reason, uint32_t frames, int64_t now);
int  net_closed(net *n, int64_t now);                          /* after net_finish: the peer knows, or we waited long enough */
