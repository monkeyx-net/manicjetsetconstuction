#include <SDL.h>
#include <SDL_mixer.h>

#include "assets.h"
#include "sound.h"

#define SAMPLERATE  22050

static int  soundOpen;

// Returns whether there is an audio device.
int sound_open(void) {
#ifdef __EMSCRIPTEN__
    soundOpen = Mix_OpenAudio(SAMPLERATE, AUDIO_S16SYS, 2, 4096) == 0;    // browsers need a longer buffer
#else
    soundOpen = Mix_OpenAudio(SAMPLERATE, AUDIO_S16SYS, 2, 512) == 0;
#endif
    if (!soundOpen) SDL_Log("No audio device (%s); sound is off", Mix_GetError());
    return soundOpen;
}

int sound_is_open(void) {
    return soundOpen;
}

void sound_close(void) {
    Mix_CloseAudio();
}

static int check_file(const char *path) {
    if (asset_file_exists(path)) return 1;
    asset_problem("Cannot find %s", path);
    return 0;
}

Mix_Music *sound_load_music(const char *path) {
    Mix_Music *m;

    if (!check_file(path) || !soundOpen) return NULL;
    m = Mix_LoadMUS(path);
    if (!m) asset_problem("Cannot load %s: %s", path, Mix_GetError());
    return m;
}

Mix_Chunk *sound_load_chunk(const char *path) {
    Mix_Chunk *c;

    if (!check_file(path) || !soundOpen) return NULL;
    c = Mix_LoadWAV(path);
    if (!c) asset_problem("Cannot load %s: %s", path, Mix_GetError());
    return c;
}
