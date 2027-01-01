#include <stdio.h>
#include <SDL.h>

// The window and the canvas every game draws on: a fixed 512×384 render target, scaled to
// the window each frame. Scale modes:
//   SCALE_INTEGER  the largest whole multiple that fits, with bars round it (the default)
//   SCALE_FIT      as large as fits, smoothly scaled: fills more, pixels unevenly sized
//   SCALE_SHARP    as large as fits: scaled up by whole multiples, then smoothly to size,
//                  so pixels stay sharp but only the last step blurs their edges

#define CANVAS_W    512
#define CANVAS_H    384

enum { SCALE_INTEGER, SCALE_FIT, SCALE_SHARP, SCALE_MODES };

// Reads the display settings (scale mode, fullscreen, window size) from a settings file of
// key=value lines, if there is one; other keys are left to the game.
void display_load_settings(const char *path);

// Writes the display settings as key=value lines, for the game's settings file.
void display_write_settings(FILE *out);

// Opens the window. fullscreen: 1 or 0 to choose, -1 for as it was last time. scale: the
// window is that many times the canvas, or if 0 the size it had last time, or else the
// largest whole multiple of the canvas the desktop has room for. Returns 0 if SDL cannot
// make a window and renderer.
int  display_open(const char *title, int fullscreen, int scale);
void display_close(void);

SDL_Window   *display_window(void);
SDL_Renderer *display_renderer(void);

// Call when the window's size changes.
void display_resized(void);

void display_toggle_fullscreen(void);
void display_next_scale_mode(void);

// Makes the canvas the render target: draw the frame, then display_present.
void display_begin(void);

// Fills a rectangle of the canvas with an opaque colour (NULL: the whole canvas).
void display_fill(const SDL_Rect *rect, SDL_Color colour);

// Shows the canvas in the window, round it the border colour.
void display_present(Uint8 r, Uint8 g, Uint8 b);

// Saves the canvas as a PNG, after display_begin and the frame's drawing. Returns 0 on failure.
int  display_save_png(const char *path);
