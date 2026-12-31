/* SHA-256 (FIPS 180-4) and HMAC-SHA256 (RFC 2104). GPL-3.0-or-later */
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; } sha256_t;
void sha256_init(sha256_t *s);
void sha256_add(sha256_t *s, const void *p, size_t n);
void sha256_end(sha256_t *s, uint8_t out[32]);
void sha256(const void *p, size_t n, uint8_t out[32]);
void hmac_sha256(const uint8_t *key, size_t klen, const void *p, size_t n, uint8_t out[32]);
int  ct_equal(const uint8_t *a, const uint8_t *b, size_t n);   /* constant time */
