#include <SDL.h>
#include <SDL_mixer.h>
#include <stdlib.h>
#include <string.h>
#include "misc.h"
#include "game.h"
#include "video.h"
#include "sound.h"
#include "audio.h"

static Mix_Music    *musTitle;
static Mix_Music    *musGame;
static int           cur_music_idx = MUS_TITLE;
static Mix_Chunk    *sfx_chunks[SFX_NONE];

#define CH_MINER    0
#define CH_EFFECT   1
#define CH_KONG     2
#define CH_FALL     3

int audio_music_playing = MUS_STOP;

void audio_drawer(void) {
    static const struct { int pos; int shape; int ink_on; int ink_off; } keys[] = {
        {  4, 1, 0x5, 0x7 },
        { 44, 2, 0x5, 0x7 },
        { 88, 0, 0x2, 0x0 },
        {128, 0, 0x2, 0x0 },
        {164, 3, 0x5, 0x7 },
        {204, 2, 0x5, 0x7 },
    };
    static const int N = sizeof(keys) / sizeof(keys[0]);
    static Uint32 last = 0;
    static int    cur  = -1;
    if (!audio_music_playing) return;
    Uint32 now = SDL_GetTicks();
    if (now - last < 150) return;
    last = now;
    if (cur >= 0)
        video_draw_piano_key(KEYBOARD + keys[cur].pos, keys[cur].shape, keys[cur].ink_off);
    cur = (cur + 1) % N;
    video_draw_piano_key(KEYBOARD + keys[cur].pos, keys[cur].shape, keys[cur].ink_on);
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
