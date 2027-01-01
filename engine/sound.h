#include <SDL_mixer.h>

// Opening the audio device and loading sound files. Without an audio device the game runs
// silently: the files must still exist, but nothing is loaded and the loaders return NULL.

int         sound_open(void);
int         sound_is_open(void);
void        sound_close(void);
Mix_Music  *sound_load_music(const char *path);
Mix_Chunk  *sound_load_chunk(const char *path);
