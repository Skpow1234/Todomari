# cmake/Dependencies.cmake
# Upstream dependencies, fetched by git tag. Todomari's core needs NOTHING; this file is
# only included when -DTODOMARI_WITH_CHAKAI=ON (the optional glue target todomari_chakai).
#
# Override the tag with -DCHAKAI_TAG=..., or use a local checkout with
# -DFETCHCONTENT_SOURCE_DIR_CHAKAI=/path/to/Chakai (offline: add
# -DFETCHCONTENT_FULLY_DISCONNECTED=ON). Chakai fetches its own Kuchi and Irodori.
include(FetchContent)

set(CHAKAI_TAG "v0.2.0" CACHE STRING "Chakai git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(chakai
  GIT_REPOSITORY https://github.com/Skpow1234/Chakai.git
  GIT_TAG        ${CHAKAI_TAG})
FetchContent_MakeAvailable(chakai)   # provides Chakai::chakai
