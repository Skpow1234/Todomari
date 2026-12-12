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
