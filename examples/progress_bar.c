/*
 * progress_bar - the Todomari M1 demo: spring-driven progress bars in a Chakai program.
 *
 *   Enter or Space   animate all three bars to 100%, the next press back to 0%
 *   q, Esc, Ctrl+C   quit (the terminal is restored)
 *
 *   --fps N          cap the animation at N frames per second (1..1000, default 60)
 *   --exit-on-settle quit by itself as soon as every bar has settled
 *
 * Each bar is one TodomariChakaiAnim (one spring, one Chakai tick id). A tick is
 * requested only while a spring is still moving, so once all bars have settled the
 * program asks for no ticks and Chakai blocks in poll: no redraws, no CPU use,
 * until the next key press.
 *
 * Deviation from the milestone text ("progress bar demo using Ishidatami + Todomari"):
 * Ishidatami has no progress widget and the Todomari core must not depend on it, so
 * the bars are drawn right here with Chakai view helpers and plain ASCII ('#' / '-',
 * so the bar is readable without color). See docs/contract.md (Decisions, M1).
 *
 * Chakai v0.2.0 has no initial command from init() and tick messages carry no
 * timestamp, so the first animation starts on a key press and this program reads a
 * monotonic clock itself (now_ms) to feed the glue.
 *
 * The model is a plain struct; update is its only mutator and view only reads it.
 * Every line ends with ESC[K and the frame with ESC[J, because Kuchi writes the frame
 * verbatim.
 */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include <chakai/chakai.h>

#include "todomari/chakai.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

#define BARS 3
#define BAR_WIDTH 40
#define FIRST_TICK_ID 100

typedef struct {
    const char *label;
    TodomariSpring spring;
} BarDef;

/* value, target, velocity, stiffness, damping: critically damped, bouncy, soft. */
static const BarDef BAR_DEFS[BARS] = {
    {"stiff ", {0.0f, 0.0f, 0.0f, 300.0f, 34.6f}},
    {"bouncy", {0.0f, 0.0f, 0.0f, 120.0f, 7.0f}},
    {"soft  ", {0.0f, 0.0f, 0.0f, 40.0f, 12.0f}},
};

typedef struct {
    TodomariChakaiAnim anim[BARS];
    unsigned ticks;       /* tick messages handled by the glue */
    unsigned runs;        /* animations started with a key press */
    int exit_on_settle;
} Demo;

static int64_t now_ms(void)
{
#if defined(_WIN32)
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
#endif
}

static int any_active(const Demo *d)
{
    int i;

    for (i = 0; i < BARS; i++) {
        if (todomari_chakai_is_active(&d->anim[i])) {
            return 1;
        }
    }
    return 0;
}

static int is_char(const ChakaiMsg *msg, uint32_t cp)
{
    return msg->key == KUCHI_KEY_CHAR && msg->mods == 0 && msg->codepoint == cp;
}

static void demo_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd)
{
    Demo *d = (Demo *)model;
    const int64_t now = now_ms();
    int i;

    if (msg->type == CHAKAI_MSG_TICK) {
        for (i = 0; i < BARS; i++) {
            int rc = todomari_chakai_update(&d->anim[i], msg, now, NULL, out_cmd);

            if (rc == TODOMARI_OK) {
                d->ticks++;
                break; /* the glue wrote the next tick request, or "none" once settled */
            }
        }
        if (d->exit_on_settle && d->runs > 0 && !any_active(d)) {
            chakai_cmd_quit(out_cmd);
        }
        return;
    }
    if (msg->type != CHAKAI_MSG_KEY) {
        return; /* a resize only needs a redraw, which the runtime does */
    }
    if (msg->key == KUCHI_KEY_ESC || is_char(msg, 'q') ||
        (msg->key == KUCHI_KEY_CHAR && (msg->mods & KUCHI_MOD_CTRL) && msg->codepoint == 'c')) {
        chakai_cmd_quit(out_cmd);
    } else if (msg->key == KUCHI_KEY_ENTER || is_char(msg, ' ')) {
        const float target = (d->runs % 2 == 0) ? 1.0f : 0.0f;
        ChakaiCmd cmds[BARS];

        for (i = 0; i < BARS; i++) {
            todomari_chakai_start(&d->anim[i], target, now, &cmds[i]);
        }
        /* Start all bars with one batch (BARS <= CHAKAI_CMD_BATCH_MAX). A bar that is
           already moving returns "none": its tick chain just continues. */
        chakai_cmd_batch(out_cmd, cmds, BARS);
        d->runs++;
    }
}

static void put_styled(ChakaiView *out, const char *text, IrodoriStyle style)
{
    chakai_view_append_styled(out, text, style);
    chakai_view_puts(out, "\x1b[K\r\n");
}

static void demo_view(const void *model, ChakaiView *out)
{
    const Demo *d = (const Demo *)model;
    const IrodoriStyle plain = irodori_style_plain();
    const IrodoriStyle bold = irodori_style_with_attrs(plain, IRODORI_ATTR_BOLD);
    const IrodoriStyle dim = irodori_style_with_attrs(plain, IRODORI_ATTR_DIM);
    char line[160];
    int i;

    snprintf(line, sizeof line, "Todomari %d.%d.%d - spring progress bars (Chakai %d.%d.%d)",
             TODOMARI_VERSION_MAJOR, TODOMARI_VERSION_MINOR, TODOMARI_VERSION_PATCH,
             CHAKAI_VERSION_MAJOR, CHAKAI_VERSION_MINOR, CHAKAI_VERSION_PATCH);
    put_styled(out, line, bold);
    put_styled(out, "", plain);
    for (i = 0; i < BARS; i++) {
        float v = todomari_chakai_value(&d->anim[i]);
        char bar[BAR_WIDTH + 1];
        int filled;
        int pct;
        int k;

        if (v < 0.0f) {
            v = 0.0f; /* a bouncy spring can overshoot: draw it clamped */
        }
        if (v > 1.0f) {
            v = 1.0f;
        }
        filled = (int)(v * (float)BAR_WIDTH + 0.5f);
        pct = (int)(v * 100.0f + 0.5f);
        for (k = 0; k < BAR_WIDTH; k++) {
            bar[k] = k < filled ? '#' : '-';
        }
        bar[BAR_WIDTH] = '\0';
        snprintf(line, sizeof line, "%s [%s] %3d%%", BAR_DEFS[i].label, bar, pct);
        put_styled(out, line, plain);
    }
    put_styled(out, "", plain);
    if (d->runs == 0) {
        put_styled(out, "status: ready", plain);
    } else if (any_active(d)) {
        put_styled(out, "status: animating", plain);
    } else {
        put_styled(out, "status: settled", plain);
    }
    put_styled(out, "", plain);
    chakai_view_append_styled(out, "Enter / Space animate, q / Esc / Ctrl+C quit", dim);
    chakai_view_puts(out, "\x1b[K\x1b[J");
}

static int usage(const char *prog)
{
    fprintf(stderr, "usage: %s [--fps N] [--exit-on-settle]   (N = 1..1000)\n", prog);
    return 2;
}

int main(int argc, char **argv)
{
    Demo demo;
    TodomariChakaiConfig cfg = {0, 0};
    ChakaiProgram prog;
    int fps = 60;
    int rc;
    int i;

    memset(&demo, 0, sizeof demo);
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--exit-on-settle") == 0) {
            demo.exit_on_settle = 1;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            char *end = NULL;
            long v = strtol(argv[++i], &end, 10);

            if (end == argv[i] || *end != '\0' || v < 1 || v > 1000) {
                return usage(argv[0]);
            }
            fps = (int)v;
        } else {
            return usage(argv[0]);
        }
    }
    cfg.min_interval_ms = todomari_chakai_interval_for_fps(fps);
    for (i = 0; i < BARS; i++) {
        if (todomari_chakai_init(&demo.anim[i], &BAR_DEFS[i].spring, FIRST_TICK_ID + i, &cfg) !=
            TODOMARI_OK) {
            fprintf(stderr, "progress_bar: invalid animation setup\n");
            return 2;
        }
    }

    memset(&prog, 0, sizeof prog);
    prog.model = &demo;
    prog.update = demo_update;
    prog.view = demo_view;
    rc = chakai_run(&prog, NULL);
    if (rc != CHAKAI_OK) {
        fprintf(stderr, "progress_bar: %s (is this an interactive terminal?)\n", chakai_strerror(rc));
        return 1;
    }
    printf("progress_bar: ticks=%u runs=%u settled=%d\n", demo.ticks, demo.runs,
           demo.runs > 0 && !any_active(&demo));
    return 0;
}
