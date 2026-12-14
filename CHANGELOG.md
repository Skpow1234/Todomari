# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md).

## [Unreleased]

## [0.2.0] - 2026-12-14

- M1 (Chakai glue), optional: CMake option `TODOMARI_WITH_CHAKAI` (default OFF) adds the static
  target `todomari_chakai` (alias `Todomari::chakai`); Chakai is fetched by tag (`CHAKAI_TAG` =
  `v0.2.0`, `cmake/Dependencies.cmake`) only when the option is ON, the core still builds and tests
  with nothing fetched
- `include/todomari/chakai.h` + `src/todomari_chakai_glue.c`: `TodomariChakaiAnim`,
  `TodomariChakaiConfig`, `TodomariChakaiResult`, `todomari_chakai_init` / `_start` / `_update` /
  `_cancel` / `_owns` / `_value` / `_is_active`, `todomari_chakai_interval_for_fps`. Tick-until-settled:
  a tick steps the spring by the real dt (clamped, default 100 ms) and the next tick command is returned
  only while the spring is moving, so nothing is requested after the settle (no tick leak). Throttle /
  FPS cap (default 16 ms, early ticks are not stepped and are re-requested), one tick id per spring
  within Chakai's limits (32 pending ticks, 8 per batch), no global state; the app passes its monotonic
  clock (`now_ms`) because Chakai v0.2.0 ticks carry no timestamp
- `examples/progress_bar.c`: Chakai demo with three spring-driven bars (plain ASCII, no Ishidatami:
  Ishidatami has no progress widget yet, recorded as an open item), `--fps N`, `--exit-on-settle`
- 48 glue unit tests (`glue_*`, label `unit`, driven by the scripted `tests/fakes/chakai_fake`) and 7
  `integration` tests (`progress_pty`, Linux pty: the demo settles, then no output and no CPU while idle)
- Docs: contract (header, M1 decisions, FPS cap and throttle note), relations, architecture,
  development (verification commands, demo, fake), milestones (M1 ticked, verified-on note)
- Unit tests now have a 60 s CTest timeout; CI has a job for the glue (`TODOMARI_WITH_CHAKAI=ON`,
  unit + integration)
- Version bumped to 0.2.0 (`project(VERSION)` and `TODOMARI_VERSION_MINOR`)
- Not verified: Windows (MSVC / MinGW) and macOS builds of the glue and the demo, compilers other
  than gcc 15

## [0.1.0] - 2026-12-14

- Initial documentation baseline
- M0 (spring step): `todomari_spring_step`, `todomari_spring_set_target`,
  `todomari_spring_is_valid`, `TodomariSpring` / `TodomariStep`, settle epsilons
  and version macros in `include/todomari/todomari.h`; closed-form damped spring
  in `src/todomari_spring.c` (exact for any dt, snaps exactly to the target when
  settled, invalid input is rejected with the spring left untouched)
- CMake build (`Todomari::todomari`, static, C17, install rules, options
  `TODOMARI_WARNINGS_AS_ERRORS` / `TODOMARI_BUILD_TESTS` / `TODOMARI_BUILD_EXAMPLES`)
- Unit tests (label `unit`, one CTest entry per case) and `examples/settling_progress`
  (dependency-free stdout demo)
- GitHub Actions CI (ubuntu gcc, windows MSVC)
- Decisions recorded in [docs/contract.md](docs/contract.md#decisions-made-in-m0)
  (float/determinism policy, NaN/inf/negative dt, settle thresholds, retargeting,
  return conventions, `todomari_spring_step` naming)
