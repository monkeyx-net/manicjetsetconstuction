#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frames.h"

void frames_clear(FRAMES *fr) {
    fr->count = 0;
}

void frames_push(FRAMES *fr, int value) {
    if (fr->count == fr->cap) {
        fr->cap = fr->cap ? fr->cap * 2 : 4096;
        fr->value = realloc(fr->value, sizeof *fr->value * (size_t)fr->cap);
    }
    fr->value[fr->count++] = value;
}

void frames_write(FILE *out, const FRAMES *fr) {
    int i;

    fprintf(out, "\nframes=%d\ninput=", fr->count);
    for (i = 0; i < fr->count; i++) {
        fprintf(out, "%s%d", i ? "," : "", fr->value[i]);
    }
    fputc('\n', out);
}

int frames_read(FILE *in, FRAMES *fr) {
    char    key[16];
    int     n = -1, value;

    frames_clear(fr);
    // the input line is long, so it is read a number at a time
    while (fscanf(in, " %15[a-z]=", key) == 1) {
        if (!strcmp(key, "frames")) {
            if (fscanf(in, "%d", &n) != 1) break;
        } else if (!strcmp(key, "input")) {
            while (fscanf(in, "%d", &value) == 1) {
                frames_push(fr, value);
                if (fgetc(in) != ',') break;
            }
        }
    }
    return n == fr->count;
}
