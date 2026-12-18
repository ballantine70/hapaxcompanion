/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Hapax companion changes: Copyright (C) 2026 Matt, GPL-3.0-only */
/* What the module keeps across power-offs: the settings (one flash object) and the six voices (the autosave, one flash
 * object, format "HAX1"). The sequencer's projects, the user presets and their formats are gone: the Hapax holds the
 * music. Derived from Felucca's project.c. */
#define PROJ_STORE_SIZE 3840u                  /* a whole storage object (storage.c ST_PAYLOAD_MAX) */
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}

static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[3840];                         /* (the staging of a backup object, up to a storage object: editor_backup.c) */
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */


/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if FELUCCA_FLASH
static persist_t persist_saved __attribute__((section(".pool")));
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if FELUCCA_FLASH
    persist_t p;
    uint32_t f = irq_save();
    uint32_t flash_id = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_id == 0x856014u || flash_id == 0xB36014u; /* known 1 MiB parts, else RAM-only */
    irq_restore(f);
    if (!flash_ok)
        return;
    fl_plain_window_init();                        /* flash above 0x93000 reads as plaintext through XIP
                                                    * (user sample sets are played from there) */
    {
        uint32_t k;
        for (k = 0; k < SMP_USER_SLOTS; k++)
            smp_user_scan(k);
    }
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_saved = p;
    }
#endif
}

static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t p;
    if (!persist_pending || !flash_ok || transport_busy() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    p = persist_saved;
    settings_export(&p);
    if (!memcmp(&p, &persist_saved, sizeof p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_saved = p;
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, never one of the four project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* ---- Hapax companion: the stored state is the six voices only (engine, sound, parameters, FM patch). No steps,
 * chain, motion or project slots: the Hapax holds all of that. One flash object (OBJ_AUTOSAVE), magic "HAX1". */
#define HX_MAGIC 0x31584148u
typedef struct {
    uint32_t magic, size;
    struct { int16_t p[P_COUNT]; uint8_t engine, preset; uint8_t fm6[FM6_PACKED]; } v[NPART];
    int16_t fx[9];                             /* the shared effects (midi_control.c HX_FXG's order) */
    uint32_t sum;
} hx_state_t;
_Static_assert(sizeof(hx_state_t) <= sizeof(project_store_t), "voice state does not fit the storage object");

static void hx_capture(hx_state_t *h)
{
    uint32_t i, j;
    uint32_t f = motion_guard();
    memset(h, 0, sizeof *h);
    h->magic = HX_MAGIC;
    h->size = sizeof *h;
    for (i = 0; i < NPART; i++) {
        for (j = 0; j < P_COUNT; j++)
            h->v[i].p[j] = motion_base_value(&trk[i], j);
        h->v[i].engine = trk[i].eng_req;
        h->v[i].preset = trk[i].preset;
        fm6_pack(fm6_patch[i], h->v[i].fm6);
    }
    motion_unguard(f);
    for (i = 0; i < NELEM(HX_FXG); i++)
        h->fx[i] = song.g[HX_FXG[i]];
    h->sum = proj_hash(h, sizeof *h - 4u);
}

static int hx_ok(const hx_state_t *h, int n)
{
    uint32_t i;
    if (n != (int)sizeof *h || h->magic != HX_MAGIC || h->size != sizeof *h || h->sum != proj_hash(h, sizeof *h - 4u))
        return 0;
    for (i = 0; i < NPART; i++)
        if (h->v[i].engine >= NENGINES || !ENGINES[h->v[i].engine])
            return 0;
    return 1;
}

static void hx_restore(const hx_state_t *h)
{
    uint32_t i, k;
    panic_req = (1u << NPART) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a state */
    for (k = 0; k < NPART; k++) {
        track_t *t = &trk[k];
        const uint32_t e = h->v[k].engine;
        t->eng_req = (uint8_t)e;
        t->user = 0;
        for (i = 0; i < P_COUNT; i++)
            t->p[i] = (int16_t)param_fit(param_desc_of(e, i), h->v[k].p[i]);
        t->preset = (uint8_t)(ENGINES[e]->npresets ? h->v[k].preset % ENGINES[e]->npresets : 0u);
        {
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(h->v[k].fm6, v);
            fm6_set_patch(k, v);
            fm6_adopt(k);
        }
    }
    for (i = 0; i < NELEM(HX_FXG); i++)
        song.g[HX_FXG[i]] = (int16_t)param_fit(&GP[HX_FXG[i]], h->fx[i]);
    fm1_irq_on();
    ui.force = 1;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NPART; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
    }
    for (i = 0; i < NELEM(HX_FXG); i++)
        h = as_mix(h, &song.g[HX_FXG[i]], sizeof song.g[0]);
    return h;
}

/* the voices as they were at power-on or at the last write */
static uint32_t proj_kept;
static void proj_kept_now(void) { proj_kept = autosave_sig(); }
static int proj_changed(void) { return autosave_sig() != proj_kept; }

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int autosave_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if FELUCCA_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    proj_wire_gen++;
    hx_capture((hx_state_t *)&proj_wire);
    as.err = st_save(OBJ_AUTOSAVE, &proj_wire, sizeof(hx_state_t)) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (hx_ok((const hx_state_t *)&proj_wire, n)) {
            hx_restore((const hx_state_t *)&proj_wire);
            rc = 1;
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    proj_kept_now();
    return rc;
}

#if FELUCCA_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif

