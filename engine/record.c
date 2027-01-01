#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "record.h"

void record_write(FILE *out, int version, const FIELD *f, int count) {
    int i, j;

    fprintf(out, "version=%d\n", version);
    for (i = 0; i < count; i++) {
        fprintf(out, "%s=", f[i].key);
        for (j = 0; j < f[i].n; j++) {
            fprintf(out, "%s%d", j ? "," : "", f[i].i ? f[i].i[j] : f[i].b[j]);
        }
        fputc('\n', out);
    }
}

int record_read(FILE *in, int version, FIELD *f, int count) {
    static char line[8192];
    int         seen = 0, found = 0, i, j, v;
    char        *k, *list, *tok, *ctx;

    while (fgets(line, sizeof line, in) && line[0] != '\n') {
        k = strtok_r(line, "=\n", &ctx);
        list = strtok_r(NULL, "\n", &ctx);
        if (!k || !list) continue;
        if (!strcmp(k, "version")) {
            found = atoi(list);
            continue;
        }
        for (i = 0; i < count && strcmp(k, f[i].key); i++) ;
        if (i == count) continue;
        for (j = 0, tok = strtok_r(list, ",", &ctx); tok && j < f[i].n; j++, tok = strtok_r(NULL, ",", &ctx)) {
            v = atoi(tok);
            if (v < f[i].lo || v > f[i].hi) return 0;
            if (f[i].i) f[i].i[j] = v;
            else f[i].b[j] = (unsigned char)v;
        }
        if (j != f[i].n) return 0;
        seen++;
    }
    return found == version && seen == count;
}

const char *record_slot_file(int slot) {
    static char name[32];

    snprintf(name, sizeof name, "savestate_%d.dat", slot);
    return name;
}

int record_file_exists(const char *path) {
    FILE *f = fopen(path, "r");

    if (!f) return 0;
    fclose(f);
    return 1;
}
