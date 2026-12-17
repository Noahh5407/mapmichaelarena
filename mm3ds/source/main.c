/* 3DS front end: input, timing and copying the rendered pixels to the two screens. */
#include <3ds.h>
#include "audio.h"
#include "game.h"

static u16 top[TOP_W * TOP_H], bottom[BOT_W * BOT_H];

/* 3DS framebuffers are stored sideways: column by column, bottom pixel first */
static void present(gfxScreen_t screen, const u16 *src, int w, int h) {
    u16 *dst = (u16 *)gfxGetFramebuffer(screen, GFX_LEFT, NULL, NULL);
    for (int x = 0; x < w; x++)
        for (int y = h - 1; y >= 0; y--)
            *dst++ = src[y * w + x];
}

static int map(u32 k) {
    int m = 0;
    if (k & KEY_LEFT)  m |= IN_LEFT;
    if (k & KEY_RIGHT) m |= IN_RIGHT;
    if (k & KEY_UP)    m |= IN_UP;
    if (k & KEY_DOWN)  m |= IN_DOWN;
    if (k & KEY_B)     m |= IN_JUMP | IN_BACK;
    if (k & KEY_A)     m |= IN_KICK | IN_OK;
    if (k & KEY_Y)     m |= IN_PUNCH;
    if (k & KEY_X)     m |= IN_SPECIAL;
    if (k & (KEY_L | KEY_R)) m |= IN_BLOCK;
    if (k & KEY_START)  m |= IN_START;
    if (k & KEY_SELECT) m |= IN_SELECT;
    return m;
}

int main(void) {
    gfxInitDefault();
    gfxSetScreenFormat(GFX_TOP, GSP_RGB565_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
    osSetSpeedupEnable(true);                  /* full speed on New 3DS */
    romfsInit();
    audio_init();
    game_init((unsigned)osGetTime());

    u64 last = osGetTime();
    float acc = 0;
    while (aptMainLoop() && !game_wants_quit()) {
        audio_update();
        hidScanInput();
        touchPosition t;
        hidTouchRead(&t);
        game_input(map(hidKeysDown()), (hidKeysDown() & KEY_TOUCH) != 0, t.px, t.py);

        /* fixed 60 Hz game logic, even if drawing is slower on an old 3DS */
        u64 now = osGetTime();
        float dt = (float)(now - last);
        last = now;
        acc += dt > 100 ? 100 : dt;
        for (; acc >= 16.67f; acc -= 16.67f) game_step(map(hidKeysHeld()));

        game_render_top(top);
        game_render_bottom(bottom);
        present(GFX_TOP, top, TOP_W, TOP_H);
        present(GFX_BOTTOM, bottom, BOT_W, BOT_H);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    audio_exit();
    romfsExit();
    gfxExit();
    return 0;
}
