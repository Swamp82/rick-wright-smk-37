/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - what survives a power-off, and where (the platform's sectors, each with a length and a CRC):
 *
 *   settings sector   `set`: the globals, the mixer, the master, each track's program and loop number
 *   program sectors   the user's programs, PS_N to a sector (tag RWP4)
 *   blobs 0 .. 3      the session's loops, one per track, as they stand (so an unsaved phrase survives)
 *   blob 4            the session's four sounds as they stand, edits included
 *   slots 0 .. 7      the loop library: entry n of every track (a piece with what is there, a piece with four loops)
 *
 * Nothing is written while something sounds or the transport runs (an erase stops the interrupts for ~50 ms): a
 * change is marked and store_idle writes it when the instrument has been quiet for a moment.
 *
 * What 0.2 .. 0.7 left is converted once, at the first start (store_boot): the settings and the mixer to 0.8's
 * scales; the programs (rw_old.h); the eight patterns into the library, each track's steps as notes (its swing,
 * nudges, ties and transpose worked in; ratchets as one note, chance as always, switched-off steps left out, the
 * recorded knob movements dropped) and the pattern that was loaded becomes the session, with its sounds. */
#define SET_VER 0x81u
typedef struct {
    uint8_t ver, tempo, midi_ch, click;         /* midi_ch 0: any; click: CLICK_* */
    int8_t tune, oct;                           /* cents, octaves */
    uint8_t ext_off, trk;                       /* 1: a MIDI clock is ignored; the track under the keys */
    uint8_t prog[NTRK];
    uint8_t level[NTRK];                        /* the mixer (rw_mix.h): 0 .. 100, 80 = 0 dB */
    int8_t pan[NTRK];                           /* -50 .. 50 */
    uint8_t send[NTRK][NSEND];                  /* 0 .. 100 */
    uint8_t dv_type, dv_amt, dv_tone, dv_mix;   /* the drive send (rw_fx.h: 0 .. 127) */
    uint8_t m_vol, m_dj, m_drive, m_comp;       /* the master (rw_fx.h) */
    uint8_t key, scale, chord, tuning;          /* rw_scale.h */
    uint8_t new_bars, count_in, grid, quant;    /* a new loop's length (0.11: 0 is FREE); the count-in in bars (0, 1); FEEL: GRID_*, 0 .. 100 */
    uint8_t loop_no[NTRK];                      /* the library entry each track's loop is (0 .. 7) */
    uint8_t loop_mute;
    uint8_t fq[4];                              /* (0.11) the tempo a FREE loop gave: its quarter in frames, Q8, low byte
                                                 * first; 0: `tempo` as it reads. `tempo` is then its nearest BPM */
    uint8_t v013;                               /* (0.13) 0x13: its defaults were taken (a new loop's LENGTH is FREE) */
    uint8_t spare[2];
#if BOARD_SMK37
    uint8_t ph[8];                              /* (SMK) the phaser: PH_OK, DEPTH 0..127, RATE, FEEDBACK, SPREAD 0..100, STAGES
                                                 * index (2 4 6 8 10 12), COLOR, 0. A store from before has none: rw_store
                                                 * loads it without them (the settings' size up to here) and ph_apply sets them */
#endif
} set_t;
#if BOARD_SMK37
#define SET_SIZE_OLD ((uint32_t)((const uint8_t *)&set.ph - (const uint8_t *)&set))
#else
#define SET_SIZE_OLD ((uint32_t)sizeof set)
#endif
static set_t set;
static uint32_t set_fq(void) { return (uint32_t)set.fq[0] | (uint32_t)set.fq[1] << 8 | (uint32_t)set.fq[2] << 16 | (uint32_t)set.fq[3] << 24; }
static void set_fq_put(uint32_t q) { set.fq[0] = (uint8_t)q; set.fq[1] = (uint8_t)(q >> 8); set.fq[2] = (uint8_t)(q >> 16); set.fq[3] = (uint8_t)(q >> 24); }
enum { CLICK_OFF, CLICK_REC, CLICK_ON, NCLICK };
static const char *const CLICK_NAME[NCLICK] = {"OFF", "REC", "ON"};
enum { GRID_32, GRID_16, GRID_8, GRID_4, NGRID };
static const char *const GRID_NAME[NGRID] = {"1/32", "1/16", "1/8", "1/4"};
static const uint8_t GRID_TICKS[NGRID] = {TPQ / 8u, TPQ / 4u, TPQ / 2u, TPQ};
static const uint8_t PROG_START[NTRK] = {0, 1, 36, 13};   /* SHINE ON, US & THEM, HEY YOU, 1 OF THESE */

static uint32_t st_wr, st_loud;                  /* (0.15.9-q2, diagnostic) flash writes let through / with sound out */
static uint32_t st_dirty, st_t;                 /* what waits to be written (ST_*), and since when nothing changed */
enum { ST_SET = 1u, ST_SOUNDS = 2u, ST_PROG0 = 4u, ST_PROG1 = 8u, ST_LOOP0 = 16u, ST_LIB = 256u };
static void store_mark(uint32_t what) { st_dirty |= what; st_t = fm1_ms; }

static void set_start(void)
{
    uint32_t t;
    memset(&set, 0, sizeof set);
    set.ver = SET_VER; set.tempo = 120; set.click = CLICK_REC;
    for (t = 0; t < NTRK; t++) {
        set.prog[t] = PROG_START[t]; set.level[t] = 80;
        set.send[t][SEND_CHORUS] = set.send[t][SEND_ECHO] = set.send[t][SEND_ROOM] = 100;
    }
    set.dv_amt = 60; set.dv_tone = 90; set.dv_mix = 127; set.m_vol = 100; set.m_dj = 64;
    set.new_bars = 0; set.count_in = 1; set.grid = GRID_16; set.quant = 0; set.v013 = 0x13u;
}

/* ---- the programs */
#define PS_N 50u
#define PS_TAG 0x35505752u                      /* "RWP5" */
#define PS_TAG_011 0x34505752u                  /* "RWP4": 0.9.3 .. 0.11's (STRINGS read fewer values: sound_strings12) */
#define PS_TAG_092 0x33505752u                  /* "RWP3": 0.9.2's (STRINGS' TONE took the level with it: sound_untone) */
#define PS_TAG_091 0x32505752u                  /* "RWP2": 0.8 .. 0.9.1's (and STRINGS and DRUMS 6 dB lower: sound_unlift) */
#define PS_TAG_OLD 0x31505752u                  /* "RWP1": 0.2 .. 0.7's sounds */
typedef struct { uint32_t tag; uint8_t used[PS_N], pad[2]; sound_t p[PS_N]; } psect_t;
_Static_assert(sizeof(psect_t) <= SETTINGS_MAX, "a program sector outgrew its flash sector");
_Static_assert(NPSECT * PS_N >= NPROG, "too few program sectors");
static psect_t psect[NPSECT];
static int prog_is_user(uint32_t n) { return psect[n % NPROG / PS_N].used[n % NPROG % PS_N] != 0; }
static void prog_get(uint32_t n, sound_t *p)    /* program n: the user's, else the factory's, else INIT */
{
    n %= NPROG;
    if (prog_is_user(n)) *p = psect[n / PS_N].p[n % PS_N];
    else if (n < NFACT) memcpy(p, RW_BANK[n], sizeof *p);
    else { sound_init(p); memcpy(p->v + NSP, "INIT", 4); }
}
static void prog_put(uint32_t n, const sound_t *p)
{
    n %= NPROG;
    psect[n / PS_N].p[n % PS_N] = *p;
    psect[n / PS_N].used[n % PS_N] = 1;
    store_mark(ST_PROG0 << (n / PS_N));
}

/* ---- the session's sounds */
#define WS_TAG 0x34575752u                      /* "RWW4" */
#define WS_TAG_011 0x33575752u                  /* "RWW3": 0.9.3 .. 0.11's */
#define WS_TAG_092 0x32575752u                  /* "RWW2": 0.9.2's */
#define WS_TAG_091 0x31575752u                  /* "RWW1": 0.8 .. 0.9.1's */
typedef struct { uint32_t tag; uint8_t edited[NTRK]; sound_t p[NTRK]; } ws_t;
static uint8_t trk_edited[NTRK];                /* the track's sound differs from its program */

/* ---- the library */
#define LIB_TAG 0x314C5752u                     /* "RWL1" */
#define NLIB NBLOB
typedef struct { uint32_t tag; uint8_t bars[NTRK]; uint16_t n[NTRK]; } lib_head_t;
static loop_t lib_loops[NTRK] __attribute__((section(".pool")));   /* one library entry, read or about to be written */
_Static_assert(sizeof(lib_head_t) + sizeof lib_loops <= SLOT_MAX, "a library entry outgrew its slot");
static uint8_t lib_bars[NLIB][NTRK];            /* what the library holds: an entry's bars (0: no loop there) */
static int lib_read(uint32_t n)                 /* entry n into lib_loops (empty loops if there is none) */
{
    lib_head_t h;
    uint32_t t;
    if (!slot_load(n, &h, sizeof h, lib_loops, sizeof lib_loops) && h.tag == LIB_TAG) {
        for (t = 0; t < NTRK; t++) if (lib_loops[t].n > LOOP_EV || lib_loops[t].bars > LOOP_BARS) lib_loops[t].n = 0;
        return 0;
    }
    for (t = 0; t < NTRK; t++) { lib_loops[t].bars = 0; lib_loops[t].pad = 0; lib_loops[t].n = 0; }
    return -1;
}
static int lib_write(uint32_t n)                /* lib_loops into entry n (the instrument must be quiet) */
{
    lib_head_t h;
    uint32_t t;
    h.tag = LIB_TAG;
    for (t = 0; t < NTRK; t++) {
        uint32_t used = lib_loops[t].n;
        memset((uint8_t *)&lib_loops[t] + 4u + 6u * used, 0, 6u * (LOOP_EV - used));   /* (what is behind the notes: nothing) */
        h.n[t] = (uint16_t)used; h.bars[t] = used ? lib_loops[t].bars : 0u;
        lib_bars[n % NLIB][t] = h.bars[t];
    }
    return slot_save(n, &h, sizeof h, lib_loops, sizeof lib_loops);
}
/* a loop on its way into the library: a copy, written when the instrument is quiet */
static loop_t lib_wait __attribute__((section(".pool")));
static uint8_t lib_wait_on, lib_wait_n, lib_wait_trk;
static int lib_save(uint32_t n, uint32_t t)     /* track t's loop as entry n; 0 if another one still waits */
{
    if (lib_wait_on) return 0;
    loop_copy(&lib_wait, lp_now[t]);
    lib_wait_n = (uint8_t)n; lib_wait_trk = (uint8_t)t; lib_wait_on = 1;
    lib_bars[n % NLIB][t] = lib_wait.n ? lib_wait.bars : 0u;
    store_mark(ST_LIB);
    return 1;
}
static int lib_load(uint32_t n, uint32_t t)     /* entry n's loop for track t into its spare (then seq_queue) */
{
    if (lib_wait_on && lib_wait_n == n && lib_wait_trk == t) { loop_copy(lp_spare[t], &lib_wait); return 1; }
    lib_read(n);
    loop_copy(lp_spare[t], &lib_loops[t]);
    return lp_spare[t]->n != 0;
}

/* ---- 0.2 .. 0.7's formats, read once */
typedef struct {
    uint8_t version, prog, tempo, midi_ch; int8_t tune, oct; uint8_t pat, click, tprog[4], lvl[4], cho[4], dly[4], rev[4]; int8_t pan[4];
    uint8_t mute, solo, rec_q, sync_int, fx[11], fx_ok, rec_qt[4], rec_qt_ok, drv[4], dv_type, dv_amt, dv_tone, dv_mix, dv_ok;
    uint8_t m_vol, m_dj, m_drive, m_comp, m_ok, link, link_ok, sc_key, sc_scale, sc_chord, sc_tun, sc_ok;
} old_set_t;
_Static_assert(sizeof(old_set_t) == 74u, "0.7's settings were 74 bytes");
typedef struct { uint8_t note[4], vel, gate, ratch, chance, nudge; } old_step_t;
typedef struct { uint16_t len; uint8_t div, swing; int8_t transp; uint8_t mute, pad[2]; } old_trk_t;
typedef struct { uint32_t magic; old_trk_t trk[4]; old_step_t st[4][256]; uint32_t auto_magic; uint8_t lanes[4][4][260]; } old_pat_t;
typedef struct { uint8_t lvl[4], cho[4], dly[4], rev[4], drv[4]; int8_t pan[4]; uint8_t mute, solo, fx[11], dv[4], m[4]; } old_mix_t;
typedef struct { uint32_t magic; uint8_t prog[4], edited[4]; sound_t p[4]; old_mix_t mx; } old_snd_t;
_Static_assert(sizeof(old_pat_t) == 13416u && sizeof(old_snd_t) == 380u, "0.7's pattern slot");
#define OLD_PAT_TAG 0x34514553u
#define OLD_SND_TAG 0x31535752u                 /* "RWS1": sounds in 0.7's form */
#define OLD_SND_TAG2 0x32535752u                /* "RWS2": in 0.8's (a development build wrote them) */
static old_pat_t old_pat __attribute__((section(".pool")));

static uint8_t old_level(uint32_t l)            /* 0 .. 127 with 100 = 0 dB, the gain its square -> half decibels around 80 */
{
    int32_t db2;
    if (!l) return 0;
    db2 = rw_log2(l * 65536u / 100u) - (16 << 16);   /* log2 of the level, Q16; the gain is its square: 12.04 dB a doubling */
    db2 = 80 + (db2 + (db2 < 0 ? -1361 : 1361)) / 2722;
    return (uint8_t)(db2 < 1 ? 1 : db2 > 100 ? 100 : db2);
}
static uint8_t old_pct(uint32_t v) { return (uint8_t)((v > 127u ? 127u : v) * 100u / 127u); }
static void old_mixer(const uint8_t *lvl, const int8_t *pan, const uint8_t *cho, const uint8_t *dly, const uint8_t *rev, const uint8_t *drv)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) {
        set.level[t] = old_level(lvl[t]);
        set.pan[t] = (int8_t)((int32_t)pan[t] * 50 / 64);
        set.send[t][SEND_CHORUS] = old_pct(cho[t]); set.send[t][SEND_ECHO] = old_pct(dly[t]);
        set.send[t][SEND_ROOM] = old_pct(rev[t]); set.send[t][SEND_DRIVE] = old_pct(drv[t]);
    }
}
/* one old track's steps as a loop */
static void old_track(const old_pat_t *o, uint32_t t, loop_t *d)
{
    const old_trk_t *k = &o->trk[t];
    uint32_t per = TPQ / STEP_PER_QUARTER[k->div % NSTEP], steps = k->len > 256u ? 256u : k->len, total = steps * per, bars, len, rep, i, c;
    d->bars = 0; d->pad = 0; d->n = 0;
    if (!steps) return;
    /* the shortest whole number of bars the steps fill exactly, else the bars they reach into */
    for (bars = 1; bars <= LOOP_BARS && bars * BAR_TICKS % total; bars++) ;
    if (bars > LOOP_BARS) { bars = (total + BAR_TICKS - 1u) / BAR_TICKS; if (bars > LOOP_BARS) bars = LOOP_BARS; }
    len = bars * BAR_TICKS;
    for (rep = 0; rep * total < len; rep++)
        for (i = 0; i < steps; i++) {
            const old_step_t *s = &o->st[t][i];
            uint32_t at = rep * total + i * per, hold, j;
            if ((s->ratch & 0x80u) || !(s->note[0] | s->note[1] | s->note[2] | s->note[3])) continue;
            if ((i & 1u) && k->swing > 50u) at += per * 2u * (k->swing - 50u) / 100u;   /* the off step later */
            at += per * (s->nudge & 127u) / 128u;
            if (at >= len) continue;
            hold = per * (s->gate > 126u ? 127u : s->gate) / 127u;
            for (j = i; o->st[t][j % steps].gate >= 127u && j - i < steps; j++) ;   /* tied into the steps that follow */
            if (j > i) hold = (j - i) * per + per * o->st[t][j % steps].gate / 127u;
            if (!hold) hold = 1;
            if (hold > len) hold = len;
            for (c = 0; c < 4u; c++)
                if (s->note[c]) {
                    lev_t e;
                    int32_t key = (int32_t)s->note[c] + k->transp;
                    if (j > i && i && o->st[t][i - 1u].gate >= 127u) {   /* a step tied from the one before: its notes that go on are not struck again */
                        const old_step_t *b = &o->st[t][i - 1u];
                        if (b->note[0] == s->note[c] || b->note[1] == s->note[c] || b->note[2] == s->note[c] || b->note[3] == s->note[c]) continue;
                    }
                    e.at = (uint16_t)at; e.len = (uint16_t)hold; e.note = (uint8_t)(key < 0 ? 0 : key > 127 ? 127 : key);
                    e.vel = s->vel ? s->vel > 127u ? 127u : s->vel : 100u;
                    loop_insert(d, &e);
                }
        }
    if (d->n) d->bars = (uint8_t)bars;
}

/* the sounds and the loops of the session, from the blobs */
static void session_load(void)
{
    static ws_t w;
    uint32_t t;
    if (!blob_load(4, &w, sizeof w) && (w.tag == WS_TAG || w.tag == WS_TAG_011 || w.tag == WS_TAG_092 || w.tag == WS_TAG_091)) {
        for (t = 0; t < NTRK; t++) {
            if (w.tag == WS_TAG_091) sound_unlift(&w.p[t]);
            if (w.tag != WS_TAG && w.tag != WS_TAG_011) sound_untone(&w.p[t]);
            if (w.tag != WS_TAG) sound_strings12(&w.p[t]);
            live_p[t] = w.p[t]; trk_edited[t] = w.edited[t];
        }
        if (w.tag != WS_TAG) st_dirty |= ST_SOUNDS;   /* (written again in the new form) */
    } else
        for (t = 0; t < NTRK; t++) { prog_get(set.prog[t], &live_p[t]); trk_edited[t] = 0; }
    for (t = 0; t < NTRK; t++)
        if (blob_load(t, lp_now[t], sizeof(loop_t)) || lp_now[t]->n > LOOP_EV || lp_now[t]->bars > LOOP_BARS) { lp_now[t]->bars = 0; lp_now[t]->pad = 0; lp_now[t]->n = 0; }
}

/* at power-on, before the audio starts. Returns 1 when an older version's data was converted */
static int store_boot(void)
{
    static old_snd_t os;
    old_set_t o;
    uint32_t i, k, t, old = 0;
    lib_head_t h;
    seq_init();
    memset(&o, 0, sizeof o);
    for (i = 0; i < NPSECT; i++) {
        if (psect_load(i, &psect[i], sizeof psect[i]) || (psect[i].tag != PS_TAG && psect[i].tag != PS_TAG_011 && psect[i].tag != PS_TAG_092 && psect[i].tag != PS_TAG_091 && psect[i].tag != PS_TAG_OLD))
            memset(&psect[i], 0, sizeof psect[i]);
        if (psect[i].tag == PS_TAG_OLD || psect[i].tag == PS_TAG_091 || psect[i].tag == PS_TAG_092 || psect[i].tag == PS_TAG_011) {
            for (k = 0; k < PS_N; k++)
                if (psect[i].used[k]) {
                    if (psect[i].tag == PS_TAG_OLD) sound_from_old(&psect[i].p[k]);
                    if (psect[i].tag != PS_TAG_092 && psect[i].tag != PS_TAG_011) sound_unlift(&psect[i].p[k]);
                    if (psect[i].tag != PS_TAG_011) sound_untone(&psect[i].p[k]);
                    sound_strings12(&psect[i].p[k]);
                }
            st_dirty |= ST_PROG0 << i;
        }
        psect[i].tag = PS_TAG;
    }
    if ((settings_load(&set, sizeof set) && settings_load(&set, SET_SIZE_OLD)) || set.ver != SET_VER) {   /* (SMK: or one without the phaser) */
        set_start();
        if ((!settings_load(&o, sizeof o) || !settings_load(&o, sizeof o - 5u)) && o.version == 7u) {   /* (- 5: before the SCALE page) */
            old = 1;
            set.tempo = o.tempo; set.midi_ch = o.midi_ch; set.tune = o.tune; set.oct = o.oct;
            set.click = o.click == 0u ? CLICK_OFF : o.click == 2u ? CLICK_ON : CLICK_REC;   /* (its COUNT-IN: LOOP SET has it now) */
            set.ext_off = o.sync_int;
            for (t = 0; t < NTRK; t++) set.prog[t] = o.tprog[t] % NPROG;
            old_mixer(o.lvl, o.pan, o.cho, o.dly, o.rev, o.drv);
            if (o.dv_ok == 0x5Du) { set.dv_type = o.dv_type % NDV; set.dv_amt = o.dv_amt; set.dv_tone = o.dv_tone; set.dv_mix = o.dv_mix; }
            else for (t = 0; t < NTRK; t++) set.send[t][SEND_DRIVE] = 0;
            if (o.m_ok == 0x3Cu) { set.m_vol = o.m_vol; set.m_dj = o.m_dj; set.m_drive = o.m_drive; set.m_comp = o.m_comp; }
            if (o.sc_ok) {
                set.key = o.sc_key % 12u; set.scale = o.sc_scale % NSCALE; set.chord = o.sc_chord % NCHORD;
                set.tuning = o.sc_tun < 5u ? o.sc_tun : o.sc_tun == 5u ? TN_EQUAL : o.sc_tun < 9u ? o.sc_tun - 1u : TN_EQUAL;
            }
        }
        st_dirty |= ST_SET;
    }
    for (i = 0; i < NLIB; i++) {                /* the library: what is there; an old pattern becomes its entry */
        if (!slot_load(i, &h, sizeof h, lib_loops, sizeof lib_loops) && h.tag == LIB_TAG) {
            for (t = 0; t < NTRK; t++) lib_bars[i][t] = h.n[t] ? h.bars[t] : 0u;
            continue;
        }
        if (slot_load(i, &old_pat, sizeof old_pat, &os, sizeof os) || old_pat.magic != OLD_PAT_TAG) continue;
        for (t = 0; t < NTRK; t++) old_track(&old_pat, t, &lib_loops[t]);
#ifndef RW_HOST
        fm1_wdt_feed();
#endif
        lib_write(i);
        if (old && i == o.pat % NLIB) {         /* the pattern that was loaded: the session */
            for (t = 0; t < NTRK; t++) { loop_copy(lp_now[t], &lib_loops[t]); blob_save(t, lp_now[t], sizeof(loop_t)); set.loop_no[t] = (uint8_t)i; }
            if (os.magic == OLD_SND_TAG || os.magic == OLD_SND_TAG2) {
                static ws_t w;
                w.tag = WS_TAG;
                for (t = 0; t < NTRK; t++) {
                    if (os.magic == OLD_SND_TAG) sound_from_old(&os.p[t]);
                    sound_unlift(&os.p[t]); sound_untone(&os.p[t]); sound_strings12(&os.p[t]);
                    w.p[t] = os.p[t]; w.edited[t] = os.edited[t]; set.prog[t] = os.prog[t] % NPROG;
                }
                old_mixer(os.mx.lvl, os.mx.pan, os.mx.cho, os.mx.dly, os.mx.rev, os.mx.drv);
                set.dv_type = os.mx.dv[0] % NDV; set.dv_amt = os.mx.dv[1]; set.dv_tone = os.mx.dv[2]; set.dv_mix = os.mx.dv[3];
                set.m_vol = os.mx.m[0]; set.m_dj = os.mx.m[1]; set.m_drive = os.mx.m[2]; set.m_comp = os.mx.m[3];
                blob_save(4, &w, sizeof w);
            }
            old = 2;
        }
    }
    if (set.trk >= NTRK) set.trk = 0;
    if (set.new_bars > LOOP_BARS) set.new_bars = 0;
    if (set.v013 != 0x13u) { set.v013 = 0x13u; set.new_bars = 0; st_dirty |= ST_SET; }   /* (0.13: FREE, once) */
    {                                           /* a FREE tempo that is not `tempo`'s (an older firmware changed it), or no tempo at all */
        uint32_t f = set_fq();
        if (f && (f < 60u * FS * 256u / 240u || f > 60u * FS * 256u / 40u || (free_bpm10(f) + 5u) / 10u != set.tempo)) set_fq_put(0);
    }
    if (set.grid >= NGRID) set.grid = GRID_16;
    session_load();
    return old != 0;
}

/* the main loop, often: write what waits, when it is safe. `quiet`: nothing sounds, the transport stands */
static void store_idle(int quiet)
{
    static ws_t w;
    uint32_t t, i;
    if (!st_dirty || !quiet || fm1_ms - st_t < 1500u) return;
    if (st_dirty & ST_LIB) {
        st_dirty &= ~(uint32_t)ST_LIB;
        if (lib_wait_on) {
            lib_read(lib_wait_n);
            loop_copy(&lib_loops[lib_wait_trk], &lib_wait);
            lib_write(lib_wait_n);
            lib_wait_on = 0;
        }
        return;                                 /* (one write a pass: the keys are read in between) */
    }
    for (t = 0; t < NTRK; t++)
        if (st_dirty & (ST_LOOP0 << t)) {
            st_dirty &= ~(ST_LOOP0 << t);
            memset((uint8_t *)lp_spare[t], 0, sizeof(loop_t));
            loop_copy(lp_spare[t], lp_now[t]);  /* (the spare is free: nothing is queued while the transport stands) */
            blob_save(t, lp_spare[t], sizeof(loop_t));
            return;
        }
    if (st_dirty & ST_SOUNDS) {
        st_dirty &= ~(uint32_t)ST_SOUNDS;
        w.tag = WS_TAG;
        for (t = 0; t < NTRK; t++) { w.p[t] = live_p[t]; w.edited[t] = trk_edited[t]; }
        blob_save(4, &w, sizeof w);
        return;
    }
    for (i = 0; i < NPSECT; i++)
        if (st_dirty & (ST_PROG0 << i)) { st_dirty &= ~(ST_PROG0 << i); psect_save(i, &psect[i], sizeof psect[i]); return; }
    if (st_dirty & ST_SET) { st_dirty &= ~(uint32_t)ST_SET; settings_save(&set, sizeof set); }
}
