#include "misc.h"
#include "audio.h"
#include "hires.h"

static int      loaderTicks = 0;
static char     loaderText[25] = "\x1\x7\x2\x2" "JetSet Willy Loading";

static void do_loader_responder() {
    action = title_action;
}

static void do_loader_ticker() {
    if (videoFlash) {
        loaderText[1] = '\x7';
        loaderText[3] = '\x2';
    } else {
        loaderText[1] = '\x2';
        loaderText[3] = '\x7';
    }

    if (loaderTicks++ == 256) {
        action = title_action;
    }
}

// The loader's drawers mark its stages for loader_render: 2 until the tune has played,
// then 3, with the block and the flashing text.
static void do_loader_drawer3() {
}

static void do_loader_drawer2() {
    if (audioMusicPlaying) {
        return;
    }

    responder = do_loader_responder;
    ticker = do_loader_ticker;
    drawer = do_loader_drawer3;
}

static void do_loader_drawer1() {
    system_border(0x1);

    audio_music(MUS_LOADER, MUS_PLAY);

    drawer = do_loader_drawer2;
}

// The loader: blue, with the credit and the date; once the tune has played, the yellow
// block (22 cells by 4) and the flashing text.
int loader_render() {
    if (drawer != do_loader_drawer2 && drawer != do_loader_drawer3) {
        return 0;
    }
    hires_fill(0, 0, WIDTH, HEIGHT, 0x1);
    hires_write(0, 23 * 8, 0x1, 0x7, "monkeyx");
    hires_write(WIDTH - hires_text_width(__DATE__), 23 * 8, 0x1, 0x0, __DATE__);
    if (drawer == do_loader_drawer3) {
        hires_fill(5 * 8, 80, 22 * 8, 32, 0x6);
        hires_write_large(6 * 8, 11 * 8, 0x0, 0x7, loaderText);
    }
    return 1;
}

void loader_action() {
    drawer = do_loader_drawer1;

    action = do_nothing;
}
