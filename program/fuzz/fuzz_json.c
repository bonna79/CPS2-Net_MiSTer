#include "../src/setup.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n) { char *b = malloc(n + !n); memcpy(b, d, n); setup s; const char *e; int r = setup_parse(b, n, &s, &e); assert((r == 0) == (e == 0)); if (!r) assert(s.delay >= 1 && s.delay <= 4 && (s.player == 1 || s.player == 2) && (s.have_peer || s.have_relay) && memchr(s.game, 0, 16)); free(b); return 0; }
