/* GPL-3.0-or-later */
#include "rb.h"
#include <string.h>
void rb_init(rb *r, const core_ops *ops, net *n, uint32_t limit) {
    memset(r, 0, sizeof *r); r->ops = ops; r->n = n; r->delay = n->c.delay; r->max_predict = n->c.max_predict; r->limit = limit;
    r->slot_ok[0] = 1; r->f_flip = r->f_skip = r->f_alt = -1;
    for (int i = 0; i < r->delay; i++) net_add_local(n, 0);           /* the first frames have neutral inputs, sent like any other */
}
int64_t rb_check(rb *r) {
    net *n = r->n; uint32_t f = r->verified, top = n->rnext < r->cur ? n->rnext : r->cur;
    for (; f < top; f++) if (r->guessed[f % NET_RING]) {
        if (r->used[f % NET_RING] != n->rin[f % NET_RING]) {
            r->st.mispredicted++;
            if (r->f_skip >= 0 && (int64_t)r->st.rollbacks == r->f_skip) { r->f_skip = -1; r->st.rollbacks++; r->guessed[f % NET_RING] = 0; continue; }
            r->verified = f; r->st.rollbacks++; r->st.depth[r->cur - f]++; r->st.loads++;
            uint32_t from = f; r->cur = f; (void)from;
            return f;
        }
        r->guessed[f % NET_RING] = 0;
    }
    r->verified = f; return -1;
}
int rb_hash_due(rb *r, uint32_t *frame) {
    uint32_t e = r->hash_all ? 1 : (uint32_t)r->n->c.hash_every;
    while (r->next_hash <= r->verified && r->next_hash <= r->cur) {
        uint32_t f = r->next_hash, s = f % CORE_SLOTS; if (!r->slot_ok[s] || r->slot_frame[s] != f) return 0;
        r->next_hash += e; *frame = f; return 1;
    }
    return 0;
}
int rb_can_run(rb *r) {
    if (r->limit && r->cur >= r->limit) return r->verified >= r->limit ? RB_DONE : RB_STALL;
    if (r->cur >= r->n->rnext && r->cur - r->n->rnext >= (uint32_t)r->max_predict) return RB_STALL;
    return RB_RAN;
}
int rb_needs_local(rb *r) { return r->cur == r->frontier && r->n->lnext == r->cur + r->delay; }
int rb_must_save(rb *r) {
    uint32_t s = r->cur % CORE_SLOTS, e = r->hash_all ? 1 : (uint32_t)r->n->c.hash_every;
    if (r->slot_ok[s] && r->slot_frame[s] == r->cur) return 0;        /* just loaded from there */
    if (r->save_policy == SAVE_PREDICTED && r->cur < r->n->rnext && r->cur % e) return 0;
    r->slot_frame[s] = r->cur; r->slot_ok[s] = 1; r->st.saves++; return 1;
}
void rb_inputs(rb *r, core_input_t *p1, core_input_t *p2, int *hidden) {
    net *n = r->n; uint32_t f = r->cur, k = f % NET_RING; core_input_t loc = n->lin[k], rem;
    if (f < n->rnext) { rem = n->rin[k]; r->guessed[k] = 0; } else { rem = n->rnext ? n->rin[(n->rnext - 1) % NET_RING] : 0; r->guessed[k] = 1; r->st.predicted++; }
    r->used[k] = rem; if (r->f_alt >= 0 && f == (uint32_t)r->f_alt) loc ^= 0x10;
    *p1 = n->c.player == 1 ? loc : rem; *p2 = n->c.player == 1 ? rem : loc; *hidden = f < r->frontier;
    /* the frame is about to run: later states are stale */
    for (int s = 0; s < CORE_SLOTS; s++) if (r->slot_ok[s] && r->slot_frame[s] > f) r->slot_ok[s] = 0;
    r->st.steps++; if (*hidden) r->st.hidden++; else r->st.new_frames++;
    r->cur++; if (r->cur > r->frontier) r->frontier = r->cur;
}
