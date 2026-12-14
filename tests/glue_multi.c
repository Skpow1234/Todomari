/* Feature: several springs at once, within Chakai's limits (CHAKAI_MAX_TICKS pending ids,
   CHAKAI_CMD_BATCH_MAX items per batch). One TodomariChakaiAnim per spring, one tick id each. */
#include "glue_util.h"

/* Starts `n` animations (ids base..base+n-1) toward `target`; returns the batched command. */
static int start_all(TodomariChakaiAnim *a, int n, float target, int64_t now, ChakaiCmd *batch)
{
    ChakaiCmd cmds[GN_MAX];
    int i;

    for (i = 0; i < n; i++) {
        CHECK_INT(todomari_chakai_start(&a[i], target, now, &cmds[i]), TODOMARI_OK);
    }
    return chakai_cmd_batch(batch, cmds, (size_t)n);
}

/* 1. three springs run side by side and all settle on their targets; the table ends empty */
TEST(three_springs_all_settle)
{
    CfRuntime rt;
    TodomariChakaiAnim a[3];
    GN g;
    ChakaiCmd batch;
    int i;

    cf_init(&rt, 0);
    memset(&g, 0, sizeof g);
    for (i = 0; i < 3; i++) {
        TodomariSpring s = t_make(0.0f, 0.0f, 60.0f + 40.0f * (float)i, 12.0f + 4.0f * (float)i);

        CHECK_INT(todomari_chakai_init(&a[i], &s, 10 + i, NULL), TODOMARI_OK);
        g.anim[g.n++] = &a[i];
    }
    CHECK_INT(start_all(a, 3, 1.0f, rt.now_ms, &batch), CHAKAI_OK);
    CHECK_INT(cf_exec(&rt, &batch), CHAKAI_OK);
    CHECK_INT(rt.count, 3);
    cf_run(&rt, gn_update, &g, 5000);
    CHECK_INT(rt.count, 0);
    for (i = 0; i < 3; i++) {
        CHECK_FEQ(a[i].spring.value, 1.0f);
        CHECK(g.handled[i] > 0);
        CHECK(!todomari_chakai_is_active(&a[i]));
    }
}

/* 2. a tick goes only to the animation that owns the id; the others report NOT_OURS and stay untouched */
TEST(tick_is_routed_by_id)
{
    TodomariChakaiAnim a;
    TodomariChakaiAnim b;
    ChakaiCmd c;
    ChakaiCmd sentinel;
    ChakaiMsg m = cf_tick_msg(2);
    TodomariChakaiResult r;
    TodomariSpring before;

    g_setup(&a, 1, NULL);
    g_setup(&b, 2, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    todomari_chakai_start(&b, 1.0f, 0, &c);
    before = a.spring;
    chakai_cmd_quit(&sentinel);
    c = sentinel;
    memset(&r, 0x5A, sizeof r);
    CHECK_INT(todomari_chakai_update(&a, &m, 16, &r, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(c.type, CHAKAI_CMD_QUIT); /* out_cmd untouched */
    CHECK_INT(r.stepped, 0x5A5A5A5A);   /* out untouched */
    CHECK(t_spring_same(&before, &a.spring));
    CHECK_INT(todomari_chakai_update(&b, &m, 16, &r, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 2, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
}

/* 3. springs with different stiffness settle at different times, each keeps its own timing */
TEST(springs_settle_independently)
{
    CfRuntime rt;
    TodomariChakaiAnim fast;
    TodomariChakaiAnim slow;
    TodomariSpring sf = t_make(0.0f, 0.0f, 400.0f, 40.0f);
    TodomariSpring ss = t_make(0.0f, 0.0f, 20.0f, 9.0f);
    GN g;
    ChakaiCmd batch;
    ChakaiCmd cmds[2];
    ChakaiMsg m;
    int64_t fast_done = -1;
    int64_t slow_done = -1;
    int guard = 0;

    cf_init(&rt, 0);
    memset(&g, 0, sizeof g);
    todomari_chakai_init(&fast, &sf, 1, NULL);
    todomari_chakai_init(&slow, &ss, 2, NULL);
    todomari_chakai_start(&fast, 1.0f, 0, &cmds[0]);
    todomari_chakai_start(&slow, 1.0f, 0, &cmds[1]);
    CHECK_INT(chakai_cmd_batch(&batch, cmds, 2), CHAKAI_OK);
    cf_exec(&rt, &batch);
    while (guard++ < 10000 && cf_next_tick(&rt, &m)) {
        ChakaiCmd c;
        TodomariChakaiAnim *who = m.id == 1 ? &fast : &slow;
        TodomariChakaiResult r;

        CHECK_INT(todomari_chakai_update(who, &m, rt.now_ms, &r, &c), TODOMARI_OK);
        cf_exec(&rt, &c);
        if (r.settled && m.id == 1 && fast_done < 0) {
            fast_done = rt.now_ms;
        }
        if (r.settled && m.id == 2 && slow_done < 0) {
            slow_done = rt.now_ms;
        }
    }
    CHECK(fast_done > 0 && slow_done > 0);
    CHECK(fast_done < slow_done);
}

/* 4. one pending slot per spring: N springs never occupy more than N ticks */
TEST(one_pending_tick_per_spring)
{
    CfRuntime rt;
    TodomariChakaiAnim a[8];
    GN g;
    ChakaiCmd batch;
    int i;

    cf_init(&rt, 0);
    memset(&g, 0, sizeof g);
    for (i = 0; i < 8; i++) {
        g_setup(&a[i], 100 + i, NULL);
        g.anim[g.n++] = &a[i];
    }
    CHECK_INT(start_all(a, 8, 1.0f, 0, &batch), CHAKAI_OK);
    CHECK_INT(batch.batch.count, 8);
    cf_exec(&rt, &batch);
    cf_run(&rt, gn_update, &g, 5000);
    CHECK_INT(rt.max_pending, 8);
    CHECK_INT(rt.error, CHAKAI_OK);
    CHECK_INT(rt.count, 0);
}

/* 5. Chakai's batch limit (8) is the app's limit for starting springs at once: 9 is rejected by Chakai */
TEST(batch_limit_is_chakais)
{
    TodomariChakaiAnim a[9];
    ChakaiCmd batch;
    int i;

    for (i = 0; i < 9; i++) {
        g_setup(&a[i], i, NULL);
    }
    CHECK_INT(CHAKAI_CMD_BATCH_MAX, 8);
    CHECK_INT(start_all(a, 9, 1.0f, 0, &batch), CHAKAI_ERR_FULL);
    CHECK_INT(batch.type, CHAKAI_CMD_NONE);
}

/* 6. the pending-tick table (32) holds 32 springs; the 33rd distinct id is the runtime's FULL error */
TEST(thirty_two_springs_fit_the_tick_table)
{
    CfRuntime rt;
    TodomariChakaiAnim a[GN_MAX];
    GN g;
    int i;
    int b;

    cf_init(&rt, 0);
    memset(&g, 0, sizeof g);
    for (i = 0; i < CHAKAI_MAX_TICKS; i++) {
        g_setup(&a[i], i, NULL);
        g.anim[g.n++] = &a[i];
    }
    for (b = 0; b < CHAKAI_MAX_TICKS; b += CHAKAI_CMD_BATCH_MAX) {
        ChakaiCmd batch;

        CHECK_INT(start_all(&a[b], CHAKAI_CMD_BATCH_MAX, 1.0f, 0, &batch), CHAKAI_OK);
        CHECK_INT(cf_exec(&rt, &batch), CHAKAI_OK);
    }
    CHECK_INT(rt.count, CHAKAI_MAX_TICKS);
    cf_run(&rt, gn_update, &g, 100000);
    CHECK_INT(rt.error, CHAKAI_OK);
    CHECK_INT(rt.count, 0);
    for (i = 0; i < CHAKAI_MAX_TICKS; i++) {
        CHECK_FEQ(a[i].spring.value, 1.0f);
    }

    /* one more distinct id on a full table: the runtime reports FULL (the limit the app must respect) */
    cf_init(&rt, 0);
    for (i = 0; i < CHAKAI_MAX_TICKS; i++) {
        ChakaiCmd c;

        todomari_chakai_start(&a[i], 0.0f, 0, &c);
        cf_exec(&rt, &c);
    }
    g_setup(&a[CHAKAI_MAX_TICKS], 999, NULL);
    {
        ChakaiCmd c;

        todomari_chakai_start(&a[CHAKAI_MAX_TICKS], 1.0f, 0, &c);
        CHECK_INT(cf_exec(&rt, &c), CHAKAI_ERR_FULL);
    }
}

/* 7. a spring started later joins the running ones; retargeting one does not disturb the others */
TEST(late_start_and_independent_retarget)
{
    CfRuntime rt;
    TodomariChakaiAnim a[3];
    GN g;
    ChakaiCmd c;
    int i;

    cf_init(&rt, 0);
    memset(&g, 0, sizeof g);
    for (i = 0; i < 3; i++) {
        g_setup(&a[i], 20 + i, NULL);
        g.anim[g.n++] = &a[i];
    }
    todomari_chakai_start(&a[0], 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    cf_run(&rt, gn_update, &g, 10);
    todomari_chakai_start(&a[1], 0.5f, rt.now_ms, &c); /* joins late */
    CHECK(g_cmd_is_tick(&c, 21, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    cf_exec(&rt, &c);
    todomari_chakai_start(&a[0], 0.75f, rt.now_ms, &c); /* retarget a running one */
    CHECK(g_cmd_is_none(&c));
    CHECK_FEQ(a[1].spring.target, 0.5f);
    CHECK_INT(rt.count, 2);
    cf_run(&rt, gn_update, &g, 5000);
    CHECK_FEQ(a[0].spring.value, 0.75f);
    CHECK_FEQ(a[1].spring.value, 0.5f);
    CHECK_FEQ(a[2].spring.value, 0.0f); /* never started */
    CHECK_INT(rt.count, 0);
}

/* 8. the app's own ticks (other ids) pass through the animations unclaimed */
TEST(foreign_tick_ids_are_not_claimed)
{
    TodomariChakaiAnim a;
    ChakaiMsg app_tick = cf_tick_msg(9999);
    ChakaiMsg key = cf_key_msg(KUCHI_KEY_ENTER, 0);
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    chakai_cmd_none(&c);
    CHECK_INT(todomari_chakai_update(&a, &app_tick, 16, &r, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(todomari_chakai_update(&a, &key, 16, &r, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK(!todomari_chakai_owns(&a, &app_tick));
    CHECK(!todomari_chakai_owns(&a, &key));
    CHECK(todomari_chakai_is_active(&a)); /* untouched: still waiting for its own tick */
}

static const TCase cases[] = {
    T_CASE(three_springs_all_settle),
    T_CASE(tick_is_routed_by_id),
    T_CASE(springs_settle_independently),
    T_CASE(one_pending_tick_per_spring),
    T_CASE(batch_limit_is_chakais),
    T_CASE(thirty_two_springs_fit_the_tick_table),
    T_CASE(late_start_and_independent_retarget),
    T_CASE(foreign_tick_ids_are_not_claimed),
};
TEST_MAIN(cases)
