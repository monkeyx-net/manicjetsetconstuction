#ifndef HIRES_H
#define HIRES_H
#include <SDL.h>

void hires_init(void);
void hires_render(SDL_Texture *lowres);
void hires_draw_title_miner(void);
void hires_draw_fps_overlay(void);
void hires_quit(void);
void hires_check_sheets(void);

#endif 
