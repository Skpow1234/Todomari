/* Feature: version macros stay in sync with project(Todomari VERSION ...). */
#include "test_util.h"

/* Same header twice: the include guard must make this a no-op. */
#include "todomari/todomari.h"

#ifndef TODOMARI_EXPECTED_VERSION_MAJOR
#error "CMake must define TODOMARI_EXPECTED_VERSION_MAJOR/MINOR/PATCH for this test"
#endif

/* Usable in the preprocessor (they must be plain integer literals). */
#if TODOMARI_VERSION_MAJOR < 0 || TODOMARI_VERSION_MINOR < 0 || TODOMARI_VERSION_PATCH < 0
#error "negative version component"
#endif

TEST(major_matches_cmake)
{
    CHECK_INT(TODOMARI_VERSION_MAJOR, TODOMARI_EXPECTED_VERSION_MAJOR);
}

TEST(minor_matches_cmake)
{
    CHECK_INT(TODOMARI_VERSION_MINOR, TODOMARI_EXPECTED_VERSION_MINOR);
}

TEST(patch_matches_cmake)
{
    CHECK_INT(TODOMARI_VERSION_PATCH, TODOMARI_EXPECTED_VERSION_PATCH);
}

TEST(components_are_sane)
{
    CHECK(TODOMARI_VERSION_MAJOR >= 0 && TODOMARI_VERSION_MAJOR < 1000);
    CHECK(TODOMARI_VERSION_MINOR >= 0 && TODOMARI_VERSION_MINOR < 1000);
    CHECK(TODOMARI_VERSION_PATCH >= 0 && TODOMARI_VERSION_PATCH < 1000);
}

TEST(usable_as_constant_expression)
{
    enum { packed = TODOMARI_VERSION_MAJOR * 10000 + TODOMARI_VERSION_MINOR * 100 + TODOMARI_VERSION_PATCH };
    CHECK_INT(packed, TODOMARI_EXPECTED_VERSION_MAJOR * 10000 +
                          TODOMARI_EXPECTED_VERSION_MINOR * 100 +
                          TODOMARI_EXPECTED_VERSION_PATCH);
}

static const TCase cases[] = {
    T_CASE(major_matches_cmake),
    T_CASE(minor_matches_cmake),
    T_CASE(patch_matches_cmake),
    T_CASE(components_are_sane),
    T_CASE(usable_as_constant_expression),
};
TEST_MAIN(cases)
