#include "chakai_fake.h"

#include <string.h>

void cf_init(CfRuntime *rt, int64_t start_ms)
{
    memset(rt, 0, sizeof *rt);
    rt->now_ms = start_ms;
}

ChakaiMsg cf_tick_msg(int id)
{
    ChakaiMsg m;

    memset(&m, 0, sizeof m);
    m.type = CHAKAI_MSG_TICK;
    m.id = id;
    return m;
}

ChakaiMsg cf_key_msg(KuchiKey key, unsigned mods)
{
    ChakaiMsg m;

    memset(&m, 0, sizeof m);
    m.type = CHAKAI_MSG_KEY;
    m.key = key;
    m.mods = mods;
    return m;
}

ChakaiMsg cf_resize_msg(int cols, int rows)
{
    ChakaiMsg m;

    memset(&m, 0, sizeof m);
    m.type = CHAKAI_MSG_RESIZE;
    m.cols = cols;
    m.rows = rows;
    return m;
}

static int find_id(const CfRuntime *rt, int id)
{
    int i;

    for (i = 0; i < rt->count; i++) {
        if (rt->slot[i].id == id) {
            return i;
        }
    }
    return -1;
}

static int arm(CfRuntime *rt, int id, int after_ms)
{
    int i = find_id(rt, id);

    if (after_ms < 0) {
        return CHAKAI_OK; /* the real runtime ignores a hand-built negative tick */
    }
    if (i < 0) {
        if (rt->count >= CHAKAI_MAX_TICKS) {
            rt->error = CHAKAI_ERR_FULL;
            return CHAKAI_ERR_FULL;
        }
        i = rt->count++;
    }
    rt->slot[i].id = id;
    rt->slot[i].deadline = rt->now_ms + after_ms;
    rt->slot[i].seq = rt->next_seq++;
    rt->armed++;
    if (rt->count > rt->max_pending) {
        rt->max_pending = rt->count;
    }
    return CHAKAI_OK;
}

static void cancel(CfRuntime *rt, int id)
{
    int i = find_id(rt, id);

    if (i >= 0) {
        rt->slot[i] = rt->slot[--rt->count];
        rt->cancelled++;
    }
}

static int exec_item(CfRuntime *rt, ChakaiCmdType type, int id, int after_ms)
{
    switch (type) {
    case CHAKAI_CMD_TICK:
        return arm(rt, id, after_ms);
    case CHAKAI_CMD_TICK_CANCEL:
        cancel(rt, id);
        return CHAKAI_OK;
    case CHAKAI_CMD_QUIT:
        rt->quit = 1;
        rt->count = 0; /* pending ticks are dropped when the run ends */
        return CHAKAI_OK;
    default:
        return CHAKAI_OK;
    }
}

int cf_exec(CfRuntime *rt, const ChakaiCmd *cmd)
{
    int i;

    if (cmd == NULL) {
        return CHAKAI_OK;
    }
    switch (cmd->type) {
    case CHAKAI_CMD_TICK:
        return exec_item(rt, CHAKAI_CMD_TICK, cmd->tick.id, cmd->tick.after_ms);
    case CHAKAI_CMD_TICK_CANCEL:
        return exec_item(rt, CHAKAI_CMD_TICK_CANCEL, cmd->tick.id, 0);
    case CHAKAI_CMD_QUIT:
        return exec_item(rt, CHAKAI_CMD_QUIT, 0, 0);
    case CHAKAI_CMD_BATCH:
        if (cmd->batch.count < 0 || cmd->batch.count > CHAKAI_CMD_BATCH_MAX) {
            return CHAKAI_OK; /* a malformed batch is ignored by the real runtime */
        }
        for (i = 0; i < cmd->batch.count; i++) {
            const ChakaiCmdItem *it = &cmd->batch.items[i];
            int rc = exec_item(rt, it->type, it->id, it->after_ms);

            if (rc != CHAKAI_OK) {
                return rc;
            }
        }
        return CHAKAI_OK;
    default:
        return CHAKAI_OK;
    }
}

void cf_advance(CfRuntime *rt, int64_t ms)
{
    if (ms > 0) {
        rt->now_ms += ms;
    }
}

static int earliest(const CfRuntime *rt)
{
    int best = -1;
    int i;

    for (i = 0; i < rt->count; i++) {
        if (best < 0 || rt->slot[i].deadline < rt->slot[best].deadline ||
            (rt->slot[i].deadline == rt->slot[best].deadline &&
             rt->slot[i].seq < rt->slot[best].seq)) {
            best = i;
        }
    }
    return best;
}

int cf_next_tick(CfRuntime *rt, ChakaiMsg *msg)
{
    int i = earliest(rt);

    if (i < 0) {
        return 0;
    }
    if (rt->slot[i].deadline > rt->now_ms) {
        rt->now_ms = rt->slot[i].deadline;
    }
    *msg = cf_tick_msg(rt->slot[i].id);
    rt->slot[i] = rt->slot[--rt->count];
    rt->delivered++;
    return 1;
}

int cf_is_pending(const CfRuntime *rt, int id)
{
    return find_id(rt, id) >= 0;
}

int64_t cf_time_left(const CfRuntime *rt, int id)
{
    int i = find_id(rt, id);

    return i < 0 ? -1 : rt->slot[i].deadline - rt->now_ms;
}

unsigned cf_run(CfRuntime *rt, CfUpdateFn update, void *ctx, unsigned max_ticks)
{
    unsigned n = 0;
    ChakaiMsg msg;

    while (n < max_ticks && !rt->quit && rt->error == CHAKAI_OK && cf_next_tick(rt, &msg)) {
        ChakaiCmd cmd;

        chakai_cmd_none(&cmd);
        update(ctx, &msg, rt->now_ms, &cmd);
        cf_exec(rt, &cmd);
        n++;
    }
    return n;
}
