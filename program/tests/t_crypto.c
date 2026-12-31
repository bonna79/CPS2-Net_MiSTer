/* Published vectors: FIPS 180-2 app. B / NIST examples for SHA-256, RFC 4231 cases 1,2,3,4,5(truncated to 128 bits),6,7 for HMAC-SHA256 */
#include "../src/crypto.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int bad, n;
static void chk(const char *name, const uint8_t *got, const char *hex, int len) {
    char h[65]; for (int i = 0; i < len; i++) sprintf(h + 2*i, "%02x", got[i]);
    int ok = strlen(hex) == (size_t)len*2 && !strcmp(h, hex); n++; bad += !ok; printf("%-28s %s\n", name, ok ? "ok" : "WRONG");
}
int main(void) {
    uint8_t o[32], k[200], d[200];
    sha256("", 0, o); chk("sha256 empty", o, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", 32);
    sha256("abc", 3, o); chk("sha256 abc", o, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", 32);
    sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, o); chk("sha256 448 bits", o, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", 32);
    char *m = malloc(1000000); memset(m, 'a', 1000000); sha256(m, 1000000, o); chk("sha256 million a", o, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", 32);
    sha256_t s; sha256_init(&s); for (int i = 0, z = 1; i < 1000000; i += z, z = z % 131 + 1) { if (z > 1000000 - i) z = 1000000 - i; sha256_add(&s, m + i, z); } sha256_end(&s, o);
    chk("sha256 million a, in pieces", o, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", 32);
    memset(k, 0x0b, 20); hmac_sha256(k, 20, "Hi There", 8, o); chk("rfc4231 case 1", o, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", 32);
    hmac_sha256((const uint8_t *)"Jefe", 4, "what do ya want for nothing?", 28, o); chk("rfc4231 case 2", o, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", 32);
    memset(k, 0xaa, 131); memset(d, 0xdd, 50); hmac_sha256(k, 20, d, 50, o); chk("rfc4231 case 3", o, "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe", 32);
    uint8_t k4[25]; for (int i = 0; i < 25; i++) k4[i] = i + 1;
    memset(d, 0xcd, 50); hmac_sha256(k4, 25, d, 50, o); chk("rfc4231 case 4", o, "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b", 32);
    uint8_t k5[20]; memset(k5, 0x0c, 20); hmac_sha256(k5, 20, "Test With Truncation", 20, o); chk("rfc4231 case 5 (128 bits)", o, "a3b6167473100ee06e0c796c2955552b", 16);
    const char *t6 = "Test Using Larger Than Block-Size Key - Hash Key First"; hmac_sha256(k, 131, t6, strlen(t6), o); chk("rfc4231 case 6", o, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", 32);
    const char *t7 = "This is a test using a larger than block-size key and a larger than block-size data. The key needs to be hashed before being used by the HMAC algorithm.";
    hmac_sha256(k, 131, t7, strlen(t7), o); chk("rfc4231 case 7", o, "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2", 32);
    free(m); printf("%d vectors, %d wrong\n", n, bad); return bad != 0;
}
