/* Feature: todomari_spring_step moves the value toward the target. */
#include "test_util.h"

#define DT60 (1.0f / 60.0f)

/* 1. from below: value rises toward the target, not past it on the first step */
TEST(moves_up_toward_target)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, DT60);
    CHECK(r.value > 0.0f);
    CHECK(r.value < 1.0f);
    CHECK_INT(r.settled, 0);
    CHECK(s.velocity > 0.0f);
}

/* 2. from above, negative target: value falls toward it */
TEST(moves_down_toward_target)
{
    TodomariSpring s = t_make(1.0f, -2.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, DT60);
    CHECK(r.value < 1.0f);
    CHECK(r.value > -2.0f);
    CHECK_INT(r.settled, 0);
    CHECK(s.velocity < 0.0f);
}

/* 3. the returned value is exactly the value stored in the spring */
TEST(returned_value_matches_state)
{
    TodomariSpring s = t_make(0.0f, 5.0f, 80.0f, 18.0f);
    int i;
    for (i = 0; i < 20; i++) {
        TodomariStep r = todomari_spring_step(&s, DT60);
        CHECK_FEQ(r.value, s.value);
    }
}

/* 4. critically damped from rest: the error shrinks monotonically */
TEST(error_shrinks_every_step)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    float prev = 1.0f;
    int i;
    for (i = 0; i < 60; i++) {
        float err;
        todomari_spring_step(&s, DT60);
        err = fabsf(s.target - s.value);
        CHECK(err < prev);
        prev = err;
    }
}

/* 5. initial velocity away from the target: first goes away, then returns and settles */
TEST(initial_velocity_away_still_returns)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    int i;
    s.velocity = -5.0f;
    r = todomari_spring_step(&s, 0.01f);
    CHECK(r.value < 0.0f); /* kicked away first */
    for (i = 0; i < 600 && !r.settled; i++) {
        r = todomari_spring_step(&s, DT60);
    }
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(s.value, 1.0f);
}

/* 6. sitting on the target but carrying velocity: it moves, not settled */
TEST(velocity_at_target_keeps_moving)
{
    TodomariSpring s = t_make(2.0f, 2.0f, 100.0f, 20.0f);
    TodomariStep r;
    s.velocity = 3.0f;
    r = todomari_spring_step(&s, 0.01f);
    CHECK(r.value > 2.0f);
    CHECK_INT(r.settled, 0);
}

/* 7. a stiffer spring (same damping ratio) is closer to the target after the same time */
TEST(stiffer_spring_is_faster)
{
    TodomariSpring soft = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring stiff = t_make(0.0f, 1.0f, 400.0f, 40.0f);
    int i;
    for (i = 0; i < 10; i++) {
        todomari_spring_step(&soft, 0.01f);
        todomari_spring_step(&stiff, 0.01f);
    }
    CHECK(fabsf(1.0f - stiff.value) < fabsf(1.0f - soft.value));
}

/* 8. step only touches the value/velocity of the spring, never its parameters */
TEST(parameters_untouched)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 123.0f, 17.0f);
    int i;
    for (i = 0; i < 100; i++) {
        todomari_spring_step(&s, DT60);
    }
    CHECK_FEQ(s.stiffness, 123.0f);
    CHECK_FEQ(s.damping, 17.0f);
    CHECK_FEQ(s.target, 1.0f);
}

static const TCase cases[] = {
    T_CASE(moves_up_toward_target),
    T_CASE(moves_down_toward_target),
    T_CASE(returned_value_matches_state),
    T_CASE(error_shrinks_every_step),
    T_CASE(initial_velocity_away_still_returns),
    T_CASE(velocity_at_target_keeps_moving),
    T_CASE(stiffer_spring_is_faster),
    T_CASE(parameters_untouched),
};
TEST_MAIN(cases)
