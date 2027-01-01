#ifndef HIRES_H
#define HIRES_H
#include <SDL.h>

void hires_init(void);
void hires_check_sheets(void);
void hires_render(void);
void hires_quit(void);

// For the screens' own render functions: drawing on the canvas in low-res pixels (each
// 2×2) and colour indexes, moved on by hires_shift (the colour cycling: 3 a cycle). The
// text takes the game's colour codes: 1 then a paper, 2 then an ink.
void hires_fill(int x, int y, int w, int h, int paper);
void hires_write(int x, int y, int paper, int ink, const char *text);
void hires_write_large(int x, int y, int paper, int ink, const char *text);
int  hires_text_width(const char *text);
void hires_shift(int by);

// Each draws its screen, when it is on screen, and returns whether it did.
int loader_render(void);
int options_render(void);
int load_render(void);

// Drawn over the rest of the screen: the title's text under the picture, the status bar,
// and "REC" or "REPLAY".
void title_render_text(void);
void game_render_status(void);
void replay_render_osd(void);

#endif
