/* SPDX-License-Identifier: GPL-3.0-only */
/* Hapax companion: the whole user interface. Three simple screens (see HAPAX.md):
 *   MAIN   six voice tiles (3 x 2): VOICE n, the engine, the sound's name
 *   SYNTH  FILTER, RES, and FX1..FX3 (hold FX: KNOB 1..3 are FX1..FX3)
 *   DRUM   FX1..FX3
 * Controls: SELECT picks the voice, PRESETS the sound, ALGORITHM steps the sound bank (SYNTH, DRUM, then each other engine), EDIT opens the voice screen,
 * HOME returns to MAIN, OCT- mutes the voice, the keys play it. KNOB 1..4: the engine's own HOME knobs (SYNTH: filter,
 * resonance, attack, release); FX held, or on a DRUM voice: KNOB 1..3 FX1..FX3, KNOB 4 LEVEL.
 * The voices are MIDI channels 1..6 (seq.c midi_base). The sequencer's state and screens are no longer reached. */

enum { HX_MAIN, HX_VOICE, HX_FX };
/* the effects screen's columns: delay, reverb, chorus; KNOB 1..4 are a column's rows (-1: none) */
static const int8_t HX_FXCOL[3][4] = {{G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}, {G_RTYPE, G_RSIZE, G_RDAMP, -1}, {G_CRATE, G_CDEPTH, -1, -1}};
static const char *const HX_FXCOLN[3] = {"DELAY", "REVERB", "CHORUS"};
#define HX_FX1 P_DLY
#define HX_FX2 P_REV
#define HX_FX3 P_CHOR
static const uint8_t HX_FXP[3] = {HX_FX1, HX_FX2, HX_FX3};
static const char *const HX_FXN[3] = {"FX1 DLY", "FX2 REV", "FX3 CHO"};

static struct {
    uint8_t sel, screen, fxcol, fxturn;      /* fxturn: a knob was turned while FX was held (so its release is not a tap) */
    uint8_t kvoice[27];                  /* the voice key k started a note on (+ 1), 0 none */
    uint32_t notes;                      /* the keys held at the last pass */
    uint32_t sig, shown;                 /* what was drawn last: signature, screen */
} hx;

static uint32_t hx_drum(const track_t *t) { return t->eng_req == ENGI_DRUM; }
/* The sounds are grouped in banks (MIDI Bank Select MSB): 0 SYNTH (ANALOG presets, then FM presets), 1 DRUM (kits), then
 * one bank for each other engine, in ENGINE_ORDER (PHASE, LOFI, SAMPLE, VOICE, TRIO, WHEEL, GRAIN, PHYS, NOISE, ADPCM). */
#define HX_NOTHER (NENG_SHOWN - 3u)
#define HX_NBANK (2u + HX_NOTHER)
static uint32_t hx_other(uint32_t n)                      /* the engine of bank 2 + n */
{
    uint32_t i;
    for (i = 0; i < NENG_SHOWN; i++) {
        uint32_t e = ENGINE_ORDER[i];
        if (e == 0u || e == ENGI_FM6 || e == ENGI_DRUM)
            continue;
        if (n-- == 0u)
            return e;
    }
    return 0;
}
static uint32_t hx_bank_of(const track_t *t)
{
    uint32_t e = t->eng_req % NENGINES, n;
    if (e == 0u || e == ENGI_FM6)
        return 0;
    if (e == ENGI_DRUM)
        return 1;
    for (n = 0; n < HX_NOTHER; n++)
        if (hx_other(n) == e)
            return 2u + n;
    return 0;
}
static uint32_t hx_nsyn(void) { return ENGINES[0]->npresets + ENGINES[ENGI_FM6]->npresets; }
static uint32_t hx_count(uint32_t bank)
{
    uint32_t n;
    if (bank == 0u)
        return hx_nsyn();
    n = ENGINES[bank == 1u ? ENGI_DRUM : hx_other(bank - 2u)]->npresets;
    return n ? n : 1u;
}
static uint32_t hx_index(const track_t *t)               /* the sound's place in its bank (SYNTH: ANALOG, then FM6) */
{
    return t->eng_req == ENGI_FM6 ? ENGINES[0]->npresets + t->preset : t->preset;
}
static void hx_load(track_t *t, uint32_t bank, uint32_t idx)
{
    uint32_t e, p = idx % hx_count(bank), na = ENGINES[0]->npresets;
    if (bank == 1u)
        e = ENGI_DRUM;
    else if (bank >= 2u)
        e = hx_other(bank - 2u);
    else if (p < na)
        e = 0;
    else {
        e = ENGI_FM6;
        p -= na;
    }
    if (t->eng_req != e)
        set_engine_of(t, e);
    apply_preset_to(t, p);
}
static const char *hx_name(const track_t *t)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    return e->npresets ? e->presets[t->preset % e->npresets].name : e->name;
}

/* the parameter a knob moves: id, or -1 */
static int32_t hx_knob_id(const track_t *t, uint32_t k, uint32_t fx)
{
    if (hx_drum(t) || fx)
        return k < 3u ? (int32_t)HX_FXP[k] : (int32_t)P_LEVEL;
    return ENGINES[t->eng_req % NENGINES]->knob[k];
}

static void hx_key_notes(uint32_t now)
{
    uint32_t k, ch = hx.notes ^ now;
    for (k = 0; k < 27u && ch; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((now >> k) & 1u) {
            track_t *t = &trk[hx.sel];
            hx.kvoice[k] = (uint8_t)(hx.sel + 1u);
            input_on(t, 53u + k, 100u);
        } else if (hx.kvoice[k]) {
            input_off(&trk[hx.kvoice[k] - 1u], 53u + k);
            hx.kvoice[k] = 0;
        }
    }
    hx.notes = now;
}

/* MIDI Program Change (the Hapax: Bank Select 0 / 1 = SYNTH / DRUM, then the sound's number in that kind's list; a number
 * past the list is ignored) */
static void hx_pc_poll(void)
{
    uint32_t k, v, bank;
    for (k = 0; k < NPART; k++) {
        if (!ui.mpc[k])
            continue;
        fm1_irq_off();
        v = ui.mpc[k];
        ui.mpc[k] = 0;
        bank = hx_bank[k];
        fm1_irq_on();
        v &= 127u;
        if (bank >= HX_NBANK)
            bank = hx_bank_of(&trk[k]);
        if (v < hx_count(bank))
            hx_load(&trk[k], bank, v);
    }
}

static void hx_input(void)
{
    uint32_t released, pressed = fm1_input_edges(&released), id, b, fx = (fm1_in.buttons >> panel.btn[B_FX]) & 1u, k;
    int32_t s;
    track_t *t;
    midi_seen = 0;                                      /* (the MIDI IN lights are gone) */
    hx_pc_poll();
    fm6_poll();
    if ((pressed >> panel.btn[B_FX]) & 1u)
        hx.fxturn = 0;
    if ((released >> panel.btn[B_FX]) & 1u && !hx.fxturn)       /* FX tapped: the effects screen, and back */
        hx.screen = hx.screen == HX_FX ? HX_VOICE : HX_FX;
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        if (b == B_HOME)
            hx.screen = HX_MAIN;
        else if (b == B_EDIT)
            hx.screen = HX_VOICE;
        else if (b == B_OCTDN)
            trk[hx.sel].p[P_MUTE] = !trk[hx.sel].p[P_MUTE];
    }
    if (hx.screen == HX_FX) {                           /* SELECT: the column; KNOB 1..4: its rows */
        if ((s = panel_enc(EN_SELECT)) != 0)
            hx.fxcol = (uint8_t)((hx.fxcol + 3u + (s > 0 ? 1u : 2u)) % 3u);
        for (k = 0; k < 4u; k++) {
            int32_t g = HX_FXCOL[hx.fxcol][k];
            if (!(s = panel_enc(EN_K1 + k)) || g < 0)
                continue;
            song.g[g] = (int16_t)param_fit(&GP[g], song.g[g] + s * (GP[g].max - GP[g].min > 20 ? 2 : 1));
        }
        panel_enc(EN_PRESET);
        panel_enc(EN_ALGO);
        hx_key_notes(fm1_in.notes);
        return;
    }
    if ((s = panel_enc(EN_SELECT)) != 0) {
        panic_req |= (uint8_t)(1u << hx.sel);
        hx.sel = (uint8_t)((hx.sel + NPART + (uint32_t)(s > 0 ? 1 : NPART - 1)) % NPART);
        song.sel = hx.sel;
    }
    t = &trk[hx.sel];
    if ((s = panel_enc(EN_PRESET)) != 0) {
        uint32_t d = hx_bank_of(t), n = hx_count(d);
        hx_load(t, d, (hx_index(t) + n + (uint32_t)(s % (int32_t)n)) % n);
    }
    if ((s = panel_enc(EN_ALGO)) != 0)
        hx_load(t, (hx_bank_of(t) + (s > 0 ? 1u : HX_NBANK - 1u)) % HX_NBANK, 0);   /* the next / previous bank's first sound */
    for (k = 0; k < 4u; k++) {
        int32_t id2, v;
        const param_desc_t *d;
        if (!(s = panel_enc(EN_K1 + k)))
            continue;
        if ((id2 = hx_knob_id(t, k, fx)) < 0)
            continue;
        hx.screen = HX_VOICE;
        if (fx)
            hx.fxturn = 1;
        d = param_desc_of(t->eng_req % NENGINES, (uint32_t)id2);
        v = t->p[id2] + s * (d->max - d->min > 20 ? 2 : 1);
        t->p[id2] = (int16_t)param_fit(d, v);
    }
    hx_key_notes(fm1_in.notes);
}

/* ------------------------------------------------------------ drawing --- */
static void hx_cell(int32_t x, int32_t y, int32_t w, int32_t h, const char *label, const param_desc_t *d, int32_t v,
                    uint32_t hot)
{
    char b[24];
    const char *unit;
    int32_t fill = d->max > d->min ? (v - d->min) * (w - 16) / (d->max - d->min) : 0;
    cv_rrect(x, y, w, h, 6, hot ? T_SEL : T_SURF, T_BG);
    cv_text_fit(x + 8, y + 6, &AF_S, label, hot ? T_INK : T_MID, hot ? T_SEL : T_SURF, w - 12);
    param_format(d, v, b, &unit);
    cv_text_fit(x + 8, y + 26, &AF_M, b, hot ? T_INK : T_TEXT, hot ? T_SEL : T_SURF, w - 12);
    cv_rect(x + 8, y + h - 12, w - 16, 4, T_RAISE);
    cv_rect(x + 8, y + h - 12, fill < 0 ? 0 : fill, 4, hot ? T_INK : T_THEME);
}

static void hx_draw_main(void)
{
    uint32_t row, col;
    for (row = 0; row < 2u; row++) {
        cv_begin(240, 112, T_BG);
        for (col = 0; col < 3u; col++) {
            uint32_t i = row * 3u + col, sel = i == hx.sel, mute = trk[i].p[P_MUTE];
            int32_t x = 8 + (int32_t)col * 76;
            uint16_t bg = sel ? T_SEL : T_SURF, ink = sel ? T_INK : mute ? T_DIM : T_TEXT;
            char b[16] = "VOICE ";
            fmt_int(b + 6, (int32_t)i + 1);
            cv_rrect(x, 4, 72, 104, 6, bg, T_BG);
            cv_text_fit(x + 6, 12, &AF_S, b, sel ? T_INK : T_MID, bg, 62);
            cv_text_fit(x + 6, 34, &AF_M, ENGINES[trk[i].eng_req % NENGINES]->name, ink, bg, 62);
            cv_text_fit(x + 6, 62, &AF_S, hx_name(&trk[i]), ink, bg, 62);
            if (mute)
                cv_text_fit(x + 6, 84, &AF_S, "MUTE", sel ? T_INK : T_WARN, bg, 62);
        }
        cv_blit(0, row ? 124u : 8u);
    }
}

static void hx_draw_voice(void)
{
    const track_t *t = &trk[hx.sel];
    const uint32_t drum = hx_drum(t), e = t->eng_req % NENGINES, fx = (fm1_in.buttons >> panel.btn[B_FX]) & 1u;
    char b[40] = "V", pf[40] = "CPU ";
    uint32_t i;
    fmt_int(b + 1, (int32_t)hx.sel + 1);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), ENGINES[e]->name, 8);
    str_cpy(b + str_len(b), " CH", 4);
    fmt_int(b + str_len(b), (int32_t)hx.sel + 1);
    fmt_int(pf + 4, (int32_t)(song.cpu_q8 * 100u / 256u));          /* the audio load, and the worst block so far */
    str_cpy(pf + str_len(pf), "% PK ", 6);
    fmt_int(pf + str_len(pf), (int32_t)(felucca_dbg.max_us / 1000u));
    str_cpy(pf + str_len(pf), ".", 2);
    fmt_int(pf + str_len(pf), (int32_t)(felucca_dbg.max_us / 100u % 10u));
    str_cpy(pf + str_len(pf), "ms", 3);
    str_cpy(pf + str_len(pf), " L", 3);
    fmt_int(pf + str_len(pf), (int32_t)felucca_dbg.late);
    cv_begin(240, 48, T_BG);
    cv_text_fit(8, 4, &AF_S, b, T_MID, T_BG, 110);
    cv_text_r(232, 4, &AF_S, pf, T_MID, T_BG);
    cv_text_fit(8, 20, &AF_M, hx_name(t), t->p[P_MUTE] ? T_DIM : T_TEXT, T_BG, 224);
    cv_blit(0, 0);
    if (!drum) {                                        /* FILTER, RES: the engine's own first two HOME knobs */
        cv_begin(240, 84, T_BG);
        for (i = 0; i < 2u; i++) {
            const param_desc_t *d = param_desc_of(e, ENGINES[e]->knob[i]);
            hx_cell(8 + (int32_t)i * 116, 0, 108, 80, e == 0u ? (i ? "RES" : "FILTER") : d->label, d, t->p[ENGINES[e]->knob[i]], !fx);
        }
        cv_blit(0, 52);
    }
    cv_begin(240, 96, T_BG);
    for (i = 0; i < 3u; i++)
        hx_cell(8 + (int32_t)i * 76, 0, 72, 90, HX_FXN[i], &TP[HX_FXP[i]], t->p[HX_FXP[i]], drum || fx);
    cv_blit(0, drum ? 60u : 140u);
    if (drum) {                                         /* below the FX: LEVEL */
        cv_begin(240, 80, T_BG);
        hx_cell(8, 0, 224, 70, "LEVEL (KNOB 4)", &TP[P_LEVEL], t->p[P_LEVEL], 0);
        cv_blit(0, 160);
    }
}

static void hx_draw_fx(void)
{
    uint32_t c, r;
    cv_begin(240, 30, T_BG);
    cv_text_fit(8, 4, &AF_S, "EFFECTS, SHARED BY ALL VOICES", T_MID, T_BG, 224);
    cv_text_fit(8, 16, &AF_S, "SELECT: COLUMN  KNOBS: VALUES", T_DIM, T_BG, 224);
    cv_blit(0, 0);
    for (c = 0; c < 3u; c++) {
        uint32_t on = c == hx.fxcol;
        uint16_t bg = on ? T_SEL : T_SURF;
        cv_begin(72, 200, T_BG);
        cv_rrect(0, 0, 72, 196, 6, bg, T_BG);
        cv_text_fit(6, 8, &AF_M, HX_FXCOLN[c], on ? T_INK : T_TEXT, bg, 62);
        for (r = 0; r < 4u; r++) {
            int32_t g = HX_FXCOL[c][r];
            char b[24];
            const char *unit;
            if (g < 0)
                continue;
            param_format(&GP[g], song.g[g], b, &unit);
            cv_text_fit(6, 36 + (int32_t)r * 40, &AF_S, GP[g].label, on ? T_INK : T_MID, bg, 62);
            cv_text_fit(6, 52 + (int32_t)r * 40, &AF_M, b, on ? T_INK : T_TEXT, bg, 62);
        }
        cv_blit(8u + c * 76u, 34);
    }
}

/* ---- the LEDs: every button glows dim; lit: a held key, FX on the effects screen, OCT- on a muted voice */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */
static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}
static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}
static void hx_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0};
    uint32_t k, c;
    static uint8_t ready;
    if (fm1_led_anim_on())                              /* the power-on sweep has them (main.c boot_leds) */
        return;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    led_put(nl, panel.btn[B_OCTDN], trk[hx.sel].p[P_MUTE] != 0);
    led_put(nl, panel.btn[B_FX], hx.screen == HX_FX);
    for (k = 0; k < 27u; k++)
        led_put(nl, 14u + k, (int)((fm1_in.notes >> k) & 1u));
    fm1_led_dim_level(0);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = 0;
        fm1_led_mid[c] = 0;
        fm1_led[c] = nl[c];
    }
}

static void draw_splash(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 92, 240, &AF_L, "HAPAX", T_TEXT, 1);
    draw_text_box(0, 128, 240, &AF_M, "COMPANION", T_THEME, 1);
    lcd_sync();
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything; letting go cancels it */
static void hx_draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 76, 240, &AF_M, "UPDATE MODE IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    draw_text_box(0, 150, 240, &AF_S, "LET GO TO CANCEL", T_MID, 1);
    lcd_sync();
    ui.force = 0;
}

/* the SysEx frame check main.c asks for (the web editor is gone: every frame is for the firmware update, ota_service) */
static int ed_service(void)
{
    const uint8_t *p;
    uint32_t n;
    return ota_frame_get(&p, &n) != 0;
}

static void style_apply(void)
{
    if (ui_style > ST_LINE)                             /* 2, the retired PIXEL: LINE; unknown: FLAT */
        ui_style = ui_style == 2u ? ST_LINE : ST_FLAT;
    if (ux.style != ui_style) {
        ux.style = ui_style;
        palette_apply();
        ui.force = 1;
    }
}

static void hx_draw(void)
{
    static uint8_t was_uboot;
    uint32_t i, sig = hx.sel * 31u + hx.screen * 7u + ((fm1_in.buttons >> panel.btn[B_FX]) & 1u) * 3u;
    style_apply();
    if (ui.uboot) {
        hx_draw_uboot();
        was_uboot = 1;
        return;
    }
    if (was_uboot) {                                    /* the countdown covered everything: all again */
        was_uboot = 0;
        hx.sig = 0;
    }
    sig += (song.cpu_q8 * 100u / 256u) * 977u + felucca_dbg.max_us / 100u * 31u + felucca_dbg.late;
    for (i = 0; i < NELEM(HX_FXG); i++)
        sig = sig * 16777619u + (uint16_t)song.g[HX_FXG[i]];
    sig += hx.fxcol * 5u;
    for (i = 0; i < NPART; i++) {
        const track_t *t = &trk[i];
        sig = sig * 16777619u + t->eng_req + (t->preset << 8) + ((uint32_t)t->p[P_MUTE] << 16);
        if (hx.screen == HX_VOICE && i == hx.sel) {
            uint32_t j;
            for (j = 0; j < P_COUNT; j++)
                sig = sig * 16777619u + (uint16_t)t->p[j];
        }
    }
    if (sig == hx.sig && hx.shown == hx.screen && !ui.force)
        return;
    if (hx.shown != hx.screen || !hx.sig)
        lcd_fill(0, 0, 240, 240, T_BG);
    hx.sig = sig | 1u;
    hx.shown = hx.screen;
    ui.force = 0;
    if (hx.screen == HX_MAIN)
        hx_draw_main();
    else if (hx.screen == HX_FX)
        hx_draw_fx();
    else
        hx_draw_voice();
}
