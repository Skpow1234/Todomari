# Todomari - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Build | CMake target `todomari` (static, exported as `Todomari::todomari`) or header-only option; deps are fetched by tag via FetchContent (see [development.md](development.md)) |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Test | Deterministic step tests (fixed dt sequences) |
| Deps | **Zero** deps in the core; optional Chakai tick helper in a tiny glue file (`todomari_chakai`, `TODOMARI_WITH_CHAKAI`, default OFF), fetched by tag via FetchContent (see [development.md](development.md)) |
| Requires | See [relations.md#requires](relations.md#requires) (the Chakai requirement applies to the glue only; the core has no gate) |
