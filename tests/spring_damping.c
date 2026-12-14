/* Feature: critically / under / over-damped behavior (sanity + accuracy). */
#include "test_util.h"

#define DT60 (1.0f / 60.0f)

/* Independent reference: RK4 on x' = v, v' = -k x - c v with a very small
   step (double precision). Returns position at time t. */
static void reference(double x0, double v0, double k, double c, double t,
                      double *x_out, double *v_out)
{
    const int n = 20000;
    const double h = t / n;
    double x = x0;
    double v = v0;
    int i;
    for (i = 0; i < n; i++) {
        double k1x = v;
        double k1v = -k * x - c * v;
        double k2x = v + 0.5 * h * k1v;
        double k2v = -k * (x + 0.5 * h * k1x) - c * k2x;
        double k3x = v + 0.5 * h * k2v;
        double k3v = -k * (x + 0.5 * h * k2x) - c * k3x;
        double k4x = v + h * k3v;
        double k4v = -k * (x + h * k3x) - c * k4x;
        x += h / 6.0 * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
        v += h / 6.0 * (k1v + 2.0 * k2v + 2.0 * k3v + k4v);
    }
    *x_out = x;
    *v_out = v;
}

/* One exact step of dt must match the reference (target 0 so value == x). */
static void check_against_reference(float k, float c, float x0, float v0, float dt)
{
    TodomariSpring s = t_make(x0, 0.0f, k, c);
    double rx;
    double rv;
    s.velocity = v0;
    reference((double)x0, (double)v0, (double)k, (double)c, (double)dt, &rx, &rv);
    todomari_spring_step(&s, dt);
    CHECK_NEAR(s.value, rx, 2e-4);
    CHECK_NEAR(s.velocity, rv, 2e-3);
}

/* Largest overshoot past the target 1.0 (0 if never past) over `steps` steps of dt. */
static float max_overshoot(TodomariSpring *s, int steps, float dt)
{
    float m = 0.0f;
    int i;
    for (i = 0; i < steps; i++) {
        todomari_spring_step(s, dt);
        if (s->value - 1.0f > m) {
            m = s->value - 1.0f;
        }
    }
    return m;
}

/* 1. critically damped (k=100, c=20): never overshoots, settles */
TEST(critical_no_overshoot)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    CHECK(max_overshoot(&s, 300, DT60) <= 1e-6f);
    CHECK_FEQ(s.value, 1.0f);
}

/* 2. under-damped (zeta = 0.2): overshoots and crosses the target several times */
TEST(under_overshoots_and_oscillates)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 4.0f);
    int crossings = 0;
    int above = 0;
    int i;
    for (i = 0; i < 300; i++) {
        int now;
        todomari_spring_step(&s, DT60);
        now = s.value > 1.0f;
        if (i > 0 && now != above) {
            crossings++;
        }
        above = now;
    }
    CHECK(crossings >= 2);
}

/* 3. under-damped overshoot matches theory: peak = 1 + exp(-pi z / sqrt(1 - z^2)) */
TEST(under_peak_matches_theory)
{
    const double zeta = 0.2; /* c = 2 zeta sqrt(k) = 4 for k = 100 */
    const double pi = 3.14159265358979323846;
    double expected = exp(-pi * zeta / sqrt(1.0 - zeta * zeta));
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 4.0f);
    float peak = max_overshoot(&s, 2000, 0.0005f);
    CHECK_NEAR(peak, expected, 2e-3);
}

/* 4. over-damped (zeta = 3): no overshoot, value is monotone rising */
TEST(over_monotone_no_overshoot)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 60.0f);
    float prev = 0.0f;
    int i;
    for (i = 0; i < 600; i++) {
        todomari_spring_step(&s, DT60);
        CHECK(s.value >= prev);
        CHECK(s.value <= 1.0f);
        prev = s.value;
    }
}

/* 5. over-damped is slower than critical at the same stiffness */
TEST(over_slower_than_critical)
{
    TodomariSpring crit = t_make(0.0f, 1.0f, 100.0f, 20.0f);
    TodomariSpring over = t_make(0.0f, 1.0f, 100.0f, 60.0f);
    int i;
    for (i = 0; i < 12; i++) { /* 0.2 s */
        todomari_spring_step(&crit, DT60);
        todomari_spring_step(&over, DT60);
    }
    CHECK(over.value < crit.value);
}

/* 6-8. closed form agrees with an independent fine RK4 reference in each regime */
TEST(critical_matches_reference)
{
    check_against_reference(100.0f, 20.0f, 1.0f, 0.0f, 0.1f);
    check_against_reference(100.0f, 20.0f, -2.0f, 5.0f, 0.4f);
}

TEST(under_matches_reference)
{
    check_against_reference(100.0f, 4.0f, 1.0f, 0.0f, 0.3f);
    check_against_reference(400.0f, 10.0f, -1.5f, 8.0f, 0.5f);
}

TEST(over_matches_reference)
{
    check_against_reference(100.0f, 60.0f, 1.0f, 0.0f, 0.3f);
    check_against_reference(50.0f, 30.0f, 2.0f, -9.0f, 0.6f);
}

/* 9. continuity across the critical boundary (no jump when c = 20 +/- tiny) */
TEST(near_critical_is_continuous)
{
    TodomariSpring a = t_make(1.0f, 0.0f, 100.0f, 19.99f);
    TodomariSpring b = t_make(1.0f, 0.0f, 100.0f, 20.0f);
    TodomariSpring c = t_make(1.0f, 0.0f, 100.0f, 20.01f);
    todomari_spring_step(&a, 0.3f);
    todomari_spring_step(&b, 0.3f);
    todomari_spring_step(&c, 0.3f);
    CHECK_NEAR(a.value, b.value, 1e-3);
    CHECK_NEAR(c.value, b.value, 1e-3);
}

/* 10. under-damped amplitude envelope decays (|error| peaks shrink) */
TEST(under_envelope_decays)
{
    TodomariSpring s = t_make(1.0f, 0.0f, 100.0f, 4.0f);
    float peak_first = 0.0f;
    float peak_last = 0.0f;
    int i;
    for (i = 0; i < 400; i++) {
        float e;
        todomari_spring_step(&s, 0.005f); /* 2 s total */
        e = fabsf(s.value);
        if (i < 100 && e > peak_first) {
            peak_first = e;
        }
        if (i >= 300 && e > peak_last) {
            peak_last = e;
        }
    }
    CHECK(peak_last < peak_first * 0.5f);
}

static const TCase cases[] = {
    T_CASE(critical_no_overshoot),
    T_CASE(under_overshoots_and_oscillates),
    T_CASE(under_peak_matches_theory),
    T_CASE(over_monotone_no_overshoot),
    T_CASE(over_slower_than_critical),
    T_CASE(critical_matches_reference),
    T_CASE(under_matches_reference),
    T_CASE(over_matches_reference),
    T_CASE(near_critical_is_continuous),
    T_CASE(under_envelope_decays),
};
TEST_MAIN(cases)
