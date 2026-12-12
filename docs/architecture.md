# Todomari - Architecture

## Suggested layout

```text
todomari/
  include/todomari/todomari.h
  src/
    todomari_spring.c
    todomari_ease.c
    todomari_chakai_glue.c   /* optional: target todomari_chakai, TODOMARI_WITH_CHAKAI=ON */
  tests/
    spring_settle.c
    fakes/                   /* optional chakai_fake, only for the glue tests */
  examples/settling_progress.c
  cmake/Dependencies.cmake   /* only fetches Chakai when TODOMARI_WITH_CHAKAI=ON */
  docs/
  CMakeLists.txt
  CHANGELOG.md
  Containerfile
  .gitignore
  README.md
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
