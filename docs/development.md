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
CMake FetchContent, declared in `cmake/Dependencies.cmake` (planned file):

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(CHAKAI_TAG "main" CACHE STRING "Chakai git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(chakai
  GIT_REPOSITORY https://github.com/Skpow1234/Chakai.git
  GIT_TAG        ${CHAKAI_TAG})
FetchContent_MakeAvailable(chakai)   # provides Chakai::chakai
```

This block is only evaluated when `TODOMARI_WITH_CHAKAI=ON`.

- One CACHE variable per dependency: `CHAKAI_TAG`.
- Bootstrap rule: until the first tag of Chakai that contains M1 (`v0.2.0`)
  exists, the default pin is `main`. This is temporary; switch to the tag as
  soon as it exists.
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
# native (paths relative to this repo, or absolute)
cmake -S . -B build-win -G "MinGW Makefiles" -DTODOMARI_WITH_CHAKAI=ON -DFETCHCONTENT_SOURCE_DIR_CHAKAI=../Chakai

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
        "FETCHCONTENT_SOURCE_DIR_CHAKAI": "../Chakai"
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
| `integration` | `settling_progress` example inside a real Chakai app | `TODOMARI_WITH_CHAKAI=ON` and a tty |

Unit tests that exist today (M0). Each file is one executable with several named
cases; CMake registers **one CTest entry per case** (`<file>.<case>`, 77 entries
including the example check). Run a single case by name, e.g.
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
| `chakai_fake` (optional; active only when `TODOMARI_WITH_CHAKAI=ON`) | Chakai runtime/tick delivery | Scripted tick msgs in, captured cmds out (verify "still moving" tick cmd is returned until settled, none after) | `tests/fakes/chakai_fake.c` |

Cannot run in a container: the `integration` tests (they need a real tty and a
real Chakai app).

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
