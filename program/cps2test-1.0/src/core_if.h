/* Contract between the rollback engine (part 3) and a CPS2 core (part 1, a simulator, or a mock). GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#define CORE_IF_VERSION 1
#define CORE_SLOTS 8                      /* states kept, frame n lives in slot n % CORE_SLOTS */
/* one player's inputs in one frame. Bits are ACTIVE HIGH here (1 = pressed); the back end inverts them for the core.
   0 right 1 left 2 down 3 up 4..9 buttons 1..6 10 start 11 coin   (same bit order as jtframe joystick[9:0]) */
typedef uint16_t core_input_t;
typedef struct core_ops {
    void *ctx;
    /* the core is stopped at the synchronisation point: first idle SDRAM instant after vertical blank starts */
    int (*save)(void *ctx, int slot);                                   /* 0 = ok */
    int (*load)(void *ctx, int slot);
    int (*run_frame)(void *ctx, core_input_t p1, core_input_t p2, int hidden);  /* runs to the next synchronisation point; hidden: re-run frame, mute it */
    int (*state_hash)(void *ctx, int slot, uint64_t *hash);             /* for desync detection */
    long (*export_state)(void *ctx, int slot, void *buf, long max);     /* bytes, <0 = error */
    int (*import_state)(void *ctx, int slot, const void *buf, long len);
} core_ops;
