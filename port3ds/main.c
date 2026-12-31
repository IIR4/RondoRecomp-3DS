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
#define SETTINGS_FILE "sdmc:/3ds/RondoRecomp/settings.bin"
#define AUDIO_FRAMES 735
#define AUDIO_BUFS 3

static Pce machine;
static ndspWaveBuf wave[AUDIO_BUFS];
static int16_t *audio_mem[AUDIO_BUFS];
static bool audio_ready;
static bool smooth_fades;
static bool widescreen;
static bool touch_was_down;
static u64 fps_epoch;
static unsigned fps_frames;
static unsigned fps_value;

static void settings_load(void)
{
    uint8_t d[8];
    FILE *f = fopen(SETTINGS_FILE, "rb");
    if (!f) return;
    size_t n = fread(d, 1, sizeof d, f);
    fclose(f);
    if (n != sizeof d || memcmp(d, "R3DS", 4) || d[4] != 1 ||
        d[6] != (uint8_t)(d[5] ^ 0xA5) || d[7] != 0x5A)
        return;
    smooth_fades = (d[5] & 1) != 0;
    widescreen = (d[5] & 2) != 0;
}

static void settings_save(void)
{
    uint8_t d[8] = {'R','3','D','S',1,0,0,0x5A};
    d[5] = (uint8_t)((smooth_fades ? 1 : 0) | (widescreen ? 2 : 0));
    d[6] = (uint8_t)(d[5] ^ 0xA5);
    FILE *f = fopen(SETTINGS_FILE ".tmp", "wb");
    if (!f) return;
    size_t n = fwrite(d, 1, sizeof d, f);
    int closed = fclose(f);
    if (n != sizeof d || closed != 0) {
        remove(SETTINGS_FILE ".tmp");
        return;
    }
    remove(SETTINGS_FILE ".bak");
    bool old = rename(SETTINGS_FILE, SETTINGS_FILE ".bak") == 0;
    if (rename(SETTINGS_FILE ".tmp", SETTINGS_FILE) == 0) {
        if (old) remove(SETTINGS_FILE ".bak");
    } else {
        if (old) (void)rename(SETTINGS_FILE ".bak", SETTINGS_FILE);
        remove(SETTINGS_FILE ".tmp");
    }
}

static void settings_apply(void)
{
    vce_set_smooth_fades(smooth_fades);
    machine.vdc.wide = widescreen ? 56 : 0;
}

static void settings_toggle(bool fade)
{
    if (fade) smooth_fades = !smooth_fades;
    else widescreen = !widescreen;
    settings_apply();
    settings_save();
}

static void bottom_status(void)
{
    consoleClear();
    printf(" RONDO RECOMP / NEW 3DS\n");
    printf("------------------------------\n");
    printf(" Touch or press X: smooth fades\n");
    printf(" Touch or press Y: wide display\n\n");
    printf(" Smooth fades : %s\n", smooth_fades ? "ON" : "OFF");
    printf(" Wide display : %s\n", widescreen ? "ON" : "OFF");
    printf(" Frame rate   : %u FPS\n", fps_value);
    printf(" Audio output : %s\n", audio_ready ? "ON" : "OFF");
    printf("\n A = Attack   B = Subweapon\n");
    printf(" START = RUN   SELECT = Select\n");
    printf("\n HOME = Exit safely\n");
}

static void settings_input(void)
{
    u32 down = hidKeysDown();
    if (down & KEY_X) settings_toggle(true);
    if (down & KEY_Y) settings_toggle(false);

    touchPosition touch;
    hidTouchRead(&touch);
    bool pressed = (hidKeysHeld() & KEY_TOUCH) != 0;
    if (pressed && !touch_was_down) {
        if (touch.py >= 35 && touch.py <= 105) {
            if (touch.px < 160) settings_toggle(true);
            else settings_toggle(false);
        }
    }
    touch_was_down = pressed;
}

static void fps_update(void)
{
    ++fps_frames;
    u64 now = osGetTime();
    if (!fps_epoch) fps_epoch = now;
    if (now - fps_epoch >= 1000) {
        fps_value = (unsigned)((u64)fps_frames * 1000 / (now - fps_epoch));
        fps_frames = 0;
        fps_epoch = now;
        bottom_status();
    }
}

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
    bool booted = false;
    const char *disc_candidates[] = {GAME_CUE, GAME_CHD};
    char last_error[256] = "No game image found.";

    /* Try both formats: a broken CUE must not block a valid CHD fallback. */
    for (unsigned i = 0; i < sizeof disc_candidates / sizeof disc_candidates[0]; ++i) {
        FILE *probe = fopen(disc_candidates[i], "rb");
        if (!probe) continue;
        fclose(probe);

        error[0] = 0;
        if (!pce_init(&machine, disc_candidates[i], error, sizeof error)) {
            snprintf(last_error, sizeof last_error, "%s: %.190s", disc_candidates[i], error);
            continue;
        }
        if (!pce_boot(&machine, error, sizeof error)) {
            snprintf(last_error, sizeof last_error, "%s: %.190s", disc_candidates[i], error);
            pce_close(&machine);
            continue;
        }
        booted = true;
        break;
    }

    if (!booted) {
        printf("Could not boot a supported game image:\n%s\n", last_error);
        printf("\nExpected: %s + its track files, or %s\n", GAME_CUE, GAME_CHD);
        printf("Place your own legally obtained game files in that folder.");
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
    settings_load();
    settings_apply();
    bottom_status();
    pce_set_program(&decomp_program);
    (void)audio_init();
    bottom_status();
    while (aptMainLoop()) {
        hidScanInput();
        /* START is the PC Engine RUN button; HOME exits through aptMainLoop(). */
        settings_input();
        machine.pad = read_pad();
        machine.vdc.wide = widescreen ? 56 : 0;
        pce_run_frame(&machine);
        fps_update();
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
