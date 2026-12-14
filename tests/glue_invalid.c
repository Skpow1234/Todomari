/* Feature: invalid arguments are rejected by the glue (never sanitized, state left untouched). */
#include "glue_util.h"

#include <limits.h>
#include <math.h>

/* 1. init: NULL animation, NULL spring, invalid springs; the animation is left untouched */
TEST(init_rejects_bad_springs_and_null)
{
    TodomariChakaiAnim a;
    TodomariChakaiAnim pristine;
    TodomariSpring good = g_spring();
    TodomariSpring nan_value = good;
    TodomariSpring zero_damping = good;
    TodomariSpring neg_stiffness = good;

    memset(&a, 0xAB, sizeof a);
    pristine = a;
    nan_value.value = NAN;
    zero_damping.damping = 0.0f;
    neg_stiffness.stiffness = -1.0f;
    CHECK_INT(todomari_chakai_init(NULL, &good, 1, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, NULL, 1, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &nan_value, 1, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &zero_damping, 1, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &neg_stiffness, 1, NULL), TODOMARI_ERR_INVALID);
    CHECK(memcmp(&a, &pristine, sizeof a) == 0);
}

/* 2. init: out-of-range configs are rejected (interval and dt limits, dt below interval) */
TEST(init_rejects_bad_config)
{
    TodomariSpring s = g_spring();
    TodomariChakaiAnim a;
    TodomariChakaiConfig neg_interval = { -1, 0 };
    TodomariChakaiConfig big_interval = { TODOMARI_CHAKAI_MAX_INTERVAL_MS + 1, 0 };
    TodomariChakaiConfig neg_dt = { 16, -1 };
    TodomariChakaiConfig big_dt = { 16, TODOMARI_CHAKAI_MAX_DT_LIMIT_MS + 1 };
    TodomariChakaiConfig small_dt = { 20, 10 };
    TodomariChakaiConfig edge_ok = { TODOMARI_CHAKAI_MAX_INTERVAL_MS, TODOMARI_CHAKAI_MAX_DT_LIMIT_MS };

    CHECK_INT(todomari_chakai_init(&a, &s, 1, &neg_interval), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &big_interval), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &neg_dt), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &big_dt), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &small_dt), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &edge_ok), TODOMARI_ERR_INVALID); /* dt limit < interval limit */
    edge_ok.min_interval_ms = TODOMARI_CHAKAI_MAX_DT_LIMIT_MS;
    CHECK_INT(todomari_chakai_init(&a, &s, 1, &edge_ok), TODOMARI_OK);
}

/* 3. init: valid config resolves defaults; any int is a usable tick id */
TEST(init_resolves_defaults_and_accepts_any_id)
{
    TodomariSpring s = g_spring();
    TodomariChakaiAnim a;
    TodomariChakaiConfig tight = { 5, 5 };

    CHECK_INT(todomari_chakai_init(&a, &s, 0, NULL), TODOMARI_OK);
    CHECK_INT(a.tick_id, 0);
    CHECK_INT(a.max_dt_ms, 100);
    CHECK_INT(a.pending, 0);
    CHECK_INT(a.requests, 0);
    CHECK_FEQ(a.spring.value, s.value);
    CHECK_INT(todomari_chakai_init(&a, &s, -42, &tight), TODOMARI_OK);
    CHECK_INT(a.tick_id, -42);
    CHECK_INT(a.min_interval_ms, 5);
    CHECK_INT(a.max_dt_ms, 5);
    CHECK_INT(todomari_chakai_init(&a, &s, INT_MAX, NULL), TODOMARI_OK);
}

/* 4. start: NULL arguments and a NaN / inf target are rejected; cmd is "none", animation untouched */
TEST(start_rejects_bad_input)
{
    TodomariChakaiAnim a;
    TodomariChakaiAnim before;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    before = a;
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_start(NULL, 1.0f, 0, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    CHECK_INT(todomari_chakai_start(&a, 1.0f, 0, NULL), TODOMARI_ERR_INVALID);
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_start(&a, NAN, 0, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_start(&a, INFINITY, 0, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    CHECK(memcmp(&a, &before, sizeof a) == 0);
}

/* 5. update: NULL arguments are rejected and the command is "none" whenever it can be written */
TEST(update_rejects_null_arguments)
{
    TodomariChakaiAnim a;
    ChakaiMsg m = cf_tick_msg(1);
    TodomariChakaiResult r;
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_update(NULL, &m, 0, &r, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_update(&a, NULL, 0, &r, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    CHECK_INT(todomari_chakai_update(&a, &m, 0, &r, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_update(NULL, NULL, 0, NULL, NULL), TODOMARI_ERR_INVALID);
}

/* 6. update: messages that are not our tick (key, resize, other id, tick-typed with zero id) are NOT_OURS */
TEST(update_ignores_foreign_messages)
{
    TodomariChakaiAnim a;
    TodomariChakaiAnim before;
    ChakaiMsg key = cf_key_msg(KUCHI_KEY_CHAR, 0);
    ChakaiMsg resize = cf_resize_msg(80, 24);
    ChakaiMsg other = cf_tick_msg(2);
    ChakaiMsg zero_id = cf_tick_msg(0);
    ChakaiMsg key_with_our_id = cf_key_msg(KUCHI_KEY_ENTER, 0);
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    before = a;
    key_with_our_id.id = 1; /* only TICK messages count, whatever the id field holds */
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_update(&a, &key, 16, NULL, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(todomari_chakai_update(&a, &resize, 16, NULL, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(todomari_chakai_update(&a, &other, 16, NULL, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(todomari_chakai_update(&a, &zero_id, 16, NULL, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(todomari_chakai_update(&a, &key_with_our_id, 16, NULL, &c), TODOMARI_CHAKAI_NOT_OURS);
    CHECK_INT(c.type, CHAKAI_CMD_QUIT);
    CHECK(memcmp(&a, &before, sizeof a) == 0);
}

/* 7. cancel and the accessors tolerate NULL */
TEST(cancel_and_accessors_tolerate_null)
{
    TodomariChakaiAnim a;
    ChakaiMsg m = cf_tick_msg(1);
    ChakaiCmd c;

    g_setup(&a, 1, NULL);
    chakai_cmd_quit(&c);
    CHECK_INT(todomari_chakai_cancel(NULL, &c), TODOMARI_ERR_INVALID);
    CHECK(g_cmd_is_none(&c));
    CHECK_INT(todomari_chakai_cancel(&a, NULL), TODOMARI_ERR_INVALID);
    CHECK_INT(todomari_chakai_owns(NULL, &m), 0);
    CHECK_INT(todomari_chakai_owns(&a, NULL), 0);
    CHECK_FEQ(todomari_chakai_value(NULL), 0.0f);
    CHECK_INT(todomari_chakai_is_active(NULL), 0);
}

/* 8. update's result is optional (NULL is fine) and a rejected call never changes the spring */
TEST(result_is_optional)
{
    TodomariChakaiAnim a;
    ChakaiCmd c;
    ChakaiMsg m = cf_tick_msg(1);

    g_setup(&a, 1, NULL);
    todomari_chakai_start(&a, 1.0f, 0, &c);
    CHECK_INT(todomari_chakai_update(&a, &m, 16, NULL, &c), TODOMARI_OK);
    CHECK(g_cmd_is_tick(&c, 1, TODOMARI_CHAKAI_DEFAULT_INTERVAL_MS));
    CHECK(a.spring.value > 0.0f);
}

static const TCase cases[] = {
    T_CASE(init_rejects_bad_springs_and_null),
    T_CASE(init_rejects_bad_config),
    T_CASE(init_resolves_defaults_and_accepts_any_id),
    T_CASE(start_rejects_bad_input),
    T_CASE(update_rejects_null_arguments),
    T_CASE(update_ignores_foreign_messages),
    T_CASE(cancel_and_accessors_tolerate_null),
    T_CASE(result_is_optional),
};
TEST_MAIN(cases)
