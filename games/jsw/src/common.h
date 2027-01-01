#ifndef COMMON_H
#define COMMON_H

#define WIDTH   256
#define HEIGHT  192

typedef unsigned char   u8;
typedef unsigned short  u16;
typedef unsigned int    u32;

typedef void (*EVENT)(void);

#include "keys.h"

extern EVENT    action, responder, ticker, drawer;

extern int      gameInput;

extern int      videoFlash;

void do_nothing(void);
void do_quit(void);

void system_border(int);
int system_rnd(void);
int system_is_key(int);
int system_is_joy_left(void);
int system_is_joy_right(void);
int system_is_joy_fire(void);
void system_set_pixel(int, int);

void loader_action(void);
void title_action(void);
void game_action(void);
void game_demo_action(void);
void die_action(void);
void gameover_action(void);

#endif
