/*
 * RondoRecomp 3DS host entry point.
 *
 * This is the first hardware-facing layer: boot the upstream PCE machine,
 * read the New 3DS controls, and present its framebuffer on the top screen.
 * Game data is expected at sdmc:/3ds/RondoRecomp/game.cue.
 *
 * Copyrighted game data and BIOS files are deliberately not included.
 */
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pce/pce.h"

#define GAME_CUE "sdmc:/3ds/RondoRecomp/game.cue"
#define TOP_W 400
#define TOP_H 240

static Pce machine;
static bool machine_ready;

static uint8_t read_pad(void)
{
    u32 k = hidKeysHeld();
    uint8_t pad = 0;
    if (k & KEY_A)      pad |= PAD_I;
    if (k & KEY_B)      pad |= PAD_II;
    if (k & KEY_SELECT) pad |= PAD_SELECT;
    if (k & KEY_START)  pad |= PAD_RUN;
    if (k & KEY_UP)     pad |= PAD_UP;
    if (k & KEY_RIGHT)  pad |= PAD_RIGHT;
    if (k & KEY_DOWN)   pad |= PAD_DOWN;
    if (k & KEY_LEFT)   pad |= PAD_LEFT;
    return pad;
}

/* Nearest-neighbour fit. Preserve the source aspect ratio and centre it. */
static void present_top(const Pce *p)
{
    u16 fbw = 0, fbh = 0;
    u8 *dst = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbw, &fbh);
    if (!dst || p->vdc.fb_w <= 0 || p->vdc.fb_h <= 0) return;

    memset(dst, 0, (size_t)fbw * fbh * 3);
    int sw = p->vdc.fb_w;
    int sh = p->vdc.fb_h;
    int dw = TOP_W, dh = TOP_H;
    if ((int64_t)dw * sh > (int64_t)dh * sw)
        dw = (int)((int64_t)dh * sw / sh);
    else
        dh = (int)((int64_t)dw * sh / sw);

    int ox = ((int)fbw - dw) / 2;
    int oy = ((int)fbh - dh) / 2;
    for (int y = 0; y < dh; ++y) {
        int sy = y * sh / dh;
        for (int x = 0; x < dw; ++x) {
            int sx = x * sw / dw;
            uint32_t c = p->vdc.fb[sy * sw + sx]; /* upstream ARGB */
            size_t at = ((size_t)(oy + y) * fbw + (ox + x)) * 3;
            dst[at + 0] = (uint8_t)c;         /* B */
            dst[at + 1] = (uint8_t)(c >> 8);  /* G */
            dst[at + 2] = (uint8_t)(c >> 16); /* R */
        }
    }
    GSPGPU_FlushDataCache(dst, (u32)((size_t)fbw * fbh * 3));
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    gfxInitDefault();
    gfxSet3D(false);
    gfxSetScreenFormat(GFX_TOP, GSP_BGR8_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
    consoleInit(GFX_BOTTOM, NULL);

    char error[256] = {0};
    if (!pce_init(&machine, GAME_CUE, error, sizeof error)) {
        printf("RondoRecomp: disc open failed\n%s\n", error);
        printf("\nPlace your own game files in:\n");
        printf("sdmc:/3ds/RondoRecomp/\n");
        printf("\nPress START to exit.");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gspWaitForVBlank();
        }
        gfxExit();
        return 1;
    }
    machine_ready = true;
    if (!pce_boot(&machine, error, sizeof error)) {
        printf("RondoRecomp: boot failed\n%s\n", error);
        pce_close(&machine);
        gfxExit();
        return 1;
    }

    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        machine.pad = read_pad();
        pce_run_frame(&machine);
        present_top(&machine);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    if (machine_ready) pce_close(&machine);
    gfxExit();
    return 0;
}
