#ifndef HIRES_H
#define HIRES_H
#include <SDL.h>
#include "misc.h"
#include "video.h"

void hires_init(void);
void hires_open_fonts(void);
void hires_render(void);
void hires_draw_title_miner(void);
void hires_draw_fps_overlay(void);
void hires_quit(void);
void hires_check_sheets(void);

// For the screens' own render functions: drawing on the canvas in low-res pixels (each 2×2)
// and colour indexes. Text is drawn ink only, from its top-left at (x, row); hires_write
// returns the x after the text.
void hires_fill(int x, int y, int w, int h, u8 ink);
int  hires_write(int row, int x, u8 ink, const char *text, VIDEO_FONT font);
int  hires_text_width(const char *text, VIDEO_FONT font);
int  hires_text_height(VIDEO_FONT font);
void hires_ticker(const TICKER_SEG *segs, int x, int y);
int  hires_ticker_width(const TICKER_SEG *segs);
void hires_draw_piano_key(int pos, int note, int ink);
void hires_draw_picture(int fx, u8 paper, u8 ink);

// Each draws its screen, when it is on screen, and returns whether it did.
int  loader_render(void);
int  title_screens_render(void);

// Parts of the game's screen: the status bar, REC and the Game Over text.
void game_render_status(void);
void replay_render_osd(void);
void gameover_render_text(void);

#endif 
