/*
 * RondoRecomp New Nintendo 3DS host.
 * Game image: sdmc:/3ds/RondoRecomp/game.cue
 * Save RAM:   sdmc:/3ds/RondoRecomp/save.bram
 * Game data is supplied by the player and is not distributed here.
 */
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pce/pce.h"
#include "port.h"

#define GAME_CUE  "sdmc:/3ds/RondoRecomp/game.cue"
#define GAME_CHD  "sdmc:/3ds/RondoRecomp/game.chd"
#define SAVE_FILE "sdmc:/3ds/RondoRecomp/save.bram"
#define AUDIO_FRAMES 735
#define AUDIO_BUFS 3

static Pce machine;
static ndspWaveBuf wave[AUDIO_BUFS];
static int16_t *audio_mem[AUDIO_BUFS];
static bool audio_ready;

static uint8_t read_pad(void)
{
    u32 k = hidKeysHeld();
    uint8_t pad = 0;
    if (k & KEY_A) pad |= PAD_I;
    if (k & KEY_B) pad |= PAD_II;
    if (k & KEY_SELECT) pad |= PAD_SELECT;
    if (k & KEY_START) pad |= PAD_RUN;
    if (k & KEY_UP) pad |= PAD_UP;
    if (k & KEY_RIGHT) pad |= PAD_RIGHT;
    if (k & KEY_DOWN) pad |= PAD_DOWN;
    if (k & KEY_LEFT) pad |= PAD_LEFT;
    return pad;
}

static bool read_save_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t data[0x800];
    size_t n = fread(data, 1, sizeof data, f);
    int close_result = fclose(f);
    if (n != sizeof data || close_result != 0 || memcmp(data, "HUBM", 4))
        return false;
    memcpy(machine.bram, data, sizeof data);
    return true;
}

static void load_save(void)
{
    /* Recover the previous complete save if power was lost during replacement. */
    if (!read_save_file(SAVE_FILE))
        (void)read_save_file(SAVE_FILE ".bak");
}

static void save_if_dirty(void)
{
    if (!machine.bram_dirty) return;

    FILE *f = fopen(SAVE_FILE ".tmp", "wb");
    if (!f) return;
    size_t n = fwrite(machine.bram, 1, 0x800, f);
    int close_result = fclose(f);
    if (n != 0x800 || close_result != 0) {
        remove(SAVE_FILE ".tmp");
        return;
    }

    /*
     * FAT rename generally cannot replace an existing destination. Keep the
     * previous save as a recovery copy until the new file is in place.
     */
    remove(SAVE_FILE ".bak");
    bool had_old = (rename(SAVE_FILE, SAVE_FILE ".bak") == 0);
    if (rename(SAVE_FILE ".tmp", SAVE_FILE) == 0) {
        machine.bram_dirty = false;
        if (had_old) remove(SAVE_FILE ".bak");
    } else {
        if (had_old) (void)rename(SAVE_FILE ".bak", SAVE_FILE);
        remove(SAVE_FILE ".tmp");
    }
}

static void present_top(void)
{
    u16 fbw = 0, fbh = 0;
    u8 *dst = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbw, &fbh);
    if (!dst || machine.vdc.fb_w <= 0 || machine.vdc.fb_h <= 0) return;

    memset(dst, 0, (size_t)fbw * fbh * 3);
    int sw = machine.vdc.fb_w;
    int sh = machine.vdc.fb_h;
    int dw = 400, dh = 240;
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
            uint32_t c = machine.vdc.fb[(size_t)sy * PCE_FB_MAX_W + (size_t)sx];
            /*
             * libctru's GSP_BGR8 framebuffer is column-major and vertically
             * inverted in memory: one column is fbh pixels, bottom-to-top.
             * gfxGetFramebuffer() reports the logical 400x240 dimensions.
             */
            size_t at = ((size_t)(ox + x) * fbh + (fbh - 1 - (oy + y))) * 3;
            dst[at] = (uint8_t)c;          /* B */
            dst[at + 1] = (uint8_t)(c >> 8); /* G */
            dst[at + 2] = (uint8_t)(c >> 16);/* R */
        }
    }
}

static bool audio_init(void)
{
    if (R_FAILED(ndspInit())) return false;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SND_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = {1.0f, 1.0f};
    ndspChnSetMix(0, mix);

    for (int i = 0; i < AUDIO_BUFS; ++i) {
        audio_mem[i] = (int16_t *)linearAlloc(AUDIO_FRAMES * 2 * sizeof(int16_t));
        if (!audio_mem[i]) {
            for (int j = 0; j < i; ++j) {
                linearFree(audio_mem[j]);
                audio_mem[j] = NULL;
            }
            ndspExit();
            return false;
        }
        memset(&wave[i], 0, sizeof wave[i]);
        wave[i].data_vaddr = audio_mem[i];
        wave[i].nsamples = AUDIO_FRAMES;
        wave[i].looping = false;
    }
    audio_ready = true;
    return true;
}

static void audio_pump(void)
{
    if (!audio_ready) return;
    for (int i = 0; i < AUDIO_BUFS; ++i) {
        if (wave[i].status != NDSP_WBUF_DONE && wave[i].status != NDSP_WBUF_FREE)
            continue;
        pce_audio_render(&machine, audio_mem[i], AUDIO_FRAMES);
        DSP_FlushDataCache(audio_mem[i], AUDIO_FRAMES * 2 * sizeof(int16_t));
        wave[i].status = NDSP_WBUF_FREE;
        ndspChnWaveBufAdd(0, &wave[i]);
    }
}

static void audio_exit(void)
{
    if (!audio_ready) return;
    ndspChnWaveBufClear(0);
    for (int i = 0; i < AUDIO_BUFS; ++i)
        if (audio_mem[i]) linearFree(audio_mem[i]);
    ndspExit();
    audio_ready = false;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);

    /* New Nintendo 3DS performance mode: faster ARM11 clock and larger L2. */
    osSetSpeedupEnable(true);
    APT_SetAppCpuTimeLimit(80);

    char error[256] = {0};
    const char *disc_path = GAME_CUE;
    FILE *probe = fopen(GAME_CUE, "rb");
    if (probe) {
        fclose(probe);
    } else {
        probe = fopen(GAME_CHD, "rb");
        if (probe) {
            fclose(probe);
            disc_path = GAME_CHD;
        }
    }
    if (!pce_init(&machine, disc_path, error, sizeof error)) {
        printf("Could not open game disc:\n%s\n", error);
        printf("\nExpected: %s or %s\n", GAME_CUE, GAME_CHD);
        printf("Put your own CUE/BIN or CHD files in that folder.");
        printf("\nPress START to quit.");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gspWaitForVBlank();
        }
        gfxExit();
        return 1;
    }

    load_save();
    pce_set_program(&decomp_program);
    if (!pce_boot(&machine, error, sizeof error)) {
        printf("Disc boot failed:\n%s\n", error);
        pce_close(&machine);
        gfxExit();
        return 1;
    }

    audio_init();
    while (aptMainLoop()) {
        hidScanInput();
        /* START is the PC Engine RUN button; HOME exits through aptMainLoop(). */
        machine.pad = read_pad();
        pce_run_frame(&machine);
        present_top();
        audio_pump();
        save_if_dirty();
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    save_if_dirty();
    audio_exit();
    pce_close(&machine);
    gfxExit();
    return 0;
}
