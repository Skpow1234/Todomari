/* Feature: no tick after settle (settled animations stop requesting ticks), cancel, soak. */
#include "glue_util.h"

/* Drive one animation to rest on the fake runtime, starting toward `target`. */
static unsigned run_to_rest(CfRuntime *rt, TodomariChakaiAnim *a, float target, G1 *g)
{
    ChakaiCmd c;

    todomari_chakai_start(a, target, rt->now_ms, &c);
    cf_exec(rt, &c);
    g1_init(g, a);
    return cf_run(rt, g1_update, g, 10000);
}

/* 1. the step that settles the spring returns "none" and clears the pending flag */
TEST(settling_step_requests_no_tick)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m;
    TodomariChakaiResult r;
    int guard = 0;

    memset(&r, 0, sizeof r);
    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    cf_exec(&rt, &c);
    while (cf_next_tick(&rt, &m) && guard++ < 1000) {
        todomari_chakai_update(&a, &m, rt.now_ms, &r, &c);
        cf_exec(&rt, &c);
        if (r.settled) {
            break;
        }
    }
    CHECK(r.settled);
    CHECK(g_cmd_is_none(&c));
    CHECK(!todomari_chakai_is_active(&a));
    CHECK_INT(rt.count, 0);
}

/* 2. after the settle nothing is pending in the runtime and every armed tick was delivered once */
TEST(runtime_is_idle_after_settle)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiMsg m;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    run_to_rest(&rt, &a, 1.0f, &g);
    CHECK_INT(rt.armed, rt.delivered);
    CHECK_INT(a.requests, rt.armed);
    CHECK_INT(cf_next_tick(&rt, &m), 0);
    CHECK_INT(g.after_settle, 0);
}

/* 3. a stale tick for our id (delivered late, after the settle) steps nothing and requests nothing */
TEST(stale_ticks_never_rearm)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiMsg m = cf_tick_msg(5);
    TodomariSpring settled;
    unsigned requests;
    int i;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    run_to_rest(&rt, &a, 1.0f, &g);
    settled = a.spring;
    requests = a.requests;
    for (i = 0; i < 100; i++) {
        ChakaiCmd c;
        TodomariChakaiResult r;

        chakai_cmd_quit(&c); /* must be overwritten with "none" */
        cf_advance(&rt, 16);
        CHECK_INT(todomari_chakai_update(&a, &m, rt.now_ms, &r, &c), TODOMARI_OK);
        CHECK(g_cmd_is_none(&c));
        CHECK_INT(r.stepped, 0);
        CHECK_INT(r.settled, 1);
        CHECK_FEQ(r.value, 1.0f);
    }
    CHECK(t_spring_same(&settled, &a.spring));
    CHECK_INT(a.requests, requests);
    CHECK(!todomari_chakai_is_active(&a));
}

/* 4. cancel while moving: tick-cancel command, runtime drops the tick, late ticks do nothing */
TEST(cancel_drops_the_pending_tick)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(5);
    TodomariChakaiResult r;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    cf_run(&rt, g1_update, &g, 4);
    CHECK_INT(rt.count, 1);
    CHECK_INT(todomari_chakai_cancel(&a, &c), TODOMARI_OK);
    CHECK_INT(c.type, CHAKAI_CMD_TICK_CANCEL);
    CHECK_INT(c.tick.id, 5);
    cf_exec(&rt, &c);
    CHECK_INT(rt.count, 0);
    CHECK(!todomari_chakai_is_active(&a));
    CHECK_INT(todomari_chakai_update(&a, &m, rt.now_ms + 100, &r, &c), TODOMARI_OK);
    CHECK(g_cmd_is_none(&c));
    CHECK_INT(r.stepped, 0);
    CHECK_INT(r.settled, 0); /* it is mid-motion, just not being driven */
}

/* 5. cancel is a no-op when nothing is pending; start resumes a cancelled animation to rest */
TEST(cancel_when_idle_is_none_and_start_resumes)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiCmd c;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    CHECK_INT(todomari_chakai_cancel(&a, &c), TODOMARI_OK);
    CHECK(g_cmd_is_none(&c));

    todomari_chakai_start(&a, 1.0f, 0, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    cf_run(&rt, g1_update, &g, 4);
    todomari_chakai_cancel(&a, &c);
    cf_exec(&rt, &c);
    cf_advance(&rt, 2000);
    CHECK_INT(todomari_chakai_start(&a, 1.0f, rt.now_ms, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 5, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    cf_exec(&rt, &c);
    cf_run(&rt, g1_update, &g, 10000);
    CHECK_FEQ(a.spring.value, 1.0f);
    CHECK_INT(rt.count, 0);
}

/* 6. soak: 500 start/settle cycles with alternating targets leave no tick behind */
TEST(soak_cycles_leave_no_ticks)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    int i;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    for (i = 0; i < 500; i++) {
        G1 g;
        float target = (i % 2 == 0) ? 1.0f : 0.0f;

        run_to_rest(&rt, &a, target, &g);
        if (rt.count != 0 || a.spring.value != target || g.after_settle != 0) {
            CHECK(0);
            break;
        }
    }
    CHECK_INT(rt.count, 0);
    CHECK_INT(rt.armed, rt.delivered);
    CHECK_INT(a.requests, rt.armed);
    CHECK_INT(rt.error, CHAKAI_OK);
}

/* 7. an idle stretch costs nothing: no ticks are pending, so no message ever arrives */
TEST(idle_time_delivers_no_ticks)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiMsg m;
    unsigned delivered;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    run_to_rest(&rt, &a, 1.0f, &g);
    delivered = rt.delivered;
    cf_advance(&rt, 3600 * 1000);
    CHECK_INT(cf_next_tick(&rt, &m), 0);
    CHECK_INT(rt.delivered, delivered);
    CHECK_INT(cf_run(&rt, g1_update, &g, 100), 0);
}

/* 8. the final value is exact (snapped), and retargeting to the same value afterwards starts nothing */
TEST(final_value_is_exact_and_same_target_is_idle)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    G1 g;
    ChakaiCmd c;

    cf_init(&rt, 0);
    g_setup(&a, 5, NULL);
    run_to_rest(&rt, &a, 0.3f, &g);
    CHECK_FEQ(a.spring.value, 0.3f);
    CHECK_FEQ(a.spring.velocity, 0.0f);
    CHECK_INT(todomari_chakai_start(&a, 0.3f, rt.now_ms, &c), TODOMARI_OK);
    CHECK(g_cmd_is_none(&c));
    CHECK(!todomari_chakai_is_active(&a));
}

static const TCase cases[] = {
    T_CASE(settling_step_requests_no_tick),
    T_CASE(runtime_is_idle_after_settle),
    T_CASE(stale_ticks_never_rearm),
    T_CASE(cancel_drops_the_pending_tick),
    T_CASE(cancel_when_idle_is_none_and_start_resumes),
    T_CASE(soak_cycles_leave_no_ticks),
    T_CASE(idle_time_delivers_no_ticks),
    T_CASE(final_value_is_exact_and_same_target_is_idle),
};
TEST_MAIN(cases)
