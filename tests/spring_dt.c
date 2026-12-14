/* Feature: dt handling (zero, tiny, large, huge, denormal). */
#include <float.h>

#include "test_util.h"

/* 1. dt == 0 changes nothing on a spring that is still moving */
TEST(zero_dt_changes_nothing)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring before;
    TodomariStep r;
    todomari_spring_step(&s, 0.016f);
    before = s;
    r = todomari_spring_step(&s, 0.0f);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(r.settled, 0);
    CHECK_FEQ(r.value, before.value);
}

/* 2. negative zero is zero, not an error */
TEST(negative_zero_dt_is_zero)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring before = s;
    TodomariStep r = todomari_spring_step(&s, -0.0f);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(r.settled, 0);
}

/* 3. tiny dt moves a tiny, physically plausible amount: x ~ 0.5 k x0 dt^2, v ~ k x0 dt */
TEST(tiny_dt_small_change)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, 1e-4f);
    CHECK(r.value > 0.0f);
    CHECK(r.value < 1e-5f);
    CHECK_NEAR(s.velocity, 100.0 * 1e-4, 1e-4);
    CHECK_INT(r.settled, 0);
}

/* 4. one big step equals many small steps (exact solution: step-size independent) */
TEST(one_big_step_equals_many_small)
{
    TodomariSpring big = t_make(0.0f, 1.0f, 100.0f, 4.0f);
    TodomariSpring small = t_make(0.0f, 1.0f, 100.0f, 4.0f);
    int i;
    todomari_spring_step(&big, 0.5f);
    for (i = 0; i < 500; i++) {
        todomari_spring_step(&small, 0.001f);
    }
    CHECK_NEAR(big.value, small.value, 2e-4);
    CHECK_NEAR(big.velocity, small.velocity, 2e-3);
}

/* 5. same equivalence for over-damped and critically damped springs */
TEST(big_step_equals_small_other_regimes)
{
    float damping[2] = { 20.0f, 60.0f };
    int k;
    for (k = 0; k < 2; k++) {
        TodomariSpring big = t_make(0.0f, 1.0f, 100.0f, damping[k]);
        TodomariSpring small = t_make(0.0f, 1.0f, 100.0f, damping[k]);
        int i;
        todomari_spring_step(&big, 0.3f);
        for (i = 0; i < 300; i++) {
            todomari_spring_step(&small, 0.001f);
        }
        CHECK_NEAR(big.value, small.value, 2e-4);
    }
}

/* 6. a huge dt lands exactly on the target and reports settled (no blow-up) */
TEST(huge_dt_lands_on_target)
{
    TodomariSpring s = t_make(-3.0f, 7.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, 1e6f);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(r.value, 7.0f);
    CHECK_FEQ(s.velocity, 0.0f);
}

/* 7. dt = FLT_MAX in every regime stays finite and settles on the target */
TEST(flt_max_dt_every_regime)
{
    float damping[3] = { 4.0f, 20.0f, 60.0f };
    int k;
    for (k = 0; k < 3; k++) {
        TodomariSpring s = t_make(1.0f, 0.0f, 100.0f, damping[k]);
        TodomariStep r = todomari_spring_step(&s, FLT_MAX);
        CHECK(isfinite(r.value));
        CHECK_INT(r.settled, 1);
        CHECK_FEQ(s.value, 0.0f);
    }
}

/* 8. dt far larger than the oscillation period of an under-damped spring settles */
TEST(dt_many_periods_underdamped)
{
    TodomariSpring s = t_make(1.0f, 0.0f, 100.0f, 2.0f);
    TodomariStep r = todomari_spring_step(&s, 20.0f);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(s.value, 0.0f);
}

/* 9. denormal dt is accepted and effectively a no-op */
TEST(denormal_dt_accepted)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, 1e-40f);
    CHECK(isfinite(r.value));
    CHECK_NEAR(r.value, 0.0, 1e-20);
    CHECK_INT(r.settled, 0);
}

/* 10. zero dt right after a retarget close to the value snaps (settle is re-evaluated) */
TEST(zero_dt_reevaluates_settle)
{
    TodomariSpring s = t_make(1.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    todomari_spring_set_target(&s, 1.0005f);
    r = todomari_spring_step(&s, 0.0f);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(s.value, 1.0005f);
}

static const TCase cases[] = {
    T_CASE(zero_dt_changes_nothing),
    T_CASE(negative_zero_dt_is_zero),
    T_CASE(tiny_dt_small_change),
    T_CASE(one_big_step_equals_many_small),
    T_CASE(big_step_equals_small_other_regimes),
    T_CASE(huge_dt_lands_on_target),
    T_CASE(flt_max_dt_every_regime),
    T_CASE(dt_many_periods_underdamped),
    T_CASE(denormal_dt_accepted),
    T_CASE(zero_dt_reevaluates_settle),
};
TEST_MAIN(cases)
