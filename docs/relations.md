# Todomari - Relations

## Requires

| Dependency | Kind | Min version | Linked in | Used for |
|------------|------|-------------|-----------|----------|
| none (core) | - | - | core | The core is pure math with its own structs; it contains no Chakai types and fetches nothing |
| Chakai | optional | v0.2.0 (M1: tick command exists) | optional target `todomari_chakai` (option `TODOMARI_WITH_CHAKAI`, default OFF) | Glue that turns ticks into value msgs and returns "still moving" cmds (`todomari_chakai_glue.c`, header `todomari/chakai.h`). Pinned by `CHAKAI_TAG` = `v0.2.0` in `cmake/Dependencies.cmake`; fetched only when the option is ON |

Summary: **Requires: nothing** for the core; Chakai >= v0.2.0 only when `TODOMARI_WITH_CHAKAI=ON`.

Not dependencies: Kuchi, Irodori, Ishidatami, console I/O, threads. With the option ON, Kuchi and
Irodori are fetched **transitively** by Chakai (Chakai's `chakai.h` includes their headers); no Todomari
translation unit calls them, and the demo uses Irodori only through Chakai's view helpers. This table is
the only place dependencies are stated authoritatively; other docs point here.

---

## Layering rules

| May depend on | Must not |
|---------------|----------|
| Nothing in the core (own structs, pure math, no Chakai types) | Kuchi; Irodori; console; threads that present frames |
| Chakai (tick/msg/cmd API) **only** in the optional `todomari_chakai` glue target, when `TODOMARI_WITH_CHAKAI=ON` | Chakai types or headers in the core; making Chakai required to build or unit-test the core |

Todomari only knows its upstream (see [Requires](#requires)). It makes no
promises about its consumers.

---

## Place in the stack

```text
 (informational) Ishidatami / apps          <- consumers, not a promise
        │   values arrive as Chakai msgs
        │
     Todomari   ← you are here
        ├── core: pure math, requires nothing
        └── todomari_chakai (optional glue, TODOMARI_WITH_CHAKAI=ON)
                │
                ▼  UPSTREAM (requires Chakai >= v0.2.0)
             Chakai  (ticks)
```

Only the optional glue target points upstream to Chakai; the core has no upstream.

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Chakai** | Upstream, optional: provides ticks; the glue returns "still moving" cmds (see [Requires](#requires)) |
| **Ishidatami** | Informational: progress/spinner consumers; values reach them as Chakai msgs. Todomari is not linked by Ishidatami. Ishidatami v0.2.0 has no progress widget, so the M1 demo draws its own bars (see [contract.md](contract.md#decisions-made-in-m1)) |
| **Ryouiki** | Informational: unrelated (geometry); may animate focus later |
| **Enpei** | Informational: Enpei may disable/reduce motion by default (e.g. over SSH) |
| **Kuchi / Irodori** | Not depended on |

Consumer rows are informational, not a promise.
