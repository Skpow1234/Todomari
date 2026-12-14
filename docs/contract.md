# Todomari - Contract

Public surface and versioning policy. The spring part (M0) and the optional Chakai
glue (M1) are implemented; ease curves and `todomari_finish` are still planned. The
API is derived from the "Suggested layout" and "API sketch" in
[architecture.md](architecture.md); deviations are listed under
[Decisions (made in M0)](#decisions-made-in-m0) and
[Decisions (made in M1)](#decisions-made-in-m1).

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/todomari/todomari.h` | Main public header: `TodomariSpring`, `TodomariStep`, `todomari_spring_step`, `todomari_spring_set_target`, `todomari_spring_is_valid`, settle epsilons, return codes, version macros (ease curves are planned for M2) | experimental |
| `include/todomari/chakai.h` | Optional Chakai glue (M1): `TodomariChakaiAnim`, `TodomariChakaiConfig`, `TodomariChakaiResult`, `todomari_chakai_init` / `_start` / `_update` / `_cancel` / `_owns` / `_value` / `_is_active`, `todomari_chakai_interval_for_fps`; turns Chakai tick messages into spring steps and returns the next tick command only while the spring is moving. Only built when `TODOMARI_WITH_CHAKAI=ON`; includes `<chakai/chakai.h>` | experimental |

The core header contains no Chakai types. The glue header is separate, is never included by
`todomari.h`, and is not installed (the glue is consumed through FetchContent, see
[development.md](development.md#dependencies)).

---

## Versioning

- Release tags follow the Foundation scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`,
  M2 -> `v0.3.0`, M3 -> `v0.4.0`.
- `v1.0.0` = success metrics met (see [milestones.md](milestones.md)) and the
  contract declared stable.
- All 0.x releases: a minor bump MAY break the API.
- Version macros in `todomari.h`: `TODOMARI_VERSION_MAJOR`,
  `TODOMARI_VERSION_MINOR`, `TODOMARI_VERSION_PATCH`.
- Exported CMake target: `Todomari::todomari`; the plain target `todomari` is
  also created. The optional glue target is `todomari_chakai`.
- Consumers pin an **exact tag** (their `TODOMARI_TAG`).
- Upgrade flow: tag Todomari first, then consumers bump their `TODOMARI_TAG`.
  Todomari itself bumps `CHAKAI_TAG` only when the optional glue needs a newer Chakai.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| Spring state + step (`TodomariSpring`, `TodomariStep`, `todomari_spring_step`, `todomari_spring_set_target`, `todomari_spring_is_valid`) | experimental | Implemented in M0; shape stays close to the sketch (see Decisions) |
| Ease curves (`todomari_ease.c`) | experimental | Basic ease-in-out planned for M2 |
| Jump-to-end / reduced motion (`todomari_finish(state)`) | experimental | Planned for M2 |
| Chakai glue (`todomari_chakai`, `todomari/chakai.h`) | experimental | Optional target, OFF by default; implemented in M1 (see [Decisions (made in M1)](#decisions-made-in-m1)) |
| Version macros | experimental | Names fixed by the Foundation scheme |
| Anything not declared in `todomari.h` | internal | No promises |

Everything is `experimental` until v1.0.0.

---

## Conventions

- Symbol prefix `todomari_` (types `Todomari*`, macros `TODOMARI_*`).
- Ownership/lifetime: all state lives in the caller's model; Todomari allocates
  nothing and keeps no references past a call.
- Error handling: pure math; invalid input is **rejected**, never sanitized
  (see [Decisions](#decisions-made-in-m0) for the exact conventions).
- Thread safety: no internal state, so functions are safe on distinct state
  objects; a single state object must not be mutated concurrently. Todomari
  never sleeps or starts threads.
- No hidden global state, no console I/O, no painting.
- Static library only: source compatibility, no ABI promise.

---

## Compatibility

| Todomari | Works with |
|----------|------------|
| core (current) | no upstream |
| `todomari_chakai` glue (optional), v0.2.0 | Chakai >= v0.2.0 (M1: tick command exists); built and tested against exactly `CHAKAI_TAG` = `v0.2.0` |

Mirrors the [Requires](relations.md#requires) table. See `CHANGELOG.md` at the
repo root for per-release changes.

---

## Decisions (made in M0)

**Step API naming.** `overview.md` mentions `todomari_step(state, dt)`; the API
sketch uses `todomari_spring_step`. Decision: **`todomari_spring_step`** (the
sketch), because `todomari_step` is ambiguous once ease curves exist (M2).
`overview.md` is informal prose and is not renamed.

**Model.** Damped spring with unit mass:
`value'' = stiffness * (target - value) - damping * value'`. `stiffness` and
`damping` are the sketch's fields; `damping` is the damping coefficient (not a
ratio). Critical damping is `damping = 2 * sqrt(stiffness)`.

**Integration and float policy.**
- State is `float` (as in the sketch). Internally the step runs in `double` and
  uses the **closed-form solution** (critically, under- and over-damped
  branches), not a numerical integrator. So the result is exact for any dt:
  one 0.5 s step equals 500 steps of 1 ms (to float rounding), and there is no
  stability limit on dt or stiffness (no explicit-Euler blow-up, no substeps).
- No fast-math, no hidden global state, no allocation. The library is built with
  `-ffp-contract=off` on GCC/Clang (no fused multiply-add differences);
  MSVC uses its default `/fp:precise`.
- The step uses `exp`, `sin`, `cos`, `sqrt` from the C library (`libm` is linked
  only where the platform needs it; checked by CMake).
- **Determinism:** the same spring state + the same sequence of dt values gives
  **bit-identical** results across runs, process restarts and copies of the state
  on the same binary/platform. **Not promised:** bit-identical results across
  different platforms, libm implementations or compilers (transcendentals can
  differ in the last bit); results agree to float precision. Tests therefore
  compare cross-platform quantities with tolerances, never against golden bits.
- A result that does not fit a `float` (overflow) counts as invalid input.

**Invalid input: reject, never sanitize.** Rejected means: the spring is left
**bit-for-bit untouched**, and the call reports what a loop needs to stop:
- `todomari_spring_step` returns `{ value = s->value (0 if s is NULL), settled = 1 }`.
  `settled = 1` on rejection is deliberate: a rejected spring cannot advance, so a
  tick loop must not keep requesting ticks forever. Callers that need to tell a
  rejection from a real settle use `todomari_spring_is_valid` and check dt themselves.
- Rejected for step: NULL spring; invalid spring (any field NaN/inf, `stiffness <= 0`,
  `damping <= 0`); `dt` NaN, +/-inf or negative; a result that would overflow `float`.
  `dt == 0` (and `-0.0`) is **accepted** and only re-evaluates the settled state;
  very large finite dt (up to `FLT_MAX`) and denormal dt are accepted.
- `damping == 0` (undamped, never settles) is invalid because the library exists to
  come to rest.
- `todomari_spring_set_target` returns `TODOMARI_OK` (0) or `TODOMARI_ERR_INVALID`
  (-1) for a NULL spring or a NaN/inf target (this also covers the untrusted-config
  case in [security.md](security.md)).
- Callers that get a wall-clock dt from a clock should clamp it to `>= 0` (a
  negative dt is rejected, which makes that frame report `settled`).

**Settle thresholds and snap.** After every accepted step (including `dt == 0`),
if `|value - target| <= TODOMARI_SETTLE_POSITION_EPSILON` **and**
`|velocity| <= TODOMARI_SETTLE_VELOCITY_EPSILON` (both `0.001f`), the spring
**snaps exactly**: `value = target`, `velocity = 0`, `settled = 1`. A spring
already at rest on its target (`value == target`, `velocity == 0`) is an exact
no-op that reports settled, so repeated steps never drift. The epsilons are
absolute (same units as `value`) and compile-time constants in `todomari.h`;
there is no stored `settled` field in the spring, the flag is derived from the
state. Consequence: for `|value|` above about 1e4 the float resolution
(ulp > 0.001) is coarser than the epsilon, so such springs settle by landing
exactly on the target; scale large values (e.g. animate 0..1 and multiply).

**Retargeting.** `todomari_spring_set_target` changes only `target`; `value` and
`velocity` are preserved (momentum carries over, no jump). A settled spring
retargeted to a different value moves again on the next step; retargeting to the
same value, or to a value within the position epsilon, stays/becomes settled on
the next step.

**Return conventions.** Only two return-code macros exist: `TODOMARI_OK` (0) and
`TODOMARI_ERR_INVALID` (-1). Predicates and flags use 0/1 `int`.

**API deviations from the sketch.**
- `todomari_spring_set_target` returns `int` instead of `void` (source
  compatible for callers that ignore it); needed to report a rejected target.
- Added `int todomari_spring_is_valid(const TodomariSpring *)`.
- Added macros `TODOMARI_OK`, `TODOMARI_ERR_INVALID`,
  `TODOMARI_SETTLE_POSITION_EPSILON`, `TODOMARI_SETTLE_VELOCITY_EPSILON`.
- `TodomariSpring` and `TodomariStep` are exactly as in the sketch.

---

## Decisions (made in M1)

Made while implementing the optional Chakai glue (v0.2.0); all stay `experimental`. The core API
and `todomari.h` are unchanged except for the version macro.

**Names and files.** Header `include/todomari/chakai.h` (the sketch's "optional: map
settled=false -> chakai_cmd_tick"), source `src/todomari_chakai_glue.c` (the architecture name),
CMake target `todomari_chakai` (alias `Todomari::chakai`), option `TODOMARI_WITH_CHAKAI` (default
OFF). Only that target links Chakai (`Chakai::chakai`, fetched at `CHAKAI_TAG` = `v0.2.0` by
`cmake/Dependencies.cmake`, and only when the option is ON). The glue library and header are not
installed or exported; a consumer builds Todomari through FetchContent with the option ON.
Headers always come from the fetched Chakai (the tests never redefine them).

**Shape: one `TodomariChakaiAnim` per spring.** It holds a `TodomariSpring`, one Chakai tick id,
the resolved config, the time of the last step and a `pending` flag (a tick has been requested and
not yet handled). All state is in the caller's struct: no global state, no allocation. Functions:
- `todomari_chakai_init(a, spring, tick_id, cfg)` copies and validates the spring; `cfg` may be NULL.
- `todomari_chakai_start(a, target, now_ms, out_cmd)` retargets (momentum kept) and writes the tick
  command that starts the chain. If a tick is already pending, or the spring is already at rest on
  the target, `*out_cmd` is "none".
- `todomari_chakai_update(a, msg, now_ms, out, out_cmd)` is the tick handler: see below.
- `todomari_chakai_cancel(a, out_cmd)` writes a tick-cancel command if a tick is pending.
- `todomari_chakai_owns`, `todomari_chakai_value`, `todomari_chakai_is_active`: accessors.
- `todomari_chakai_interval_for_fps(fps)`: `ceil(1000 / fps)` ms for 1..1000 FPS.

**The app supplies the clock.** Chakai v0.2.0 tick messages carry only the id, not a timestamp
(Chakai lists this as an open item), and Chakai's own clock is internal. So every `start` / `update`
call takes `now_ms`, a monotonic millisecond reading from the app's clock (the demo reads
`clock_gettime(CLOCK_MONOTONIC)` / `GetTickCount64`). The glue never reads a clock, never sleeps and
has no I/O, which also keeps it fully testable with a virtual clock.

**Tick handling (`todomari_chakai_update`).**
- A message that is not a `CHAKAI_MSG_TICK` with this animation's id returns
  `TODOMARI_CHAKAI_NOT_OURS` (1) and touches neither `*out` nor `*out_cmd`, so the app can try the
  next animation or handle the message itself.
- Our tick: the spring is stepped by the real elapsed time since the previous step, clamped (below);
  `*out` (optional) gets the value for the view, `settled`, `stepped` and the applied `dt_sec`; `*out_cmd`
  is a tick command (delay = the configured interval) **only if the spring is still moving**, else
  "none". Result: the tick chain ends on the step that settles and nothing is requested after it (no
  tick leak). Chakai ticks are one-shot, so "none" is all it takes to stop.
- Stale tick (no tick pending: after the settle, after `cancel`, or a tick that was already in
  flight): nothing is stepped, `*out_cmd` is "none", never a new request. `settled` then reports whether
  the spring is at rest.
- Returns `TODOMARI_OK` (our tick), `TODOMARI_CHAKAI_NOT_OURS`, or `TODOMARI_ERR_INVALID` (NULL `a`,
  `msg` or `out_cmd`; `*out_cmd` is set to "none" when non-NULL). Invalid input is rejected, never
  sanitized, as in M0; a rejected `init` / `start` leaves the animation untouched.

**dt clamp.** `dt = min(now_ms - last_ms, max_dt_ms)`, default `max_dt_ms = max(100, interval)`;
configurable 1..10000 and never below the interval. A long gap (suspended process, stalled loop)
advances the animation by at most `max_dt_ms` instead of jumping it; the animation continues from where
it was, slowing down relative to wall time for that frame. A clock that goes backwards counts as dt 0
and re-anchors the animation. Elapsed time is computed in unsigned 64-bit, so any `int64_t` timestamps
are safe.

**FPS cap and throttle note.** The tick delay is `min_interval_ms` (default 16 ms, about 60 FPS; for an
FPS cap use `todomari_chakai_interval_for_fps`). Chakai's tick is a delay, not a frame clock: the next
deadline is armed after `update` returns, so the real rate is **at most** one step per interval and is
lower when `update` / `view` / the terminal are slow (the dt is always the measured time, so the
motion stays correct). Throttle: a tick that arrives sooner than `min_interval_ms` after the last step
(e.g. several ticks reaching the same animation) is not stepped; the glue re-requests the tick for the
remaining time, so no more than one step happens per interval and only one tick per animation is ever
pending. A redraw happens for every tick message because Chakai redraws after each update. Recommended
caps: 60 FPS locally, 15-30 FPS over SSH or on slow terminals, and `todomari_finish` / no animation for
reduced motion (planned M2; see [overview](overview.md) and Enpei).

**Several springs at once.** Use one `TodomariChakaiAnim` and one distinct tick id per spring (ids are
the app's choice and must not collide with its other ticks). Limits come from Chakai v0.2.0 and are not
changed here: at most `CHAKAI_MAX_TICKS` (32) pending ticks per `chakai_run` (a 33rd distinct id ends
the run with `CHAKAI_ERR_FULL`), so at most 32 animations (fewer if the app uses other ticks) can move at
once; at most `CHAKAI_CMD_BATCH_MAX` (8) commands per batch, so start more than 8 springs from several
updates, or one at a time. Each moving spring costs one pending tick; each tick message is routed by id
(`todomari_chakai_owns` / the `NOT_OURS` code). The glue does not share one tick between springs.

**Demo and the Ishidatami deviation.** The milestone says "progress bar demo using Ishidatami +
Todomari". Ishidatami v0.2.0 has no progress widget and the core must not depend on it, so
`examples/progress_bar.c` is a self-contained Chakai program: three spring-driven bars (stiff, bouncy,
soft) drawn with Chakai view helpers and plain ASCII, started with Enter / Space, settling, then idle
until the next key. It adds **no** Ishidatami dependency. Chakai v0.2.0 has no initial command from
`init()`, so the first animation starts on a key press. The demo includes `<chakai/chakai.h>`, which
pulls in Kuchi's and Irodori's headers; no Todomari translation unit calls Kuchi.

**Version.** `TODOMARI_VERSION_*` and `project(VERSION)` are 0.2.0. The `version` unit test compares the
macros with the CMake version at build time, so it does not change on a bump.

---

## Open items

- A Todomari progress-bar demo (or widget) **using Ishidatami**, as the M1 milestone text asked: needs
  an Ishidatami progress widget first; it would live in Ishidatami or an app. Until then
  `examples/progress_bar.c` is the demo.
- Chakai: a tick message without a timestamp (the app passes its own clock to the glue), and no initial
  command from `init()`; both are Chakai open items. If Chakai adds them, the glue can drop the `now_ms`
  parameter or start by itself.
- Whether the glue should offer a "group" type that shares one tick among several springs (saves
  pending-tick slots) instead of one tick per spring.
- Windows: the glue, the demo and their tests were not built or run natively on Windows (see
  [milestones.md](milestones.md)); there is no automated tty test for the Windows console.
- Signature of `todomari_finish(state)` and the ease-curve functions (not in the sketch).
- Whether the epsilons should become per-spring or user-configurable (they are
  fixed absolute constants in M0).
- Whether a future `todomari_spring_step` variant should report rejection
  explicitly (e.g. a status field) instead of `settled = 1`.
- Whether the optional spinner (M3) is in scope for this repo.
