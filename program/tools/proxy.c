/* Impairment proxy and relay stand-in. GPL-3.0-or-later
   proxy <seconds of life> <scale> <seed> <portA> <toA> <portB> <toB> <relay port or 0> k=v ...
   What arrives on portA (from console A) leaves from portB towards 127.0.0.1:toB, and the other way round.
   The relay port forwards datagrams between the two holders of the same 16-byte token.
   delay jitter (ms, one way; jitter uniform 0..j added to the delay), dba (extra ms B->A), loss dupl reorder (%), reorder_ms (extra delay of a reordered packet),
   burst (% chance per packet to enter a burst) burst_ms (every packet lost during it), cut=a:b (direct path dead from a to b seconds, b=0: for ever), corrupt (%): one bit flipped in a copy, replay (%): an old packet sent again,
   lazy=1: no impairment until the first DATA packet, so that the snapshot transfer does not dominate runs in stretched time */
#include <arpa/inet.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <signal.h>
typedef struct { int64_t at; int sock, len; struct sockaddr_in to; uint64_t id; uint8_t b[1400]; } pk;
static pk **heap; static int nh, cap; static uint64_t ids; static volatile sig_atomic_t stop; static void sig(int s) { (void)s; stop = 1; }
static int less(pk *a, pk *b) { return a->at < b->at || (a->at == b->at && a->id < b->id); }
static void push(pk *p) { if (nh == cap) heap = realloc(heap, (cap = cap * 2 + 64) * sizeof *heap); int i = nh++; heap[i] = p; while (i && less(heap[i], heap[(i-1)/2])) { pk *t = heap[i]; heap[i] = heap[(i-1)/2]; heap[(i-1)/2] = t; i = (i-1)/2; } }
static pk *pop(void) { pk *r = heap[0]; heap[0] = heap[--nh]; for (int i = 0;;) { int c = 2*i+1; if (c >= nh) break; if (c+1 < nh && less(heap[c+1], heap[c])) c++; if (!less(heap[c], heap[i])) break; pk *t = heap[i]; heap[i] = heap[c]; heap[c] = t; i = c; } return r; }
static int64_t now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ll + t.tv_nsec; }
static uint64_t rs; static double u(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (rs >> 11) / 9007199254740992.0; }
static double delay, jitter, dba, loss, dupl, reorder, reorder_ms = 30, burst, burst_ms = 100, corrupt, replay, lazy, cuta = -1, cutb; static double scale;
static struct { uint64_t in, in_bytes, lost, burst, dup, late, corrupt, replay, out, cut, warm; int64_t burst_end; uint8_t old[1400]; int oldlen; double dsum; uint64_t dn; } st[2];
static int mk(int port) { int s = socket(AF_INET, SOCK_DGRAM, 0), z = 1 << 20; struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(port); setsockopt(s, SOL_SOCKET, SO_RCVBUF, &z, sizeof z); setsockopt(s, SOL_SOCKET, SO_SNDBUF, &z, sizeof z); if (bind(s, (void *)&a, sizeof a)) { perror("bind"); exit(1); } return s; }
static void sched(int dir, int s, struct sockaddr_in to, const uint8_t *b, int n, int64_t t, double extra) {
    double d = delay + (dir ? dba : 0) + jitter * u() + extra; pk *p = malloc(sizeof *p); p->at = t + (int64_t)(d * 1e6 * scale); p->sock = s; p->to = to; p->len = n; p->id = ids++; memcpy(p->b, b, n); st[dir].dsum += d; st[dir].dn++; push(p);
}
static void handle(int dir, int s, struct sockaddr_in to, uint8_t *b, int n, int64_t t, int64_t t0, int direct) {
    if (n > 1400) return;
    st[dir].in++; st[dir].in_bytes += n; double sec = (t - t0) / 1e9 / scale;
    if (direct && cuta >= 0 && sec >= cuta && (cutb <= 0 || sec < cutb)) { st[dir].cut++; return; }
    if (lazy) { if (n >= 48 && b[0] == 0x43 && b[1] == 0x50 && b[3] == 8) lazy = 0; else { double d = delay, j = jitter; delay = jitter = 0; sched(dir, s, to, b, n, t, dir ? -dba : 0); delay = d; jitter = j; st[dir].warm++; return; } }     /* perfect network until the match begins (first DATA packet) */
    double r[8]; for (int i = 0; i < 8; i++) r[i] = u() * 100;     /* always the same number of draws per packet */
    if (t < st[dir].burst_end) { st[dir].burst++; return; }
    if (r[0] < burst) { st[dir].burst_end = t + (int64_t)(burst_ms * 1e6 * scale); st[dir].burst++; return; }
    if (r[1] < corrupt) { uint8_t c[1400]; memcpy(c, b, n); int k = (int)(u() * n * 8); c[k / 8] ^= 1 << (k & 7); sched(dir, s, to, c, n, t, 0); st[dir].corrupt++; }
    if (r[2] < replay && st[dir].oldlen) { sched(dir, s, to, st[dir].old, st[dir].oldlen, t, 0); st[dir].replay++; }
    if (r[3] < 5) { memcpy(st[dir].old, b, n); st[dir].oldlen = n; }
    if (r[4] < loss) { st[dir].lost++; return; }
    double x = 0; if (r[5] < reorder) { x = reorder_ms; st[dir].late++; }
    sched(dir, s, to, b, n, t, x); if (r[6] < dupl) { sched(dir, s, to, b, n, t, 0); st[dir].dup++; }
}
int main(int c, char **v) {
    if (c < 9) return 2;
    signal(SIGTERM, sig); double life = atof(v[1]); scale = atof(v[2]); rs = strtoull(v[3], 0, 0) * 0x9e3779b97f4a7c15ull | 1; for (int i = 0; i < 10; i++) u();
    for (int i = 9; i < c; i++) { char *e = strchr(v[i], '='); if (!e) return 2; *e++ = 0; double x = atof(e);
#define O(n) else if (!strcmp(v[i], #n)) n = x;
        if (!strcmp(v[i], "cut")) { cuta = x; cutb = strchr(e, ':') ? atof(strchr(e, ':') + 1) : 0; } O(delay) O(jitter) O(dba) O(loss) O(dupl) O(reorder) O(reorder_ms) O(burst) O(burst_ms) O(corrupt) O(replay) O(lazy) else { fprintf(stderr, "option %s?\n", v[i]); return 2; } }
    int pa = atoi(v[4]), pb = atoi(v[6]), pr = atoi(v[8]); struct pollfd f[3] = {{pa ? mk(pa) : -1, POLLIN, 0}, {pb ? mk(pb) : -1, POLLIN, 0}, {pr ? mk(pr) : -1, POLLIN, 0}};
    struct sockaddr_in ta = {0}, tb; ta.sin_family = AF_INET; ta.sin_addr.s_addr = htonl(INADDR_LOOPBACK); tb = ta; ta.sin_port = htons(atoi(v[5])); tb.sin_port = htons(atoi(v[7]));
    struct { uint8_t tok[16]; struct sockaddr_in a[2]; int n; } rel[16]; int nrel = 0; uint64_t rfwd = 0; int64_t t0 = now();
    while (!stop && now() - t0 < life * 1e9) {
        int64_t w = nh ? heap[0]->at - now() : 5000000; if (w < 0) w = 0; if (w > 5000000) w = 5000000; struct timespec ts = {0, w}; ppoll(f, 3, &ts, 0);
        for (int k = 0; k < 3; k++) if (f[k].revents & POLLIN) for (int i = 0; i < 64; i++) {
            uint8_t b[2048]; struct sockaddr_in from; socklen_t fl = sizeof from; int n = recvfrom(f[k].fd, b, sizeof b, MSG_DONTWAIT, (void *)&from, &fl); if (n < 0) break; int64_t t = now();
            if (k == 0) handle(0, f[1].fd, tb, b, n, t, t0, 1); else if (k == 1) handle(1, f[0].fd, ta, b, n, t, t0, 1);
            else if (n >= 16) { int j = 0; while (j < nrel && memcmp(rel[j].tok, b, 16)) j++; if (j == nrel) { if (nrel == 16) continue; nrel++; memcpy(rel[j].tok, b, 16); rel[j].n = 0; }
                int m = 0; while (m < rel[j].n && (rel[j].a[m].sin_port != from.sin_port || rel[j].a[m].sin_addr.s_addr != from.sin_addr.s_addr)) m++; if (m == rel[j].n) { if (m == 2) continue; rel[j].a[rel[j].n++] = from; }
                if (rel[j].n == 2) { rfwd++; handle(from.sin_port == ta.sin_port ? 0 : 1, f[2].fd, rel[j].a[!m], b, n, t, t0, 0); } }
        }
        int64_t t = now(); while (nh && heap[0]->at <= t) { pk *p = pop(); sendto(p->sock, p->b, p->len, 0, (void *)&p->to, sizeof p->to); free(p); }
    }
    printf("{"); for (int d = 0; d < 2; d++) printf("%s\"%s\":{\"in\":%llu,\"bytes\":%llu,\"lost\":%llu,\"burst_lost\":%llu,\"dup\":%llu,\"reordered\":%llu,\"corrupt\":%llu,\"replayed\":%llu,\"cut\":%llu,\"delay_avg_ms\":%.2f}", d ? "," : "", d ? "BA" : "AB", (unsigned long long)st[d].in, (unsigned long long)st[d].in_bytes, (unsigned long long)st[d].lost, (unsigned long long)st[d].burst, (unsigned long long)st[d].dup, (unsigned long long)st[d].late, (unsigned long long)st[d].corrupt, (unsigned long long)st[d].replay, (unsigned long long)st[d].cut, st[d].dn ? st[d].dsum / st[d].dn : 0);
    printf(",\"relayed\":%llu,\"seconds\":%.3f}\n", (unsigned long long)rfwd, (now() - t0) / 1e9 / scale); return 0;
}
