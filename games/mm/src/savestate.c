#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "savestate.h"
#include "game.h"
#include "record.h"
#include "display.h"

int game_config_lives   = 3;
int game_config_level   = 0;
int game_config_show_fps = 0;

static const char *CONFIG_FILE = "gameconfig.dat";

void game_config_save(void) {
    FILE *f = fopen(CONFIG_FILE, "w");
    if (!f) return;
    fprintf(f, "lives=%d\nlevel=%d\nshowfps=%d\n", game_config_lives, game_config_level, game_config_show_fps);
    fprintf(f, "levelhs=");
    for (int i = 0; i < num_levels; i++) {
        if (i) fputc(',', f);
        fprintf(f, "%d", game_get_level_hi_score(i));
    }
    fputc('\n', f);
    display_write_settings(f);
    fclose(f);
}

// Reads the persistent config file and restores lives count, starting level, and per-level high scores.
void game_config_load(void) {
    FILE *f = fopen(CONFIG_FILE, "r");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char *k = strtok(line, "=\n");
        char *v = strtok(NULL, "\n");
        if (!k || !v) continue;
        if (strcmp(k, "lives") == 0) game_config_lives = atoi(v);
        else if (strcmp(k, "level") == 0) game_config_level = atoi(v);
        else if (strcmp(k, "showfps") == 0) game_config_show_fps = atoi(v);
        else if (strcmp(k, "levelhs") == 0) {
            char *tmp = strdup(v);
            char *tok = strtok(tmp, ",");
            int i = 0;
            while (tok && i < num_levels) {
                game_set_level_hi_score(i++, atoi(tok));
                tok = strtok(NULL, ",");
            }
            free(tmp);
        }
    }
    fclose(f);
}

// snapshots ---------------------------------------------------------------------
// A snapshot is written as a record (see engine/record.h): each field is a run of ints in
// the SNAPSHOT, with the range its values must lie in when read back.

#define VERSION     2
#define MAX_FIELDS  32
#define ANY         0x7fffffff

static int field_list(SNAPSHOT *s, FIELD f[MAX_FIELDS]) {
    int n = 0, r;

#define INTS(k, p, cnt, l, h)   f[n++] = RECORD_INTS(k, p, cnt, l, h)
    INTS("level", &s->level, 1, 0, MAX_LEVELS - 1);
    INTS("lives", &s->lives, 1, 0, ANY);
    INTS("air", &s->air, 1, 0, ANY);
    INTS("kongfallen", &s->kong_fallen, 1, 0, 1);
    INTS("score", &s->score, 1, 0, ANY);
    INTS("timing", &s->timing, 3, 0, ANY);
    INTS("tiletypes", s->tiles.tile_type, 512, 0, T_RAMPR);
    INTS("tilegfx", s->tiles.tile_gfx, 512, -1, MAX_SLOTS * 8 - 1);
    INTS("collapsedata", s->tiles.collapse_data, 512, -ANY, ANY);
    INTS("itemcount", &s->tiles.item_count, 1, 0, 512);
    INTS("miner", &s->miner, 10, -ANY, ANY);
    INTS("portalready", &s->portal.ready, 1, 0, 1);
    for (r = 0; r < 8; r++) {
        f[n] = RECORD_INTS("", &s->npc[r], 9, -ANY, ANY);
        snprintf(f[n++].key, sizeof f[0].key, "npc%d", r);
    }
#undef INTS
    return n;
}

void savestate_capture(SNAPSHOT *s) {
    int hiscore;

    s->level = game_level;
    s->lives = game_lives;
    s->air = game_air;
    s->kong_fallen = kong_fallen ? 1 : 0;
    game_get_scores(&s->score, &hiscore);
    game_get_timing(&s->timing.timer_acc, &s->timing.ticks);
    s->timing.convey_phase = level_conveyor_phase();
    level_get_save_data(&s->tiles);
    miner_get_save_data(&s->miner);
    portal_get_save_data(&s->portal);
    npcs_get_save_data(s->npc);
}

void savestate_write(FILE *out, const SNAPSHOT *snapshot) {
    SNAPSHOT s = *snapshot;
    FIELD    f[MAX_FIELDS];
    int      n = field_list(&s, f);

    record_write(out, VERSION, f, n);
}

// Reads a snapshot written by savestate_write, up to a blank line or the end. Returns 0
// if any field is missing or out of range, so a damaged file cannot upset the game.
int savestate_read(FILE *in, SNAPSHOT *s) {
    FIELD   f[MAX_FIELDS];
    int     n = field_list(s, f), i;

    memset(s, 0, sizeof *s);
    if (!record_read(in, VERSION, f, n)) return 0;
    if (s->level >= num_levels || s->miner.tile < 0 || s->miner.tile > 511) return 0;
    for (i = 0; i < 8; i++) {
        if (s->npc[i].move < MOVE_NONE || s->npc[i].move > MOVE_EUGENE) return 0;
    }
    return 1;
}

static SNAPSHOT     pending;
static int          has_pending_restore;

// Starts the game from a snapshot, after game_reset: the level, lives and score now, and
// the rest once the level is set up (savestate_apply_pending_restore).
void savestate_start(const SNAPSHOT *s) {
    int hiscore;

    game_level = s->level;
    game_lives = s->lives;
    game_air = s->air;
    kong_fallen = s->kong_fallen;
    game_get_scores(NULL, &hiscore);
    game_set_scores(s->score, hiscore);
    pending = *s;
    has_pending_restore = 1;
}

int savestate_has_pending_restore(void) {
    return has_pending_restore;
}

void savestate_apply_pending_restore(void) {
    if (!has_pending_restore) return;
    has_pending_restore = 0;

    level_set_save_data(&pending.tiles);
    miner_set_save_data(&pending.miner);
    npcs_set_save_data(pending.npc);
    level_restore_switches();
    portal_set_save_data(&pending.portal);

    game_air        = pending.air;
    game_air_old    = 224;
    game_draw_air   = do_nothing;
    kong_fallen     = pending.kong_fallen;
    game_set_timing(pending.timing.timer_acc, pending.timing.ticks);
    level_set_conveyor_phase(pending.timing.convey_phase);

    if (pending.portal.ready) portal_ready();

    game_draw_score();
    game_draw_hi_score();
}

// slots ---------------------------------------------------------------------------
int savestate_exists(int slot) {
    return record_file_exists(record_slot_file(slot));
}

void savestate_delete(int slot) {
    remove(record_slot_file(slot));
}

static int read_slot(int slot, SNAPSHOT *s) {
    FILE    *f = fopen(record_slot_file(slot), "r");
    int     ok;

    if (!f) return 0;
    ok = savestate_read(f, s);
    fclose(f);
    return ok;
}

int savestate_get_info(int slot, SAVE_INFO *info) {
    static SNAPSHOT s;

    if (!read_slot(slot, &s)) return 0;
    if (info) {
        info->level = s.level;
        info->lives = s.lives;
        info->score = s.score;
    }
    return 1;
}

void savestate_save(int slot) {
    SNAPSHOT    s;
    FILE        *f = fopen(record_slot_file(slot), "w");

    if (!f) return;
    savestate_capture(&s);
    savestate_write(f, &s);
    fclose(f);
}

// Reads a slot and starts the game from it, once game_reset has been called.
int savestate_load(int slot) {
    static SNAPSHOT s;

    if (!read_slot(slot, &s)) return 0;
    savestate_start(&s);
    return 1;
}
