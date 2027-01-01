#include <SDL.h>

#include "loop.h"

#ifndef __EMSCRIPTEN__
static Uint64   tickLast, tickAcc;
static int      tickSlept;
#endif

void loop_start(void) {
#ifndef __EMSCRIPTEN__
    tickLast = SDL_GetPerformanceCounter();
#endif
}

int loop_ticks_due(int rate) {
#ifdef __EMSCRIPTEN__
    (void)rate;
    return 1;
#else
    // A present that comes within 10% of a tick counts as exactly one, to absorb vsync jitter
    // (not after a sleep: that time is measured, and must count in full).
    Uint64 freq = SDL_GetPerformanceFrequency(), period = freq / (Uint64)rate;
    Uint64 now = SDL_GetPerformanceCounter(), delta = now - tickLast;
    Uint32 ms;
    int    ticks;

    tickLast = now;
    if (!tickSlept && delta > period - period / 10 && delta < period + period / 10) {
        delta = period;
    }
    tickSlept = 0;
    tickAcc += delta;
    ticks = (int)(tickAcc / period);
    tickAcc -= (Uint64)ticks * period;
    // after a stall, don't race to catch up
    if (ticks > 4) {
        ticks = 4;
        tickAcc = 0;
    }
    if (ticks == 0) {
        ms = (Uint32)((period - tickAcc) * 1000 / freq);
        SDL_Delay(ms > 0 ? ms : 1);
        tickSlept = 1;
    }
    return ticks;
#endif
}
