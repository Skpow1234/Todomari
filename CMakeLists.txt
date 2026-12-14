cmake_minimum_required(VERSION 3.20)

project(Todomari VERSION 0.1.0 LANGUAGES C)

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
# Tests (all labelled `unit`; no terminal, no network)
# ---------------------------------------------------------------------------
if(TODOMARI_BUILD_TESTS)
  enable_testing()

  # Each test file is one executable holding several named cases. Cases are
  # declared in the C file as `TEST(name)`; the lines are scanned here so every
  # case becomes its own CTest entry `<file>.<name>`. A case missing from the
  # table at the bottom of the file triggers an unused-function warning.
  function(todomari_add_test_file test_name)
    add_executable(${test_name} tests/${test_name}.c)
    target_link_libraries(${test_name} PRIVATE todomari)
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
      set_tests_properties(${test_name}.${case_name} PROPERTIES LABELS unit)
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
endif()

# ---------------------------------------------------------------------------
# Examples (tiny stdout demo; no TUI, no upstream)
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
endif()

# ---------------------------------------------------------------------------
# Install: static library + public headers (+ exported targets)
# ---------------------------------------------------------------------------
install(TARGETS todomari
  EXPORT TodomariTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT TodomariTargets
  NAMESPACE Todomari::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Todomari)
