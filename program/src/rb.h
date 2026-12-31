/* Rollback scheduler over core_ops. One step = at most one frame run by the core. GPL-3.0-or-later
   A frame re-run costs as much real time as a new one: nothing here assumes otherwise. */
#pragma once
#include "core_if.h"
#include "net.h"
enum { RB_RAN, RB_STALL, RB_WAIT, RB_DONE, RB_ERROR };
enum { SAVE_EVERY, SAVE_PREDICTED };       /* SPEC: every frame. PREDICTED: only frames run with a guessed input can be rolled back to, the others need no state */
typedef struct {
    uint64_t steps, new_frames, hidden, rollbacks, depth[CORE_SLOTS + 1], saves, loads, predicted, mispredicted;
} rb_stats;
typedef struct {
    const core_ops *ops; net *n; int delay, max_predict, save_policy; uint32_t limit;      /* limit: frames to play, 0 = no limit */
    uint32_t cur, frontier, verified;      /* cur: next frame to run; frontier: highest frame ever reached; verified: all frames below ran with the true inputs */
    core_input_t used[NET_RING]; uint8_t guessed[NET_RING];
    uint32_t slot_frame[CORE_SLOTS]; int slot_ok[CORE_SLOTS];
    uint32_t hash_all; uint32_t next_hash;  /* hash_all: hash every confirmed frame (tests), otherwise one every n->c.hash_every */
    rb_stats st;
    /* deliberate faults for the negative controls */
    int64_t f_flip, f_skip, f_alt;
} rb;
void rb_init(rb *r, const core_ops *ops, net *n, uint32_t limit);      /* state 0 is in slot 0 and loaded */
/* phase 1, with the network locked: corrects past guesses. Returns the frame to load, or -1 */
int64_t rb_check(rb *r);
int rb_hash_due(rb *r, uint32_t *frame);    /* 1: the state of *frame is final and in its slot: hash it */
int rb_can_run(rb *r);                      /* RB_RAN: go on, RB_STALL: prediction limit, RB_DONE */
int rb_needs_local(rb *r);                  /* 1: the frame is new, sample an input with net_add_local */
int rb_must_save(rb *r);                    /* the state of cur must be saved before running it */
void rb_inputs(rb *r, core_input_t *p1, core_input_t *p2, int *hidden);        /* inputs for cur, true or predicted */
