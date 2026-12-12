# Todomari - Milestones

## Milestones

### M0 — Spring step
- [ ] Spring struct + step until settled
- [ ] Unit tests with fixed dt
- [ ] Example prints values (no TUI required)

### M1 — Chakai glue
- [ ] Tick-until-settled helper
- [ ] Progress bar demo using Ishidatami + Todomari
- [ ] FPS throttle note in docs

### M2 — Ease curves + reduced motion
- [ ] Basic ease-in-out
- [ ] `todomari_finish(state)` jump
- [ ] Document when Enpei/SSH should disable motion

### M3 — Polish
- [ ] Spinner driven by settle (optional)
- [ ] Soak: no tick leak after settled

---

## Success metrics

1. Spring tests are deterministic without a tty.
2. Settled animations stop requesting ticks.
3. Widgets remain usable with Todomari compiled out.
4. No Todomari translation unit calls Kuchi.
