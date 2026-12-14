/* Feature: todomari_spring_set_target (retargeting, including mid-motion). */
#include "test_util.h"

#define DT60 (1.0f / 60.0f)

static int settle(TodomariSpring *s, int max_steps)
{
    TodomariStep r;
    int i;
    r.value = s->value;
    r.settled = 0;
    for (i = 0; i < max_steps && !r.settled; i++) {
        r = todomari_spring_step(s, DT60);
    }
    return r.settled;
}

/* 1. retarget keeps value and velocity (momentum carries over) */
TEST(keeps_value_and_velocity)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    float value;
    float velocity;
    int i;
    for (i = 0; i < 5; i++) {
        todomari_spring_step(&s, DT60);
    }
    value = s.value;
    velocity = s.velocity;
    CHECK_INT(todomari_spring_set_target(&s, -4.0f), TODOMARI_OK);
    CHECK_FEQ(s.value, value);
    CHECK_FEQ(s.velocity, velocity);
    CHECK_FEQ(s.target, -4.0f);
}

/* 2. after a mid-motion retarget the spring settles exactly on the new target */
TEST(settles_on_new_target)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    int i;
    for (i = 0; i < 5; i++) {
        todomari_spring_step(&s, DT60);
    }
    todomari_spring_set_target(&s, -4.0f);
    CHECK_INT(settle(&s, 1200), 1);
    CHECK_FEQ(s.value, -4.0f);
    CHECK_FEQ(s.velocity, 0.0f);
}

/* 3. momentum: reversing the target mid-motion does not turn the value around instantly */
TEST(reversal_is_continuous)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    float before;
    TodomariStep r;
    int i;
    for (i = 0; i < 5; i++) {
        todomari_spring_step(&s, DT60);
    }
    before = s.value;
    todomari_spring_set_target(&s, -1.0f);
    r = todomari_spring_step(&s, 0.0f);
    CHECK_FEQ(r.value, before); /* no jump */
    r = todomari_spring_step(&s, 0.001f);
    CHECK(r.value > before); /* still carried forward by velocity */
    CHECK_INT(r.settled, 0);
}

/* 4. retargeting a settled spring wakes it up */
TEST(wakes_settled_spring)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    CHECK_INT(settle(&s, 600), 1);
    todomari_spring_set_target(&s, 2.0f);
    r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 0);
    CHECK(r.value > 1.0f);
    CHECK_INT(settle(&s, 600), 1);
    CHECK_FEQ(s.value, 2.0f);
}

/* 5. retargeting to the same value leaves a settled spring settled and untouched */
TEST(same_target_is_noop)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring before;
    TodomariStep r;
    CHECK_INT(settle(&s, 600), 1);
    before = s;
    CHECK_INT(todomari_spring_set_target(&s, 1.0f), TODOMARI_OK);
    r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 1);
    CHECK(t_spring_same(&s, &before));
}

/* 6. a retarget within the position epsilon of a settled spring snaps right away */
TEST(tiny_retarget_snaps)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    CHECK_INT(settle(&s, 600), 1);
    todomari_spring_set_target(&s, 1.0005f);
    r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(s.value, 1.0005f);
}

/* 7. many rapid retargets (every step) never go non-finite; last target wins */
TEST(rapid_retargets_stay_finite)
{
    TodomariSpring s = t_make(0.0f, 0.0f, 150.0f, 12.0f);
    int i;
    for (i = 0; i < 2000; i++) {
        float target = (i % 2 == 0) ? 100.0f : -100.0f;
        todomari_spring_set_target(&s, target);
        todomari_spring_step(&s, DT60);
        CHECK(isfinite(s.value) && isfinite(s.velocity));
        CHECK(fabsf(s.value) < 1000.0f);
    }
    todomari_spring_set_target(&s, 42.0f);
    CHECK_INT(settle(&s, 2400), 1);
    CHECK_FEQ(s.value, 42.0f);
}

/* 8. a rejected retarget (NaN) mid-motion keeps the old target and the motion */
TEST(rejected_retarget_keeps_motion)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring before;
    int i;
    for (i = 0; i < 3; i++) {
        todomari_spring_step(&s, DT60);
    }
    before = s;
    CHECK_INT(todomari_spring_set_target(&s, NAN), TODOMARI_ERR_INVALID);
    CHECK(t_spring_same(&s, &before));
    CHECK_INT(settle(&s, 600), 1);
    CHECK_FEQ(s.value, 1.0f);
}

static const TCase cases[] = {
    T_CASE(keeps_value_and_velocity),
    T_CASE(settles_on_new_target),
    T_CASE(reversal_is_continuous),
    T_CASE(wakes_settled_spring),
    T_CASE(same_target_is_noop),
    T_CASE(tiny_retarget_snaps),
    T_CASE(rapid_retargets_stay_finite),
    T_CASE(rejected_retarget_keeps_motion),
};
TEST_MAIN(cases)
