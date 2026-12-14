/* Optional Chakai glue (target todomari_chakai). The only Todomari source that
   includes Chakai. No global state, no allocation, no clock: time comes in as an
   argument. See include/todomari/chakai.h and docs/contract.md. */
#include "todomari/chakai.h"

#include <limits.h>
#include <string.h>

static void cmd_none(ChakaiCmd *c)
{
    if (c != NULL) {
        chakai_cmd_none(c);
    }
}

/* Request the next tick `after_ms` from now. after_ms is always >= 1 here. */
static void request_tick(TodomariChakaiAnim *a, ChakaiCmd *out_cmd, int after_ms)
{
    if (chakai_cmd_tick(out_cmd, a->tick_id, after_ms) == 0) {
        a->pending = 1;
        if (a->requests < UINT_MAX) {
            a->requests++;
        }
    } else {
        /* Cannot happen (out_cmd != NULL and after_ms >= 0); fail closed: no tick. */
        chakai_cmd_none(out_cmd);
        a->pending = 0;
    }
}

int todomari_chakai_interval_for_fps(int fps)
{
    if (fps < 1 || fps > 1000) {
        return TODOMARI_ERR_INVALID;
    }
    return (1000 + fps - 1) / fps;
}

int todomari_chakai_init(TodomariChakaiAnim *a, const TodomariSpring *spring,
                         int tick_id, const TodomariChakaiConfig *cfg)
{
    int interval = TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS;
    int max_dt = 0;

    if (a == NULL || spring == NULL || !todomari_spring_is_valid(spring)) {
        return TODOMARI_ERR_INVALID;
    }
    if (cfg != NULL) {
        if (cfg->min_interval_ms < 0 || cfg->min_interval_ms > TODOMARI_CHAKAI_MAX_INTERVAL_MS ||
            cfg->max_dt_ms < 0 || cfg->max_dt_ms > TODOMARI_CHAKAI_MAX_DT_LIMIT_MS) {
            return TODOMARI_ERR_INVALID;
        }
        if (cfg->min_interval_ms != 0) {
            interval = cfg->min_interval_ms;
        }
        max_dt = cfg->max_dt_ms;
    }
    if (max_dt == 0) {
        max_dt = interval > TODOMARI_CHAKAI_DEFAULT_MAX_DT_MS ? interval
                                                              : TODOMARI_CHAKAI_DEFAULT_MAX_DT_MS;
        if (max_dt > TODOMARI_CHAKAI_MAX_DT_LIMIT_MS) {
            max_dt = TODOMARI_CHAKAI_MAX_DT_LIMIT_MS;
        }
    }
    if (max_dt < interval) {
        return TODOMARI_ERR_INVALID;
    }
    memset(a, 0, sizeof *a);
    a->spring = *spring;
    a->tick_id = tick_id;
    a->min_interval_ms = interval;
    a->max_dt_ms = max_dt;
    return TODOMARI_OK;
}

int todomari_chakai_start(TodomariChakaiAnim *a, float target, int64_t now_ms,
                          ChakaiCmd *out_cmd)
{
    cmd_none(out_cmd);
    if (a == NULL || out_cmd == NULL) {
        return TODOMARI_ERR_INVALID;
    }
    if (todomari_spring_set_target(&a->spring, target) != TODOMARI_OK) {
        return TODOMARI_ERR_INVALID;
    }
    if (a->pending) {
        return TODOMARI_OK; /* the running tick chain picks up the new target */
    }
    if (todomari_spring_step(&a->spring, 0.0f).settled) {
        return TODOMARI_OK; /* already at rest on the target (value snapped): nothing to run */
    }
    a->last_ms = now_ms;
    request_tick(a, out_cmd, a->min_interval_ms);
    return TODOMARI_OK;
}

int todomari_chakai_owns(const TodomariChakaiAnim *a, const ChakaiMsg *msg)
{
    return a != NULL && msg != NULL && msg->type == CHAKAI_MSG_TICK && msg->id == a->tick_id;
}

int todomari_chakai_update(TodomariChakaiAnim *a, const ChakaiMsg *msg, int64_t now_ms,
                           TodomariChakaiResult *out, ChakaiCmd *out_cmd)
{
    TodomariChakaiResult res;
    TodomariStep step;
    uint64_t elapsed;
    int64_t dt_ms;

    if (a == NULL || msg == NULL || out_cmd == NULL) {
        cmd_none(out_cmd);
        return TODOMARI_ERR_INVALID;
    }
    if (!todomari_chakai_owns(a, msg)) {
        return TODOMARI_CHAKAI_NOT_OURS;
    }

    memset(&res, 0, sizeof res);
    cmd_none(out_cmd);

    if (!a->pending) {
        /* Stale tick (the animation settled or was cancelled): report, never re-arm. */
        res.settled = todomari_spring_step(&a->spring, 0.0f).settled;
        res.value = a->spring.value;
        if (out != NULL) {
            *out = res;
        }
        return TODOMARI_OK;
    }
    a->pending = 0; /* this tick is consumed; a new one is requested below if needed */

    if (now_ms < a->last_ms) {
        a->last_ms = now_ms; /* the clock went backwards: dt 0, re-anchor */
    }
    elapsed = (uint64_t)now_ms - (uint64_t)a->last_ms;

    if (elapsed < (uint64_t)a->min_interval_ms) {
        /* Throttle: too early for another step; ask again for the remaining time. */
        res.value = a->spring.value;
        res.settled = 0;
        request_tick(a, out_cmd, a->min_interval_ms - (int)elapsed);
        if (out != NULL) {
            *out = res;
        }
        return TODOMARI_OK;
    }

    dt_ms = elapsed > (uint64_t)a->max_dt_ms ? (int64_t)a->max_dt_ms : (int64_t)elapsed;
    res.dt_sec = (float)dt_ms / 1000.0f;
    step = todomari_spring_step(&a->spring, res.dt_sec);
    a->last_ms = now_ms;
    res.stepped = 1;
    res.value = a->spring.value;
    res.settled = step.settled;
    if (!step.settled) {
        request_tick(a, out_cmd, a->min_interval_ms);
    }
    if (out != NULL) {
        *out = res;
    }
    return TODOMARI_OK;
}

int todomari_chakai_cancel(TodomariChakaiAnim *a, ChakaiCmd *out_cmd)
{
    cmd_none(out_cmd);
    if (a == NULL || out_cmd == NULL) {
        return TODOMARI_ERR_INVALID;
    }
    if (a->pending) {
        chakai_cmd_tick_cancel(out_cmd, a->tick_id);
        a->pending = 0;
    }
    return TODOMARI_OK;
}

float todomari_chakai_value(const TodomariChakaiAnim *a)
{
    return a != NULL ? a->spring.value : 0.0f;
}

int todomari_chakai_is_active(const TodomariChakaiAnim *a)
{
    return a != NULL && a->pending;
}
