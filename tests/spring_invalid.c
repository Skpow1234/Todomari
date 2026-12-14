/* Feature: invalid input handling (reject, leave state untouched). */
#include <float.h>

#include "test_util.h"

static TodomariSpring moving(void)
{
    TodomariSpring s = t_make(0.25f, 1.0f, 100.0f, 20.0f);
    s.velocity = 0.5f;
    return s;
}

/* 1. NULL spring: step returns {0, settled}, set_target and is_valid reject */
TEST(null_spring)
{
    TodomariStep r = todomari_spring_step(NULL, 0.016f);
    CHECK_FEQ(r.value, 0.0f);
    CHECK_INT(r.settled, 1);
    CHECK_INT(todomari_spring_set_target(NULL, 1.0f), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_spring_is_valid(NULL), 0);
}

/* 2. NaN dt is rejected: state untouched, value reported, settled so loops end */
TEST(nan_dt_rejected)
{
    TodomariSpring s = moving();
    TodomariSpring before = s;
    TodomariStep r = todomari_spring_step(&s, NAN);
    CHECK(t_spring_same(&s, &before));
    CHECK_FEQ(r.value, 0.25f);
    CHECK_INT(r.settled, 1);
}

/* 3. +inf dt is rejected */
TEST(inf_dt_rejected)
{
    TodomariSpring s = moving();
    TodomariSpring before = s;
    TodomariStep r = todomari_spring_step(&s, INFINITY);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(r.settled, 1);
    r = todomari_spring_step(&s, -INFINITY);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(r.settled, 1);
}

/* 4. negative dt is rejected (no time travel) */
TEST(negative_dt_rejected)
{
    TodomariSpring s = moving();
    TodomariSpring before = s;
    TodomariStep r = todomari_spring_step(&s, -0.016f);
    CHECK(t_spring_same(&s, &before));
    CHECK_FEQ(r.value, 0.25f);
    CHECK_INT(r.settled, 1);
    r = todomari_spring_step(&s, -FLT_MIN);
    CHECK(t_spring_same(&s, &before));
}

/* 5. non-finite state fields (value, target, velocity) are rejected */
TEST(nonfinite_state_rejected)
{
    float bad[3] = { NAN, INFINITY, -INFINITY };
    int field;
    int i;
    for (field = 0; field < 3; field++) {
        for (i = 0; i < 3; i++) {
            TodomariSpring s = moving();
            TodomariSpring before;
            TodomariStep r;
            if (field == 0) {
                s.value = bad[i];
            } else if (field == 1) {
                s.target = bad[i];
            } else {
                s.velocity = bad[i];
            }
            before = s;
            r = todomari_spring_step(&s, 0.016f);
            CHECK(t_spring_same(&s, &before));
            CHECK_INT(r.settled, 1);
        }
    }
}

/* 6. bad parameters: stiffness/damping zero, negative, NaN or inf are rejected */
TEST(bad_parameters_rejected)
{
    float bad[5] = { 0.0f, -1.0f, NAN, INFINITY, -INFINITY };
    int i;
    for (i = 0; i < 5; i++) {
        TodomariSpring a = moving();
        TodomariSpring b = moving();
        TodomariSpring before_a;
        TodomariSpring before_b;
        TodomariStep r;
        a.stiffness = bad[i];
        b.damping = bad[i];
        before_a = a;
        before_b = b;
        r = todomari_spring_step(&a, 0.016f);
        CHECK(t_spring_same(&a, &before_a));
        CHECK_INT(r.settled, 1);
        r = todomari_spring_step(&b, 0.016f);
        CHECK(t_spring_same(&b, &before_b));
        CHECK_INT(r.settled, 1);
    }
}

/* 7. set_target rejects NaN/inf and keeps the old target */
TEST(set_target_rejects_nonfinite)
{
    float bad[3] = { NAN, INFINITY, -INFINITY };
    int i;
    for (i = 0; i < 3; i++) {
        TodomariSpring s = moving();
        TodomariSpring before = s;
        CHECK_INT(todomari_spring_set_target(&s, bad[i]), TODOMARI_ERR_INVALID);
        CHECK(t_spring_same(&s, &before));
    }
    {
        TodomariSpring s = moving();
        CHECK_INT(todomari_spring_set_target(&s, 3.5f), TODOMARI_OK);
        CHECK_FEQ(s.target, 3.5f);
    }
}

/* 8. is_valid: accepts a good spring, rejects each broken field */
TEST(is_valid_cases)
{
    TodomariSpring s = moving();
    CHECK_INT(todomari_spring_is_valid(&s), 1);
    s = moving();
    s.value = NAN;
    CHECK_INT(todomari_spring_is_valid(&s), 0);
    s = moving();
    s.stiffness = 0.0f;
    CHECK_INT(todomari_spring_is_valid(&s), 0);
    s = moving();
    s.damping = 0.0f; /* undamped never settles: rejected */
    CHECK_INT(todomari_spring_is_valid(&s), 0);
    s = moving();
    s.velocity = INFINITY;
    CHECK_INT(todomari_spring_is_valid(&s), 0);
}

/* 9. a result that does not fit a float is rejected instead of becoming inf/UB */
TEST(float_overflow_rejected)
{
    /* displacement 2*FLT_MAX, stiff and lightly damped; at t = pi/1000 the
       swing goes ~2*FLT_MAX past the target on the other side */
    TodomariSpring s = t_make(FLT_MAX, -FLT_MAX, 1e6f, 1.0f);
    TodomariSpring before = s;
    TodomariStep r = todomari_spring_step(&s, 0.0031415927f);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(r.settled, 1);
    CHECK(isfinite(s.value) && isfinite(s.velocity));
}

/* 10. a rejected step does not poison later valid use of the same spring */
TEST(recovers_after_rejected_input)
{
    TodomariSpring s = moving();
    TodomariStep r;
    int i;
    todomari_spring_step(&s, NAN);
    todomari_spring_step(&s, -1.0f);
    todomari_spring_set_target(&s, NAN);
    CHECK_FEQ(s.target, 1.0f);
    r.settled = 0;
    for (i = 0; i < 600 && !r.settled; i++) {
        r = todomari_spring_step(&s, 1.0f / 60.0f);
    }
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(s.value, 1.0f);
}

static const TCase cases[] = {
    T_CASE(null_spring),
    T_CASE(nan_dt_rejected),
    T_CASE(inf_dt_rejected),
    T_CASE(negative_dt_rejected),
    T_CASE(nonfinite_state_rejected),
    T_CASE(bad_parameters_rejected),
    T_CASE(set_target_rejects_nonfinite),
    T_CASE(is_valid_cases),
    T_CASE(float_overflow_rejected),
    T_CASE(recovers_after_rejected_input),
};
TEST_MAIN(cases)
