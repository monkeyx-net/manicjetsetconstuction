// Fixed-rate game ticks, paced by the clock rather than vsync: a window's vsync may be
// ignored, or run at another rate than the ticks.

// Call once, just before the loop starts.
void loop_start(void);

// How many ticks at `rate` a second are due since the last call, at most 4. When none are,
// sleeps until the next one is and returns 0: the frame need not be drawn again. On the web
// the browser calls the loop at the tick rate, so one tick is always due.
int  loop_ticks_due(int rate);
