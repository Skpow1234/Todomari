# Todomari

**止まり** — *stopping / coming to rest*  
Motion and spring/settle helpers for the Chakai Stack. C17 static library.

Inspiration (ideas only, not an API clone): **Harmonica** — springs and
animation timing. **Todomari** is about values that move and then **rest**,
not a scene graph or game engine.

---

## What we are building

A **pure motion math** library that:

1. Steps spring / ease / lerp state by `dt`
2. Reports current value + “settled?” flag
3. Integrates with **Chakai** via tick messages
4. Never paints and never opens a terminal
5. Stays optional — apps and widgets work without it

Typical uses: spinner ease, progress bar settle, panel slide, focus pulse.

### In scope (after Chakai tick works)

| Area | Details |
|------|---------|
| Spring | Stiffness / damping / velocity toward target |
| Lerp / ease | Simple curves for non-spring cases |
| Step API | `todomari_step(state, dt) -> value, settled` |
| Tick glue | Helpers to request Chakai ticks until settled |
| Disable | No-op / jump-to-end mode for low-FPS / SSH |

### Out of scope (early)

- Rendering (**Irodori** / widgets do that)
- Threads that paint
- Full keyframe timelines
- Physics engine / collisions
- Cloning Harmonica APIs

---

## Summary

| Question | Answer |
|----------|--------|
| What is Todomari? | **Settle / spring math** for tick-driven UI |
| MVP? | Spring step + settled flag + tick glue |
| Must not? | Paint or open a terminal |
| Motto? | Move, then **stop** |
