/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the pages: which four values each one holds, how a knob moves them, and how they are drawn.
 *
 *   the play page, the browser, the save dialog   the look of 0.2 .. 0.7 (rw_ui.h: the prism and its comet, four
 *                                                 cards, the curves in the band, the browser's page)
 *   every other page                              the edit layout (ui_edit, "Contour"): a small title, the page's
 *                                                 picture large in the middle - the same curves, from the sound's
 *                                                 actual values (rw_curves.h) - and four readings under it, the one
 *                                                 being turned marked; drawn as a scene (rw_scene.h)
 *
 * A slot of a page is a value of the sound (SP_*), or one of the instrument's own settings (G_*: rw_store.h set). */
enum { PG_PERFORM, PG_ENGINE, PG_OSC1, PG_OSC2, PG_VOICE, PG_OSCMOD, PG_FILTER, PG_FILTER2, PG_FENV, PG_AENV, PG_LFO, PG_LFODEST,
       PG_LFO2, PG_ARP, PG_DELAY, PG_REVERB, PG_CHORUS, PG_PHASER, PG_PHASER2, PG_DRIVE, PG_OUTPUT, PG_GLOBAL, PG_CLOCK, PG_SCALE,
       PG_MIXER, PG_BROWSER, PG_SAVE, PG_SEQ, NPAGE };
enum { G_NONE = -1, G_MIDICH = -2, G_TUNE = -3, G_CPU = -4, G_VER = -5, G_TEMPO = -6, G_CLICK = -7, G_SYNC = -8, G_KEY = -9, G_SCALE = -10,
       G_CHORD = -11, G_TUNING = -12, G_DVTYPE = -13, G_DVAMT = -14, G_DVTONE = -15, G_DVMIX = -16, G_GR = -17, G_OCT = -18,
       G_PHRATE = -19, G_PHFB = -20, G_PHDEPTH = -21, G_PHSTAGES = -22, G_PHCOLOR = -23, G_PHSPREAD = -24 };
typedef struct { const char *title, *caption; int8_t p[4]; } page_t;
static const page_t PAGE[NPAGE] = {
    [PG_PERFORM] = {"PLAY", "", {G_NONE, G_NONE, G_NONE, G_NONE}},
    [PG_ENGINE] = {"ENGINE", "WHAT MAKES THE SOUND", {SP_ENGINE, SP_E1, SP_E2, SP_E3}},
    [PG_OSC1] = {"OSC 1", "FIRST OSCILLATOR", {SP_A_SHAPE, SP_A_WIDTH, SP_A_LEVEL, SP_NOISE}},
    [PG_OSC2] = {"OSC 2", "SECOND OSCILLATOR", {SP_B_SHAPE, SP_B_WIDTH, SP_B_LEVEL, SP_B_PITCH}},
    [PG_VOICE] = {"VOICE", "HOW THE KEYS PLAY IT", {SP_PLAY, SP_STACK, SP_DETUNE, SP_GLIDE}},
    [PG_OSCMOD] = {"OSC MOD", "OSC 2 AGAINST OSC 1", {SP_SYNC, SP_CROSS, SP_B_SWEEP, SP_B_FINE}},
    [PG_FILTER] = {"FILTER", "CUTOFF: PLAY K1", {SP_RESO, SP_CONTOUR, SP_FOLLOW, SP_FILTER}},
    [PG_FILTER2] = {"FILTER +", "DRIVE AND VELOCITY", {SP_PUSH, SP_VEL_CUT, SP_VEL_LEVEL, SP_BLEND}},
    [PG_FENV] = {"FILTER ENV", "THE FILTER'S CONTOUR", {SP_C_RISE, SP_C_FALL, SP_C_HOLD, SP_C_FADE}},
    [PG_AENV] = {"AMP ENV", "THE LOUDNESS", {SP_L_RISE, SP_L_FALL, SP_L_HOLD, SP_L_FADE}},
    [PG_LFO] = {"LFO", "THE SLOW WAVE", {SP_LFO_SHAPE, SP_LFO_RATE, SP_LFO_WAIT, SP_LFO_START}},
    [PG_LFODEST] = {"LFO DEST", "MODULATION DEPTH", {SP_LFO_PITCH, SP_LFO_WIDTH, SP_LFO_CUT, SP_LFO_LEVEL}},
    [PG_LFO2] = {"LFO +", "TARGETS AND WHEELS", {SP_LFO_PITCH_ON, SP_LFO_WIDTH_ON, SP_WHEEL, SP_BEND}},
    [PG_ARP] = {"ARP", "ARP: ON / OFF", {SP_ARP, SP_ARP_STEP, SP_ARP_RANGE, SP_ARP_GATE}},
    [PG_DELAY] = {"ECHO", "THE PROGRAM'S ECHO", {SP_ECHO_TIME, SP_ECHO_FB, SP_ECHO_MIX, SP_ECHO_TONE}},
    [PG_REVERB] = {"REVERB", "THE PROGRAM'S ROOM", {SP_ROOM_TIME, SP_ROOM_DAMP, SP_ROOM_MIX, SP_ROOM_PRE}},
    [PG_CHORUS] = {"CHORUS", "THE PROGRAM'S CHORUS", {SP_CHO_RATE, SP_CHO_DEPTH, SP_CHO_MIX, G_NONE}},
    [PG_PHASER] = {"PHASER", "THE SWEEPING NOTCHES", {G_PHRATE, G_PHFB, G_PHDEPTH, G_PHCOLOR}},   /* (the SMK's: rw_phaser.h) */
    [PG_PHASER2] = {"PHASER +", "STAGES AND STEREO", {G_PHSTAGES, G_PHSPREAD, G_NONE, G_NONE}},
    [PG_DRIVE] = {"DRIVE", "THE MIXER'S DRIVE SEND", {G_DVTYPE, G_DVAMT, G_DVTONE, G_DVMIX}},
    [PG_OUTPUT] = {"OUTPUT", "THE PROGRAM'S LEVEL", {SP_DRIFT, SP_WIDE, SP_LEVEL, SP_TRIM}},
    [PG_GLOBAL] = {"GLOBAL", "THE INSTRUMENT", {G_MIDICH, G_TUNE, G_OCT, G_VER}},
    [PG_CLOCK] = {"CLOCK", "TEMPO AND SYNC", {G_TEMPO, G_CLICK, G_SYNC, G_NONE}},
    [PG_SCALE] = {"SCALE", "KEY, CHORDS, TUNING", {G_KEY, G_SCALE, G_CHORD, G_TUNING}},
    [PG_MIXER] = {"MIXER", "", {G_NONE, G_NONE, G_NONE, G_NONE}},
    [PG_BROWSER] = {"PRESETS", "", {G_NONE, G_NONE, G_NONE, G_NONE}},
    [PG_SAVE] = {"SAVE", "", {G_NONE, G_NONE, G_NONE, G_NONE}},
    [PG_SEQ] = {"LOOPS", "", {G_NONE, G_NONE, G_NONE, G_NONE}},
};
/* the play page's four knobs, per engine. (0.10) Four sets of them a track: ALGORITHM turns through the sets (it
 * stops at the first and the last, so all the way left is always the first), each track remembers its own until the
 * power goes. The first set is what the page had to 0.9; the others bring what the edit pages hold under the hands.
 * Every knob is a value its engine reads: DRUMS has no swing to offer. (0.12) STRINGS has its sustain, brightness,
 * drive, ensemble speed, LFO on the tone and detune now, and its sets are the ones first asked for; the registers,
 * TOUCH, the vibrato's rate and delay and BEND are on the edit pages they always were on (ENGINE, FILTER +, LFO,
 * LFO +) */
#define NPERF 4u
typedef struct { int8_t p; const char *label; } perf_t;
#define PERF_FX {{SP_ECHO_TIME, "ECHO TIME"}, {SP_ECHO_FB, "FEEDBACK"}, {SP_CHO_MIX, "CHORUS"}, {SP_ROOM_MIX, "REVERB"}}
#define PERF_FILTER {{SP_CONTOUR, "CONTOUR"}, {SP_C_RISE, "F ATTACK"}, {SP_C_FALL, "F DECAY"}, {SP_PUSH, "DRIVE"}}
#define PERF_MOD {{SP_LFO_RATE, "LFO RATE"}, {SP_LFO_CUT, "LFO DEPTH"}, {SP_LFO_PITCH, "VIBRATO"}, {SP_LFO_WIDTH, "PWM"}}
static const perf_t PERF[NENGINE][NPERF][4] = {
    [EG_POLY] = {{{SP_CUTOFF, "CUTOFF"}, {SP_RESO, "RESONANCE"}, {SP_L_FADE, "RELEASE"}, {SP_ECHO_MIX, "ECHO"}}, PERF_FILTER, PERF_MOD, PERF_FX},
    [EG_LEAD] = {{{SP_CUTOFF, "CUTOFF"}, {SP_RESO, "RESONANCE"}, {SP_GLIDE, "GLIDE"}, {SP_ECHO_MIX, "ECHO"}}, PERF_FILTER, PERF_MOD, PERF_FX},
    [EG_STRINGS] = {{{SP_CUTOFF, "TONE"}, {SP_E3, "ENSEMBLE"}, {SP_L_FADE, "RELEASE"}, {SP_ROOM_MIX, "REVERB"}},
                    {{SP_L_RISE, "ATTACK"}, {SP_L_HOLD, "SUSTAIN"}, {SP_BLEND, "BRIGHTNESS"}, {SP_PUSH, "DRIVE"}},
                    {{SP_LFO_PITCH, "VIBRATO"}, {SP_DRIFT, "ENS SPEED"}, {SP_LFO_CUT, "LFO > TONE"}, {SP_DETUNE, "DETUNE"}},
                    {{SP_ECHO_MIX, "ECHO"}, {SP_ECHO_TIME, "ECHO TIME"}, {SP_CHO_MIX, "CHORUS"}, {SP_ROOM_TIME, "RVB DECAY"}}},
    [EG_DRUMS] = {{{SP_E2, "TUNE"}, {SP_E3, "DECAY"}, {SP_CUTOFF, "TONE"}, {SP_PUSH, "DRIVE"}},
                  {{SP_E1, "KIT"}, {SP_LEVEL, "VOLUME"}, {SP_CHO_MIX, "CHORUS"}, {SP_ROOM_MIX, "REVERB"}},
                  {{SP_ECHO_MIX, "ECHO"}, {SP_ECHO_TIME, "ECHO TIME"}, {SP_ECHO_FB, "FEEDBACK"}, {SP_ECHO_TONE, "ECHO TONE"}},
                  {{SP_ROOM_MIX, "REVERB"}, {SP_ROOM_TIME, "RVB DECAY"}, {SP_ROOM_DAMP, "DAMPING"}, {SP_ROOM_PRE, "PREDELAY"}}},
};
static const char *const PERF_NAME[NENGINE][NPERF] = {   /* (the toast when ALGORITHM turns) */
    [EG_POLY] = {"1 PLAY", "2 FILTER", "3 MODULATION", "4 EFFECTS"},
    [EG_LEAD] = {"1 PLAY", "2 FILTER", "3 MODULATION", "4 EFFECTS"},
    [EG_STRINGS] = {"1 PLAY", "2 SHAPE", "3 MOTION", "4 EFFECTS"},
    [EG_DRUMS] = {"1 PLAY", "2 KIT", "3 ECHO", "4 ROOM"},
};
static uint8_t perf_set[NTRK];                  /* which set each track's play page shows */
static const char TRK_L[NTRK] = {'A', 'B', 'C', 'D'};
static const uint16_t TRK_C[NTRK] = {RW_GREEN, RW_BLUE, RW_YELLOW, RW_ORANGE};

/* ---- what the panel is on */
static uint32_t page = PG_PERFORM, ui_fresh = 1;
static uint32_t ui_knob_t, ui_knob_k;           /* the knob turned last, and when (| 1; 0: long ago) */
static uint32_t ui_big_t, ui_big_k;             /* (0.13) the play page's: its picture stays 1.5 s */
static const char *toast;
static uint32_t toast_t;
static void say(const char *s) { toast = s; toast_t = fm1_ms; }
static int toasting(void) { return toast && fm1_ms - toast_t < 1500u; }
static uint32_t mix_row;                        /* the mixer's row: LEVEL, PAN, the four sends, MASTER */
static uint32_t m_last, m_avg, m_max, mtr_peak, m_miss, m_late, m_isr, m_gr = 65536;   /* the meters, read four times a second */

#define TRK (set.trk % NTRK)
static sound_t *cur(void) { return &live_p[TRK]; }
/* (0.9.3) Another engine starts from its own voice (rw_params.h sp_engine_start), so the sound that was there is
 * gone from the track - and ENGINE is a knob that is turned past the engines in between. The sound from before the
 * turn is therefore kept aside: as long as nothing else was touched since (the track's sound is still exactly what
 * the last change of engine left), coming back to the engine it had brings it back whole */
static sound_t eng_was[NTRK], eng_left[NTRK];
static uint8_t eng_kept[NTRK], eng_edited[NTRK];
static void sound_set(uint32_t t, uint32_t p, int32_t v)
{
    sound_t *d = &live_p[t %= NTRK];
    v = clampi(v, 0, sp_def(d->v, p)->max);
    if (d->v[p] == v) return;
    if (p == SP_ENGINE) {
        uint32_t turning = eng_kept[t] && !memcmp(d, &eng_left[t], sizeof *d);
        if (turning && sp_engine(eng_was[t].v) == (uint32_t)v) {
            *d = eng_was[t]; trk_edited[t] = eng_edited[t]; eng_kept[t] = 0;
            store_mark(ST_SOUNDS);
            return;
        }
        if (!turning) { eng_was[t] = *d; eng_edited[t] = trk_edited[t]; eng_kept[t] = 1; }
        d->v[p] = (uint8_t)v;
        sp_engine_start(d->v);
        eng_left[t] = *d;
    } else d->v[p] = (uint8_t)v;
    trk_edited[t] = 1;
    store_mark(ST_SOUNDS);
}
static void trk_load(uint32_t t, uint32_t n)
{
    t %= NTRK; n %= NPROG;
    prog_get(n, &live_p[t]);
    set.prog[t] = (uint8_t)n; trk_edited[t] = 0;
    store_mark(ST_SET | ST_SOUNDS);
}
#if BOARD_SMK37
/* (SMK) the phaser's settings (set.ph, rw_store.h): a store without them gets the defaults here */
enum { PH_OK, PH_DEPTH, PH_RATE, PH_FB, PH_SPREAD, PH_NST, PH_COLOR };
#define PH_MAGIC 0xA5u
static void ph_apply(void)
{
    uint8_t *ph = set.ph;
    if (ph[PH_OK] != PH_MAGIC) {                /* the defaults: off, 0.3 Hz, 40 % feedback, 90 degrees, six stages, COLOR off */
        ph[PH_OK] = PH_MAGIC; ph[PH_DEPTH] = 0; ph[PH_RATE] = 35; ph[PH_FB] = 45; ph[PH_SPREAD] = 50; ph[PH_NST] = 2; ph[PH_COLOR] = 0; ph[7] = 0;
    }
    if (ph[PH_DEPTH] > 127u) ph[PH_DEPTH] = 127u;
    if (ph[PH_RATE] > 100u) ph[PH_RATE] = 100u;
    if (ph[PH_FB] > 100u) ph[PH_FB] = 100u;
    if (ph[PH_SPREAD] > 100u) ph[PH_SPREAD] = 100u;
    if (ph[PH_NST] > 5u) ph[PH_NST] = 2u;
    ph[PH_COLOR] = ph[PH_COLOR] != 0u;
    ctl_ph_depth = ph[PH_DEPTH];
    ctl_ph_step = (4870u * (uint32_t)rw_exp2((int32_t)(ph[PH_RATE] * 4797u))) >> 14;
    ctl_ph_fb = (int32_t)ph[PH_FB] * 295;       /* 100: 0.9 */
    ctl_ph_spread = (uint32_t)ph[PH_SPREAD] * 21474836u;   /* 100: half a turn */
    ctl_ph_n = 2u + 2u * ph[PH_NST];
    ctl_ph_color = ph[PH_COLOR];
}
#endif
/* the settings to the engine */
static void set_apply(void)
{
    uint32_t t;
#if BOARD_SMK37
    ph_apply();
#endif
    for (t = 0; t < NTRK; t++) mix_set(t, set.level[t], set.pan[t], set.send[t]);
    ctl_dv_type = set.dv_type; ctl_dv_amt = set.dv_amt; ctl_dv_tone = set.dv_tone; ctl_dv_mix = set.dv_mix;
    ctl_m_vol = set.m_vol; ctl_m_dj = set.m_dj; ctl_m_drive = set.m_drive; ctl_m_comp = set.m_comp;
    ctl_tempo = set.tempo; ctl_free_q8 = set_fq(); ctl_tune8 = set.tune * 256 / 100; ctl_fx_trk = TRK;
    sq_mute = set.loop_mute;
    if (sc_key != set.key || sc_scale != set.scale || sc_chord != set.chord) ctl_panic = 1;   /* (a held chord would not find its notes again) */
    sc_key = set.key; sc_scale = set.scale; sc_chord = set.chord;
    if (sc_tuning != set.tuning || !tun16[127]) { sc_tuning = set.tuning; scale_tune(); }
}
static void set_changed(void) { store_mark(ST_SET); set_apply(); }

/* ---- a slot's reading, a slot turned */
typedef struct { const char *label; char val[16]; const char *unit; uint32_t present; } rd_t;
static int32_t page_slot(uint32_t pg, uint32_t i)
{
    return pg == PG_PERFORM ? PERF[sp_engine(cur()->v)][perf_set[set.trk % NTRK] % NPERF][i & 3u].p : PAGE[pg % NPAGE].p[i & 3u];
}
static void fmt_pct127(char *s, uint32_t v) { fmt_u(s, (v * 100u + 63u) / 127u); }
static void fmt_tempo(char *s)                  /* (0.11) a FREE loop's tempo shows its tenth: 96.4 */
{
    uint32_t f = set_fq(), b = free_bpm10(f);
    if (ctl_ext_quarter) fmt_u(s, 60u * FS / ctl_ext_quarter);
    else if (f) { fmt_u(s, b / 10u); scat(s, "."); fmt_u(s + slen(s), b % 10u); }
    else fmt_u(s, set.tempo);
}
static void rd_get(uint32_t pg, uint32_t i, rd_t *r)
{
    static const char *const DL[4] = {"TYPE", "DRIVE", "TONE", "MIX"};
    static const char *const DVN[NDV] = {"OVERDRV", "DIST", "FUZZ", "CRUSH"};
    const uint8_t *sv = cur()->v;
    int32_t p = page_slot(pg, i);
    r->label = ""; r->val[0] = 0; r->unit = ""; r->present = 0;
    if (p == G_NONE) return;
    if (p >= 0) {
        if (p >= SP_E1 && p <= SP_E3 && sp_engine(sv) == EG_POLY) return;   /* (the poly voice has no values of its own) */
        r->present = 1;
        r->label = pg == PG_PERFORM ? PERF[sp_engine(sv)][perf_set[set.trk % NTRK] % NPERF][i & 3u].label : sp_def(sv, (uint32_t)p)->label;
        if (pg == PG_PERFORM && p == SP_CUTOFF && sp_engine(sv) >= EG_STRINGS) { fmt_u(r->val, (sv[p] * 100u + 127u) / 254u); r->unit = "%"; }
        else r->unit = sp_text(sv, (uint32_t)p, sv[p], r->val);
        return;
    }
    r->present = 1;
    switch (p) {
    case G_MIDICH: r->label = "MIDI CH"; if (set.midi_ch) fmt_u(r->val, set.midi_ch); else scat(r->val, "ANY"); break;
    case G_TUNE: r->label = "TUNE"; if (set.tune < 0) { scat(r->val, "-"); fmt_u(r->val + 1, (uint32_t)-set.tune); } else { scat(r->val, set.tune ? "+" : ""); fmt_u(r->val + slen(r->val), (uint32_t)set.tune); } r->unit = "CENT"; break;
    case G_OCT: r->label = "OCTAVE"; if (set.oct < 0) { scat(r->val, "-"); fmt_u(r->val + 1, (uint32_t)-set.oct); } else { scat(r->val, set.oct ? "+" : ""); fmt_u(r->val + slen(r->val), (uint32_t)set.oct); } break;
    case G_VER: r->label = "VERSION"; scat(r->val, APP_VER); break;
    case G_TEMPO: r->label = "TEMPO"; fmt_tempo(r->val); r->unit = "BPM"; break;
    case G_CLICK: r->label = "CLICK"; scat(r->val, CLICK_NAME[set.click % NCLICK]); break;
    case G_SYNC: r->label = "SYNC"; scat(r->val, set.ext_off ? "OWN" : "AUTO"); break;
    case G_KEY: r->label = "KEY"; scat(r->val, KEY_NAME[set.key % 12u]); break;
    case G_SCALE: r->label = "SCALE"; scat(r->val, SCALE_NAME[set.scale % NSCALE]); break;
    case G_CHORD: r->label = "CHORD"; scat(r->val, CHORD_NAME[set.chord % NCHORD]); break;
    case G_TUNING: r->label = "TUNING"; scat(r->val, TUNING_NAME[set.tuning % NTUNING]); break;
    case G_DVTYPE: r->label = DL[0]; scat(r->val, DVN[set.dv_type % NDV]); break;
    case G_DVAMT: r->label = DL[1]; fmt_pct127(r->val, set.dv_amt); r->unit = "%"; break;
    case G_DVTONE: r->label = DL[2]; fmt_pct127(r->val, set.dv_tone); r->unit = "%"; break;
    case G_DVMIX: r->label = DL[3]; fmt_pct127(r->val, set.dv_mix); r->unit = "%"; break;
#if BOARD_SMK37
    case G_PHRATE: r->label = "RATE"; fmt_u(r->val, set.ph[PH_RATE]); r->unit = "%"; break;   /* (0.05 .. 8 Hz) */
    case G_PHFB: r->label = "FEEDBACK"; fmt_u(r->val, set.ph[PH_FB]); r->unit = "%"; break;
    case G_PHDEPTH: r->label = "DEPTH"; fmt_pct127(r->val, set.ph[PH_DEPTH]); r->unit = "%"; break;
    case G_PHCOLOR: r->label = "COLOR"; scat(r->val, set.ph[PH_COLOR] ? "ON" : "OFF"); break;
    case G_PHSTAGES: r->label = "STAGES"; fmt_u(r->val, 2u + 2u * set.ph[PH_NST]); break;
    case G_PHSPREAD: r->label = "SPREAD"; fmt_u(r->val, set.ph[PH_SPREAD]); r->unit = "%"; break;
#endif
    default: r->present = 0; break;
    }
}
static void set_step(uint8_t *v, int32_t e, int32_t lo, int32_t hi) { *v = (uint8_t)clampi((int32_t)*v + e, lo, hi); }
static void rd_turn(uint32_t pg, uint32_t i, int32_t e)
{
    static uint32_t last[4];
    int32_t p = page_slot(pg, i);
    uint32_t dt = fm1_ms - last[i & 3u];
    last[i & 3u] = fm1_ms;
    if (p == G_NONE) return;
    ui_knob_k = i; ui_knob_t = fm1_ms | 1u;
    if (pg == PG_PERFORM) { ui_big_k = i; ui_big_t = fm1_ms | 1u; }
    if (p >= 0) {
        const uint8_t *sv = cur()->v;
        if (p >= SP_E1 && p <= SP_E3 && sp_engine(sv) == EG_POLY) return;
        if (sp_def(sv, (uint32_t)p)->max > 48u) e *= dt < 25u ? 4 : dt < 60u ? 2 : 1;   /* a long range: a quick turn goes further */
        sound_set(TRK, (uint32_t)p, (int32_t)sv[p] + e);
        return;
    }
    switch (p) {
    case G_MIDICH: set_step(&set.midi_ch, e, 0, 16); break;
    case G_TUNE: set.tune = (int8_t)clampi(set.tune + e, -50, 50); break;
    case G_OCT: set.oct = (int8_t)clampi(set.oct + e, -3, 3); break;
    case G_TEMPO: if (!ctl_ext_quarter) { set_step(&set.tempo, e, 40, 240); set_fq_put(0); } break;   /* (a turn: whole BPM again) */
    case G_CLICK: set_step(&set.click, e, 0, NCLICK - 1); break;
    case G_SYNC: set_step(&set.ext_off, e, 0, 1); if (set.ext_off) ctl_ext_quarter = 0; break;
    case G_KEY: set_step(&set.key, e, 0, 11); break;
    case G_SCALE: set_step(&set.scale, e, 0, NSCALE - 1); break;
    case G_CHORD: set_step(&set.chord, e, 0, NCHORD - 1); break;
    case G_TUNING: set_step(&set.tuning, e, 0, NTUNING - 1); break;
    case G_DVTYPE: set_step(&set.dv_type, e, 0, NDV - 1); break;
    case G_DVAMT: set_step(&set.dv_amt, e * (dt < 60u ? 2 : 1), 0, 127); break;
    case G_DVTONE: set_step(&set.dv_tone, e * (dt < 60u ? 2 : 1), 0, 127); break;
    case G_DVMIX: set_step(&set.dv_mix, e * (dt < 60u ? 2 : 1), 0, 127); break;
#if BOARD_SMK37
    case G_PHRATE: set_step(&set.ph[PH_RATE], e * (dt < 60u ? 2 : 1), 0, 100); break;
    case G_PHFB: set_step(&set.ph[PH_FB], e * (dt < 60u ? 2 : 1), 0, 100); break;
    case G_PHDEPTH: set_step(&set.ph[PH_DEPTH], e * (dt < 25u ? 4 : dt < 60u ? 2 : 1), 0, 127); break;
    case G_PHCOLOR: set.ph[PH_COLOR] = e > 0; break;   /* right: on, left: off */
    case G_PHSTAGES: set_step(&set.ph[PH_NST], e, 0, 5); break;
    case G_PHSPREAD: set_step(&set.ph[PH_SPREAD], e * (dt < 60u ? 2 : 1), 0, 100); break;
#endif
    default: return;
    }
    set_changed();
}

/* ---- the mixer's rows */
static const char *const MIX_ROW[7] = {"LEVEL", "PAN", "SEND CHORUS", "SEND ECHO", "SEND ROOM", "SEND DRIVE", "MASTER"};
static void mix_get(uint32_t i, rd_t *r, int32_t *bar, int32_t *mid)   /* bar 0 .. 100 of the picture; mid: it grows from the middle */
{
    static const char *const ML[NTRK] = {"A", "B", "C", "D"}, *const MM[4] = {"VOLUME", "FILTER", "DRIVE", "COMP"};
    r->present = 1; r->val[0] = 0; r->unit = ""; *mid = 0;
    if (mix_row == 6u) {
        const uint8_t v = i == 0u ? set.m_vol : i == 1u ? set.m_dj : i == 2u ? set.m_drive : set.m_comp;
        r->label = MM[i];
        if (i == 1u) {
            int32_t d = (int32_t)v - 64;
            if (d > -2 && d < 2) scat(r->val, "OFF"); else { scat(r->val, d < 0 ? "LP " : "HP "); fmt_u(r->val + 3, (uint32_t)(d < 0 ? -d : d)); }
            *bar = v * 100 / 128; *mid = 1;
        } else if (i == 0u) { fmt_u(r->val, v); *bar = v * 100 / 127; }
        else { fmt_pct127(r->val, v); r->unit = "%"; *bar = v * 100 / 127; }
        return;
    }
    r->label = ML[i];
    if (mix_row == 0u) {                        /* half a decibel a step around 80 */
        int32_t d = ((int32_t)set.level[i] - 80) * 5;
        *bar = set.level[i];
        if (!set.level[i]) scat(r->val, "OFF");
        else { if (d) scat(r->val, d < 0 ? "-" : "+"); if (d < 0) d = -d; sp_put_tenths(r->val + slen(r->val), (uint32_t)d); r->unit = "DB"; }
    } else if (mix_row == 1u) {
        int32_t pn = set.pan[i];
        if (!pn) scat(r->val, "C"); else { scat(r->val, pn < 0 ? "L" : "R"); fmt_u(r->val + 1, (uint32_t)(pn < 0 ? -pn : pn)); }
        *bar = pn + 50; *mid = 1;
    } else { fmt_u(r->val, set.send[i][mix_row - 2u]); r->unit = "%"; *bar = set.send[i][mix_row - 2u]; }
}
static void mix_turn(uint32_t i, int32_t e)
{
    ui_knob_k = i; ui_knob_t = fm1_ms | 1u;
    if (mix_row == 6u) set_step(i == 0u ? &set.m_vol : i == 1u ? &set.m_dj : i == 2u ? &set.m_drive : &set.m_comp, e, 0, 127);
    else if (mix_row == 0u) set_step(&set.level[i], e, 0, 100);
    else if (mix_row == 1u) set.pan[i] = (int8_t)clampi(set.pan[i] + e, -50, 50);
    else set_step(&set.send[i][mix_row - 2u], e * 2, 0, 100);
    set_changed();
}

/* ---- the browser: three factory banks and the user's (only what is there is shown) */
#define NBANK 4u
static const uint8_t BANK_AT[NBANK + 1u] = {0, 24, NSONG, NFACT, NPROG};
static const char *const BANK_NAME[NBANK] = {"BANK 1 / DAWN", "BANK 2 / PRISM", "BANK 3 / BEAT", "BANK 4 / USER"};
static const char *const BANK_WORD[NBANK] = {"DAWN", "PRISM", "BEAT", "USER"};
static uint32_t br_slot, br_keep_prog, br_keep_edit, br_bank_t;
static sound_t br_keep;
static int br_shown(uint32_t n) { return n < NFACT || prog_is_user(n); }
static uint32_t bank_no(uint32_t n) { uint32_t b = 0; while (b + 1u < NBANK && n >= BANK_AT[b + 1u]) b++; return b; }
static uint32_t br_step(uint32_t n, int32_t e)
{
    uint32_t k, guard;
    for (k = (uint32_t)(e < 0 ? -e : e); k; k--)
        for (guard = NPROG; guard; guard--) {
            n = (n + (e < 0 ? NPROG - 1u : 1u)) % NPROG;
            if (br_shown(n)) break;
        }
    return n;
}
static void bank_of(uint32_t n, uint32_t *count, uint32_t *pos)
{
    uint32_t b = bank_no(n), i, c = 0;
    *pos = 0;
    for (i = BANK_AT[b]; i < BANK_AT[b + 1u]; i++) if (br_shown(i)) { if (i == n) *pos = c; c++; }
    *count = c;
}
static void browser_open(void)
{
    br_keep = *cur(); br_keep_prog = set.prog[TRK] % NPROG; br_keep_edit = trk_edited[TRK];
    br_slot = br_keep_prog;
    page = PG_BROWSER;
}
static void browser_show(uint32_t n) { br_slot = n % NPROG; prog_get(br_slot, cur()); }   /* heard at once, kept by SEL */
static void browser_close(int keep)
{
    if (keep) trk_load(TRK, br_slot);
    else { *cur() = br_keep; trk_edited[TRK] = (uint8_t)br_keep_edit; }
    page = PG_PERFORM;
}
static void browser_bank(int32_t e)
{
    uint32_t b = bank_no(br_slot), guard;
    for (guard = NBANK; guard; guard--) {
        uint32_t i;
        b = (b + (e < 0 ? NBANK - 1u : 1u)) % NBANK;
        for (i = BANK_AT[b]; i < BANK_AT[b + 1u]; i++) if (br_shown(i)) { browser_show(i); br_bank_t = fm1_ms | 1u; return; }
    }
}

/* ---- the save dialog: a place in the user's bank, a name */
static uint32_t sv_slot, sv_field, sv_cur;
static char sv_name[SOUND_NAME + 1u];
static void save_open(void)
{
    uint32_t i, n = set.prog[TRK] % NPROG;
    if (n < NFACT) { n = NFACT; while (n + 1u < NPROG && prog_is_user(n)) n++; }   /* a factory program: the first free place */
    sv_slot = n; sv_field = 0; sv_cur = 0;
    for (i = 0; i < SOUND_NAME; i++) { uint8_t c = cur()->v[NSP + i]; sv_name[i] = (char)(c >= 32u && c < 96u ? c : ' '); }
    sv_name[SOUND_NAME] = 0;
    page = PG_SAVE;
}
static void save_do(void)
{
    uint32_t i;
    for (i = 0; i < SOUND_NAME; i++) cur()->v[NSP + i] = (uint8_t)sv_name[i];
    prog_put(sv_slot, cur());
    eng_kept[TRK] = 0;                          /* (saved: this is the program now) */
    set.prog[TRK] = (uint8_t)sv_slot; trk_edited[TRK] = 0;
    store_mark(ST_SET | ST_SOUNDS);
    say("SAVED");
    page = PG_PERFORM;
}

#include "rw_curves.h"
static void curves_of(rw_curves_t *q)
{
    q->pv = q->fx = cur()->v; q->eng = sp_engine(cur()->v);
    q->quarter_ms = ctl_ext_quarter ? ctl_ext_quarter * 1000u / FS : 60000u / (set.tempo ? set.tempo : 120u);
    q->dv_type = set.dv_type; q->dv_amt = set.dv_amt; q->drum = dr_ui_last[TRK];
    {                                           /* (0.13) the play page's picture: the knob turned in the last 1.5 s, else the set's first */
        const perf_t *ps = PERF[q->eng][perf_set[TRK] % NPERF];
        if (ui_big_t && (fm1_ms | 1u) - ui_big_t >= 1500u) ui_big_t = 0;
        q->big = ps[ui_big_t ? ui_big_k & 3u : 0u].p;
    }
}
static void head_tag(char *tag)                 /* A 007* */
{
    tag[0] = TRK_L[TRK]; tag[1] = ' ';
    fmt_nn(tag + 2, set.prog[TRK] % NPROG + 1u, 3);
    if (trk_edited[TRK]) scat(tag, "*");
}

/* ================= the play page, the browser, the save dialog ================= */
static uint32_t pr_lvl, pr_ph;
/* the two prisms' story (rw_ui.h): the comet in silence; a key: a pulse runs from the left edge to the prism in
 * 170 ms and leaves the line; when it hits, the rainbow, by the output's level; let go: the rainbow fades (450 ms),
 * the line draws back and thins (750 ms), the comet goes on from there */
static uint32_t prism_story(uint32_t mid, uint32_t *k_prism)
{
    static uint32_t st, st_t, q0, grow_t, pr_t;
    uint32_t on, el = fm1_ms - st_t;
    if (fm1_ms - pr_t >= 100u) {                /* the rays follow the output's peak: up at once, down a step a read */
        static const uint16_t PR_AT[6] = {200, 700, 2000, 4500, 9000, 15000};   /* of 32768: about -44 .. -7 dBFS */
        uint32_t pk = ui_prism_peak, l = 0, keep = 0;
        ui_prism_peak = 0; pr_t = fm1_ms;
        while (l < 6u && pk > PR_AT[l]) l++;
        while (keep < 6u && pk > PR_AT[keep] * 5u / 8u) keep++;   /* (4 dB of hysteresis) */
        pr_lvl = l > pr_lvl ? l : keep < pr_lvl ? pr_lvl - 1u : pr_lvl;
    }
    on = ui_keys_down || (sq_run && pr_lvl >= 2u);
    switch (st) {
    case 0:
        if (on) {
            if (rw_idle_side == 1u) *k_prism = 0;
            rw_idle_side = 0; st = 1; st_t = fm1_ms; q0 = 0; rw_line_q = 1; rw_line_floor = 256;
        }
        break;
    case 1:
        rw_line_q = q0 + el * 256u / 170u;
        rw_line_floor = rw_line_floor + 64u > 256u ? 256u : rw_line_floor + 64u;
        if (rw_line_q >= 256u) { rw_line_q = 256; rw_line_floor = 256; st = 2; rw_ray_grow = 64; grow_t = fm1_ms; }
        break;
    case 2:
        if (fm1_ms - grow_t >= 50u) {
            grow_t = fm1_ms;
            rw_ray_grow = rw_ray_grow + 64u > 256u ? 256u : rw_ray_grow + 64u;
            rw_ray_dim = rw_ray_dim + 64u > 256u ? 256u : rw_ray_dim + 64u;
        }
        if (!on) { st = 3; st_t = fm1_ms - (256u - rw_ray_dim) * 450u / 256u; }
        break;
    case 3:
        if (on) { st = 2; break; }
        if (el >= 450u) { rw_ray_dim = 0; st = 4; st_t = fm1_ms; } else rw_ray_dim = 256u - el * 256u / 450u;
        break;
    default:
        if (on) { st = 1; q0 = rw_line_q; st_t = fm1_ms; break; }
        if (el >= 750u) { st = 0; pr_ph = (mid * 40u >> 8) / 6u; rw_idle_side = 0; rw_idle_t = fm1_ms; rw_line_q = 0; rw_line_floor = 256; rw_ray_dim = 256; }
        else { rw_line_q = 256u - el * 216u / 750u; rw_line_floor = 256u - el * 256u / 750u; }
        break;
    }
    rw_ray_lvl = st == 2u || st == 3u ? (int32_t)(pr_lvl ? pr_lvl : 1u) : 0;
    if (st == 4u) rw_ray_dim = 0;
    return (uint32_t)rw_ray_lvl * 64u + (rw_ray_lvl ? rw_ray_dim / 52u * 8u + rw_ray_grow / 64u : 0u);   /* what the rays' strip shows */
}
static void draw_classic(void)
{
    static uint32_t k_hdr, k_card[4], k_band, k_foot, k_body, k_rule = 1, k_prism, mode = 0xFFu, t_last, t_curve, t_beam, t_fan;
    uint32_t i, h, sent = 0, rays, eng = sp_engine(cur()->v), pr_on = page == PG_PERFORM;
    uint16_t accent = RW_ENGINE_C[eng], tc = accent;
    char title[24], sub[40], tag[12];
    if (!ui_fresh && fm1_ms - t_last < 30u) return;
    t_last = fm1_ms;
    if (ui_fresh || page != mode) {
        ui_fresh = 0; mode = page;
        k_hdr = k_band = k_foot = k_body = k_prism = 0;
        for (i = 0; i < 4u; i++) k_card[i] = 0;
        scene_forget();
    }
    title[0] = sub[0] = tag[0] = 0;
    sound_name(sub, cur()->v);
    head_tag(tag);
    if (page == PG_PERFORM) scat(title, ENGINE_NAME[eng]);
    else if (page == PG_BROWSER) {
        uint32_t c, at;
        bank_of(br_slot, &c, &at);
        if (br_bank_t && (fm1_ms | 1u) - br_bank_t < 1000u) scat(title, BANK_WORD[bank_no(br_slot)]);   /* the bank just chosen: its name */
        else { br_bank_t = 0; scat(title, "PRESETS"); }
        sub[0] = 0; scat(sub, BANK_NAME[bank_no(br_slot)]);
        fmt_nn(tag, at + 1u, 3); scat(tag, "/"); fmt_nn(tag + 4, c, 3);
        tc = RW_CREAM;
    } else { scat(title, "SAVE"); sub[0] = 0; scat(sub, "STORE CURRENT SOUND"); tag[0] = 0; tc = RW_YELLOW; }
    rays = prism_story(page == PG_BROWSER ? RW_BO_MID : RW_HP_MID, &k_prism);
    rw_hdr_dots = pr_on ? (int32_t)(perf_set[TRK] % NPERF) : -1;
    h = rw_hash(rw_hash(rw_hash(tc + pr_on * 977u + (uint32_t)(rw_hdr_dots + 1) * 7919u, title), sub), tag) | 1u;
    if (h != k_hdr) {
        k_hdr = h; sent++;
        rw_header(title, tc, sub, tag, pr_on ? (int32_t)pr_lvl : page == PG_BROWSER ? -2 : -1, pr_ph);
        k_rule = 1; k_prism = pr_on ? rays + 1u : 0u; t_fan = fm1_ms;
    } else if (pr_on && (k_prism != rays + 1u || (rw_ray_lvl && pr_lvl && fm1_ms - t_fan >= 200u))) {   /* the rays: a change, or their flicker */
        k_prism = rays + 1u; t_fan = fm1_ms; rw_prism_fan(title, tc, (int32_t)pr_lvl, pr_ph);
    } else if (pr_on && !rw_line_q) {           /* silence: the one pulse a step on, left of the prism or right of it */
        uint32_t w = rw_idle_step(&pr_ph, RW_HP_MID, RW_ECG_W, fm1_ms);
        if (w == 0u) rw_prism_beam(title, tc, (int32_t)pr_lvl, pr_ph);
        else if (w == 1u) rw_prism_ecg(title, tc, (int32_t)pr_lvl, pr_ph);
    } else if (pr_on && fm1_ms - t_beam >= 50u) { t_beam = fm1_ms; pr_ph++; rw_prism_beam(title, tc, (int32_t)pr_lvl, pr_ph); }

    if (page == PG_PERFORM) {
        knob_view_t k[4];
        uint32_t age = (fm1_ms | 1u) - ui_knob_t, lvl = !ui_knob_t ? 0u : age < 160u ? 3u : age < 320u ? 2u : age < 480u ? 1u : 0u;
        int32_t seg = -1;
        rw_curves_t q;
        for (i = 0; i < 4u; i++) {
            rd_t r;
            rd_get(page, i, &r);
            memset(&k[i], 0, sizeof k[i]);
            k[i].label = r.label; k[i].present = (int32_t)r.present;
            sp_put_word(k[i].value, r.val); sp_put_word(k[i].unit, r.unit);
            h = rw_hash(rw_hash(rw_hash(accent + r.present * 7u, k[i].label), k[i].value), k[i].unit) | 1u;
            if (h != k_card[i]) { k_card[i] = h; sent++; rw_card(i, &k[i], accent); }
        }
        /* the spectrum rule answers the knob just turned, in the card's colour, and fades in half a second */
        if (!lvl) ui_knob_t = 0;
        else for (i = 0; i < 6u; i++) if (RW_SPECTRUM[i] == accent && k[ui_knob_k & 3u].present) seg = (int32_t)i;
        h = lvl && seg >= 0 ? 2u + lvl + ((uint32_t)seg << 4) + ((ui_knob_k & 3u) << 8) : 1u;
        if (h != k_rule) { k_rule = h; rw_rule(seg, ui_knob_k, lvl); }
        /* the sound's own curves: never in a pass that sent a card or the header, at most 15 a second */
        curves_of(&q);
        h = (rw_curves_key(page, &q) * 31u + accent) | 1u;
        if (h != k_band && (!k_band || (!sent && fm1_ms - t_curve >= 66u))) { k_band = h; t_curve = fm1_ms; rw_curves(page, &q, accent); }
    } else if (page == PG_BROWSER) {
        rw_browser_t b;
        sound_t q;
        uint32_t c, at;
        bank_of(br_slot, &c, &at);
        fmt_nn(b.num, br_slot + 1u, 3);
        sound_name(b.name, cur()->v);
        b.engine = ENGINE_NAME[eng];
        b.state = br_slot == br_keep_prog ? "LOADED" : "PREVIEW";
        prog_get(br_step(br_slot, -1), &q); sound_name(b.prev, q.v);
        prog_get(br_step(br_slot, 1), &q); sound_name(b.next, q.v);
        b.accent = accent; b.pos = at; b.count = c; b.plvl = (int32_t)pr_lvl; b.pph = pr_ph;
        h = rw_hash(rw_hash(rw_hash(rw_hash(br_slot * 977u + eng + c * 131u, b.name), b.state), b.next), b.prev) | 1u;
        if (h != k_body) { k_body = h; rw_browser(&b); k_prism = rays + 1u; t_fan = fm1_ms; }
        else if (!sent && fm1_ms - t_fan >= 100u && (k_prism != rays + 1u || (rw_ray_lvl && pr_lvl && fm1_ms - t_fan >= 200u))) {
            k_prism = rays + 1u; t_fan = fm1_ms; rw_bo_fan_strip((int32_t)pr_lvl, pr_ph);
        } else if (!sent && !rw_line_q) {
            uint32_t w = rw_idle_step(&pr_ph, RW_BO_MID, RW_BO_EW, fm1_ms);
            if (w == 0u) rw_bo_beam_strip((int32_t)pr_lvl, pr_ph);
            else if (w == 1u) rw_bo_ecg_strip((int32_t)pr_lvl, pr_ph);
        } else if (!sent && fm1_ms - t_beam >= 50u) { t_beam = fm1_ms; pr_ph++; rw_bo_beam_strip((int32_t)pr_lvl, pr_ph); }
    } else {
        static char there[SOUND_NAME + 2u];
        rw_save_t s;
        sound_t q;
        fmt_nn(s.dest, sv_slot + 1u, 3);
        for (i = 0; i <= SOUND_NAME; i++) s.name[i] = sv_name[i];
        s.bank = "USER BANK";
        if (prog_is_user(sv_slot)) { prog_get(sv_slot, &q); sound_name(there, q.v); s.there = there; } else s.there = "EMPTY";
        s.hint = sv_field ? "ALGO: POS  SELECT: CHAR" : "SEL: NAME  SELECT: SLOT";
        s.field = sv_field; s.cursor = sv_cur;
        h = rw_hash(rw_hash(sv_slot * 977u + sv_field * 31u + sv_cur, s.name), s.there) | 1u;
        if (h != k_body) { k_body = h; rw_save(&s); }
    }
    {
        char f[48];
        uint16_t fc = RW_MUTED;
        f[0] = 0;
        if (toasting()) { scat(f, toast); fc = RW_ORANGE; }
        else if (page == PG_BROWSER) scat(f, "PRESETS:SCROLL  SEL:LOAD  SELECT:BANK");
        else if (page == PG_SAVE) scat(f, "SAVE: STORE   HOME: CANCEL");
        else {
            if (ctl_latch >> TRK & 1u) scat(f, "HOLD  ");
            if (cur()->v[SP_ARP]) scat(f, "ARP  ");
            if (sq_rec == RS_WRITING) scat(f, "REC  "); else if (sq_run) scat(f, "PLAY  ");
            if (set.oct) { scat(f, "OCT"); scat(f, set.oct < 0 ? "-" : "+"); fmt_u(f + slen(f), (uint32_t)(set.oct < 0 ? -set.oct : set.oct)); scat(f, "  "); }
            if (f[0]) { f[slen(f) - 2u] = 0; fc = RW_CREAM; }
            else scat(f, "ALGO: KNOBS  SELECT: TRACK");
        }
        h = rw_hash(fc, f) | 1u;
        if (h != k_foot) { k_foot = h; if (page == PG_BROWSER && !toasting()) rw_footer_small(f, fc); else rw_footer(f, fc); }
    }
}

/* ================= the edit layout ================= */
static const strip_t EDIT_STRIPS[] = {{0, 32, 0}, {32, 108, 1}, {140, 40, 0}, {180, 40, 0}, {220, 20, 0}};
static uint16_t page_accent(uint32_t pg)
{
    switch (pg) {
    case PG_DELAY: return RW_ORANGE;
    case PG_REVERB: return RW_BLUE;
    case PG_CHORUS: case PG_PHASER: case PG_PHASER2: return RW_VIOLET;
    case PG_DRIVE: return RW_RED;
    case PG_GLOBAL: case PG_MIXER: return RW_CREAM;
    case PG_CLOCK: case PG_SCALE: return RW_GREEN;
    default: return RW_ENGINE_C[sp_engine(cur()->v)];
    }
}
static const char *page_hint(uint32_t pg)
{
    if (pg == PG_ARP) return "ARP: ON/OFF   SEL: HOLD";
    if (pg == PG_GLOBAL) return "SEL: RESET METER  GLO: NEXT";
    if (pg == PG_MIXER) return "SELECT: ROW   HOME: PLAY";
    if (pg >= PG_ENGINE && pg <= PG_FILTER2) return "EDIT: NEXT   HOME: PLAY";
    if (pg == PG_FENV || pg == PG_AENV) return "ENV: NEXT   HOME: PLAY";
    if (pg >= PG_LFO && pg <= PG_LFO2) return "LFO: NEXT   HOME: PLAY";
    if (pg >= PG_DELAY && pg <= PG_PHASER2) return "FX: NEXT   HOME: PLAY";
    return "GLO: NEXT   HOME: PLAY";
}
static void frame_head(const char *title, uint16_t tc, const char *right)
{
    g_text(12, 6, &FONT_S, title, tc);
    host_fits(228 - text_w(&FONT_S, right) - 12 - text_w(&FONT_S, title) - 6, 0, right);   /* (the two meet) */
    g_right(228, 6, &FONT_S, right, RW_MUTED);
    g_spectrum(29);
}
static void frame_foot(const char *hint)
{
    g_rect(12, 220, 216, 1, RW_RULE);
    if (toasting()) g_centre(223, &FONT_S, toast, RW_ORANGE); else g_centre(223, &FONT_S, hint, RW_MUTED);
}
static void reading(uint32_t i, const rd_t *r, uint16_t accent)
{
    int32_t x = 12 + (int32_t)(i & 1u) * 112, y = 141 + (int32_t)(i / 2u) * 39;
    uint32_t on = ui_knob_t && ui_knob_k == i && (fm1_ms | 1u) - ui_knob_t < 700u;
    char l[20], v[24];
    if (!r->present) return;
    l[0] = (char)('1' + i); l[1] = ' '; l[2] = 0; scat(l, r->label);
    v[0] = 0; scat(v, r->val);
    if (r->unit[0] == '%') scat(v, "%");
    else if (r->unit[0]) { scat(v, " "); scat(v, r->unit[0] == 'S' && r->unit[1] == 'E' ? "ST" : r->unit[0] == 'C' && r->unit[1] == 'E' ? "CT" : r->unit); }
    g_text(x, y, &FONT_S, l, on ? accent : RW_MUTED);
    if (g_big_w(v, 11) <= 100) g_big(x, y + 15, v, on ? accent : RW_CREAM, 11);
    else if (g_big_w(r->val, 11) <= 100) { g_big(x, y + 15, r->val, on ? accent : RW_CREAM, 11); }
    else g_text(x, y + 18, &FONT_S, v, on ? accent : RW_CREAM);
    if (on) g_rect(x - 5, y + 3, 2, 32, accent);
}
/* the middle of a page that has no curve */
static void hero_text(const char *a, uint16_t ca, const char *b, uint16_t cb)
{
    g_centre(76, &FONT_S, a, ca);
    if (b) g_centre(100, &FONT_S, b, cb);
}
static void scene_edit(void)
{
    uint32_t pg = page, i;
    uint16_t accent = page_accent(pg);
    char right[24], l1[44], l2[44];
    rd_t r;
    right[0] = TRK_L[TRK]; right[1] = ' '; fmt_nn(right + 2, set.prog[TRK] % NPROG + 1u, 3); scat(right, " ");
    sound_name(right + slen(right), cur()->v);
    if (trk_edited[TRK]) scat(right, "*");
    frame_head(PAGE[pg].title, accent, right);
    g_text(14, 35, &FONT_S, PAGE[pg].caption, RW_MUTED);
    l1[0] = l2[0] = 0;
    if (pg == PG_FILTER) { const char *u = sp_text(cur()->v, SP_CUTOFF, cur()->v[SP_CUTOFF], l1); scat(l1, " "); scat(l1, u); g_right(226, 35, &FONT_S, l1, RW_CREAM); }
    if (rw_curves_has(pg)) {
        rw_curves_t q;
        curves_of(&q);
        if (g_own(54, 84, rw_curves_key(pg, &q) * 31u + accent)) {
            cu_yb = 70; cu_h = 62; cv_oy += 58;
            rw_curves_draw(pg, &q, accent);
            cv_oy -= 58; cu_yb = 30; cu_h = 28;
        }
    } else if (pg == PG_GLOBAL) {               /* the render meter: the last half-buffer, the last second's mean, the largest
                                                 * since the reset; deadlines missed, late starts, the interrupt's largest */
        scat(l1, "CPU "); fmt_u(l1 + slen(l1), m_last * 100u / MT_BLOCK_US); scat(l1, "%  AVG "); fmt_u(l1 + slen(l1), m_avg * 100u / MT_BLOCK_US);
        scat(l1, "%  PEAK "); fmt_u(l1 + slen(l1), mtr_peak * 100u / MT_BLOCK_US); scat(l1, "%");
        scat(l2, "MISS "); fmt_u(l2 + slen(l2), m_miss > 9999u ? 9999u : m_miss);
        scat(l2, "  LATE "); fmt_u(l2 + slen(l2), m_late > 9999u ? 9999u : m_late);
        scat(l2, "  ISR "); fmt_u(l2 + slen(l2), m_isr > 99999u ? 99999u : m_isr); scat(l2, "US");
#if defined(RW_USB_DIAG) && FELUCCA_UAC && !defined(RW_HOST)
        l1[0] = l2[0] = 0;                      /* (diagnostic build) the USB audio stream's counters */
        {   /* (0.15.9-q3, diagnostic) WHEN: T = seconds since power-on; M count @ the last miss; the last three
             * long gaps between queued packets as seconds@ms. The owner notes T when he hears a hiss */
            uint32_t k;
            scat(l1, "T "); fmt_u(l1 + slen(l1), fm1_ms / 1000u);
            scat(l1, " M "); fmt_u(l1 + slen(l1), uac.missed % 1000u); scat(l1, "@"); fmt_u(l1 + slen(l1), uac.m_at / 1000u);
            scat(l1, " W "); fmt_u(l1 + slen(l1), st_wr % 100u); scat(l1, "/"); fmt_u(l1 + slen(l1), st_loud % 100u);
            /* (q4) Q gaps split: H = the packet sat queued (the host did not take it), C = the service did not run;
             * S = service-entry gaps > 1.5 ms / the longest in ms; and the last gap as s@ms */
            (void)k;
            scat(l2, "Q"); fmt_u(l2 + slen(l2), uac.gaps % 1000u);
            scat(l2, " H"); fmt_u(l2 + slen(l2), uac.q_host % 1000u); scat(l2, " C"); fmt_u(l2 + slen(l2), uac.q_cpu % 1000u);
            scat(l2, " S"); fmt_u(l2 + slen(l2), uac.s_gaps % 1000u); scat(l2, "/"); fmt_u(l2 + slen(l2), (uac.s_max + 500u) / 1000u);
            if (uac.gaps) { scat(l2, " "); fmt_u(l2 + slen(l2), uac.q_at[0] / 1000u); scat(l2, "@"); fmt_u(l2 + slen(l2), (uac.q_us[0] + 500u) / 1000u); }
        }
        hero_text(l1, RW_CREAM, l2, RW_CREAM);
#else
        hero_text(l1, RW_CREAM, l2, m_miss ? RW_RED : RW_MUTED);
#endif
    } else if (pg == PG_CLOCK) {
        hero_text(set.ext_off ? "OWN TEMPO" : ctl_ext_quarter ? "FOLLOWING THE MIDI CLOCK" : "NO MIDI CLOCK: OWN TEMPO", RW_CREAM,
                  set.ext_off ? "A MIDI CLOCK IS IGNORED" : "CLICK REC: WHILE RECORDING", RW_MUTED);
    } else if (pg == PG_OUTPUT) {               /* the limiter at the output: the most it held back in the last quarter second */
        uint32_t db10 = m_gr >= 65536u ? 0u : (uint32_t)((16 << 16) - rw_log2(m_gr)) * 602u / 65536u / 10u;   /* tenths of a dB */
        scat(l1, "LIMITER  -"); sp_put_tenths(l1 + slen(l1), db10 > 999u ? 999u : db10); scat(l1, " DB");
        g_centre(70, &FONT_S, l1, db10 >= 30u ? RW_ORANGE : RW_CREAM);
        g_rect(40, 96, 160, 1, RW_RULE);
        g_rect(40, 92, (int32_t)(db10 > 120u ? 160u : db10 * 160u / 120u), 4, db10 >= 30u ? RW_ORANGE : accent);
        g_centre(108, &FONT_S, "TRIM: ITS PLACE IN THE MIX", RW_MUTED);
    } else if (pg == PG_SCALE) {                /* the twelve notes from C: the scale's lit, KEY's own in cream */
        const uint8_t *st = SCALE_STEPS[set.scale % NSCALE];
        for (i = 0; i < 12u; i++) {
            uint32_t rel = (i + 12u - set.key % 12u) % 12u, k, in = 0, black = (0x54Au >> i) & 1u;
            for (k = 0; k < SCALE_LEN[set.scale % NSCALE]; k++) in |= st[k] == rel;
            g_rect(27 + (int32_t)i * 16, black ? 70 : 84, 12, 22, !rel ? RW_CREAM : in ? accent : RW_RULE);
        }
        g_centre(114, &FONT_S, set.chord ? "ONE KEY PLAYS A CHORD" : "", RW_MUTED);
    }
    for (i = 0; i < 4u; i++) { rd_get(pg, i, &r); reading(i, &r, accent); }
    frame_foot(page_hint(pg));
}
static uint8_t mx_meter[NTRK];
static void scene_mixer(void)
{
    uint32_t i;
    rd_t r;
    int32_t bar, mid;
    frame_head("MIXER", RW_CREAM, MIX_ROW[mix_row % 7u]);
    g_text(14, 35, &FONT_S, mix_row == 6u ? "AFTER THE FOUR TRACKS" : "THE FOUR TRACKS", RW_MUTED);
    for (i = 0; i < 4u; i++) {
        int32_t x = 26 + (int32_t)i * 52, hgt;
        uint16_t c = mix_row == 6u ? RW_CREAM : TRK_C[i];
        mix_get(i, &r, &bar, &mid);
        bar = clampi(bar, 0, 100);
        g_rect(x, 132, 30, 1, RW_RULE);
        if (mid) { hgt = (bar - 50) * 36 / 50; if (hgt >= 0) g_rect(x + 8, 96 - hgt, 14, hgt + 1, c); else g_rect(x + 8, 96, 14, -hgt, c); g_rect(x, 96, 30, 1, RW_RULE); }
        else { hgt = bar * 72 / 100; g_rect(x + 8, 132 - hgt, 14, hgt, c); }
        if (mix_row != 6u) {
            if (i == TRK) g_rect(x + 8, 136, 14, 2, RW_CREAM);
            g_rect(x + 26, 132 - mx_meter[i], 3, mx_meter[i], RW_MUTED);
        }
        reading(i, &r, c);
    }
    frame_foot(page_hint(PG_MIXER));
}
static void mixer_meters(void)                  /* a peak rises at once and falls a few rows a read */
{
    static uint32_t t;
    uint32_t u;
    if (fm1_ms - t < 60u) return;
    t = fm1_ms;
    for (u = 0; u < NTRK; u++) {
        uint32_t pk = ui_trk_peak[u], mm = 0;
        ui_trk_peak[u] = 0;
        while (mm < 72u && pk > 6400u * (mm + 1u) / 72u * (mm + 1u) / 72u) mm++;   /* (a square law: quiet notes show) */
        mx_meter[u] = (uint8_t)(mm > mx_meter[u] ? mm : mx_meter[u] > 6u ? mx_meter[u] - 6u : 0u);
    }
}
