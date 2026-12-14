/* Feature: determinism. Same state + same dt sequence => bit-identical results.
   (Same binary/platform; cross-platform bit-equality is NOT promised, see
   docs/contract.md.) */
#include "test_util.h"

#define DT60 (1.0f / 60.0f)

/* A fixed, irregular dt pattern (no randomness). */
static const float k_dts[8] = { 0.016f, 0.017f, 0.0f, 0.033f, 0.008f, 0.1f, 0.001f, 0.016f };

static uint64_t run_trajectory(TodomariSpring s, int steps)
{
    uint64_t h = 1469598103934665603ULL;
    int i;
    for (i = 0; i < steps; i++) {
        TodomariStep r = todomari_spring_step(&s, k_dts[i % 8]);
        h = t_hash_float(h, r.value);
        h = t_hash_float(h, s.velocity);
        h = t_hash_float(h, (float)r.settled);
    }
    return h;
}

/* 1. two springs with the same state and the same fixed-dt sequence stay bit-identical */
TEST(same_sequence_identical)
{
    TodomariSpring a = t_make(0.0f, 1.0f, 120.0f, 9.0f);
    TodomariSpring b = a;
    int i;
    for (i = 0; i < 500; i++) {
        TodomariStep ra = todomari_spring_step(&a, DT60);
        TodomariStep rb = todomari_spring_step(&b, DT60);
        CHECK_INT(t_bits(ra.value) == t_bits(rb.value), 1);
        CHECK_INT(ra.settled == rb.settled, 1);
    }
    CHECK(t_spring_same(&a, &b));
}

/* 2. a whole trajectory fingerprint is identical across repeated runs */
TEST(repeated_runs_same_hash)
{
    TodomariSpring s = t_make(-2.0f, 3.0f, 90.0f, 7.0f);
    uint64_t h1 = run_trajectory(s, 300);
    uint64_t h2 = run_trajectory(s, 300);
    uint64_t h3 = run_trajectory(s, 300);
    /* printed so two process runs can be diffed (same platform only) */
    printf("trajectory hash %016llx\n", (unsigned long long)h1);
    CHECK(h1 == h2);
    CHECK(h2 == h3);
}

/* 3. no hidden global state: interleaving other springs does not change a trajectory */
TEST(no_shared_state_between_springs)
{
    TodomariSpring solo = t_make(0.0f, 1.0f, 100.0f, 6.0f);
    TodomariSpring a = solo;
    TodomariSpring other = t_make(50.0f, -9.0f, 300.0f, 30.0f);
    int i;
    for (i = 0; i < 200; i++) {
        todomari_spring_step(&solo, k_dts[i % 8]);
    }
    for (i = 0; i < 200; i++) {
        todomari_spring_step(&other, 0.02f);
        todomari_spring_step(&a, k_dts[i % 8]);
        todomari_spring_set_target(&other, (float)i);
    }
    CHECK(t_spring_same(&solo, &a));
}

/* 4. a copy of the state replays identically (state is fully in the struct) */
TEST(copied_state_replays_identically)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 6.0f);
    TodomariSpring copy;
    int i;
    for (i = 0; i < 40; i++) {
        todomari_spring_step(&s, DT60);
    }
    copy = s;
    for (i = 0; i < 100; i++) {
        todomari_spring_step(&s, k_dts[i % 8]);
        todomari_spring_step(&copy, k_dts[i % 8]);
    }
    CHECK(t_spring_same(&s, &copy));
}

/* 5. irregular but fixed dt sequence is reproducible, and differs from a different sequence */
TEST(irregular_sequence_reproducible_and_sensitive)
{
    TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 6.0f);
    TodomariSpring a = s;
    TodomariSpring b = s;
    int i;
    for (i = 0; i < 64; i++) {
        todomari_spring_step(&a, k_dts[i % 8]);
        todomari_spring_step(&b, k_dts[i % 8]);
    }
    CHECK(t_spring_same(&a, &b));
    todomari_spring_step(&b, 0.0001f);
    CHECK(!t_spring_same(&a, &b)); /* the hash/compare is actually sensitive */
}

/* 6. read-only helpers and rejected calls do not perturb a trajectory */
TEST(queries_and_rejects_do_not_perturb)
{
    TodomariSpring a = t_make(0.0f, 1.0f, 100.0f, 6.0f);
    TodomariSpring b = a;
    int i;
    for (i = 0; i < 100; i++) {
        todomari_spring_step(&a, DT60);
        (void)todomari_spring_is_valid(&b);
        todomari_spring_step(&b, NAN);
        todomari_spring_step(&b, -1.0f);
        todomari_spring_set_target(&b, INFINITY);
        todomari_spring_step(&b, DT60);
    }
    CHECK(t_spring_same(&a, &b));
}

/* 7. settle time (in steps) is reproducible for fixed dt */
TEST(settle_step_count_reproducible)
{
    int counts[3];
    int run;
    for (run = 0; run < 3; run++) {
        TodomariSpring s = t_make(0.0f, 1.0f, 100.0f, 20.0f);
        int n = 0;
        while (!todomari_spring_step(&s, DT60).settled && n < 1000) {
            n++;
        }
        counts[run] = n;
    }
    CHECK(counts[0] > 0 && counts[0] < 1000);
    CHECK_INT(counts[0], counts[1]);
    CHECK_INT(counts[1], counts[2]);
}

static const TCase cases[] = {
    T_CASE(same_sequence_identical),
    T_CASE(repeated_runs_same_hash),
    T_CASE(no_shared_state_between_springs),
    T_CASE(copied_state_replays_identically),
    T_CASE(irregular_sequence_reproducible_and_sensitive),
    T_CASE(queries_and_rejects_do_not_perturb),
    T_CASE(settle_step_count_reproducible),
};
TEST_MAIN(cases)
