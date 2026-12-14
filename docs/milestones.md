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
- [x] Spring struct + step until settled
- [x] Unit tests with fixed dt
- [x] Example prints values (no TUI required)

**Verify:** `ctest -L unit` passes; the example prints a value sequence that converges to the target.
**Requires:** none.

### M1 — Chakai glue (release: v0.2.0)
**Goal:** Optional glue that turns Chakai ticks into value msgs and keeps requesting ticks until settled.

**Deliverables:**
- [x] Tick-until-settled helper (`include/todomari/chakai.h`, `src/todomari_chakai_glue.c`; 48 unit tests with `chakai_fake`)
- [x] Progress bar demo using Todomari + Chakai (`examples/progress_bar.c`) - **deviation:** not "using Ishidatami", see below
- [x] FPS throttle note in docs ([contract.md](contract.md#decisions-made-in-m1), [development.md](development.md#fps-cap-and-throttle))

**Verify:** configure with `-DTODOMARI_WITH_CHAKAI=ON`, `ctest -L unit` passes (glue tests with `chakai_fake`); the demo settles in a real Chakai app (`integration`, needs a tty).
**Requires:** Chakai >= v0.2.0 (tick command exists), only for the optional `todomari_chakai` target.

**Verified on (M1):** Linux, gcc 15.3 in Podman (`gcc:15`), Chakai fetched at tag `v0.2.0`:
Debug with `-Werror`, Release, and ASan + UBSan, all with `TODOMARI_WITH_CHAKAI=ON`
(125 `unit` + 7 `integration` tests, all passing); with the option OFF, no network, the
core builds with nothing fetched and its 77 unit tests pass; the integration tests were also
run 20 times in a row without a failure. A deliberate mutation (the glue always re-requesting a tick)
makes both the unit and the integration tests fail, so they do detect a tick leak.
**Not verified:** Windows (MSVC and MinGW), macOS, a real (non-pty) terminal emulator, and any
compiler other than gcc 15. The glue and demo have not been built natively on Windows; Chakai's
Windows console backend has no automated tty test, so the demo's integration test is Linux-only.

**Deviation (progress bar demo):** the milestone text says "using Ishidatami + Todomari", but
Ishidatami v0.2.0 has no progress widget and the Todomari core must not depend on it. The demo
therefore draws its own bars with Chakai view helpers and plain ASCII (`#` / `-`). The Ishidatami
version is an open item (see [contract.md](contract.md#open-items)): it needs an Ishidatami progress
widget first and would live in Ishidatami or in an app, not in this repo.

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

Features beyond M3: see [roadmap.md](roadmap.md).
