# Todomari - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 — Spring step | v0.1.0 | none |
| M1 — Chakai glue | v0.2.0 | Chakai >= v0.2.0 (optional target `todomari_chakai` only) |
| M2 — Ease curves + reduced motion | v0.3.0 | none |
| M3 — Polish | v0.4.0 | none |

See [relations.md#requires](relations.md#requires) for the authoritative dependency table.

### M0 — Spring step (release: v0.1.0)
**Goal:** A spring that steps by a fixed dt until it settles, testable without a terminal.

**Deliverables:**
- [ ] Spring struct + step until settled
- [ ] Unit tests with fixed dt
- [ ] Example prints values (no TUI required)

**Verify:** `ctest -L unit` passes; the example prints a value sequence that converges to the target.
**Requires:** none.

### M1 — Chakai glue (release: v0.2.0)
**Goal:** Optional glue that turns Chakai ticks into value msgs and keeps requesting ticks until settled.

**Deliverables:**
- [ ] Tick-until-settled helper
- [ ] Progress bar demo using Ishidatami + Todomari
- [ ] FPS throttle note in docs

**Verify:** configure with `-DTODOMARI_WITH_CHAKAI=ON`, `ctest -L unit` passes (glue tests with `chakai_fake`); the demo settles in a real Chakai app (`integration`, needs a tty).
**Requires:** Chakai >= v0.2.0 (tick command exists), only for the optional `todomari_chakai` target.

### M2 — Ease curves + reduced motion (release: v0.3.0)
**Goal:** Simple ease curves and a way to jump straight to the end value.

**Deliverables:**
- [ ] Basic ease-in-out
- [ ] `todomari_finish(state)` jump
- [ ] Document when Enpei/SSH should disable motion

**Verify:** `ctest -L unit` covers ease endpoints and `todomari_finish` landing exactly on the target and reporting settled.
**Requires:** none.

### M3 — Polish (release: v0.4.0)
**Goal:** Optional spinner driven by settle, and proof that settled animations stop requesting ticks.

**Deliverables:**
- [ ] Spinner driven by settle (optional)
- [ ] Soak: no tick leak after settled

**Verify:** the soak test (`ctest -L unit`) shows zero tick requests after settled.
**Requires:** none.

---

## Success metrics

1. Spring tests are deterministic without a tty.
2. Settled animations stop requesting ticks.
3. Widgets remain usable with Todomari compiled out.
4. No Todomari translation unit calls Kuchi.

---

## Suggested start

Guidance, not a requirement: the core milestones (M0, M2, M3) can start any
time since they need no upstream. The Chakai glue (M1) is only worth building
once Chakai has a tick command (Chakai >= v0.2.0).
