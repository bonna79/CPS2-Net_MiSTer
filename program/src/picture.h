/* two lines in a box in the middle of a 384x224 picture, lines of 512 words 0x00RRGGBB. Also used by the bench of the circuit. GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#include <string.h>
#include "font.h"
static void draw(volatile uint32_t *p, int cy, const char *s, int k, uint32_t col) {
    int x = 192 - (int)strlen(s) * 3 * k + k / 2; for (; *s; s++, x += 6 * k) for (int r = 0; r < 7 * k; r++) for (int i = 0; i < 5 * k; i++)
        if (FONT[(*s - 32) & 63][r / k] >> (4 - i / k) & 1 && x + i >= 0 && x + i < 384) p[(cy + r) * 512 + x + i] = col;
}
static void draw_notice(volatile uint32_t *p, const char *a, const char *b) {
    for (int y = 76; y < 148; y++) for (int x = 24; x < 360; x++) p[y * 512 + x] = y < 78 || y > 145 || x < 26 || x > 357 ? 0xF1F000 : 0x0000A0;
    int one = strlen(b) == 1; draw(p, 88, a, 2, 0xF1F000); draw(p, one ? 110 : 118, b, one ? 4 : 2, 0xFFFFFF);
}
