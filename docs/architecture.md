# Todomari - Architecture

## Suggested layout

```text
todomari/
  include/todomari/todomari.h           [M0, exists]
  src/
    todomari_spring.c                   [M0, exists]
    todomari_ease.c                     [planned: M2]
    todomari_chakai_glue.c              [planned: M1] optional: target todomari_chakai, TODOMARI_WITH_CHAKAI=ON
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
    fakes/                              [planned: M1] optional chakai_fake, only for the glue tests
  examples/settling_progress.c          [M0, exists] stdout demo, no dependencies
  cmake/Dependencies.cmake              [planned: M1] only fetches Chakai when TODOMARI_WITH_CHAKAI=ON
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

/* optional: map settled=false -> chakai_cmd_tick */
```

All state lives in the caller’s model (Ishidatami progress, app struct, …).

Implemented in M0 as sketched, with two small additions: `todomari_spring_set_target`
returns `int` (rejects NaN/inf) and `todomari_spring_is_valid` exists. See
[contract.md](contract.md#decisions-made-in-m0) for the decisions (closed-form
step, settle epsilons and snap, retargeting, invalid-input policy).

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
| Glue in Todomari vs app | Convenience vs keeping math package pure |
