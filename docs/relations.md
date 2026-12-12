# Todomari - Relations

## Place in the stack

```text
Ishidatami / apps
        │
     Todomari   ← you are here  (msgs only)
        │
     Chakai  (ticks)
```

| May depend on | Must not |
|---------------|----------|
| Chakai **message/tick conventions** only (or be header-only pure math) | Kuchi; Irodori; console; threads that present frames |

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Chakai** | Provides ticks; receives “still moving” cmds |
| **Ishidatami** | Progress/spinner consumers |
| **Ryouiki** | Unrelated (geometry), may animate focus later |
| **Enpei** | Prefer reduced motion over SSH by default |
| **Kuchi / Irodori** | Not depended on |
