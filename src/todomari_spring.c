#include "todomari/todomari.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

/* The step uses the closed-form solution of the damped harmonic oscillator, so
   it is exact for any dt and unconditionally stable (no substepping, no
   explicit-Euler blow-up). Internal math is double; state is stored as float.
   No global state, no fast-math. */

/* |a^2 - k| <= CRITICAL_REL * k is treated as critically damped; this avoids
   the cancellation in the over/under-damped formulas near zeta == 1. */
#define CRITICAL_REL 1e-8

static int finite_f(float x)
{
    return isfinite(x) != 0;
}

/* Solution for displacement x0 = value - target and velocity v0 after t
   seconds, mass 1, stiffness k, damping c. */
static void advance(double x0, double v0, double k, double c, double t,
                    double *x, double *v)
{
    const double a = 0.5 * c;
    const double disc = a * a - k;

    if (fabs(disc) <= CRITICAL_REL * k) {
        /* critically damped */
        const double e = exp(-a * t);
        const double b = v0 + a * x0;
        *x = e * (x0 + b * t);
        *v = e * (v0 - a * b * t);
    } else if (disc < 0.0) {
        /* under-damped */
        const double wd = sqrt(-disc);
        const double e = exp(-a * t);
        const double cs = cos(wd * t);
        const double sn = sin(wd * t);
        *x = e * (x0 * cs + ((v0 + a * x0) / wd) * sn);
        *v = e * (v0 * cs - ((a * v0 + k * x0) / wd) * sn);
    } else {
        /* over-damped: x = c1*exp(r1 t) + c2*exp(r2 t), r1*r2 = k */
        const double beta = sqrt(disc);
        const double r2 = -(a + beta);
        const double r1 = -k / (a + beta); /* stable form of -a + beta */
        const double c1 = (v0 - r2 * x0) / (2.0 * beta);
        const double c2 = x0 - c1;
        const double e1 = exp(r1 * t);
        const double e2 = exp(r2 * t);
        *x = c1 * e1 + c2 * e2;
        *v = c1 * r1 * e1 + c2 * r2 * e2;
    }
}

int todomari_spring_is_valid(const TodomariSpring *s)
{
    if (s == NULL) {
        return 0;
    }
    return finite_f(s->value) && finite_f(s->target) && finite_f(s->velocity) &&
           finite_f(s->stiffness) && s->stiffness > 0.0f && finite_f(s->damping) &&
           s->damping > 0.0f;
}

/* Snap and report settled when both thresholds are met. */
static int settle_check(TodomariSpring *s)
{
    if (fabsf(s->value - s->target) <= TODOMARI_SETTLE_POSITION_EPSILON &&
        fabsf(s->velocity) <= TODOMARI_SETTLE_VELOCITY_EPSILON) {
        s->value = s->target;
        s->velocity = 0.0f;
        return 1;
    }
    return 0;
}

TodomariStep todomari_spring_step(TodomariSpring *s, float dt_sec)
{
    TodomariStep out;
    double x;
    double v;
    double nv;
    double nvel;

    out.value = 0.0f;
    out.settled = 1;
    if (s == NULL) {
        return out;
    }
    out.value = s->value;
    /* !(dt >= 0) also rejects NaN; isfinite rejects +inf. */
    if (!todomari_spring_is_valid(s) || !(dt_sec >= 0.0f) || !finite_f(dt_sec)) {
        return out;
    }

    /* Already at rest on the target: exact no-op, never drifts. */
    if (s->value == s->target && s->velocity == 0.0f) {
        return out;
    }

    if (dt_sec > 0.0f) {
        advance((double)s->value - (double)s->target, (double)s->velocity,
                (double)s->stiffness, (double)s->damping, (double)dt_sec, &x, &v);
        nv = (double)s->target + x;
        nvel = v;
        /* Reject NaN and anything that does not fit a float (the double ->
           float conversion would be undefined behavior). */
        if (!(fabs(nv) <= (double)FLT_MAX) || !(fabs(nvel) <= (double)FLT_MAX)) {
            return out;
        }
        s->value = (float)nv;
        s->velocity = (float)nvel;
    }

    out.settled = settle_check(s);
    out.value = s->value;
    return out;
}

int todomari_spring_set_target(TodomariSpring *s, float target)
{
    if (s == NULL || !finite_f(target)) {
        return TODOMARI_ERR_INVALID;
    }
    s->target = target;
    return TODOMARI_OK;
}
