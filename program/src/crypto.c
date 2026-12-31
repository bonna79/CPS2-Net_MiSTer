/* GPL-3.0-or-later */
#include "crypto.h"
#include <string.h>
static const uint32_t K[64] = {
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }
static void block(sha256_t *s, const uint8_t *p) {
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4*i] << 24 | (uint32_t)p[4*i+1] << 16 | (uint32_t)p[4*i+2] << 8 | p[4*i+3];
    for (int i = 16; i < 64; i++)
        w[i] = w[i-16] + w[i-7] + (ror(w[i-15],7) ^ ror(w[i-15],18) ^ w[i-15] >> 3) + (ror(w[i-2],17) ^ ror(w[i-2],19) ^ w[i-2] >> 10);
    memcpy(v, s->h, 32);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = v[7] + (ror(v[4],6) ^ ror(v[4],11) ^ ror(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint32_t t2 = (ror(v[0],2) ^ ror(v[0],13) ^ ror(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 28); v[4] += t1; v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
}
void sha256_init(sha256_t *s) {
    static const uint32_t h0[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(s->h, h0, 32); s->len = 0;
}
void sha256_add(sha256_t *s, const void *pv, size_t n) {
    const uint8_t *p = pv; size_t o = s->len & 63; s->len += n;
    if (o) { size_t k = 64 - o < n ? 64 - o : n; memcpy(s->buf + o, p, k); p += k; n -= k; if (o + k < 64) return; block(s, s->buf); }
    for (; n >= 64; p += 64, n -= 64) block(s, p);
    if (n) memcpy(s->buf, p, n);
}
void sha256_end(sha256_t *s, uint8_t out[32]) {
    uint64_t bits = s->len * 8; uint8_t pad[72] = {0x80}; size_t o = s->len & 63, n = (o < 56 ? 56 : 120) - o;
    for (int i = 0; i < 8; i++) pad[n + i] = bits >> (56 - 8 * i);
    sha256_add(s, pad, n + 8);
    for (int i = 0; i < 32; i++) out[i] = s->h[i/4] >> (24 - 8 * (i & 3));
}
void sha256(const void *p, size_t n, uint8_t out[32]) { sha256_t s; sha256_init(&s); sha256_add(&s, p, n); sha256_end(&s, out); }
void hmac_sha256(const uint8_t *key, size_t klen, const void *p, size_t n, uint8_t out[32]) {
    uint8_t k[64] = {0}, t[64]; sha256_t s;
    if (klen > 64) sha256(key, klen, k); else memcpy(k, key, klen);
    for (int i = 0; i < 64; i++) t[i] = k[i] ^ 0x36;
    sha256_init(&s); sha256_add(&s, t, 64); sha256_add(&s, p, n); sha256_end(&s, out);
    for (int i = 0; i < 64; i++) t[i] = k[i] ^ 0x5c;
    sha256_init(&s); sha256_add(&s, t, 64); sha256_add(&s, out, 32); sha256_end(&s, out);
}
int ct_equal(const uint8_t *a, const uint8_t *b, size_t n) { uint8_t d = 0; while (n--) d |= *a++ ^ *b++; return d == 0; }
