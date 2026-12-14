/* Todomari - optional Chakai glue (target `todomari_chakai`, CMake option
   TODOMARI_WITH_CHAKAI, default OFF).

   Turns Chakai tick messages into spring steps and answers with the Chakai
   command that asks for the NEXT tick, but only while the spring is still
   moving, so a settled animation stops requesting ticks (no tick leak).

   - Needs <chakai/chakai.h> (Chakai >= v0.2.0: tick command, batch, ChakaiCmd union).
     This header is never included by the core (todomari.h has no Chakai types).
   - No hidden global state, no allocation, no clock and no I/O: all state lives in
     the caller's TodomariChakaiAnim and the caller passes the current time
     (monotonic milliseconds) into every call. Chakai v0.2.0 tick messages carry
     only the id, not a timestamp, so the app reads its own clock. Todomari never
     sleeps and never paints.
   - One TodomariChakaiAnim = one spring = one Chakai tick id. Several springs
     running at once use several ids (see docs/contract.md for Chakai's limits:
     CHAKAI_MAX_TICKS pending ids, CHAKAI_CMD_BATCH_MAX items per batch).

   See docs/contract.md for the decisions (dt clamp, throttle, return codes). */
#ifndef TODOMARI_CHAKAI_H
#define TODOMARI_CHAKAI_H

#include <stdint.h>

#include <chakai/chakai.h>

#include "todomari/todomari.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Return code of todomari_chakai_update: the message is not a tick of this
   animation (another message type or another tick id). Nothing was touched. */
#define TODOMARI_CHAKAI_NOT_OURS 1

/* Defaults (a zero field in TodomariChakaiConfig selects them). 16 ms is about 60 FPS. */
#define TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS 16
#define TODOMARI_CHAKAI_DEFAULT_MAX_DT_MS 100

/* Accepted ranges: 1..MAX_INTERVAL_MS for the interval (so at most 1000 FPS and at
   least one tick per minute), 1..MAX_DT_LIMIT_MS for the dt clamp. */
#define TODOMARI_CHAKAI_MAX_INTERVAL_MS 60000
#define TODOMARI_CHAKAI_MAX_DT_LIMIT_MS 10000

typedef struct {
    /* Throttle / FPS cap: the minimum time between two spring steps, and the delay
       passed to the Chakai tick command. 0 = TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS.
       Use todomari_chakai_interval_for_fps() to derive it from an FPS cap. */
    int min_interval_ms;
    /* dt clamp: the most time (ms) one step may advance the spring, however long
       it has been since the previous step (suspended process, stalled loop).
       0 = max(TODOMARI_CHAKAI_DEFAULT_MAX_DT_MS, min_interval_ms). Must be >=
       min_interval_ms. */
    int max_dt_ms;
} TodomariChakaiConfig;

/* State of one animated spring. Plain data, owned by the caller (usually inside
   the Chakai model); treat the fields other than `spring` as read-only. The
   spring may be read freely; to retarget, use todomari_chakai_start(). */
typedef struct {
    TodomariSpring spring;
    int tick_id;         /* Chakai tick id used by this animation */
    int min_interval_ms; /* resolved config (defaults applied) */
    int max_dt_ms;
    int64_t last_ms;     /* time of the last step (or of start) */
    int pending;         /* 1 = a tick has been requested and not yet handled */
    unsigned requests;   /* tick commands issued so far (saturates) */
} TodomariChakaiAnim;

/* What one handled tick did. */
typedef struct {
    float value;   /* the value to draw (the spring's value after this call) */
    int settled;   /* 1 = the spring is at rest on its target */
    int stepped;   /* 1 = the spring advanced in this call, 0 = throttled or stale tick */
    float dt_sec;  /* the (clamped) dt that was applied; 0 when stepped == 0 */
} TodomariChakaiResult;

/* Smallest interval in ms that does not exceed `fps` frames per second:
   ceil(1000 / fps). fps must be 1..1000, otherwise TODOMARI_ERR_INVALID (-1). */
int todomari_chakai_interval_for_fps(int fps);

/* Prepare `a` for `spring` (copied; it must satisfy todomari_spring_is_valid) and
   Chakai tick id `tick_id` (any int; it must not be used by other ticks of the
   same chakai_run). `cfg` may be NULL (all defaults). Nothing is requested yet.
   Returns TODOMARI_OK, or TODOMARI_ERR_INVALID (a == NULL, invalid spring, or a
   config outside the ranges above; *a is left untouched). */
int todomari_chakai_init(TodomariChakaiAnim *a, const TodomariSpring *spring,
                         int tick_id, const TodomariChakaiConfig *cfg);

/* Move the spring toward `target` (momentum is kept, see todomari_spring_set_target)
   and, if it is not already at rest, write the tick command that starts the
   animation to *out_cmd. If a tick is already pending (retarget while moving) or
   the spring is already settled on the target, *out_cmd is "none": the running
   tick chain continues, or nothing needs to run. `now_ms` is the app's monotonic
   clock in milliseconds. Returns TODOMARI_OK or TODOMARI_ERR_INVALID (a or
   out_cmd NULL, or target NaN/inf; the animation is untouched and *out_cmd is
   "none" when out_cmd is non-NULL). */
int todomari_chakai_start(TodomariChakaiAnim *a, float target, int64_t now_ms,
                          ChakaiCmd *out_cmd);

/* Handle a Chakai message. Call it from update() for every message.
   - Not a CHAKAI_MSG_TICK with this animation's id: returns
     TODOMARI_CHAKAI_NOT_OURS and touches neither *out nor *out_cmd, so the app
     can try the next animation or handle the message itself.
   - Our tick: steps the spring by the real elapsed time clamped to max_dt_ms and
     fills *out (optional, may be NULL). *out_cmd becomes a tick command (delay =
     min_interval_ms) ONLY if the spring is still moving, otherwise "none": the
     chain ends and nothing is requested after the spring settles. A tick that
     arrives earlier than min_interval_ms after the last step is throttled: the
     spring is not stepped (stepped == 0) and the tick is re-requested for the
     remaining time. A stale tick (none pending: after settle or todomari_chakai_cancel)
     does not step and never requests another tick.
   - The clock going backwards counts as dt 0 and re-anchors the animation.
   Returns TODOMARI_OK for our tick, TODOMARI_CHAKAI_NOT_OURS, or
   TODOMARI_ERR_INVALID (a, msg or out_cmd NULL; *out_cmd is "none" when
   non-NULL). */
int todomari_chakai_update(TodomariChakaiAnim *a, const ChakaiMsg *msg, int64_t now_ms,
                           TodomariChakaiResult *out, ChakaiCmd *out_cmd);

/* Stop the animation where it is: writes the tick-cancel command if a tick is
   pending, otherwise "none". The spring keeps its value and velocity; a later
   todomari_chakai_start() resumes from there. Returns TODOMARI_OK or
   TODOMARI_ERR_INVALID (a or out_cmd NULL). */
int todomari_chakai_cancel(TodomariChakaiAnim *a, ChakaiCmd *out_cmd);

/* 1 if `msg` is a CHAKAI_MSG_TICK carrying a->tick_id (a and msg non-NULL), else 0. */
int todomari_chakai_owns(const TodomariChakaiAnim *a, const ChakaiMsg *msg);

/* The current value for the view (0 if a is NULL). */
float todomari_chakai_value(const TodomariChakaiAnim *a);

/* 1 if a tick is pending for this animation (it is moving and will be stepped),
   0 if it is at rest, cancelled, or a is NULL. */
int todomari_chakai_is_active(const TodomariChakaiAnim *a);

#ifdef __cplusplus
}
#endif

#endif /* TODOMARI_CHAKAI_H */
