# Todomari - Contract

Public surface and versioning policy. Everything here is planned (no code yet);
the API is derived from the "Suggested layout" and "API sketch" in
[architecture.md](architecture.md).

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/todomari/todomari.h` | Main public header: `TodomariSpring`, `TodomariStep`, `todomari_spring_step`, `todomari_spring_set_target`, ease curves, version macros | experimental |
| Chakai glue declarations (header location not decided, see [Open items](#open-items)) | Optional: map `settled == 0` to a Chakai tick cmd; only built when `TODOMARI_WITH_CHAKAI=ON` | experimental |

The core header contains no Chakai types.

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
| Spring state + step (`TodomariSpring`, `TodomariStep`, `todomari_spring_step`, `todomari_spring_set_target`) | experimental | Core of the library; shape expected to stay close to the sketch |
| Ease curves (`todomari_ease.c`) | experimental | Basic ease-in-out planned for M2 |
| Jump-to-end / reduced motion (`todomari_finish(state)`) | experimental | Planned for M2 |
| Chakai glue (`todomari_chakai`) | experimental | Optional target, OFF by default |
| Version macros | experimental | Names fixed by the Foundation scheme |
| Anything not declared in `todomari.h` | internal | No promises |

Everything is `experimental` until v1.0.0.

---

## Conventions

- Symbol prefix `todomari_` (types `Todomari*`, macros `TODOMARI_*`).
- Ownership/lifetime: all state lives in the caller's model; Todomari allocates
  nothing and keeps no references past a call.
- Error handling: pure math; no error codes in the sketch. Rejecting NaN/inf
  targets is a policy question (see [security.md](security.md) and Open items).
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
| `todomari_chakai` glue (optional) | Chakai >= v0.2.0 (M1: tick command exists) |

Mirrors the [Requires](relations.md#requires) table. See `CHANGELOG.md` at the
repo root for per-release changes.

---

## Open items

- Header location and name for the optional Chakai glue (not in the suggested layout).
- Step API naming: `overview.md` mentions `todomari_step(state, dt)` while the
  API sketch uses `todomari_spring_step`; the sketch is used here.
- Signature of `todomari_finish(state)` and the ease-curve functions (not in the sketch).
- Whether `todomari_spring_step` rejects/sanitizes NaN/inf inputs or leaves it to callers.
- Float policy and determinism across platforms (documented precision, rounding rules).
- Whether the M1 progress-bar demo "using Ishidatami + Todomari" lives in this
  repo (it would need Ishidatami as an `examples-only` dependency, not decided)
  or in an app; the `settling_progress` example in the layout is assumed not to need it.
- Whether the optional spinner (M3) is in scope for this repo.
