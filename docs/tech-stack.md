# Todomari - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Build | CMake target `todomari` (static) or header-only option |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Test | Deterministic step tests (fixed dt sequences) |
| Deps | Prefer **zero** hard deps; optional Chakai tick helper in a tiny glue file |
| Phase gate | After Chakai M1 (tick command exists) |
