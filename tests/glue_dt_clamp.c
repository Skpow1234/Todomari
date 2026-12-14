/* Feature: dt clamping in the glue (large gaps between ticks never jump the animation). */
#include "glue_util.h"

/* Value a fresh g_spring() toward 1.0 has after one step of dt_ms milliseconds. */
static float reference_after(int dt_ms)
{
    TodomariSpring ref = g_spring();

    ref.target = 1.0f;
    todomari_spring_step(&ref, (float)dt_ms / 1000.0f);
    return ref.value;
}

/* Start at t0 and deliver one tick of our id at `now`. */
static void one_tick(TodomariChakaiAnim *a, int64_t t0, int64_t now, TodomariChakaiResult *r,
                     ChakaiCmd *c)
{
    ChakaiMsg m = cf_tick_msg(a->tick_id);

    todomari_chakai_start(a, 1.0f, t0, c);
    CHECK_INT(todomari_chakai_update(a, &m, now, r, c), TODOMARI_OK);
}

/* 1. a long gap (10 s) is clamped to the default max dt (100 ms) */
TEST(long_gap_is_clamped_to_default_max)
{
    TodomariChakaiAnim a;
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    CHECK_INT(a.max_dt_ms, TODOMARI_CHAKAI_DEFAULT_MAX_DT_MS);
    one_tick(&a, 0, 10000, &r, &c);
    CHECK_INT(r.stepped, 1);
    CHECK_FEQ(r.dt_sec, 100.0f / 1000.0f);
    CHECK_FEQ(r.value, reference_after(100));
    CHECK(r.value < 1.0f); /* did not jump to the target */
}

/* 2. boundary: a gap of exactly max dt is applied in full, one ms more is clamped */
TEST(gap_at_max_is_not_clamped_one_more_is)
{
    TodomariChakaiAnim a;
    TodomariChakaiAnim b;
    TodomariChakaiResult ra;
    TodomariChakaiResult rb;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    g_setup(&b, 1, NULL);
    one_tick(&a, 0, 100, &ra, &c);
    one_tick(&b, 0, 101, &rb, &c);
    CHECK_FEQ(ra.dt_sec, 100.0f / 1000.0f);
    CHECK_FEQ(rb.dt_sec, 100.0f / 1000.0f);
    CHECK_FEQ(ra.value, rb.value);
}

/* 3. a gap below the clamp is used as is (real dt, not the nominal interval) */
TEST(real_dt_below_clamp_is_used)
{
    TodomariChakaiAnim a;
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    one_tick(&a, 1000, 1037, &r, &c); /* the loop was late: 37 ms instead of 16 */
    CHECK_FEQ(r.dt_sec, 37.0f / 1000.0f);
    CHECK_FEQ(r.value, reference_after(37));
}

/* 4. a custom clamp is honored */
TEST(custom_max_dt)
{
    TodomariChakaiConfig cfg = { 16, 50 };
    TodomariChakaiAnim a;
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, &cfg);
    one_tick(&a, 0, 5000, &r, &c);
    CHECK_FEQ(r.dt_sec, 50.0f / 1000.0f);
    CHECK_FEQ(r.value, reference_after(50));
}

/* 5. the clock going backwards counts as dt 0 and re-anchors; the next on-time tick steps normally */
TEST(clock_backwards_is_dt_zero_and_reanchors)
{
    TodomariChakaiAnim a;
    TodomariChakaiResult r;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(1);
    TodomariSpring before;

    g_setup(&a, 1, NULL);
    todomari_chakai_start(&a, 1.0f, 5000, &c);
    before = a.spring;
    CHECK_INT(todomari_chakai_update(&a, &m, 4000, &r, &c), TODOMARI_OK);
    CHECK_INT(r.stepped, 0);
    CHECK(t_spring_same(&before, &a.spring));
    CHECK(g_cmd_is_tick(&c, 1, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    CHECK_INT(a.last_ms, 4000);
    CHECK_INT(todomari_chakai_update(&a, &m, 4016, &r, &c), TODOMARI_OK);
    CHECK_INT(r.stepped, 1);
    CHECK_FEQ(r.dt_sec, 16.0f / 1000.0f);
}

/* 6. extreme timestamps do not overflow: INT64 ends, negative start */
TEST(extreme_timestamps)
{
    TodomariChakaiAnim a;
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    one_tick(&a, INT64_MIN, INT64_MAX, &r, &c);
    CHECK_INT(r.stepped, 1);
    CHECK_FEQ(r.dt_sec, 100.0f / 1000.0f);

    g_setup(&a, 1, NULL);
    one_tick(&a, -1000000, 0, &r, &c);
    CHECK_FEQ(r.dt_sec, 100.0f / 1000.0f);

    g_setup(&a, 1, NULL);
    one_tick(&a, INT64_MAX - 20, INT64_MAX, &r, &c);
    CHECK_FEQ(r.dt_sec, 20.0f / 1000.0f);
}

/* 7. clamping slows the animation instead of freezing it: after one huge gap it still settles */
TEST(animation_still_settles_after_a_huge_gap)
{
    CfRuntime rt;
    TodomariChakaiAnim a;
    ChakaiCmd c;
    G1 g;

    cf_init(&rt, 0);
    g_setup(&a, 1, NULL);
    todomari_chakai_start(&a, 1.0f, rt.now_ms, &c);
    cf_exec(&rt, &c);
    g1_init(&g, &a);
    cf_run(&rt, g1_update, &g, 3);
    cf_advance(&rt, 3600 * 1000); /* the process was suspended for an hour */
    cf_run(&rt, g1_update, &g, 1000);
    CHECK_FEQ(a.spring.value, 1.0f);
    CHECK_INT(rt.count, 0);
}

/* 8. when the interval is above 100 ms the default clamp follows it; a clamp below the interval is invalid */
TEST(default_clamp_follows_a_slow_interval)
{
    TodomariChakaiConfig slow = { 250, 0 };
    TodomariChakaiConfig bad = { 250, 100 };
    TodomariChakaiAnim a;
    TodomariSpring s = g_spring();

    g_setup(&a, 1, &slow);
    CHECK_INT(a.min_interval_ms, 250);
    CHECK_INT(a.max_dt_ms, 250);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &bad), TODOMARI_ERR_INVALID);
}

static const TCase cases[] = {
    T_CASE(long_gap_is_clamped_to_default_max),
    T_CASE(gap_at_max_is_not_clamped_one_more_is),
    T_CASE(real_dt_below_clamp_is_used),
    T_CASE(custom_max_dt),
    T_CASE(clock_backwards_is_dt_zero_and_reanchors),
    T_CASE(extreme_timestamps),
    T_CASE(animation_still_settles_after_a_huge_gap),
    T_CASE(default_clamp_follows_a_slow_interval),
};
TEST_MAIN(cases)
