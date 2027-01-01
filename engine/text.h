#include <SDL.h>

// Text from TTF fonts, drawn on the canvas. Each string is rendered once into a white
// texture, cached, and tinted when drawn. Open fonts after display_open.
//   TEXT_SHARP   hard-edged pixels, for pixel fonts
//   TEXT_SMOOTH  anti-aliased

typedef struct FONT FONT;

enum { TEXT_SHARP, TEXT_SMOOTH };

// size is the font's height in pixels. Problems go to asset_problem; returns NULL.
FONT *text_open(const char *path, int size, int style);
void  text_close(FONT *font);

// Size of text when drawn at scale 1.
int   text_width(FONT *font, const char *text);
int   text_height(FONT *font);

// Draws text with its top-left at canvas pixel (x, y), each pixel of it scale×scale.
void  text_draw(FONT *font, const char *text, int x, int y, int scale, SDL_Color ink);
