/* Tiny stdout demo: a spring pulls a "progress" value from 0 to 1 at 60 Hz
   and stops once it settles. No TUI, no Chakai, no other dependency. */
#include <stdio.h>

#include "todomari/todomari.h"

int main(void)
{
    TodomariSpring s = { 0.0f, 1.0f, 0.0f, 100.0f, 14.0f }; /* a little bounce */
    const float dt = 1.0f / 60.0f;
    const int max_steps = 1000; /* safety net; a settled spring stops long before */
    int i;

    for (i = 1; i <= max_steps; i++) {
        TodomariStep r = todomari_spring_step(&s, dt);
        printf("step %3d  value %.6f%s\n", i, (double)r.value, r.settled ? "  settled" : "");
        if (r.settled) {
            printf("settled at %.6f after %d steps (%.2f s)\n", (double)s.value, i,
                   (double)((float)i * dt));
            return 0;
        }
    }
    printf("did not settle in %d steps\n", max_steps);
    return 1;
}
