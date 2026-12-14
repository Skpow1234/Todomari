/* Tiny self-written test helper (no external framework).

   A test file defines cases with TEST(name) { ... }, lists them in a table
   and ends with `TEST_MAIN(table)`. Run with no argument to run every case,
   or with a case name to run just that one (CMake registers one CTest entry
   per TEST(...) line). */
#ifndef TODOMARI_TEST_UTIL_H
#define TODOMARI_TEST_UTIL_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "todomari/todomari.h"

static int t_checks = 0;
static int t_failures = 0;

#define T_FAIL(...)                                                          \
    do {                                                                     \
        t_failures++;                                                        \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);                 \
        fprintf(stderr, __VA_ARGS__);                                        \
        fputc('\n', stderr);                                                 \
    } while (0)

#define CHECK(cond)                                                          \
    do {                                                                     \
        t_checks++;                                                          \
        if (!(cond)) {                                                       \
            T_FAIL("check failed: %s", #cond);                               \
        }                                                                    \
    } while (0)

#define CHECK_INT(actual, expected)                                          \
    do {                                                                     \
        long t_a_ = (long)(actual);                                          \
        long t_e_ = (long)(expected);                                        \
        t_checks++;                                                          \
        if (t_a_ != t_e_) {                                                  \
            T_FAIL("%s: got %ld, expected %ld", #actual, t_a_, t_e_);        \
        }                                                                    \
    } while (0)

/* Exact float equality (used for snaps and "unchanged" checks). */
#define CHECK_FEQ(actual, expected)                                          \
    do {                                                                     \
        double t_a_ = (double)(actual);                                      \
        double t_e_ = (double)(expected);                                    \
        t_checks++;                                                          \
        if (!(t_a_ == t_e_)) {                                               \
            T_FAIL("%s: got %.9g, expected exactly %.9g", #actual, t_a_,     \
                   t_e_);                                                    \
        }                                                                    \
    } while (0)

#define CHECK_NEAR(actual, expected, tol)                                    \
    do {                                                                     \
        double t_a_ = (double)(actual);                                      \
        double t_e_ = (double)(expected);                                    \
        double t_t_ = (double)(tol);                                         \
        t_checks++;                                                          \
        if (!(fabs(t_a_ - t_e_) <= t_t_)) {                                  \
            T_FAIL("%s: got %.9g, expected %.9g +/- %g", #actual, t_a_,      \
                   t_e_, t_t_);                                              \
        }                                                                    \
    } while (0)

/* Bit pattern of a float, for bit-exact comparisons (also distinguishes NaN). */
static inline uint32_t t_bits(float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    return u;
}

/* True if every field of the two springs is bit-identical. */
static inline int t_spring_same(const TodomariSpring *a, const TodomariSpring *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

static inline TodomariSpring t_make(float value, float target, float stiffness,
                                    float damping)
{
    TodomariSpring s;
    memset(&s, 0, sizeof s);
    s.value = value;
    s.target = target;
    s.velocity = 0.0f;
    s.stiffness = stiffness;
    s.damping = damping;
    return s;
}

/* FNV-1a over the bits of a float, to fingerprint whole trajectories. */
static inline uint64_t t_hash_float(uint64_t h, float f)
{
    uint32_t u = t_bits(f);
    int i;
    for (i = 0; i < 4; i++) {
        h ^= (uint64_t)((u >> (8 * i)) & 0xFFu);
        h *= 1099511628211ULL;
    }
    return h;
}

typedef struct {
    const char *name;
    void (*fn)(void);
} TCase;

#define TEST(name) static void test_##name(void)
#define T_CASE(name) { #name, test_##name }

static inline int t_run(const TCase *cases, size_t n, int argc, char **argv)
{
    size_t i;
    int ran = 0;
    for (i = 0; i < n; i++) {
        int before;
        if (argc > 1 && strcmp(argv[1], cases[i].name) != 0) {
            continue;
        }
        before = t_failures;
        cases[i].fn();
        ran++;
        printf("case %s: %s\n", cases[i].name, t_failures == before ? "ok" : "FAILED");
    }
    if (ran == 0) {
        fprintf(stderr, "no such case: %s\n", argc > 1 ? argv[1] : "(none)");
        return 2;
    }
    if (t_failures != 0) {
        fprintf(stderr, "%d of %d checks FAILED\n", t_failures, t_checks);
        return 1;
    }
    printf("%d case(s), %d checks passed\n", ran, t_checks);
    return 0;
}

#define TEST_MAIN(table)                                                     \
    int main(int argc, char **argv)                                          \
    {                                                                        \
        return t_run(table, sizeof(table) / sizeof((table)[0]), argc, argv); \
    }

#endif /* TODOMARI_TEST_UTIL_H */
