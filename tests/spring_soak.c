/* Feature: soak. Many steps never diverge, never grow, and stay settled. */
#include <float.h>

#include "test_util.h"

#define DT60 (1.0f / 60.0f)

/* Tiny deterministic LCG so the "random" dt sequence is reproducible. */
static uint32_t lcg(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

/* 1. a million steps at 60 Hz: finite throughout, settled and snapped at the end */
TEST(million_steps_converge)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    int i;
    int bad = 0;
    for (i = 0; i < 1000000; i++) {
        todomari_spring_step(&s, DT60);
        if (!isfinite(s.value) || !isfinite(s.velocity)) {
            bad++;
        }
    }
    CHECK_INT(bad, 0);
    CHECK_FEQ(s.value, 1.0f);
    CHECK_FEQ(s.velocity, 0.0f);
}

/* 2. a million extra steps after settling change nothing, bit for bit */
TEST(million_steps_after_settle_unchanged)
{
    TodomariSpring s = t_make(5.0f, -5.0f, 100.0f, 20.0f);
    TodomariSpring snapshot;
    int changed = 0;
    int i;
    for (i = 0; i < 1000 && !todomari_spring_step(&s, DT60).settled; i++) {
    }
    snapshot = s;
    for (i = 0; i < 1000000; i++) {
        TodomariStep r = todomari_spring_step(&s, DT60);
        if (!r.settled || !t_spring_same(&s, &snapshot)) {
            changed++;
        }
    }
    CHECK_INT(changed, 0);
}

/* 3. parameter grid x damping regimes: bounded by 2x the initial distance, ends settled */
TEST(parameter_grid_bounded)
{
    const float stiffness[5] = { 1.0f, 25.0f, 100.0f, 1000.0f, 50000.0f };
    const float zeta[5] = { 0.05f, 0.5f, 1.0f, 2.0f, 20.0f };
    int a;
    int b;
    for (a = 0; a < 5; a++) {
        for (b = 0; b < 5; b++) {
            float damping = 2.0f * zeta[b] * sqrtf(stiffness[a]);
            TodomariSpring s = t_make(0.0f, 1.0f, stiffness[a], damping);
            float limit = 2.0f + 1e-3f;
            int i;
            int bad = 0;
            for (i = 0; i < 20000; i++) {
                todomari_spring_step(&s, DT60);
                if (!isfinite(s.value) || fabsf(s.value) > limit) {
                    bad++;
                }
            }
            CHECK_INT(bad, 0);
            /* slowest corner (k=1, zeta=20) needs well over 20000 steps: only
               check the settled landing where the physics says it must be done */
            if (zeta[b] <= 2.0f && stiffness[a] >= 25.0f) {
                CHECK_FEQ(s.value, 1.0f);
            }
        }
    }
}

/* 4. energy never grows (fixed dt, lightly damped), within float rounding noise */
TEST(energy_never_grows)
{
    TodomariSpring s = t_make(1.0f, 0.0f, 100.0f, 0.5f);
    double e_prev = 100.0 * 1.0 * 1.0; /* k x^2 + v^2 with v = 0 */
    int i;
    int grew = 0;
    for (i = 0; i < 20000; i++) {
        double e;
        TodomariStep r = todomari_spring_step(&s, DT60);
        e = 100.0 * (double)s.value * (double)s.value +
            (double)s.velocity * (double)s.velocity;
        if (e > e_prev * (1.0 + 1e-5)) {
            grew++;
        }
        e_prev = e;
        if (r.settled) {
            break;
        }
    }
    CHECK_INT(grew, 0);
}

/* 5. 200k steps with an irregular deterministic dt in [0, 0.5): finite, then settles */
TEST(irregular_dt_never_diverges)
{
    uint32_t rng = 12345u;
    TodomariSpring s = t_make(0.0f, 10.0f, 200.0f, 8.0f);
    int i;
    int bad = 0;
    for (i = 0; i < 200000; i++) {
        float dt = (float)(lcg(&rng) >> 8) / 16777216.0f * 0.5f;
        if (i % 5000 == 0) {
            todomari_spring_set_target(&s, (float)((int)(lcg(&rng) >> 24) - 128));
        }
        todomari_spring_step(&s, dt);
        if (!isfinite(s.value) || !isfinite(s.velocity) || fabsf(s.value) > 1000.0f) {
            bad++;
        }
    }
    CHECK_INT(bad, 0);
    for (i = 0; i < 100000 && !todomari_spring_step(&s, DT60).settled; i++) {
    }
    CHECK(i < 100000);
    CHECK_FEQ(s.value, s.target);
}

/* 6. extreme dt extremes interleaved (tiny, huge, FLT_MAX) stay finite */
TEST(extreme_dt_mix_stays_finite)
{
    const float dts[6] = { 1e-30f, 1e-6f, 1.0f, 1e6f, FLT_MAX, 0.0f };
    TodomariSpring s = t_make(3.0f, -3.0f, 100.0f, 10.0f);
    int i;
    int bad = 0;
    for (i = 0; i < 6000; i++) {
        todomari_spring_step(&s, dts[i % 6]);
        if (i % 7 == 0) {
            todomari_spring_set_target(&s, (i % 2 == 0) ? 3.0f : -3.0f);
        }
        if (!isfinite(s.value) || !isfinite(s.velocity)) {
            bad++;
        }
    }
    CHECK_INT(bad, 0);
}

/* 7. 100k very small steps (dt = 1e-6, 0.1 s of motion) stay finite and have moved */
TEST(tiny_steps_accumulate)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    int i;
    for (i = 0; i < 100000; i++) {
        todomari_spring_step(&s, 1e-6f);
    }
    CHECK(isfinite(s.value));
    CHECK(s.value > 0.1f);
    CHECK(s.value < 1.0f);
}

/* 8. very soft / very stiff springs from a large offset stay bounded */
TEST(soft_and_stiff_extremes)
{
    TodomariSpring soft = t_make(1e6f, 0.0f, 0.001f, 0.1f);
    TodomariSpring stiff = t_make(1e6f, 0.0f, 1e7f, 1e4f);
    int i;
    for (i = 0; i < 10000; i++) {
        todomari_spring_step(&soft, DT60);
        todomari_spring_step(&stiff, DT60);
        CHECK(fabsf(soft.value) <= 1e6f * 2.0f);
        CHECK(fabsf(stiff.value) <= 1e6f * 2.0f);
    }
    CHECK_FEQ(stiff.value, 0.0f);
}

static const TCase cases[] = {
    T_CASE(million_steps_converge),
    T_CASE(million_steps_after_settle_unchanged),
    T_CASE(parameter_grid_bounded),
    T_CASE(energy_never_grows),
    T_CASE(irregular_dt_never_diverges),
    T_CASE(extreme_dt_mix_stays_finite),
    T_CASE(tiny_steps_accumulate),
    T_CASE(soft_and_stiff_extremes),
};
TEST_MAIN(cases)
