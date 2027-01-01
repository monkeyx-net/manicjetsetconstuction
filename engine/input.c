#include <SDL.h>

#include "input.h"

#define STICK_DEAD  8000

static const Uint8          *keyState;
static SDL_GameController   *controller;
static int                  useController;

static void ctrl_open(int index) {
    if (!controller && SDL_IsGameController(index)) {
        controller = SDL_GameControllerOpen(index);
    }
}

static void ctrl_close(SDL_JoystickID id) {
    int i;

    if (!controller || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) != id) {
        return;
    }
    SDL_GameControllerClose(controller);
    controller = NULL;
    for (i = 0; i < SDL_NumJoysticks(); i++) {
        ctrl_open(i);
    }
}

void input_init(int use_controller) {
    int i;

    keyState = SDL_GetKeyboardState(NULL);
    useController = use_controller;
    if (useController) {
        for (i = 0; i < SDL_NumJoysticks(); i++) {
            ctrl_open(i);
        }
    }
}

void input_quit(void) {
    if (controller) {
        SDL_GameControllerClose(controller);
        controller = NULL;
    }
}

int input_is_fullscreen_toggle(const SDL_Event *event) {
    return event->type == SDL_KEYDOWN && !event->key.repeat &&
           (event->key.keysym.sym == SDLK_F11 ||
            (event->key.keysym.sym == SDLK_RETURN && event->key.keysym.mod & KMOD_ALT));
}

int input_is_scale_mode_key(const SDL_Event *event) {
    return event->type == SDL_KEYDOWN && !event->key.repeat && event->key.keysym.sym == SDLK_F10;
}

static int button_key(Uint8 button) {
    switch (button) {
      case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return KEY_LEFT;
      case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return KEY_RIGHT;
      case SDL_CONTROLLER_BUTTON_DPAD_UP:       return KEY_UP;
      case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return KEY_DOWN;
      case SDL_CONTROLLER_BUTTON_A:
      case SDL_CONTROLLER_BUTTON_START:         return KEY_ENTER;
      case SDL_CONTROLLER_BUTTON_B:
      case SDL_CONTROLLER_BUTTON_BACK:          return KEY_ESCAPE;
      case SDL_CONTROLLER_BUTTON_X:
      case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return KEY_PAUSE;
      case SDL_CONTROLLER_BUTTON_Y:
      case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return KEY_MUTE;
      default:                                  return KEY_ELSE;
    }
}

static int keyboard_key(SDL_Keycode sym) {
    switch (sym) {
      case SDLK_RETURN:     return KEY_ENTER;
      case SDLK_ESCAPE:     return KEY_ESCAPE;
      case SDLK_PAUSE:
      case SDLK_TAB:        return KEY_PAUSE;
      case SDLK_LALT:
      case SDLK_RALT:       return KEY_MUTE;
      case SDLK_LEFT:       return KEY_LEFT;
      case SDLK_RIGHT:      return KEY_RIGHT;
      case SDLK_UP:         return KEY_UP;
      case SDLK_DOWN:       return KEY_DOWN;
      case SDLK_DELETE:     return KEY_DELETE;
      case SDLK_0:          return KEY_0;
      default:
        if (sym >= SDLK_1 && sym <= SDLK_9) return KEY_1 + (int)(sym - SDLK_1);
        if (sym >= SDLK_a && sym <= SDLK_z) return KEY_A + (int)(sym - SDLK_a);
        return KEY_ELSE;
    }
}

int input_event(const SDL_Event *event) {
    if (useController) {
        switch (event->type) {
          case SDL_CONTROLLERDEVICEADDED:
            ctrl_open(event->cdevice.which);
            return KEY_NONE;
          case SDL_CONTROLLERDEVICEREMOVED:
            ctrl_close(event->cdevice.which);
            return KEY_NONE;
          case SDL_CONTROLLERBUTTONDOWN:
            return button_key(event->cbutton.button);
        }
    }
    if (event->type != SDL_KEYDOWN || event->key.repeat || input_is_fullscreen_toggle(event) ||
        input_is_scale_mode_key(event)) {
        return KEY_NONE;
    }
    return keyboard_key(event->key.keysym.sym);
}

// The keyboard key polled for each KEY_*
static SDL_Keycode held_keycode(int key) {
    switch (key) {
      case KEY_LEFT:    return SDLK_LEFT;
      case KEY_RIGHT:   return SDLK_RIGHT;
      case KEY_JUMP:    return SDLK_SPACE;
      case KEY_ENTER:   return SDLK_RETURN;
      case KEY_LSHIFT:  return SDLK_LSHIFT;
      case KEY_RSHIFT:  return SDLK_RSHIFT;
      case KEY_0:       return SDLK_0;
      case KEY_ESCAPE:  return SDLK_ESCAPE;
      case KEY_PAUSE:   return SDLK_PAUSE;
      case KEY_MUTE:    return SDLK_LALT;
      case KEY_UP:      return SDLK_UP;
      case KEY_DOWN:    return SDLK_DOWN;
      case KEY_DELETE:  return SDLK_DELETE;
      default:
        if (key >= KEY_1 && key <= KEY_9) return SDLK_1 + (key - KEY_1);
        if (key >= KEY_A && key <= KEY_Z) return SDLK_a + (key - KEY_A);
        return SDLK_UNKNOWN;
    }
}

int input_key_held(int key) {
    SDL_Keycode sym = held_keycode(key);

    return sym != SDLK_UNKNOWN && keyState[SDL_GetScancodeFromKey(sym)];
}

static int button(SDL_GameControllerButton b) {
    return SDL_GameControllerGetButton(controller, b);
}

int input_pad_held(int key) {
    Sint16 x, y;

    if (!controller) return 0;
    x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
    y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
    switch (key) {
      case KEY_LEFT:    return button(SDL_CONTROLLER_BUTTON_DPAD_LEFT)  || x < -STICK_DEAD;
      case KEY_RIGHT:   return button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || x >  STICK_DEAD;
      case KEY_UP:      return button(SDL_CONTROLLER_BUTTON_DPAD_UP)    || y < -STICK_DEAD;
      case KEY_DOWN:    return button(SDL_CONTROLLER_BUTTON_DPAD_DOWN)  || y >  STICK_DEAD;
      case KEY_JUMP:    return button(SDL_CONTROLLER_BUTTON_A) || button(SDL_CONTROLLER_BUTTON_B);
      default:          return 0;
    }
}
