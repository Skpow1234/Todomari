/* Todomari - motion math: springs that move a value and then come to rest.
   Pure math: no I/O, no threads, no allocation, no global state, no Chakai types.
   See docs/contract.md for the full contract (decisions, error conventions). */
#ifndef TODOMARI_H
#define TODOMARI_H

#ifdef __cplusplus
extern "C" {
#endif

/* Keep in sync with project(Todomari VERSION ...) in CMakeLists.txt
   (checked by the `version` unit test). */
#define TODOMARI_VERSION_MAJOR 0
#define TODOMARI_VERSION_MINOR 1
#define TODOMARI_VERSION_PATCH 0

/* Return codes (functions that can reject their input). */
#define TODOMARI_OK 0
#define TODOMARI_ERR_INVALID (-1)

/* Settle thresholds, in the same units as `value`/`target` (absolute, not
   relative). After an accepted step, if |value - target| <= position epsilon
   AND |velocity| <= velocity epsilon, the spring snaps exactly to
   value == target, velocity == 0 and reports settled. */
#define TODOMARI_SETTLE_POSITION_EPSILON 0.001f
#define TODOMARI_SETTLE_VELOCITY_EPSILON 0.001f

/* Damped spring toward `target` with unit mass:
     value'' = stiffness * (target - value) - damping * value'
   stiffness must be finite and > 0; damping must be finite and > 0 (an
   undamped spring never settles, so it is rejected). All five fields must be
   finite. State lives entirely in the caller's struct. */
typedef struct {
    float value;
    float target;
    float velocity;
    float stiffness;
    float damping;
} TodomariSpring;

typedef struct {
    float value;
    int settled; /* 0/1: 1 = at rest on the target (or step rejected), stop ticking */
} TodomariStep;

/* Returns 1 if `s` is non-NULL and all fields satisfy the rules above, else 0. */
int todomari_spring_is_valid(const TodomariSpring *s);

/* Advance the spring by dt_sec seconds (finite, >= 0; 0 is accepted and only
   re-evaluates the settled state). Exact for any dt (no fixed substeps).
   Rejected input (NULL, invalid spring, NaN/inf/negative dt, or a result that
   would overflow float) leaves the spring untouched and returns
   { s->value (0 if s is NULL), settled = 1 } so tick loops terminate. */
TodomariStep todomari_spring_step(TodomariSpring *s, float dt_sec);

/* Change the target; value and velocity are preserved (momentum carries over).
   Returns TODOMARI_OK, or TODOMARI_ERR_INVALID (spring untouched) if `s` is
   NULL or `target` is NaN/inf. */
int todomari_spring_set_target(TodomariSpring *s, float target);

#ifdef __cplusplus
}
#endif

#endif /* TODOMARI_H */
