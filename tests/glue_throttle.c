/* Feature: throttle / FPS cap (minimum interval between spring steps and between ticks). */
#include "glue_util.h"

/* 1. FPS -> interval helper: ceil(1000 / fps), range 1..1000 */
TEST(interval_for_fps_values)
{
    CHECK_INT(todomari_chakai_interval_for_fps(60), 17);
    CHECK_INT(todomari_chakai_interval_for_fps(30), 34);
    CHECK_INT(todomari_chakai_interval_for_fps(100), 10);
    CHECK_INT(todomari_chakai_interval_for_fps(1), 1000);
    CHECK_INT(todomari_chakai_interval_for_fps(1000), 1);
    CHECK_INT(todomari_chakai_interval_for_fps(0), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_interval_for_fps(-5), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_interval_for_fps(1001), TODOMARI_ERR_INVALID);
}

/* 2. defaults: NULL config and an all-zero config both mean 16 ms (about 60 FPS) */
TEST(default_interval_is_16ms)
{
    TodomariChakaiConfig zero = { 0, 0 };
    TodomariChakaiAnim a;
    TodomariChakaiAnim b;

    g_setup(&a, 1, NULL);
    g_setup(&b, 1, &zero);
    CHECK_INT(a.min_interval_ms, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS);
    CHECK_INT(b.min_interval_ms, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS);
    CHECK_INT(TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS, 16);
}

/* 3. the configured interval is the delay of every tick command */
TEST(interval_is_the_tick_delay)
{
    int fps_ms = todomari_chakai_interval_for_fps(30);
    TodomariChakaiConfig cfg;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(4);
    TodomariChakaiResult r;

    cfg.min_interval_ms = fps_ms;
    cfg.max_dt_ms = 0;
    g_setup(&a, 4, &cfg);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    CHECK(g_cmd_is_tick(&c, 4, 34));
    CHECK_INT(todomari_chakai_update(&a, &m, 34, &r, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 4, 34));
}

/* 4. a tick that arrives too early is not stepped; it is re-requested for the remaining time */
TEST(early_tick_is_not_stepped_and_is_rescheduled)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(2);
    TodomariChakaiResult r;
    TodomariSpring before;

    g_setup(&a, 2, NULL);
    todomari_chakai_start(&a, 1.0f, 1000, &c);
    before = a.spring;
    CHECK_INT(todomari_chakai_update(&a, &m, 1004, &r, &c), TODOMARI_OK);
    CHECK_INT(r.stepped, 0);
    CHECK_INT(r.settled, 0);
    CHECK_FEQ(r.dt_sec, 0.0f);
    CHECK(t_spring_same(&before, &a.spring));
    CHECK(g_cmd_is_tick(&c, 2, 12)); /* 16 - 4 */
    CHECK(todomari_chakai_is_active(&a));
}

/* 5. the time of a throttled tick is not lost: the next on-time tick steps by the full gap */
TEST(throttled_time_accumulates_into_next_step)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(2);
    TodomariChakaiResult r;

    g_setup(&a, 2, NULL);
    todomari_chakai_start(&a, 1.0f, 1000, &c);
    todomari_chakai_update(&a, &m, 1004, &r, &c); /* throttled */
    CHECK_INT(todomari_chakai_update(&a, &m, 1016, &r, &c), TODOMARI_OK);
    CHECK_INT(r.stepped, 1);
    CHECK_FEQ(r.dt_sec, 16.0f / 1000.0f);
}

/* 6. a flood of ticks (every ms for a virtual second) steps at most once per interval */
TEST(flood_of_ticks_is_rate_limited)
{
    TodomariChakaiConfig cfg = { 50, 0 };
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(2);
    TodomariChakaiResult r;
    int t;
    int steps = 0;

    g_setup(&a, 2, &cfg);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    for (t = 1; t <= 1000; t++) {
        if (todomari_chakai_update(&a, &m, t, &r, &c) == TODOMARI_OK) {
            steps += r.stepped;
        }
    }
    CHECK(steps >= 10 && steps <= 20); /* 1000 ms / 50 ms = 20 at most */
}

/* 7. the FPS cap holds end to end: a full animation never delivers more ticks than the cap allows */
TEST(fps_cap_bounds_the_tick_rate)
{
    TodomariChakaiConfig cfg = { 100, 0 }; /* 10 FPS */
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;
    unsigned n;

    cf_init(&rt, 0);
    g_setup(&a, 2, &cfg);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    n = cf_run(&rt, g1_update, &g, 1000);
    CHECK_FEQ(a.spring.value, 1.0f);
    CHECK((int64_t)n <= rt.now_ms / 100 + 1);
    CHECK_INT(g.stepped, n); /* on-time ticks: every one stepped */
}

/* 8. the throttled re-request keeps exactly one pending tick (no pile-up) */
TEST(throttle_never_piles_up_ticks)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(2);
    TodomariChakaiResult r;
    int i;

    cf_init(&rt, 0);
    g_setup(&a, 2, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    for (i = 0; i < 50; i++) {
        cf_advance(&rt, 1); /* a stray early tick every ms (e.g. a duplicate source) */
        if (todomari_chakai_update(&a, &m, rt.now_ms, &r, &c) == TODOMARI_OK) {
            cf_exec(&rt, &c);
        }
    }
    CHECK_INT(rt.count, 1);
    CHECK_INT(rt.max_pending, 1);
}

static const TCase cases[] = {
    T_CASE(interval_for_fps_values),
    T_CASE(default_interval_is_16ms),
    T_CASE(interval_is_the_tick_delay),
    T_CASE(early_tick_is_not_stepped_and_is_rescheduled),
    T_CASE(throttled_time_accumulates_into_next_step),
    T_CASE(flood_of_ticks_is_rate_limited),
    T_CASE(fps_cap_bounds_the_tick_rate),
    T_CASE(throttle_never_piles_up_ticks),
};
TEST_MAIN(cases)
