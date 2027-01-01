#include <stdio.h>

// A replay's input: one int a frame, written after its start record as
// "frames=<count>" and "input=a,b,c" lines.

typedef struct {
    int     *value;
    int     count, cap;
} FRAMES;

void frames_clear(FRAMES *);
void frames_push(FRAMES *, int value);
void frames_write(FILE *out, const FRAMES *);

// Reads what frames_write wrote; returns 0 unless the count matches.
int  frames_read(FILE *in, FRAMES *);
