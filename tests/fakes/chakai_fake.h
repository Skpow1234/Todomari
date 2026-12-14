/*
 * chakai_fake - a tiny scripted stand-in for Chakai's runtime TICK behavior, for the
 * glue unit tests (only built with TODOMARI_WITH_CHAKAI=ON).
 *
 * It replaces only what chakai_run does with commands and time: it executes the
 * ChakaiCmd values an update returned (tick arm / replace / cancel, batch in order,
 * quit), keeps the table of pending ticks (limit CHAKAI_MAX_TICKS, like the real one),
 * and delivers due ticks in deadline order on a VIRTUAL clock, so no test sleeps.
 * The types and constants (ChakaiMsg, ChakaiCmd, CHAKAI_MAX_TICKS, ...) are the real
 * ones from the fetched <chakai/chakai.h>; the fake never redefines them.
 *
 * Not modelled: key / resize delivery, the "never two ticks back to back" rule, the
 * frame buffer and the terminal.
 */
#ifndef TODOMARI_TEST_CHAKAI_FAKE_H
#define TODOMARI_TEST_CHAKAI_FAKE_H

#include <chakai/chakai.h>

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int id;
    int64_t deadline;
    unsigned seq;
} CfSlot;

typedef struct {
    int64_t now_ms;                 /* virtual monotonic clock */
    CfSlot slot[CHAKAI_MAX_TICKS];  /* pending ticks */
    int count;                      /* pending ticks */
    unsigned next_seq;
    int error;                      /* sticky: CHAKAI_ERR_FULL once the table overflowed */
    int quit;                       /* a quit command was executed */
    unsigned armed;                 /* tick commands executed (arm or replace) */
    unsigned cancelled;             /* tick-cancel commands that dropped a pending tick */
    unsigned delivered;             /* tick messages delivered */
    int max_pending;                /* high-water mark of count */
} CfRuntime;

void cf_init(CfRuntime *rt, int64_t start_ms);

/* Message builders (all other fields zero, like the real runtime). */
ChakaiMsg cf_tick_msg(int id);
ChakaiMsg cf_key_msg(KuchiKey key, unsigned mods);
ChakaiMsg cf_resize_msg(int cols, int rows);

/* Execute a command the way the runtime does after update returns (deadline = now + after_ms).
 * Returns CHAKAI_OK or CHAKAI_ERR_FULL (also stored in rt->error). */
int cf_exec(CfRuntime *rt, const ChakaiCmd *cmd);

/* Advance the virtual clock by `ms` (>= 0) without delivering anything. */
void cf_advance(CfRuntime *rt, int64_t ms);

/* Deliver the earliest pending tick: moves the virtual clock to its deadline if that
 * is in the future, removes it and fills *msg. Returns 1, or 0 if nothing is pending. */
int cf_next_tick(CfRuntime *rt, ChakaiMsg *msg);

/* 1 if a tick with this id is pending. */
int cf_is_pending(const CfRuntime *rt, int id);

/* Deadline of the pending tick `id` minus now (can be <= 0); -1 if not pending. */
int64_t cf_time_left(const CfRuntime *rt, int id);

/* The app's update callback as seen by cf_run (now_ms = the virtual clock at delivery). */
typedef void (*CfUpdateFn)(void *ctx, const ChakaiMsg *msg, int64_t now_ms, ChakaiCmd *out_cmd);

/* Run the loop: deliver the next tick, call update, execute the returned command,
 * until no tick is pending, a quit command ran, an error happened or `max_ticks` ticks
 * were delivered. Returns the number of ticks delivered by this call. */
unsigned cf_run(CfRuntime *rt, CfUpdateFn update, void *ctx, unsigned max_ticks);

#endif /* TODOMARI_TEST_CHAKAI_FAKE_H */
