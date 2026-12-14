# Todomari - Local development

How to build, test and run Todomari locally. The commands assume the project
has a `CMakeLists.txt` (see [architecture.md](architecture.md) for the planned layout).

## Quick start (this repo only)

Clone only this repo; nothing else is needed.

```powershell
git clone https://github.com/Skpow1234/Todomari.git
cd Todomari
```

Native Windows (gcc MinGW):

```powershell
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

Native Windows (MSVC, from "Developer PowerShell for VS"):

```powershell
cmake -S . -B build-msvc
cmake --build build-msvc --config Debug
ctest --test-dir build-msvc -C Debug -L unit --output-on-failure
```

Podman (Linux, gcc):

```powershell
podman build -t todomari-dev -f Containerfile .
podman run --rm -it -v "${PWD}:/work/Todomari" -w /work/Todomari todomari-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Use a separate build folder per environment (`build-win`, `build-linux`,
`build-msvc`) so CMake caches do not clash.

---

## Dependencies

Declared in [relations.md#requires](relations.md#requires). Todomari's core
requires **nothing**, so nothing is fetched by default.

The only upstream is Chakai, and only for the optional glue target. When
`TODOMARI_WITH_CHAKAI=ON` (default OFF) it is fetched by git tag with
CMake FetchContent, declared in `cmake/Dependencies.cmake`:

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(CHAKAI_TAG "v0.2.0" CACHE STRING "Chakai git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(chakai
  GIT_REPOSITORY https://github.com/Skpow1234/Chakai.git
  GIT_TAG        ${CHAKAI_TAG})
FetchContent_MakeAvailable(chakai)   # provides Chakai::chakai
```

This file is only included when `TODOMARI_WITH_CHAKAI=ON`; with the option OFF nothing is fetched
(checked with `--network none`, see [Verification](#verification-m1)).

- One CACHE variable per dependency: `CHAKAI_TAG`, pinned to the exact tag `v0.2.0`.
- Chakai brings Kuchi and Irodori itself (its own `cmake/Dependencies.cmake`); they are not
  declared here and not direct requirements of Todomari.
- Optional deps use the option `TODOMARI_WITH_<DEP>` (default OFF), e.g.
  `-DTODOMARI_WITH_CHAKAI=ON` adds the `todomari_chakai` target. The core never
  needs it.

---

## Working on several repos at once

The `Foundation/` folder holding all repos side by side is only a local
convenience; nothing in this repo requires it.

To use a local Chakai checkout instead of the fetched tag (only relevant with
`TODOMARI_WITH_CHAKAI=ON`), use CMake's built-in override:

```powershell
# native (any checkout of Chakai; use an absolute path)
cmake -S . -B build-win -G "MinGW Makefiles" -DTODOMARI_WITH_CHAKAI=ON -DFETCHCONTENT_SOURCE_DIR_CHAKAI=C:/path/to/your/Chakai

# inside Podman (Foundation mounted at /work, see Podman section)
cmake -S . -B build-linux -G Ninja -DTODOMARI_WITH_CHAKAI=ON -DFETCHCONTENT_SOURCE_DIR_CHAKAI=/work/Chakai
```

Offline: add `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` together with the override.

Keep personal overrides in `CMakeUserPresets.json` (gitignored):

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local-chakai",
      "generator": "MinGW Makefiles",
      "binaryDir": "${sourceDir}/build-win",
      "cacheVariables": {
        "TODOMARI_WITH_CHAKAI": "ON",
        "FETCHCONTENT_SOURCE_DIR_CHAKAI": "C:/path/to/your/Chakai"
      }
    }
  ]
}
```

Release flow: tag the upstream (Chakai) first -> bump `CHAKAI_TAG` here ->
run the integration tests.

---

## Standalone mode

Works alone (clone this repo, run cmake, `ctest -L unit` passes):

- The whole core: spring step, ease curves, jump-to-end, settle behavior.
- With `TODOMARI_WITH_CHAKAI=ON`: the glue target builds against the Chakai
  headers fetched at the pinned tag, and its unit tests run against a fake.

CTest labels:

| Label | Tests | Needs |
|-------|-------|-------|
| `unit` | Deterministic fixed-dt step tests; settle behavior; soak (no tick leak after settled); glue tests with `chakai_fake` (only when `TODOMARI_WITH_CHAKAI=ON`) | no terminal, no network |
| `integration` | `examples/progress_bar` (the Chakai demo) inside a pseudo-terminal created by the test: it settles, then stops redrawing and using CPU, retargets, exits | `TODOMARI_WITH_CHAKAI=ON`, Linux (POSIX pty); no real terminal needed, so it also runs in Podman |

Unit tests that exist today. Each file is one executable with several named
cases; CMake registers **one CTest entry per case** (`<file>.<case>`): 77 entries for the core
(including the example check) and 48 more glue entries with `TODOMARI_WITH_CHAKAI=ON` (125 `unit` in
total), plus 7 `integration` entries. Run a single case by name, e.g.
`ctest -R spring_settle.snaps_exactly` or `build-linux/spring_settle snaps_exactly_to_target`.
The tests use a tiny self-written helper (`tests/test_util.h`), no framework.

| File | Feature | Cases |
|------|---------|-------|
| `tests/spring_step.c` | step moves toward the target | 8 |
| `tests/spring_settle.c` | settled flag, epsilons, exact snap, stays settled | 10 |
| `tests/spring_damping.c` | critical / under / over-damped behavior, closed form vs RK4 reference | 10 |
| `tests/spring_dt.c` | zero / tiny / large / huge / denormal dt, step-size independence | 10 |
| `tests/spring_invalid.c` | NULL, NaN, inf, negative dt, bad state/parameters, overflow | 10 |
| `tests/spring_retarget.c` | `todomari_spring_set_target`, mid-motion retarget | 8 |
| `tests/spring_determinism.c` | same fixed-dt sequence gives bit-identical results | 7 |
| `tests/spring_soak.c` | millions of steps never diverge, no growth, stays settled | 8 |
| `tests/version.c` | `TODOMARI_VERSION_*` match `project(VERSION)` | 5 |
| `example.settling_progress` | the demo converges and prints `settled at 1.000000` | 1 |

Glue unit tests (M1; only with `TODOMARI_WITH_CHAKAI=ON`, driven by `tests/fakes/chakai_fake.*`):

| File | Feature | Cases |
|------|---------|-------|
| `tests/glue_tick_settle.c` | tick-until-settled: start, chain until settled, retarget, restart | 8 |
| `tests/glue_dt_clamp.c` | dt clamp: long gaps, boundary, custom max, clock going backwards, extreme timestamps | 8 |
| `tests/glue_throttle.c` | min interval / FPS cap: early ticks, flood, cap holds end to end, no pile-up | 8 |
| `tests/glue_multi.c` | several springs: routing by id, independent settling, batch limit 8, tick table limit 32 | 8 |
| `tests/glue_no_leak.c` | no tick after settle: stale ticks, cancel, 500-cycle soak, idle time | 8 |
| `tests/glue_invalid.c` | NULL / NaN / bad config / foreign messages | 8 |

Integration tests (label `integration`, `tests/progress_pty.c`): `settle_then_idle`, `retarget_twice`,
`exit_on_settle`, `quit_during_animation`, `fps_cap`, `bad_args`, `not_a_tty`. After "status: settled" the
test requires zero output bytes and at most 2 CPU clock ticks (of 100 per second) of the child during an
800 ms window: that is the observable proof that no tick is requested after the settle.

The determinism test prints a trajectory hash; two runs of the same binary print
the same value (it is not compared with a constant, because bit-equality across
platforms is not promised, see [contract.md](contract.md#decisions-made-in-m0)).

CMake options: `TODOMARI_WARNINGS_AS_ERRORS` (default OFF; CI turns it ON for
gcc), `TODOMARI_BUILD_TESTS` and `TODOMARI_BUILD_EXAMPLES` (default ON only when
Todomari is the top-level project). The example is `settling_progress`
(`build-linux/settling_progress`).

Fakes (headers always come from upstream; fakes replace behavior only):

| Fake | Replaces upstream behavior | Minimal subset it must provide | Planned path |
|------|----------------------------|--------------------------------|--------------|
| none for the core | - | The core is pure and deterministic; fixed-dt tests need no fake | - |
| `chakai_fake` (optional; active only when `TODOMARI_WITH_CHAKAI=ON`) | Chakai runtime/tick delivery | Executes returned commands (tick arm / replace / cancel, batch, quit; limits 32 pending / 8 per batch), delivers due ticks in deadline order on a virtual clock (nothing sleeps), counts armed / delivered ticks | `tests/fakes/chakai_fake.c` / `.h` |

The fake never redefines a Chakai type: `ChakaiMsg`, `ChakaiCmd`, `CHAKAI_MAX_TICKS` and the
`chakai_cmd_*` constructors are the real ones from the fetched Chakai. It does not model key or resize
delivery, the "never two ticks in a row" rule, or the terminal.

The `integration` tests need a pseudo-terminal, which Podman provides, so they run in the container
(`ctest -L integration`); they are Linux-only and are not run on Windows.

## FPS cap and throttle

Chakai ticks are one-shot timers, so the animation rate is set by the delay the glue asks for:

- Default 16 ms between ticks (about 60 FPS). `TodomariChakaiConfig.min_interval_ms` changes it;
  `todomari_chakai_interval_for_fps(30)` gives 34 ms.
- The rate is an **upper bound**: the next deadline is armed after `update` returns, so a slow update/view/terminal
  lowers it. The spring is always stepped by the measured time (clamped to `max_dt_ms`, default 100 ms), so the
  motion stays correct at any rate.
- A tick that arrives sooner than the interval after the last step is not stepped and is re-requested for the
  remaining time (one step per interval at most, one pending tick per animation).
- Every tick message makes Chakai redraw, so the FPS cap is also the redraw cap. Suggested values: 60 FPS
  locally, 15-30 FPS over SSH or on slow terminals, and no animation at all for reduced motion
  (`todomari_finish`, planned for M2).
- Settled animations request nothing: no ticks, no redraws, no CPU until the next key (see the
  `integration` tests).
- Chakai allows at most 32 pending ticks per run and 8 commands per batch; each moving spring uses one tick id
  (see [contract.md](contract.md#decisions-made-in-m1)).

## Demo

`examples/progress_bar.c` (built with `TODOMARI_WITH_CHAKAI=ON`; needs an interactive terminal):

```powershell
podman run --rm -it -v "${PWD}:/work/Todomari" -w /work/Todomari todomari-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DTODOMARI_WITH_CHAKAI=ON && cmake --build /tmp/b && /tmp/b/progress_bar"
```

Enter / Space animates three spring-driven bars to 100% and back to 0%; `q`, Esc or Ctrl+C quit;
`--fps N` caps the frame rate; `--exit-on-settle` quits when every bar has settled. It draws its own
bars (plain ASCII) because Ishidatami has no progress widget; see
[contract.md](contract.md#decisions-made-in-m1).

## Verification (M1)

Release check, from the repo root in PowerShell (Debug with `-Werror`, glue ON, unit + integration):

```powershell
podman build -t todomari-dev -f Containerfile .
podman run --rm -v "${PWD}:/work/Todomari" -w /work/Todomari todomari-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DTODOMARI_WARNINGS_AS_ERRORS=ON -DTODOMARI_WITH_CHAKAI=ON && cmake --build /tmp/b && ctest --test-dir /tmp/b --output-on-failure"
# the option OFF: nothing is fetched, the core and its 77 unit tests build and pass offline
podman run --rm --network none -v "${PWD}:/work/Todomari" -w /work/Todomari todomari-dev bash -c "cmake -S . -B /tmp/off -G Ninja -DTODOMARI_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/off && ctest --test-dir /tmp/off --output-on-failure"
# sanitizers (add -DCMAKE_BUILD_TYPE=Release for the Release run)
#   -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
# repeat the integration tests
#   ctest --test-dir /tmp/b -L integration --repeat until-fail:20
```

Build in `/tmp` inside the container, as above, so the host folder does not collect build output
and a Windows bind mount is not slowed down.

---

## Podman

```powershell
# one-time: build the image
podman build -t todomari-dev -f Containerfile .

# start a shell in the container (Foundation mounted so local overrides are visible)
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Todomari todomari-dev bash

# inside the container
cmake -S . -B build-linux -G Ninja
# with a local Chakai override (optional glue):
# cmake -S . -B build-linux -G Ninja -DTODOMARI_WITH_CHAKAI=ON -DFETCHCONTENT_SOURCE_DIR_CHAKAI=/work/Chakai
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Mounting only this repo also works (`-v "${PWD}:/work/Todomari"`); the parent
mount is only needed for local overrides.

If the mount is empty, run `podman machine start` first and make sure the repo
is under a folder shared with the Podman machine (`C:\Users\...` by default).

Todomari is pure math, so the container needs no terminal for `unit` tests.

---

## Native Windows (gcc / MSVC)

Install a gcc toolchain (WinLibs build of MinGW-w64):

- Download: <https://winlibs.com/> (pick a UCRT, POSIX threads build)
- Or with winget: `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Alternative: MSYS2, <https://www.msys2.org/>

Open a new terminal so `gcc` is on `PATH`, then:

```powershell
gcc --version
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

MSVC is also supported (see [tech-stack.md](tech-stack.md)); use the
"Developer PowerShell for VS" and `cmake -S . -B build-msvc`.
