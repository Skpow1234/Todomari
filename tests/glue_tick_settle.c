/* Feature: tick-until-settled helper (todomari_chakai_start / todomari_chakai_update),
   driven by the scripted chakai_fake runtime on a virtual clock. */
#include "glue_util.h"

/* 1. normal use: start asks for the first tick after one interval */
TEST(start_requests_first_tick)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;

    g_setup(&a, 7, NULL);
    CHECK_INT(todomari_chakai_start(&a, 1.0f, 1000, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 7, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    CHECK(todomari_chakai_is_active(&a));
    CHECK_INT(a.requests, 1);
    CHECK_FEQ(a.spring.target, 1.0f);
}

/* 2. ticks keep coming until the spring settles exactly on the target, then the chain ends */
TEST(runs_until_settled_on_target)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;
    unsigned n;

    cf_init(&rt, 1000);
    g_setup(&a, 3, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    n = cf_run(&rt, g1_update, &g, 1000);
    CHECK(n > 10 && n < 200);
    CHECK_INT(g.handled, n);
    CHECK_INT(rt.count, 0);
    CHECK_FEQ(a.spring.value, 1.0f);
    CHECK_FEQ(a.spring.velocity, 0.0f);
    CHECK(g.last.settled);
    CHECK(!todomari_chakai_is_active(&a));
}

/* 3. the value handed to the view is the spring's value, and it never moves backwards
      for a critically damped spring (no overshoot) */
TEST(value_for_view_is_monotone_and_matches_spring)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;

    cf_init(&rt, 0);
    g_setup(&a, 3, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    cf_run(&rt, g1_update, &g, 1000);
    CHECK(g.monotone);
    CHECK_FEQ(g.last.value, a.spring.value);
    CHECK_FEQ(todomari_chakai_value(&a), 1.0f);
}

/* 4. boundary: starting toward the value the spring already sits on requests nothing */
TEST(start_on_settled_spring_requests_nothing)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;

    g_setup(&a, 3, NULL);
    CHECK_INT(todomari_chakai_start(&a, 0.0f, 500, &c), TODOMARI_OK);
    CHECK(g_cmd_is_none(&c));
    CHECK(!todomari_chakai_is_active(&a));
    CHECK_INT(a.requests, 0);
}

/* 5. lifecycle: retargeting while moving does not add a second tick; the same chain continues */
TEST(retarget_while_moving_keeps_one_tick_chain)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;

    cf_init(&rt, 0);
    g_setup(&a, 3, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    CHECK_INT(cf_run(&rt, g1_update, &g, 5), 5);
    CHECK_INT(rt.count, 1);
    CHECK_INT(todomari_chakai_start(&a, 0.25f, rt.now_ms, &c), TODOMARI_OK);
    CHECK(g_cmd_is_none(&c)); /* nothing new to arm: the pending tick carries on */
    cf_exec(&rt, &c);
    CHECK_INT(rt.count, 1);
    cf_run(&rt, g1_update, &g, 1000);
    CHECK_FEQ(a.spring.value, 0.25f);
    CHECK_INT(rt.count, 0);
}

/* 6. lifecycle: after settling, a new start runs again and settles again */
TEST(restart_after_settle)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;

    cf_init(&rt, 0);
    g_setup(&a, 3, NULL);
    g1_init(&g, &a);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    cf_run(&rt, g1_update, &g, 1000);
    CHECK_FEQ(a.spring.value, 1.0f);

    cf_advance(&rt, 5000); /* idle for a long time: no ticks, no cost */
    CHECK_INT(todomari_chakai_start(&a, 0.0f, rt.now_ms, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 3, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    cf_exec(&rt, &c);
    cf_run(&rt, g1_update, &g, 1000);
    CHECK_FEQ(a.spring.value, 0.0f);
    CHECK_INT(rt.count, 0);
}

/* 7. every non-final step asks again with the configured delay, the final step asks for nothing */
TEST(each_step_rearms_with_interval_until_last)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m;
    int steps = 0;
    int last_was_none = 0;

    cf_init(&rt, 0);
    g_setup(&a, 3, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    while (cf_next_tick(&rt, &m) && steps < 1000) {
        TodomariChakaiResult r;

        CHECK_INT(todomari_chakai_update(&a, &m, rt.now_ms, &r, &c), TODOMARI_OK);
        steps++;
        if (r.settled) {
            last_was_none = g_cmd_is_none(&c);
            break;
        }
        CHECK(g_cmd_is_tick(&c, 3, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
        cf_exec(&rt, &c);
    }
    CHECK(last_was_none);
    CHECK_INT(a.requests, steps); /* the start request + one per non-final step */
}

/* 8. dt applied on an on-time tick equals the interval */
TEST(on_time_tick_steps_by_the_interval)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(3);
    TodomariChakaiResult r;

    g_setup(&a, 3, NULL);
    todomari_chakai_start(&a, 1.0f, 1000, &c);
    CHECK_INT(todomari_chakai_update(&a, &m, 1016, &r, &c), TODOMARI_OK);
    CHECK_INT(r.stepped, 1);
    CHECK_NEAR(r.dt_sec, 0.016, 1e-7);
    CHECK(r.value > 0.0f && r.value < 1.0f);
    CHECK_INT(r.settled, 0);
}

static const TCase cases[] = {
    T_CASE(start_requests_first_tick),
    T_CASE(runs_until_settled_on_target),
    T_CASE(value_for_view_is_monotone_and_matches_spring),
    T_CASE(start_on_settled_spring_requests_nothing),
    T_CASE(retarget_while_moving_keeps_one_tick_chain),
    T_CASE(restart_after_settle),
    T_CASE(each_step_rearms_with_interval_until_last),
    T_CASE(on_time_tick_steps_by_the_interval),
};
TEST_MAIN(cases)
