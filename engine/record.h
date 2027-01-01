#include <stdio.h>

// A record is a version line, then one "key=a,b,c" line per field, ended by a blank line or
// the end of the file. A field is a run of ints or bytes in the caller's struct, all of whose
// values must lie in lo..hi when read back.

typedef struct {
    char            key[16];
    int             *i;
    unsigned char   *b;
    int             n, lo, hi;
} FIELD;

#define RECORD_INTS(key, p, count, lo, hi)   ((FIELD){key, (int *)(p), NULL, count, lo, hi})
#define RECORD_BYTES(key, p, count, lo, hi)  ((FIELD){key, NULL, (unsigned char *)(p), count, lo, hi})

void record_write(FILE *out, int version, const FIELD *fields, int count);

// Returns 0 unless the version matches and every field is there and in range.
int  record_read(FILE *in, int version, FIELD *fields, int count);

// Save slots: savestate_<slot>.dat
const char *record_slot_file(int slot);
int         record_file_exists(const char *path);
