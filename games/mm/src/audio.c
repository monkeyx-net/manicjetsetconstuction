#include <SDL.h>
#include <SDL_mixer.h>
#include <stdlib.h>
#include <string.h>
#include "misc.h"
#include "game.h"
#include "video.h"
#include "sound.h"
#include "audio.h"
#include "hires.h"

static Mix_Music    *musTitle;
static Mix_Music    *musGame;
static int           cur_music_idx = MUS_TITLE;
static Mix_Chunk    *sfx_chunks[SFX_NONE];

#define CH_MINER    0
#define CH_EFFECT   1
#define CH_KONG     2
#define CH_FALL     3

int audio_music_playing = MUS_STOP;

static const struct { int pos; int shape; int ink_on; int ink_off; } keys[] = {
    {  4, 1, 0x5, 0x7 },
    { 44, 2, 0x5, 0x7 },
    { 88, 0, 0x2, 0x0 },
    {128, 0, 0x2, 0x0 },
    {164, 3, 0x5, 0x7 },
    {204, 2, 0x5, 0x7 },
};
#define N_KEYS  ((int)(sizeof(keys) / sizeof(keys[0])))

static int keys_drawn;      // the keys drawn since the screen was cleared, a bit each
static int key_lit = -1;    // the one last drawn lit

void audio_drawer(void) {
    static Uint32 last = 0;
    static int    cur  = -1;
    if (!audio_music_playing) return;
    Uint32 now = SDL_GetTicks();
    if (now - last < 150) return;
    last = now;
    if (cur >= 0) {
        video_draw_piano_key(KEYBOARD + keys[cur].pos, keys[cur].shape, keys[cur].ink_off);
        keys_drawn |= 1 << cur;
    }
    cur = (cur + 1) % N_KEYS;
    video_draw_piano_key(KEYBOARD + keys[cur].pos, keys[cur].shape, keys[cur].ink_on);
    keys_drawn |= 1 << cur;
    key_lit = cur;
}

// The screen under the keys was cleared (or the keyboard drawn afresh).
void audio_keys_cleared(void) {
    keys_drawn = 0;
}

// The keys audio_drawer has drawn since the screen was cleared, as it left them.
void audio_render_keys(void) {
    int k;

    for (k = 0; k < N_KEYS; k++) {
        if (keys_drawn & 1 << k)
            hires_draw_piano_key(KEYBOARD + keys[k].pos, keys[k].shape, k == key_lit ? keys[k].ink_on : keys[k].ink_off);
    }
}

void audio_init(void) {
    sound_open();
    Mix_AllocateChannels(8);
    Mix_ReserveChannels(4);
    musTitle = sound_load_music("sfx/music/title.ogg");
    musGame  = sound_load_music("sfx/music/game.ogg");
    sfx_chunks[SFX_DIE]      = sound_load_chunk("sfx/sounds/die.ogg");
    sfx_chunks[SFX_KONG]     = sound_load_chunk("sfx/sounds/kong.ogg");
    sfx_chunks[SFX_GAMEOVER] = sound_load_chunk("sfx/sounds/gameover.ogg");
    sfx_chunks[SFX_AIR]      = sound_load_chunk("sfx/sounds/air.ogg");
    sfx_chunks[SFX_VICTORY]  = sound_load_chunk("sfx/sounds/victory.ogg");
    sfx_chunks[SFX_JUMP]     = sound_load_chunk("sfx/sounds/jump.ogg");
    sfx_chunks[SFX_FALL]     = sound_load_chunk("sfx/sounds/fall.ogg");
}

void audio_quit(void) {
    int i;
    Mix_HaltMusic();
    Mix_HaltChannel(-1);

    if (musTitle)  { Mix_FreeMusic(musTitle);  musTitle = NULL; }
    if (musGame)   { Mix_FreeMusic(musGame);   musGame  = NULL; }
    for (i = 0; i < SFX_NONE; i++)
        if (sfx_chunks[i]) { Mix_FreeChunk(sfx_chunks[i]); sfx_chunks[i] = NULL; }

    sound_close();
}

static void start_music(int idx) {
    Mix_Music *m    = (idx == MUS_GAME) ? musGame : musTitle;
    int        loops = (idx == MUS_GAME) ? -1 : 0;
    if (m)
        Mix_PlayMusic(m, loops);
}

void audio_music(int music, int playing) {
    cur_music_idx       = music;
    audio_music_playing = playing;
    Mix_HaltMusic();
    if (playing)
        start_music(music);
}

void audio_play(int playing) {
    audio_music_playing = playing;
    if (!playing) {
        Mix_PauseMusic();
    } else {
        if (Mix_PausedMusic())
            Mix_ResumeMusic();
        else if (!Mix_PlayingMusic())
            start_music(cur_music_idx);
    }
}

void audio_fall_halt(void) {
    Mix_HaltChannel(CH_FALL);
}

void audio_sfx(int sfx) {
    Mix_Chunk *c = (sfx < SFX_NONE) ? sfx_chunks[sfx] : NULL;
    if (!c) return;
    if (sfx == SFX_KONG) {
        Mix_PlayChannel(CH_KONG, c, 0);
    } else if (sfx == SFX_JUMP) {
        Mix_HaltChannel(CH_MINER);
        Mix_PlayChannel(CH_MINER, c, 0);
    } else if (sfx == SFX_FALL) {
        Mix_HaltChannel(CH_MINER);
        Mix_PlayChannel(CH_FALL, c, 0);
    } else {
        Mix_HaltChannel(CH_MINER);
        Mix_HaltChannel(CH_EFFECT);
        Mix_HaltChannel(CH_FALL);
        Mix_PlayChannel(CH_EFFECT, c, 0);
    }
}
