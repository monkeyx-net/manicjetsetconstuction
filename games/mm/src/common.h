#ifndef COMMON_H
#define COMMON_H

#define WIDTH       256
#define HEIGHT      192
#define MAX_LEVELS  100

#include "keys.h"

typedef unsigned char   u8;
typedef unsigned short  u16;
typedef unsigned int    u32;

typedef void (*EVENT)(void);

extern EVENT    action, responder, ticker, drawer;
extern int      game_input;

void do_nothing(void);
void do_quit(void);

void loader_action(void);
void title_action(void);
void title_init(void);
int  title_miner_active(void);
void game_action(void);
void gameover_action(void);
void trans_action(void);
void lives_action(void);
void victory_action(void);

#endif
