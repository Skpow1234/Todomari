# Todomari - Architecture

## Suggested layout

```text
todomari/
  include/todomari/todomari.h           [M0, exists]
  include/todomari/chakai.h             [M1, exists] optional glue header (only with TODOMARI_WITH_CHAKAI=ON)
  src/
    todomari_spring.c                   [M0, exists]
    todomari_ease.c                     [planned: M2]
    todomari_chakai_glue.c              [M1, exists] optional: target todomari_chakai, TODOMARI_WITH_CHAKAI=ON
  tests/
    test_util.h                         [M0, exists] tiny assert helper (no framework)
    spring_step.c                       [M0, exists] one executable per feature, several named cases each
    spring_settle.c                     [M0, exists]
    spring_damping.c                    [M0, exists]
    spring_dt.c                         [M0, exists]
    spring_invalid.c                    [M0, exists]
    spring_retarget.c                   [M0, exists]
    spring_determinism.c                [M0, exists]
    spring_soak.c                       [M0, exists]
    version.c                           [M0, exists]
    glue_util.h                         [M1, exists] helpers shared by the glue tests
    glue_tick_settle.c                  [M1, exists] tick-until-settled
    glue_dt_clamp.c                     [M1, exists] dt clamp
    glue_throttle.c                     [M1, exists] FPS cap / throttle
    glue_multi.c                        [M1, exists] several springs, Chakai limits
    glue_no_leak.c                      [M1, exists] no tick after settle, cancel, soak
    glue_invalid.c                      [M1, exists] invalid arguments
    progress_pty.c                      [M1, exists] integration (pty): the demo settles, idles, exits
    fakes/chakai_fake.[ch]              [M1, exists] scripted Chakai tick runtime on a virtual clock, glue tests only
  examples/settling_progress.c          [M0, exists] stdout demo, no dependencies
  examples/progress_bar.c               [M1, exists] Chakai demo: spring-driven bars (TODOMARI_WITH_CHAKAI=ON)
  cmake/Dependencies.cmake              [M1, exists] only fetches Chakai (CHAKAI_TAG v0.2.0) when TODOMARI_WITH_CHAKAI=ON
  .github/workflows/ci.yml              [M0, exists]
  docs/                                 [exists]
  CMakeLists.txt                        [M0, exists]
  CHANGELOG.md                          [exists]
  Containerfile                         [exists]
  .gitignore                            [exists]
  README.md                             [exists]
```

The core (`todomari_spring.c`, `todomari_ease.c`) has no Chakai types; only
`todomari_chakai_glue.c` uses Chakai. See [relations.md#requires](relations.md#requires).

---

## API sketch

```c
typedef struct {
    float value;
    float target;
    float velocity;
    float stiffness;
    float damping;
} TodomariSpring;

typedef struct {
    float value;
    int settled; /* 0/1 */
} TodomariStep;

TodomariStep todomari_spring_step(TodomariSpring *s, float dt_sec);
void todomari_spring_set_target(TodomariSpring *s, float target);

/* optional: map settled=false -> chakai_cmd_tick (implemented in include/todomari/chakai.h, see below) */
```

All state lives in the caller’s model (Ishidatami progress, app struct, …).

Implemented in M0 as sketched, with two small additions: `todomari_spring_set_target`
returns `int` (rejects NaN/inf) and `todomari_spring_is_valid` exists. See
[contract.md](contract.md#decisions-made-in-m0) for the decisions (closed-form
step, settle epsilons and snap, retargeting, invalid-input policy).

### Chakai glue (M1, optional)

```c
#include <todomari/chakai.h>          /* needs <chakai/chakai.h>; target todomari_chakai */

int todomari_chakai_init(TodomariChakaiAnim *a, const TodomariSpring *s, int tick_id,
                         const TodomariChakaiConfig *cfg);
int todomari_chakai_start(TodomariChakaiAnim *a, float target, int64_t now_ms, ChakaiCmd *out_cmd);
int todomari_chakai_update(TodomariChakaiAnim *a, const ChakaiMsg *msg, int64_t now_ms,
                           TodomariChakaiResult *out, ChakaiCmd *out_cmd);
```

Flow: `update` (key) -> `todomari_chakai_start` -> command out -> Chakai arms the tick ->
`update` (tick) -> `todomari_chakai_update` steps the spring by the clamped real dt and returns the next
tick command **only while the spring is moving** -> `view` draws `todomari_chakai_value`. When the spring
settles the chain simply ends: no tick is pending, Chakai blocks in poll, nothing is drawn or computed
until the next key. One animation per spring and per tick id; the app owns the clock (`now_ms`) because
Chakai v0.2.0 ticks carry no timestamp. Details, limits (32 pending ticks, batches of 8), dt clamp and
throttle: [contract.md](contract.md#decisions-made-in-m1).

---

## Best approaches

1. **Pure functions** — step in, state out; easy to test.
2. **Chakai owns time** — Todomari never sleeps or starts threads.
3. **Settled = stop ticking** — avoid burning CPU when idle.
4. **Jump-to-end mode** — accessibility / SSH / `prefers reduced motion`.
5. **Float policy** — document precision; don’t animate layout integers blindly without rounding rules.
6. **Optional** — spinner works with discrete frames before Todomari exists.
7. **No paint** — return numbers; Irodori draws the bar.

---

## Tradeoffs

| Topic | Tradeoff |
|-------|----------|
| Springs vs discrete frames | Polish vs simplicity |
| Float vs fixed-point | Ease vs determinism across platforms |
| Always-on tick | Smooth vs CPU/battery on remote sessions |
| Glue in Todomari vs app | Convenience vs keeping math package pure (chosen: optional target, OFF by default; the core never sees Chakai) |
| One tick per spring vs one shared tick | Simple, independent springs vs fewer pending-tick slots (32 max in Chakai v0.2.0); chosen: one per spring |
| App-supplied clock vs glue-owned clock | One more argument vs a hidden clock / global state; chosen: the app passes `now_ms` |
