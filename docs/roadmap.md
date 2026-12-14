# Todomari - Roadmap

Backlog of features planned **beyond** the current milestones M0-M3 (see [milestones.md](milestones.md)).
Existing release tags are not renumbered; items here land in later 0.x tags or never. **Nothing in this
file is a promise**: it is a list of candidates, ordered by theme, and any item can be dropped or
reshaped. The core stays pure math (no I/O, no threads, no allocation, no Chakai types) and every item
keeps the rules in [contract.md](contract.md): reject invalid input, never sanitize; state lives in the
caller's structs.

Items marked **(found in review)** were not in the original idea list; they came from reading the
contract, open items and code headers.

**Legend.** Priority: P1 = next after M3, P2 = useful, P3 = nice to have. Status: Planned = intended
and scoped, Idea = needs a decision first. "Needs" names the upstream repo and minimum tag, or `none`.
Dependencies are stated authoritatively in [relations.md#requires](relations.md#requires).

## Already shipped (not repeated below)

| Shipped | Where |
|---------|-------|
| Closed-form damped spring step, exact for any dt (v0.1.0) | [contract.md](contract.md#decisions-made-in-m0) |
| Settle thresholds with exact snap, `settled` flag derived from state | [contract.md](contract.md#decisions-made-in-m0) |
| Retarget keeps value and velocity (`todomari_spring_set_target`) | [contract.md](contract.md#decisions-made-in-m0) |
| Bit-identical results on one binary/platform; invalid input rejected | [contract.md](contract.md#decisions-made-in-m0) |
| Optional Chakai glue: tick-until-settled, clamped dt, FPS throttle, no tick leak (v0.2.0) | [contract.md](contract.md#decisions-made-in-m1) |

Planned inside M2/M3 and therefore **not** listed as roadmap items: basic ease-in-out, `todomari_finish`,
reduced-motion documentation, optional settle-driven spinner, tick-leak soak.

---

## Springs

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Preset spring configs | Named `TodomariSpring` presets (gentle, snappy, bouncy, critically damped) so callers do not hand-tune stiffness/damping | none | P1 | Planned |
| Damping-ratio / frequency constructor | Build a spring from damping ratio and angular frequency (or period) instead of raw stiffness/damping; critical damping is `damping = 2 * sqrt(stiffness)` today | none | P1 | Planned |
| Spring for vectors (2D / 3D / N) | One step for several components sharing one settled flag (panel slide x/y, resize w/h); N-component variant works on a caller array | none | P1 | Planned |
| Spring for color | Spring over a 0..1 blend factor; the caller supplies the channel interpolation, Todomari never knows color spaces | none | P2 | Planned |
| Velocity inheritance on retarget | Extend today's `set_target` momentum carry-over across motion types: hand off value + velocity between spring, tween and ease so interrupting an animation does not jump | none | P2 | Idea |
| Bounded / clamped springs | Optional min/max on the value (hard stop, or clamp with velocity zeroed) so overshoot never leaves a valid range such as 0..1 | none | P2 | Planned |
| Duration / bounce constructor (found in review) | Describe a spring by "settles in about T seconds with bounce B" instead of physical constants, which is easier to reason about for UI | none | P2 | Idea |
| Configurable settle epsilons (found in review) | Per-spring or per-call position/velocity epsilons instead of the fixed `0.001f` constants (open item in [contract.md](contract.md#open-items)); also helps large-valued springs | none | P2 | Idea |
| Explicit rejection status for step (found in review) | A step variant that reports "rejected" separately from "settled" instead of `settled = 1` (open item) | none | P3 | Idea |
| Smooth-follow (max speed) (found in review) | Critically damped follower with a speed cap for chasing a moving target (cursor, scroll offset) without overshoot | none | P2 | Idea |

## Time and frame pacing

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Fixed-timestep accumulator | Core helper that turns variable frame times into a whole number of fixed steps; for deterministic tests and the physics items below. Usable without Chakai | none | P1 | Planned |
| Delta-time helper | Frame time from two timestamps, FPS computation, clamping (the clamp logic currently lives only in the Chakai glue); app supplies the clock, no clock reads in the core | none | P1 | Planned |
| Interpolation alpha (found in review) | Leftover fraction of the accumulator so the view can interpolate between the last two fixed steps | none | P2 | Planned |
| Time scale and pause (found in review) | Global slow-motion factor and pause/resume applied to dt before stepping; also useful for debugging animations | none | P3 | Idea |
| Shared tick group in the glue (found in review) | One Chakai tick driving several springs instead of one pending tick each (limit 32 in Chakai v0.2.0); open item in [contract.md](contract.md#open-items) | Chakai >= v0.2.0 | P2 | Idea |
| Glue for tweens / timelines (found in review) | Reuse the tick-until-settled chain for tweens, timelines and filters, not only springs | Chakai >= v0.2.0 | P2 | Idea |
| Drop `now_ms` from the glue (found in review) | If Chakai ticks carry a timestamp and an initial command, the glue can stop taking the app clock | Chakai tag TBD (tick timestamp not released) | P3 | Idea |

## Easing, tweens and timelines

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Ease curve family | In / out / in-out for quad, cubic, quart, expo, sine, back, elastic and bounce, as plain functions `t -> t'`; builds on the basic ease-in-out from M2 | none | P1 | Planned |
| Cubic-bezier | Curve from four control values (the usual two-point form), solved numerically with a documented iteration cap | none | P1 | Planned |
| Tweens | Duration, delay, repeat count and yoyo over any ease curve, stepped by dt with a settled flag like the spring | none | P1 | Planned |
| Timelines: sequence and parallel | Run tweens/springs one after another or together; one aggregate settled flag, caller-owned fixed-size storage (no allocation) | none | P2 | Planned |
| Staggers | Offset the start of N items by a fixed or eased delay (list rows appearing one by one) | none | P2 | Planned |
| Keyframes with interpolation | Value at times t0..tn with per-segment ease or linear interpolation; caller-provided array | none | P2 | Planned |
| Ease lookup by enum (found in review) | Select a curve by id (`TODOMARI_EASE_*`) so configs and tests can name curves without function pointers | none | P2 | Idea |
| Step / stop-motion easing (found in review) | `steps(n)` curve for discrete frames; fits character cells and low-FPS links | none | P3 | Idea |
| Spring sampled as a curve (found in review) | Precompute a spring response into a fixed-duration ease so it can sit in timelines and keyframes | none | P3 | Idea |

## Motion for cells and scrolling

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Inertial scrolling | Fling with friction: initial velocity decays to rest, settled flag ends the tick chain | none | P2 | Planned |
| Rubber-banding | Overscroll with resistance and spring-back to the bounds; combines the spring and the fling | none | P2 | Planned |
| Value smoothing filters | Exponential smoothing and moving average for noisy inputs (load meters, throughput bars) | none | P2 | Planned |
| Cell rounding rules (found in review) | Convert a float value to a column/row with documented rounding and optional hysteresis, so animated layout does not flicker (see "Float policy" in [architecture.md](architecture.md#best-approaches)) | none | P1 | Planned |
| Projectile and simple particles | Gravity, drag and bounce on bounds for a handful of caller-owned particles; stays far from a physics engine | none | P3 | Idea |
| Angle / wrap values (found in review) | Shortest-path interpolation for cyclic values (spinner phase, hue) | none | P3 | Idea |

## Motion policy

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Reduced-motion global switch | One caller-owned flag (passed in, no hidden global state) that makes every helper jump to its end; builds on `todomari_finish` (M2) | none | P1 | Planned |
| Finish / jump for all motion types | `finish` for tweens, timelines, filters and groups, landing exactly on the target and reporting settled | none | P1 | Planned |
| Motion budget (found in review) | Cap on simultaneously moving animations to respect Chakai's pending-tick limit and slow links | Chakai >= v0.2.0 (glue only) | P3 | Idea |

## Determinism and numerics

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Determinism guarantees | Stronger documented tiers than "same binary, same platform": what is promised across runs, compilers and platforms, and which functions avoid libm transcendentals | none | P2 | Idea |
| Fixed-point (integer-only) build | Build option with Q-format state for embedded / no-FPU targets; trades precision for cross-platform bit-identical results | none | P3 | Idea |
| Unit-tested numeric stability bounds | Tests that state and check limits: dt range, stiffness range, large values, denormals, overflow, for every new motion type | none | P1 | Planned |
| Property / fuzz tests (found in review) | Randomized sequences (retarget, dt, parameters) checking invariants: no NaN, always settles, never leaves bounds | none | P2 | Planned |
| Tolerance table for cross-platform checks (found in review) | Documented per-function error bounds so consumers can compare against reference values | none | P3 | Idea |
| Wider platform verification (found in review) | Native Windows (MSVC, MinGW), macOS, clang and 32-bit builds; today only gcc 15 on Linux is verified | none | P2 | Planned |

## Packaging and consumers

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Spinner and pulse generators | Settle-driven spinner (M3, optional) plus pulse / breathing generators that return a 0..1 phase; numbers only, never paint | none | P3 | Idea |
| Glue for other layers | Optional glue targets next to `todomari_chakai`, each off by default; the core never links them | Chakai >= v0.2.0 (existing glue) | P3 | Idea |
| Widget-level helpers | Animated progress, scroll offsets and similar live in the consumers (Ishidatami, apps), built on this core; listed so nobody adds them here | consumers (Ishidatami progress widget) | P3 | Idea |
| Install and export of the glue target (found in review) | The glue is consumed only through FetchContent today; decide whether to install/export `todomari_chakai` | Chakai >= v0.2.0 | P3 | Idea |
| Single-file / header-only option (found in review) | The tech stack mentions a header-only option; decide whether it is worth the maintenance | none | P3 | Idea |
| Ishidatami progress demo (found in review) | Progress bar using Ishidatami, as the original M1 text asked; needs an Ishidatami progress widget first and lives outside this repo | Ishidatami (progress widget, tag TBD) | P3 | Idea |
| Focus pulse for Ryouiki (found in review) | Optional animated focus cue driven by Ryouiki's focus signals; wiring belongs to the app | Ryouiki >= v0.2.0 (app-side only) | P3 | Idea |

---

## Open questions

- Should vectors and colors be separate types or one generic N-component spring with a caller-provided stride?
- Does a tween/timeline need its own settled definition (time-based) or can it reuse the epsilon snap?
- Is the fixed-point build a second implementation of the same API, or a separate header with its own types?
- Which cross-platform determinism tier is worth promising before v1.0.0, given libm differences?
- Should the reduced-motion switch be a parameter on every call, a flag in each state struct, or a helper in the glue only?
- Where is the line with consumers: do progress and scroll helpers belong in Ishidatami, in apps, or in an optional Todomari target?
- Is keyframe/timeline storage best as caller arrays with a fixed capacity, as in Ryouiki, or as an intrusive list?
- Do particles belong in this repo at all, or in an app-level or separate package?

Features beyond M3 are only tracked here; the milestone list stays in [milestones.md](milestones.md).
