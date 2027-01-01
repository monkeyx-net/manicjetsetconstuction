#include <SDL.h>

// The indexed screen: a picture of palette indices, drawn through a 256-colour palette, for
// screens whose colours cycle. It is the one streaming texture the engine allows, so there
// is only ever one. Open it after display_open.

int    indexed_open(int w, int h);      // 0 if the texture cannot be made
void   indexed_close(void);

// The w×h indices, a row at a time. Writing to them takes effect at the next indexed_draw.
Uint8 *indexed_pixels(void);

// Sets palette entries first to first + count - 1. Alpha is kept: 0 is clear.
void   indexed_set_palette(int first, int count, const SDL_Color *colours);

// Draws the picture into dst on the canvas (NULL: the whole canvas).
void   indexed_draw(const SDL_Rect *dst);
