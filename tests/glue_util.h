/* Shared helpers for the Chakai glue unit tests (TODOMARI_WITH_CHAKAI=ON only). */
#ifndef TODOMARI_TEST_GLUE_UTIL_H
#define TODOMARI_TEST_GLUE_UTIL_H

#include "test_util.h"

#include "todomari/chakai.h"

#include "chakai_fake.h"

/* A critically damped spring from 0 toward 1 (settles in about a second). */
static inline TodomariSpring g_spring(void)
{
    return t_make(0.0f, 0.0f, 100.0f, 20.0f);
}

/* Init `a` with g_spring(), tick id `id` and optional config; the init must succeed. */
static inline void g_setup(TodomariChakaiAnim *a, int id, const TodomariChakaiConfig *cfg)
{
    TodomariSpring s = g_spring();

    CHECK_INT(todomari_chakai_init(a, &s, id, cfg), TODOMARI_OK);
}

static inline int g_cmd_is_none(const ChakaiCmd *c)
{
    return c->type == CHAKAI_CMD_NONE;
}

static inline int g_cmd_is_tick(const ChakaiCmd *c, int id, int after_ms)
{
    return c->type == CHAKAI_CMD_TICK && c->tick.id == id && c->tick.after_ms == after_ms;
}

/* One animation driven by cf_run. */
typedef struct {
    TodomariChakaiAnim *anim;
    TodomariChakaiResult last;
    unsigned handled;      /* ticks handled (TODOMARI_OK) */
    unsigned stepped;      /* of those, ticks that stepped the spring */
    unsigned after_settle; /* ticks handled after a result said settled */
    int seen_settled;
    float prev_value;
    int monotone;          /* value never decreased (valid for target above start, no overshoot) */
} G1;

static inline void g1_init(G1 *g, TodomariChakaiAnim *a)
{
    memset(g, 0, sizeof *g);
    g->anim = a;
    g->monotone = 1;
    g->prev_value = a->spring.value;
}

static inline void g1_update(void *ctx, const ChakaiMsg *msg, int64_t now_ms, ChakaiCmd *out)
{
    G1 *g = (G1 *)ctx;
    TodomariChakaiResult r;

    if (todomari_chakai_update(g->anim, msg, now_ms, &r, out) != TODOMARI_OK) {
        return;
    }
    if (g->seen_settled) {
        g->after_settle++;
    }
    g->handled++;
    g->stepped += (unsigned)r.stepped;
    if (r.value < g->prev_value) {
        g->monotone = 0;
    }
    g->prev_value = r.value;
    if (r.settled) {
        g->seen_settled = 1;
    }
    g->last = r;
}

/* N animations, dispatch by id; each tick goes to the animation that owns it. */
#define GN_MAX 40

typedef struct {
    TodomariChakaiAnim *anim[GN_MAX];
    int n;
    unsigned handled[GN_MAX];
    unsigned not_ours;
} GN;

static inline void gn_update(void *ctx, const ChakaiMsg *msg, int64_t now_ms, ChakaiCmd *out)
{
    GN *g = (GN *)ctx;
    int i;
    int handled = 0;

    for (i = 0; i < g->n; i++) {
        ChakaiCmd c;
        int rc;

        chakai_cmd_none(&c);
        rc = todomari_chakai_update(g->anim[i], msg, now_ms, NULL, &c);
        if (rc == TODOMARI_OK) {
            g->handled[i]++;
            *out = c;
            handled = 1;
            break;
        }
        if (rc == TODOMARI_CHAKAI_NOT_OURS) {
            g->not_ours++;
        }
    }
    (void)handled;
}

#endif /* TODOMARI_TEST_GLUE_UTIL_H */
