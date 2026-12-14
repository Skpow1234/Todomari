cmake_minimum_required(VERSION 3.20)

project(Todomari VERSION 0.2.0 LANGUAGES C)

include(GNUInstallDirs)
include(CheckCSourceCompiles)

# Tests and examples default to ON only when Todomari is the top-level project.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(TODOMARI_IS_TOP_LEVEL ON)
else()
  set(TODOMARI_IS_TOP_LEVEL OFF)
endif()

option(TODOMARI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(TODOMARI_BUILD_TESTS "Build the Todomari unit tests" ${TODOMARI_IS_TOP_LEVEL})
option(TODOMARI_BUILD_EXAMPLES "Build the Todomari examples" ${TODOMARI_IS_TOP_LEVEL})
option(TODOMARI_WITH_CHAKAI "Build the optional Chakai glue target todomari_chakai (fetches Chakai)" OFF)

# C17 where CMake knows it (3.21+); CMake 3.20 only knows up to C11.
if(CMAKE_VERSION VERSION_LESS 3.21)
  set(TODOMARI_C_STANDARD 11)
else()
  set(TODOMARI_C_STANDARD 17)
endif()

# Compiler warnings, applied per target (never leaked to consumers).
function(todomari_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
    if(TODOMARI_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(TODOMARI_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

function(todomari_set_standard target)
  set_target_properties(${target} PROPERTIES
    C_STANDARD ${TODOMARI_C_STANDARD}
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
endfunction()

# libm: link it only where the platform needs it (glibc yes, MSVC/MinGW no).
set(TODOMARI_MATH_TEST_SOURCE "
#include <math.h>
int main(int argc, char **argv)
{
  volatile double x = (double)argc;
  (void)argv;
  return (int)(sin(x) + cos(x) + exp(x) + sqrt(x));
}")
check_c_source_compiles("${TODOMARI_MATH_TEST_SOURCE}" TODOMARI_MATH_IN_LIBC)
set(TODOMARI_MATH_LIBS "")
if(NOT TODOMARI_MATH_IN_LIBC)
  set(CMAKE_REQUIRED_LIBRARIES m)
  check_c_source_compiles("${TODOMARI_MATH_TEST_SOURCE}" TODOMARI_MATH_IN_LIBM)
  unset(CMAKE_REQUIRED_LIBRARIES)
  if(TODOMARI_MATH_IN_LIBM)
    set(TODOMARI_MATH_LIBS m)
  endif()
endif()

# ---------------------------------------------------------------------------
# Library (static, no dependencies)
# ---------------------------------------------------------------------------
add_library(todomari STATIC
  src/todomari_spring.c)
add_library(Todomari::todomari ALIAS todomari)

target_include_directories(todomari
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
if(TODOMARI_MATH_LIBS)
  target_link_libraries(todomari PUBLIC ${TODOMARI_MATH_LIBS})
endif()
if(NOT MSVC)
  # Determinism: never fuse a*b+c differently per compiler/flags.
  target_compile_options(todomari PRIVATE -ffp-contract=off)
endif()
todomari_set_standard(todomari)
todomari_set_warnings(todomari)

# ---------------------------------------------------------------------------
# Optional Chakai glue (TODOMARI_WITH_CHAKAI=ON). Chakai (and through it Kuchi and
# Irodori) is fetched ONLY here; with the option OFF nothing is fetched and the
# core above is all that is built.
# ---------------------------------------------------------------------------
if(TODOMARI_WITH_CHAKAI)
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Dependencies.cmake) # provides Chakai::chakai

  add_library(todomari_chakai STATIC
    src/todomari_chakai_glue.c)
  add_library(Todomari::chakai ALIAS todomari_chakai)
  target_link_libraries(todomari_chakai PUBLIC todomari Chakai::chakai)
  todomari_set_standard(todomari_chakai)
  todomari_set_warnings(todomari_chakai)
  if(NOT MSVC)
    target_compile_options(todomari_chakai PRIVATE -ffp-contract=off)
  endif()
endif()

# ---------------------------------------------------------------------------
# Tests (all labelled `unit`; no terminal, no network)
# ---------------------------------------------------------------------------
if(TODOMARI_BUILD_TESTS)
  enable_testing()

  # Each test file is one executable holding several named cases. Cases are
  # declared in the C file as `TEST(name)`; the lines are scanned here so every
  # case becomes its own CTest entry `<file>.<name>`. A case missing from the
  # table at the bottom of the file triggers an unused-function warning.
  # Optional arguments: SOURCES <extra sources>, LIBS <extra link libraries>,
  # INCLUDES <extra include dirs> (used by the glue tests and their fake).
  function(todomari_add_test_file test_name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS;INCLUDES" ${ARGN})
    add_executable(${test_name} tests/${test_name}.c ${ARG_SOURCES})
    target_link_libraries(${test_name} PRIVATE todomari ${ARG_LIBS})
    if(ARG_INCLUDES)
      target_include_directories(${test_name} PRIVATE ${ARG_INCLUDES})
    endif()
    todomari_set_standard(${test_name})
    todomari_set_warnings(${test_name})
    if(NOT MSVC)
      target_compile_options(${test_name} PRIVATE -ffp-contract=off)
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/${test_name}.c)
    file(STRINGS tests/${test_name}.c case_lines REGEX "^TEST\\([A-Za-z0-9_]+\\)")
    foreach(line IN LISTS case_lines)
      string(REGEX REPLACE "^TEST\\(([A-Za-z0-9_]+)\\).*" "\\1" case_name "${line}")
      add_test(NAME ${test_name}.${case_name} COMMAND ${test_name} ${case_name})
      set_tests_properties(${test_name}.${case_name} PROPERTIES LABELS unit TIMEOUT 60)
    endforeach()
  endfunction()

  foreach(test_name
      spring_step spring_settle spring_damping spring_dt spring_invalid
      spring_retarget spring_determinism spring_soak version)
    todomari_add_test_file(${test_name})
  endforeach()

  # Keep the version macros in include/todomari/todomari.h in sync with project().
  target_compile_definitions(version PRIVATE
    TODOMARI_EXPECTED_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    TODOMARI_EXPECTED_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    TODOMARI_EXPECTED_VERSION_PATCH=${PROJECT_VERSION_PATCH})

  # Glue unit tests: the glue + the scripted chakai_fake (tests/fakes/). The Chakai
  # headers come from the fetched tag; the fake only replaces runtime behavior.
  if(TODOMARI_WITH_CHAKAI)
    foreach(test_name
        glue_tick_settle glue_dt_clamp glue_throttle glue_multi glue_no_leak
        glue_invalid)
      todomari_add_test_file(${test_name}
        SOURCES tests/fakes/chakai_fake.c
        LIBS todomari_chakai
        INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes)
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/glue_util.h
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/chakai_fake.h
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/chakai_fake.c)
    endforeach()
  endif()
endif()

# ---------------------------------------------------------------------------
# Examples (stdout demo, no upstream; with TODOMARI_WITH_CHAKAI=ON also the
# Chakai progress-bar demo)
# ---------------------------------------------------------------------------
if(TODOMARI_BUILD_EXAMPLES)
  add_executable(settling_progress examples/settling_progress.c)
  target_link_libraries(settling_progress PRIVATE todomari)
  todomari_set_standard(settling_progress)
  todomari_set_warnings(settling_progress)

  # The demo converges to the target and says so: check that in CTest too.
  if(TODOMARI_BUILD_TESTS)
    add_test(NAME example.settling_progress COMMAND settling_progress)
    set_tests_properties(example.settling_progress PROPERTIES
      LABELS unit
      PASS_REGULAR_EXPRESSION "settled at 1\\.000000")
  endif()

  if(TODOMARI_WITH_CHAKAI)
    add_executable(progress_bar examples/progress_bar.c)
    target_link_libraries(progress_bar PRIVATE todomari_chakai)
    todomari_set_standard(progress_bar)
    todomari_set_warnings(progress_bar)

    # Integration test (label `integration`): the real demo in a pseudo-terminal.
    # POSIX pty, so Linux only (the Windows console backend has no automated tty test).
    if(TODOMARI_BUILD_TESTS AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
      add_executable(progress_pty tests/progress_pty.c)
      todomari_set_standard(progress_pty)
      todomari_set_warnings(progress_pty)
      find_library(TODOMARI_UTIL_LIBRARY util) # openpty(): separate libutil on glibc < 2.34
      if(TODOMARI_UTIL_LIBRARY)
        target_link_libraries(progress_pty PRIVATE ${TODOMARI_UTIL_LIBRARY})
      endif()
      add_dependencies(progress_pty progress_bar)
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/progress_pty.c)
      foreach(scenario
          settle_then_idle retarget_twice exit_on_settle quit_during_animation
          fps_cap bad_args not_a_tty)
        add_test(NAME progress_pty.${scenario}
                 COMMAND progress_pty $<TARGET_FILE:progress_bar> ${scenario})
        set_tests_properties(progress_pty.${scenario} PROPERTIES LABELS integration TIMEOUT 60)
      endforeach()
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Install: static library + public headers (+ exported targets)
# ---------------------------------------------------------------------------
install(TARGETS todomari
  EXPORT TodomariTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  PATTERN "chakai.h" EXCLUDE)
install(EXPORT TodomariTargets
  NAMESPACE Todomari::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Todomari)
# The glue library is NOT installed or exported: it links Chakai::chakai, which a
# consumer gets by building Todomari with FetchContent (see docs/development.md).
# include/todomari/chakai.h is not installed either (it is part of the glue).
