/* Feature: settling (settled flag, epsilons, exact snap, stays settled). */
#include "test_util.h"

#define DT60 (1.0f / 60.0f)

/* Steps at 60 Hz until settled; returns the step count, or -1 if not settled in max_steps. */
static int run_until_settled(TodomariSpring *s, int max_steps)
{
    int i;
    for (i = 1; i <= max_steps; i++) {
        if (todomari_spring_step(s, DT60).settled) {
            return i;
        }
    }
    return -1;
}

/* 1. a critically damped spring settles in a bounded time */
TEST(settles_within_bound)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    int n = run_until_settled(&s, 180); /* 3 s */
    CHECK(n > 0);
    CHECK(n > 10); /* but not instantly */
}

/* 2. settling snaps exactly: value == target, velocity == 0 */
TEST(snaps_exactly_to_target)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    CHECK(run_until_settled(&s, 600) > 0);
    r = todomari_spring_step(&s, DT60);
    CHECK_FEQ(s.value, 1.0f);
    CHECK_FEQ(s.velocity, 0.0f);
    CHECK_FEQ(r.value, 1.0f);
}

/* 3. snap with a non-trivial negative target (no rounding residue) */
TEST(snaps_to_negative_fractional_target)
{
    TodomariSpring s = t_make(300.25f, -250.5f, 60.0f, 15.0f);
    CHECK(run_until_settled(&s, 1200) > 0);
    CHECK_FEQ(s.value, -250.5f);
    CHECK_FEQ(s.velocity, 0.0f);
}

/* 4. not settled while still moving (first step of a long move) */
TEST(not_settled_while_moving)
{
    TodomariSpring s = t_make(0.0f, 10.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 0);
    r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 0);
}

/* 5. once settled, further steps keep it settled and bit-identical */
TEST(stays_settled_after_settle)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring snapshot;
    int i;
    CHECK(run_until_settled(&s, 600) > 0);
    snapshot = s;
    for (i = 0; i < 1000; i++) {
        TodomariStep r = todomari_spring_step(&s, DT60);
        CHECK_INT(r.settled, 1);
    }
    CHECK(t_spring_same(&s, &snapshot));
}

/* 6. a spring that starts at rest on its target is settled immediately */
TEST(settled_at_start)
{
    TodomariSpring s = t_make(4.0f, 4.0f, 100.0f, 20.0f);
    TodomariStep r = todomari_spring_step(&s, DT60);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(r.value, 4.0f);
    CHECK_FEQ(s.velocity, 0.0f);
}

/* 7. boundary: inside the position epsilon at rest -> snaps; just outside -> does not */
TEST(position_epsilon_boundary)
{
    TodomariSpring in = t_make(1.0f - 0.0005f, 1.0f, 100.0f, 20.0f);
    TodomariSpring out = t_make(1.0f - 0.01f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    r = todomari_spring_step(&in, 0.0f);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(in.value, 1.0f);
    r = todomari_spring_step(&out, 0.0f);
    CHECK_INT(r.settled, 0);
    CHECK(out.value != 1.0f);
}

/* 8. boundary: on the target but moving faster than the velocity epsilon is not settled */
TEST(velocity_epsilon_boundary)
{
    TodomariSpring fast = t_make(1.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring slow = t_make(1.0f, 1.0f, 100.0f, 20.0f);
    TodomariStep r;
    fast.velocity = 0.01f;
    slow.velocity = 0.0005f;
    r = todomari_spring_step(&fast, 0.0f);
    CHECK_INT(r.settled, 0);
    CHECK_FEQ(fast.velocity, 0.01f);
    r = todomari_spring_step(&slow, 0.0f);
    CHECK_INT(r.settled, 1);
    CHECK_FEQ(slow.velocity, 0.0f);
}

/* 9. the documented epsilons are the ones in the header */
TEST(epsilon_constants)
{
    CHECK_FEQ(TODOMARI_SETTLE_POSITION_EPSILON, 0.001f);
    CHECK_FEQ(TODOMARI_SETTLE_VELOCITY_EPSILON, 0.001f);
}

/* 10. settled flag is reported on the same step that snaps (the last moving step has 0) */
TEST(settled_flag_matches_snap)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    int i;
    for (i = 0; i < 600; i++) {
        TodomariStep r = todomari_spring_step(&s, DT60);
        if (r.settled) {
            CHECK_FEQ(s.value, s.target);
            CHECK_FEQ(s.velocity, 0.0f);
            return;
        }
        CHECK(!(s.value == s.target && s.velocity == 0.0f));
    }
    CHECK(0); /* never settled */
}

static const TCase cases[] = {
    T_CASE(settles_within_bound),
    T_CASE(snaps_exactly_to_target),
    T_CASE(snaps_to_negative_fractional_target),
    T_CASE(not_settled_while_moving),
    T_CASE(stays_settled_after_settle),
    T_CASE(settled_at_start),
    T_CASE(position_epsilon_boundary),
    T_CASE(velocity_epsilon_boundary),
    T_CASE(epsilon_constants),
    T_CASE(settled_flag_matches_snap),
};
TEST_MAIN(cases)
