#include <SDL.h>

#include "keys.h"

// Keyboard and game controller input, as KEY_* codes. One controller is used at a time:
// the first found, or the next one when it is unplugged.

void input_init(int use_controller);
void input_quit(void);

// The KEY_* for a key or controller button pressed, or KEY_NONE for any other event (key
// repeats and the display keys included). Controllers plugged in or out are handled here.
int  input_event(const SDL_Event *event);

// F11 or Alt+Enter
int  input_is_fullscreen_toggle(const SDL_Event *event);

// F10: the next scale mode (see display.h)
int  input_is_scale_mode_key(const SDL_Event *event);

// Whether a key is held on the keyboard, or held on the controller (KEY_LEFT, KEY_RIGHT,
// KEY_UP and KEY_DOWN from the d-pad or left stick, KEY_JUMP from A or B).
int  input_key_held(int key);
int  input_pad_held(int key);
