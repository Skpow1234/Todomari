# Todomari

**止まり** — *stopping / coming to rest*  
Motion and spring/settle helpers for the Chakai Stack. C17 static library.

**Requires:** nothing (core); Chakai >= v0.2.0 only for the optional `todomari_chakai` glue target (`TODOMARI_WITH_CHAKAI`, default OFF).

## Status

v0.2.0 (M1): the spring step (core, no dependencies) and the optional Chakai glue
(`todomari/chakai.h`, target `todomari_chakai`): it turns Chakai tick messages into spring steps and
requests the next tick only while the spring is still moving, so settled animations stop ticking.
Enable it with `-DTODOMARI_WITH_CHAKAI=ON` (Chakai `v0.2.0` is fetched only then); the demo is
`examples/progress_bar.c`. Experimental API. Verified on Linux (gcc 15 in Podman) only; see
[docs/milestones.md](docs/milestones.md) for what was and was not verified.

## Documentation

All project documentation lives in [`docs/`](docs/).

| Doc | What it covers |
|-----|----------------|
| [docs/overview.md](docs/overview.md) | What the project is, in/out of scope, summary |
| [docs/architecture.md](docs/architecture.md) | Suggested layout, API sketch, best approaches, tradeoffs |
| [docs/relations.md](docs/relations.md) | Requires table, place in the stack and relation to other packages |
| [docs/contract.md](docs/contract.md) | Public headers, versioning, API stability |
| [docs/tech-stack.md](docs/tech-stack.md) | Language (C17), build, platform and library choices |
| [docs/milestones.md](docs/milestones.md) | Milestones M0-M3 and success metrics |
| [docs/roadmap.md](docs/roadmap.md) | Backlog of features beyond M3 (not a promise) |
| [docs/security.md](docs/security.md) | Security considerations and threat notes |
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies, standalone mode |

## Root files

- `CHANGELOG.md` - release notes
- `Containerfile` - Linux (gcc) build/test image for Podman or Docker
- `CONTRIBUTING.md` - rules: compile and test before pushing; at least 5 unit tests per feature (read it before contributing)

## How to reference these docs

- **Inside this repo:** use relative links, e.g. `[architecture](docs/architecture.md)` from the root, or `[relations](relations.md)` between docs.
- **To a section:** append the heading anchor, e.g. `docs/milestones.md#milestones`.
- **From another project:** use plain text `Todomari/docs/<doc>.md` or the GitHub URL `https://github.com/Skpow1234/Todomari/blob/main/docs/<doc>.md`. Repos are independent; the sibling-folder layout (`Foundation/`) is only a local convenience.
- **In chat or commits:** use the short form `Todomari/docs/<doc>.md` (for example `Todomari/docs/tech-stack.md`).

## Tech stack at a glance

C17. See [docs/tech-stack.md](docs/tech-stack.md) for details.

Build and run: [docs/development.md](docs/development.md) (Podman `Containerfile` included).
