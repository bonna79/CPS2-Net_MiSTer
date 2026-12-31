/* Small strict JSON reader, only as much as SPEC.md needs. GPL-3.0-or-later */
#include "setup.h"
#include <string.h>
#include <stdlib.h>
typedef struct { const char *p, *e; const char *err; setup *s; } ctx;
enum { K_VERSION = 1, K_ID = 2, K_GAME = 4, K_ROM = 8, K_PLAYER = 16, K_PORT = 32, K_KEY = 64, K_DELAY = 128, K_PEER = 256, K_RELAY = 512, K_PIP = 1024, K_PPORT = 2048, K_RIP = 4096, K_RPORT = 8192, K_TOKEN = 16384, K_ALL = 1023 };
static void ws(ctx *c) { while (c->p < c->e && (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r')) c->p++; }
static int fail(ctx *c, const char *m) { if (!c->err) c->err = m; return -1; }
static int lit(ctx *c, const char *w) { size_t l = strlen(w); if ((size_t)(c->e - c->p) < l || memcmp(c->p, w, l)) return 0; c->p += l; return 1; }
static int hexv(int ch) { return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1; }
/* string into buf (always terminated); longer strings are an error. \uXXXX becomes '?' */
static int str(ctx *c, char *buf, size_t max) {
    size_t n = 0; ws(c); if (c->p >= c->e || *c->p != '"') return fail(c, "string expected"); c->p++;
    while (c->p < c->e && *c->p != '"') {
        unsigned char ch = *c->p++; if (ch < 0x20) return fail(c, "control character in string");
        if (ch == '\\') { if (c->p >= c->e) break; ch = *c->p++; switch (ch) { case 'n': ch = '\n'; break; case 't': ch = '\t'; break; case 'r': ch = '\r'; break; case 'b': ch = '\b'; break; case 'f': ch = '\f'; break; case '"': case '\\': case '/': break;
            case 'u': for (int i = 0; i < 4; i++) if (c->p >= c->e || hexv(*c->p++) < 0) return fail(c, "bad \\u"); ch = '?'; break; default: return fail(c, "bad escape"); } }
        if (n + 1 >= max) return fail(c, "string too long");
        buf[n++] = ch;
    }
    if (c->p >= c->e) return fail(c, "unterminated string");
    c->p++; buf[n] = 0; if (strlen(buf) != n) return fail(c, "NUL in string"); return 0;
}
static int integer(ctx *c, int *v) {
    ws(c);
    long x = 0; int d = 0, neg = 0;
    if (c->p < c->e && *c->p == '-') { neg = 1; c->p++; }
    while (c->p < c->e && *c->p >= '0' && *c->p <= '9') { x = x * 10 + *c->p++ - '0'; if (++d > 9) return fail(c, "number too large"); }
    if (!d || (c->p < c->e && (*c->p == '.' || *c->p == 'e' || *c->p == 'E'))) return fail(c, "integer expected");
    *v = neg ? -x : x; return 0;
}
static int hex(ctx *c, uint8_t *out, int n, const char *m) { char b[130]; if (str(c, b, sizeof b)) return -1; if (strlen(b) != (size_t)n * 2) return fail(c, m); for (int i = 0; i < n; i++) { int a = hexv(b[2*i]), d = hexv(b[2*i+1]); if (a < 0 || d < 0) return fail(c, m); out[i] = a << 4 | d; } return 0; }
static int skip(ctx *c, int depth) {                       /* value of an unknown key */
    char b[1024]; ws(c); if (depth > 8 || c->p >= c->e) return fail(c, "value expected");
    if (*c->p == '"') return str(c, b, sizeof b);
    if (*c->p == '{' || *c->p == '[') { char o = *c->p++, z = o == '{' ? '}' : ']'; ws(c); if (c->p < c->e && *c->p == z) { c->p++; return 0; }
        for (;;) { if (o == '{') { if (str(c, b, sizeof b)) return -1; ws(c); if (c->p >= c->e || *c->p++ != ':') return fail(c, "':' expected"); } if (skip(c, depth + 1)) return -1; ws(c); if (c->p >= c->e) return fail(c, "truncated"); char k = *c->p++; if (k == z) return 0;
            if (k != ',') return fail(c, "',' expected"); } }
    if (lit(c, "null") || lit(c, "true") || lit(c, "false")) return 0;
    if (*c->p == '-') c->p++;
    const char *q = c->p; while (c->p < c->e && strchr("0123456789.eE+-", *c->p) && *c->p) c->p++; return c->p > q ? 0 : fail(c, "value expected");
}
static int object(ctx *c, int where) {                     /* where: 0 top, 1 peer, 2 relay */
    setup *s = c->s; char k[64]; ws(c);
    if (c->p >= c->e || *c->p != '{') return fail(c, "object expected");
    c->p++; ws(c);
    if (c->p < c->e && *c->p == '}') { c->p++; return 0; }
    for (;;) {
        if (str(c, k, sizeof k)) return -1;
        ws(c);
        if (c->p >= c->e || *c->p++ != ':') return fail(c, "':' expected");
        ws(c);
        unsigned bit = 0; int r = 0;
#define KEY(w, n, b) (where == w && !strcmp(k, n) && (bit = b))
        if (KEY(0, "version", K_VERSION)) r = integer(c, &s->version); else if (KEY(0, "match_id", K_ID)) r = str(c, s->match_id, sizeof s->match_id);
        else if (KEY(0, "game", K_GAME)) r = str(c, s->game, sizeof s->game); else if (KEY(0, "rom_sha256", K_ROM)) r = hex(c, s->rom, 32, "rom_sha256: 64 hex digits expected");
        else if (KEY(0, "player", K_PLAYER)) r = integer(c, &s->player); else if (KEY(0, "local_port", K_PORT)) r = integer(c, &s->local_port); else if (KEY(0, "delay", K_DELAY)) r = integer(c, &s->delay);
        else if (KEY(0, "key", K_KEY)) r = hex(c, s->key, 32, "key: 64 hex digits expected");
        else if (KEY(0, "peer", K_PEER)) { if (!lit(c, "null")) { s->have_peer = 1; r = object(c, 1); } }
        else if (KEY(0, "relay", K_RELAY)) { if (!lit(c, "null")) { s->have_relay = 1; r = object(c, 2); } }
        else if (KEY(1, "ip", K_PIP)) r = str(c, s->peer_ip, sizeof s->peer_ip); else if (KEY(1, "port", K_PPORT)) r = integer(c, &s->peer_port);
        else if (KEY(2, "ip", K_RIP)) r = str(c, s->relay_ip, sizeof s->relay_ip); else if (KEY(2, "port", K_RPORT)) r = integer(c, &s->relay_port);
        else if (KEY(2, "token", K_TOKEN)) { ws(c); if (!lit(c, "null")) r = hex(c, s->token, 16, "token: 32 hex digits expected"); else bit = 0; }
        else r = skip(c, 0);
        if (r) return -1;
        if (bit & s->seen) return fail(c, "duplicate key");
        s->seen |= bit; ws(c); if (c->p >= c->e) return fail(c, "truncated"); char z = *c->p++; if (z == '}') return 0; if (z != ',') return fail(c, "',' expected"); 
    }
}
int setup_parse(const char *t, size_t len, setup *s, const char **err) {
    memset(s, 0, sizeof *s); ctx c = {t, t + len, 0, s}; *err = 0;
    if (!object(&c, 0)) { ws(&c); if (c.p != c.e) fail(&c, "text after the object"); }
    if (!c.err) {
        if ((s->seen & K_ALL) != K_ALL) fail(&c, "missing key"); else if (s->version != 1) fail(&c, "version is not 1"); else if (s->player != 1 && s->player != 2) fail(&c, "player must be 1 or 2");
        else if (s->delay < 0 || s->delay > 4) fail(&c, "delay must be 0 (automatic) or 1..4"); else if (s->local_port < 0 || s->local_port > 65535) fail(&c, "local_port"); else if (!s->game[0]) fail(&c, "game is empty");
        else if (!s->have_peer && !s->have_relay) fail(&c, "neither peer nor relay");
        else if (s->have_peer && ((s->seen & (K_PIP | K_PPORT)) != (K_PIP | K_PPORT) || s->peer_port < 1 || s->peer_port > 65535)) fail(&c, "peer");
        else if (s->have_relay && ((s->seen & (K_RIP | K_RPORT | K_TOKEN)) != (K_RIP | K_RPORT | K_TOKEN) || s->relay_port < 1 || s->relay_port > 65535)) fail(&c, "relay (ip, port and token of 16 bytes)");
    }
    *err = c.err; return c.err ? -1 : 0;
}
