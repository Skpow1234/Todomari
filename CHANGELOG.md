# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md).

## [Unreleased]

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
