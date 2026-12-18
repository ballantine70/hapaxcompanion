/* SPDX-License-Identifier: GPL-3.0-only */
/* Hapax companion: renders ui_hapax.c's three screens on the host (tests/ui_test.c's stubs) to PPM files.
 *   hx_render OUTDIR */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "hx_stubs.h"
#include "../firmware/src/ui_hapax.c"

static void ppm(const char *dir, const char *name)
{
    char path[512];
    uint32_t i;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) { fprintf(stderr, "cannot write %s\n", path); return; }
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}
static void shot(const char *dir, const char *name)
{
    hx.sig = 0; ui.force = 1;
    hx_draw(); hx_draw();
    ppm(dir, name);
}
static void ui_power_on(void)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        set_engine_of(t, TRK_DEF[i][0]);
        apply_preset_to(t, TRK_DEF[i][1]);
        t->engine = t->eng_req;
    }
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "build/hx";
    uint32_t i;
    ui_power_on();
    settings.palette = UI_GREY_INDEX; palette_set(UI_GREY_INDEX);
    for (i = 0; i < NPART; i++) {
        set_engine_of(&trk[i], i < 2 ? 0 : i < 4 ? ENGI_FM6 : ENGI_DRUM);
        apply_preset_to(&trk[i], i < 4 ? i * 3 : i - 4);
    }
    trk[3].p[P_MUTE] = 1;
    hx.sel = 1; hx.screen = HX_MAIN; shot(out, "main");
    hx.sel = 0; hx.screen = HX_VOICE; shot(out, "synth_analog");
    hx.sel = 2; shot(out, "synth_fm");
    hx.sel = 4; shot(out, "drum");
    hx.screen = HX_FX; hx.fxcol = 1; shot(out, "fx");
    return 0;
}
