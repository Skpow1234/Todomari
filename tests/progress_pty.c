/*
 * Integration test (label: integration, Linux): runs examples/progress_bar inside a
 * pseudo-terminal that this test creates, starts the spring animation with a key press
 * and checks that it settles, that the program then stops requesting ticks (no output
 * and no CPU use while idle), that it can be started again, and that it exits cleanly.
 *
 * Every step waits (bounded) for specific output before the next input is sent. The only
 * time-based checks are the idle windows after "settled", where the expected behavior IS
 * "nothing happens": zero bytes of output and (almost) no CPU time.
 *
 * usage: progress_pty <path-to-progress_bar> <scenario>
 *   scenarios: settle_then_idle, retarget_twice, exit_on_settle, quit_during_animation,
 *              fps_cap, bad_args, not_a_tty
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define EXPECT_TIMEOUT_MS 8000
#define IDLE_WINDOW_MS 800
#define MAX_IDLE_CPU_TICKS 2 /* of sysconf(_SC_CLK_TCK), normally 100 per second */
#define ALT_ENTER "\x1b[?1049h"
#define ALT_LEAVE "\x1b[?1049l"
#define FRAME_END "\x1b[K\x1b[J"
#define DASH40 "----------------------------------------"
#define HASH40 "########################################"

static int g_failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            g_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

typedef struct {
    int            master;
    int            slave; /* kept open by the parent: stable termios view, no EIO */
    pid_t          pid;
    unsigned char  buf[1 << 20];
    size_t         len;
    size_t         mark; /* expectations match after this offset, in order */
    struct termios orig;
    int            reaped;
    int            status;
} Session;

static Session S;
static const char *g_demo;

static int64_t now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void dump_tail(void)
{
    size_t i = S.len > 600 ? S.len - 600 : 0;

    fprintf(stderr, "  last output bytes: ");
    for (; i < S.len; i++) {
        unsigned char c = S.buf[i];

        if (c >= 0x20 && c < 0x7F) {
            fputc(c, stderr);
        } else {
            fprintf(stderr, "\\x%02x", c);
        }
    }
    fputc('\n', stderr);
}

/* extra: NULL-terminated argument list for the demo (may be NULL). */
static int start(int cols, int rows, char *const *extra)
{
    struct winsize ws;
    char *argv[8];
    int n = 0;

    argv[n++] = (char *)g_demo;
    while (extra != NULL && *extra != NULL && n < 6) {
        argv[n++] = *extra++;
    }
    argv[n] = NULL;

    memset(&S, 0, sizeof S);
    memset(&ws, 0, sizeof ws);
    ws.ws_col = (unsigned short)cols;
    ws.ws_row = (unsigned short)rows;
    if (openpty(&S.master, &S.slave, NULL, NULL, &ws) != 0) {
        perror("openpty");
        return -1;
    }
    if (tcgetattr(S.slave, &S.orig) != 0) {
        perror("tcgetattr");
        return -1;
    }
    S.pid = fork();
    if (S.pid < 0) {
        perror("fork");
        return -1;
    }
    if (S.pid == 0) {
        struct rlimit nocore = {0, 0};
        sigset_t none;

        close(S.master);
        setsid();
        if (ioctl(S.slave, TIOCSCTTY, 0) != 0) {
            _exit(125);
        }
        dup2(S.slave, 0);
        dup2(S.slave, 1);
        dup2(S.slave, 2);
        if (S.slave > 2) {
            close(S.slave);
        }
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        setrlimit(RLIMIT_CORE, &nocore);
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        unsetenv("NO_COLOR");
        execv(g_demo, argv);
        _exit(127);
    }
    return 0;
}

static void pump(int ms)
{
    struct pollfd p;

    p.fd = S.master;
    p.events = POLLIN;
    p.revents = 0;
    if (poll(&p, 1, ms) > 0 && (p.revents & POLLIN) && S.len < sizeof S.buf) {
        ssize_t n = read(S.master, S.buf + S.len, sizeof S.buf - S.len);

        if (n > 0) {
            S.len += (size_t)n;
        }
    }
}

static int find_from(const char *needle, size_t from, size_t *pos)
{
    size_t nl = strlen(needle);
    size_t i;

    if (S.len < nl) {
        return 0;
    }
    for (i = from; i + nl <= S.len; i++) {
        if (memcmp(S.buf + i, needle, nl) == 0) {
            *pos = i;
            return 1;
        }
    }
    return 0;
}

/* Wait (bounded) until `needle` shows up after the previous match. */
static int expect(const char *needle)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;
    size_t pos;

    for (;;) {
        if (find_from(needle, S.mark, &pos)) {
            S.mark = pos + strlen(needle);
            return 1;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  timed out waiting for output: \"%s\"\n", needle);
            dump_tail();
            return 0;
        }
        pump(50);
    }
}

/* True if `needle` occurs in the output between offsets [from, to). */
static int seen_between(const char *needle, size_t from, size_t to)
{
    size_t nl = strlen(needle);
    size_t i;

    for (i = from; i + nl <= to && i + nl <= S.len; i++) {
        if (memcmp(S.buf + i, needle, nl) == 0) {
            return 1;
        }
    }
    return 0;
}

static void send_keys(const char *s)
{
    size_t n = strlen(s);

    if (write(S.master, s, n) != (ssize_t)n) {
        perror("write master");
    }
}

static int wait_exit(void)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;

    while (!S.reaped) {
        pid_t r = waitpid(S.pid, &S.status, WNOHANG);

        if (r == S.pid) {
            S.reaped = 1;
            break;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  child did not exit; killing it\n");
            kill(S.pid, SIGKILL);
            waitpid(S.pid, &S.status, 0);
            S.reaped = 1;
            return 0;
        }
        pump(20);
    }
    while (S.len < sizeof S.buf) { /* collect output written just before exit */
        size_t before = S.len;

        pump(0);
        if (S.len == before) {
            break;
        }
    }
    return 1;
}

static void finish_session(void)
{
    if (!S.reaped && S.pid > 0) {
        kill(S.pid, SIGKILL);
        waitpid(S.pid, &S.status, 0);
        S.reaped = 1;
    }
    close(S.master);
    close(S.slave);
}

static int termios_restored(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return now.c_iflag == S.orig.c_iflag && now.c_oflag == S.orig.c_oflag &&
           now.c_cflag == S.orig.c_cflag && now.c_lflag == S.orig.c_lflag &&
           memcmp(now.c_cc, S.orig.c_cc, sizeof now.c_cc) == 0;
}

static void check_clean_exit(void)
{
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == 0);
    CHECK(termios_restored());
}

/* utime + stime of the child in clock ticks, or -1 if unreadable. */
static long cpu_ticks(pid_t pid)
{
    char path[64];
    char line[1024];
    FILE *f;
    char *p;
    unsigned long ut = 0;
    unsigned long st = 0;

    snprintf(path, sizeof path, "/proc/%ld/stat", (long)pid);
    f = fopen(path, "r");
    if (f == NULL) {
        return -1;
    }
    if (fgets(line, sizeof line, f) == NULL) {
        fclose(f);
        return -1;
    }
    fclose(f);
    p = strrchr(line, ')'); /* the command name may contain spaces */
    if (p == NULL || sscanf(p + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &ut, &st) != 2) {
        return -1;
    }
    return (long)(ut + st);
}

/* After a "settled" frame: wait for the end of that frame, then require a silent window:
 * no new output bytes and (almost) no CPU time. Without tick requests Chakai blocks in poll. */
static void check_idle_after_settle(void)
{
    size_t len_before;
    long cpu_before;
    long cpu_after;

    CHECK(expect("Ctrl+C quit"));
    CHECK(expect(FRAME_END));
    len_before = S.len;
    cpu_before = cpu_ticks(S.pid);
    {
        const int64_t end = now_ms() + IDLE_WINDOW_MS;

        while (now_ms() < end) {
            pump(50); /* collects anything the program would write */
        }
    }
    cpu_after = cpu_ticks(S.pid);
    if (S.len != len_before) {
        fprintf(stderr, "  %zu bytes of output while idle after settle\n", S.len - len_before);
        dump_tail();
    }
    CHECK(S.len == len_before);
    CHECK(cpu_before >= 0 && cpu_after >= 0);
    if (cpu_before >= 0 && cpu_after >= 0) {
        if (cpu_after - cpu_before > MAX_IDLE_CPU_TICKS) {
            fprintf(stderr, "  idle CPU: %ld ticks in %d ms\n", cpu_after - cpu_before, IDLE_WINDOW_MS);
        }
        CHECK(cpu_after - cpu_before <= MAX_IDLE_CPU_TICKS);
    }
}

static int start_and_wait_first_frame(char *const *extra)
{
    if (start(80, 24, extra) != 0) {
        return 0;
    }
    if (!expect(ALT_ENTER) || !expect("status: ready")) {
        return 0;
    }
    return 1;
}

/* The program prints "progress_bar: ticks=N runs=R settled=S" on the main screen when it exits. */
static int parse_summary(unsigned *ticks, unsigned *runs, int *settled)
{
    size_t pos;

    if (!find_from("progress_bar: ticks=", 0, &pos)) {
        return 0;
    }
    return sscanf((const char *)S.buf + pos, "progress_bar: ticks=%u runs=%u settled=%d", ticks, runs,
                  settled) == 3;
}

static void scenario_settle_then_idle(void)
{
    unsigned ticks = 0;
    unsigned runs = 0;
    int settled = -1;
    size_t from;

    if (!start_and_wait_first_frame(NULL)) {
        CHECK(0);
        finish_session();
        return;
    }
    from = S.len;
    send_keys("\r");
    CHECK(expect("status: animating"));
    CHECK(expect("status: settled"));
    CHECK(seen_between("[" HASH40 "] 100%", from, S.len));
    check_idle_after_settle();
    send_keys("q");
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("progress_bar: ticks="));
    check_clean_exit();
    CHECK(parse_summary(&ticks, &runs, &settled));
    CHECK(ticks > 10 && ticks < 2000);
    CHECK(runs == 1);
    CHECK(settled == 1);
    finish_session();
}

static void scenario_retarget_twice(void)
{
    unsigned ticks = 0;
    unsigned runs = 0;
    int settled = -1;
    size_t from;

    if (!start_and_wait_first_frame(NULL)) {
        CHECK(0);
        finish_session();
        return;
    }
    from = S.len;
    send_keys("\r");
    CHECK(expect("status: settled"));
    CHECK(seen_between("[" HASH40 "] 100%", from, S.len));
    check_idle_after_settle();

    from = S.len; /* nothing arrived while idle, so this is also the old end */
    send_keys(" "); /* Space: back to 0% */
    CHECK(expect("status: animating"));
    CHECK(expect("status: settled"));
    CHECK(seen_between("[" DASH40 "]   0%", from, S.len));
    check_idle_after_settle();

    send_keys("\x03"); /* Ctrl+C is a key in raw mode */
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("progress_bar: ticks="));
    check_clean_exit();
    CHECK(parse_summary(&ticks, &runs, &settled));
    CHECK(runs == 2);
    CHECK(settled == 1);
    finish_session();
}

static void scenario_exit_on_settle(void)
{
    char *args[] = {"--exit-on-settle", NULL};
    unsigned ticks = 0;
    unsigned runs = 0;
    int settled = -1;

    if (!start_and_wait_first_frame(args)) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("\r");
    CHECK(expect("status: animating"));
    CHECK(expect(ALT_LEAVE)); /* no key needed: it quits when everything has settled */
    CHECK(expect("progress_bar: ticks="));
    check_clean_exit();
    CHECK(parse_summary(&ticks, &runs, &settled));
    CHECK(settled == 1);
    CHECK(ticks > 10);
    finish_session();
}

static void scenario_quit_during_animation(void)
{
    unsigned ticks = 0;
    unsigned runs = 0;
    int settled = -1;

    if (!start_and_wait_first_frame(NULL)) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("\r");
    CHECK(expect("status: animating"));
    send_keys("q"); /* the soft bar needs about a second: this is mid-animation */
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("progress_bar: ticks="));
    check_clean_exit(); /* pending ticks are dropped by Chakai, the terminal is restored */
    CHECK(parse_summary(&ticks, &runs, &settled));
    CHECK(runs == 1);
    CHECK(settled == 0);
    finish_session();
}

static void scenario_fps_cap(void)
{
    char *args[] = {"--fps", "10", NULL};
    unsigned ticks = 0;
    unsigned runs = 0;
    int settled = -1;
    int64_t t0;
    int64_t elapsed;

    if (!start_and_wait_first_frame(args)) {
        CHECK(0);
        finish_session();
        return;
    }
    t0 = now_ms();
    send_keys("\r");
    CHECK(expect("status: settled"));
    elapsed = now_ms() - t0;
    check_idle_after_settle();
    send_keys("q");
    CHECK(expect("progress_bar: ticks="));
    check_clean_exit();
    CHECK(parse_summary(&ticks, &runs, &settled));
    /* 3 bars, each ticks at most every 100 ms while it moves: at most 3 * (elapsed/100 + 1) ticks.
       An uncapped loop would be several times higher. */
    if (ticks > 3u * (unsigned)(elapsed / 100 + 2)) {
        fprintf(stderr, "  %u ticks in %lld ms is above the 10 FPS cap\n", ticks, (long long)elapsed);
    }
    CHECK(ticks >= 3 && ticks <= 3u * (unsigned)(elapsed / 100 + 2));
    CHECK(settled == 1);
    finish_session();
}

/* Run the demo with stdin / stdout / stderr that are not a terminal. */
static void run_piped(char *const *extra, int expect_status, const char *expect_text)
{
    int fds[2];
    pid_t pid;
    char out[1024];
    size_t len = 0;
    int status = 0;
    char *argv[8];
    int n = 0;

    argv[n++] = (char *)g_demo;
    while (extra != NULL && *extra != NULL && n < 6) {
        argv[n++] = *extra++;
    }
    argv[n] = NULL;

    if (pipe(fds) != 0) {
        CHECK(0);
        return;
    }
    pid = fork();
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDONLY);

        dup2(devnull, 0);
        dup2(fds[1], 1);
        dup2(fds[1], 2);
        close(fds[0]);
        close(fds[1]);
        execv(g_demo, argv);
        _exit(127);
    }
    close(fds[1]);
    for (;;) {
        ssize_t r = read(fds[0], out + len, sizeof out - 1 - len);

        if (r <= 0) {
            break;
        }
        len += (size_t)r;
    }
    out[len] = '\0';
    close(fds[0]);
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == expect_status);
    CHECK(strstr(out, expect_text) != NULL);
    CHECK(strstr(out, "\x1b[") == NULL); /* no escape sequences written to a non-tty */
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <progress_bar> <scenario>\n", argv[0]);
        return 2;
    }
    g_demo = argv[1];
    if (strcmp(argv[2], "settle_then_idle") == 0) {
        scenario_settle_then_idle();
    } else if (strcmp(argv[2], "retarget_twice") == 0) {
        scenario_retarget_twice();
    } else if (strcmp(argv[2], "exit_on_settle") == 0) {
        scenario_exit_on_settle();
    } else if (strcmp(argv[2], "quit_during_animation") == 0) {
        scenario_quit_during_animation();
    } else if (strcmp(argv[2], "fps_cap") == 0) {
        scenario_fps_cap();
    } else if (strcmp(argv[2], "bad_args") == 0) {
        char *bad[] = {"--fps", "0", NULL};

        run_piped(bad, 2, "usage:");
    } else if (strcmp(argv[2], "not_a_tty") == 0) {
        run_piped(NULL, 1, "progress_bar: cannot open the terminal");
    } else {
        fprintf(stderr, "unknown scenario %s\n", argv[2]);
        return 2;
    }
    if (g_failures != 0) {
        fprintf(stderr, "progress_pty %s: %d checks FAILED\n", argv[2], g_failures);
        return 1;
    }
    printf("progress_pty %s: ok\n", argv[2]);
    return 0;
}
