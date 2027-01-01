#ifndef SAVESTATE_H
#define SAVESTATE_H

#include <stdio.h>
#include "common.h"
#include "game.h"

#define NUM_SLOTS 5

typedef struct {
    int level;
    int lives;
    int score;
} SAVE_INFO;

extern int game_config_lives;
extern int game_config_level;
extern int game_config_show_fps;

void game_config_save(void);
void game_config_load(void);

// The game timer, tick count and conveyor phase, as game_get_timing and level_conveyor_phase give them
typedef struct {
    int timer_acc, ticks, convey_phase;
} TIMING_SAVE;

// Everything that changes during a game, as save states and replays store it.
typedef struct {
    int         level, lives, air, kong_fallen, score;
    TIMING_SAVE timing;
    LEVEL_SAVE  tiles;
    MINER_SAVE  miner;
    PORTAL_SAVE portal;
    NPC_SAVE    npc[8];
} SNAPSHOT;

void savestate_capture(SNAPSHOT *);
void savestate_write(FILE *, const SNAPSHOT *);
int  savestate_read(FILE *, SNAPSHOT *);
void savestate_start(const SNAPSHOT *);

int  savestate_exists(int slot);
void savestate_delete(int slot);
int  savestate_get_info(int slot, SAVE_INFO *info);

void savestate_save(int slot);
int  savestate_load(int slot);

int  savestate_has_pending_restore(void);
void savestate_apply_pending_restore(void);

#endif
