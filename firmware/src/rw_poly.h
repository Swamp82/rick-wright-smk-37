/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the POLY engine (0.6): its own polyphonic subtractive voice, written from scratch on rw_dsp.h. It
 * took the place of the two-oscillator voice the fork started from. (0.8) It reads the sound's values by Rick Wright's
 * own table and laws (rw_params.h): levels in half decibels, depths and times on exponential scales, the cutoff in
 * half semitones - part_prepare below is where a stored value becomes what the voices compute with.
 *
 *   the voices      eight, shared by the four tracks. POLY takes them in turn; PAIR two per key, detuned and panned
 *                   apart; STACK a group of 1 .. 8 for one key; MONO a group of one. Groups play legato (a key
 *                   still down: the pitch moves, nothing restarts) and fall back to the key still held
 *   one voice       two oscillators (sawtooth, pulse or both; OSC 2 with its interval and fine tune, hard sync to
 *                   OSC 1, OSC 2 bending OSC 1's frequency: X-MOD) and noise into a mixer; the mixer's output through
 *                   a tanh (DRIVE pushes into it) into the filter - the 12 dB state-variable one read as low, high,
 *                   band, notch or anywhere between low and high (SEM), or the 24 dB ladder; a knee; the amplifier;
 *                   its place in the stereo picture
 *   control         every 16 frames: two RC envelopes (filter, amplifier), the track's LFO as this voice sees it
 *                   (its own phase in SPREAD, its own fade-in), glide, key and velocity tracking, the wheel
 *   VINTAGE         each of the eight voices is a little off in tune, cutoff and envelope times, and wanders
 *
 * What a track's sound needs once per block for all its voices (the knobs turned into the numbers the voices use,
 * the LFO) is the part (part_t); the STRINGS and DRUMS engines read a few of its numbers too.
 * The LEAD engine (rw_lead.h) is a voice of this file with a third oscillator and a feedback path. */

/* ---- the envelope: an RC stage per segment, level Q24 */
#define RW_ENV_ONE (1 << 24)
#define RW_ENV_FLOOR 2048                       /* -78 dB: under this a fading voice is over */
enum { RW_REST, RW_RISING, RW_FALLING, RW_HOLDING, RW_FADING };
typedef struct { uint32_t seg; int32_t lvl; } rw_env_t;
#define RW_RC(lvl, to, k) ((int32_t)(((int64_t)((to) - (lvl)) * (int32_t)(k)) >> 24))

/* rise, fall, fade: the knobs 0 .. 200; hold: the sustain level Q24; stretch: this voice's times, +-n/128 */
static inline void rw_env_run(rw_env_t *e, uint32_t rise, uint32_t fall, int32_t hold, uint32_t fade, int32_t down, int32_t stretch)
{
    int32_t k;
    if (down && e->seg == RW_FADING) e->seg = RW_RISING;   /* (the key again while it fades: up from where it is) */
    if (!down && e->seg != RW_REST) e->seg = RW_FADING;
    switch (e->seg) {
    case RW_RISING:                             /* towards 1 3/8, cut at 1: the curve of a capacitor that never arrives */
        k = (int32_t)RW_RISE[rise > 200u ? 200u : rise]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, RW_ENV_ONE + (RW_ENV_ONE * 3 >> 3), k);
        if (e->lvl >= RW_ENV_ONE) { e->lvl = RW_ENV_ONE; e->seg = RW_FALLING; }
        break;
    case RW_FALLING:                            /* towards the sustain level, and a slope of 1/2^20 a block so it gets there */
        k = (int32_t)RW_FALL[fall > 200u ? 200u : fall]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, hold, k) - 16;
        if (e->lvl <= hold + 64) { e->lvl = hold; e->seg = RW_HOLDING; }
        break;
    case RW_HOLDING:
        e->lvl = hold;                          /* (the knob moves it) */
        break;
    case RW_FADING:
        k = (int32_t)RW_FALL[fade > 200u ? 200u : fade]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, 0, k) - 32;     /* (the slope ends the tail: the RC alone never does) */
        if (e->lvl < RW_ENV_FLOOR) { e->lvl = 0; e->seg = RW_REST; }
        break;
    default:
        e->lvl = 0;
    }
}

/* ---- a track's sound, once per block */
typedef struct {
    const sound_t *p;
    uint32_t eng;                               /* the track's engine this block, ENG_* */
    /* the LFO: one per track */
    uint32_t lfo_ph, lfo_was, lfo_next, lfo_seed;   /* the phase; the random shapes' last and next value */
    int32_t lfo_val;                            /* this block, -32768 .. 32767 */
    /* what moves slowly */
    int32_t cut_sm, res_sm;                     /* CUTOFF (Q8 semitones over note 8) and RESO (Q8 of 0 .. 200), gliding to the knob in ~25 ms */
    int32_t bend_sm, bend8;                     /* the bend gliding (Q16 semitones, ~6 ms), and in Q8 */
    int32_t last_pitch16;                       /* the key before: where a glide starts */
    /* the knobs as the voices use them */
    uint32_t shape[2], pw[2], sync, xmod, kind, glide;
    int32_t mix[3], mix_noise, push;            /* the mixer's levels 0 .. 1008 (the third: LEAD's OSC 3), DRIVE's gain Q12 */
    int32_t damp, fb;                           /* the resonance as the 12 dB filter takes it (2R, Q12) and the ladder (Q10) */
    int32_t w_lo, w_band, w_hi;                 /* how the 12 dB filter's three outputs are read, /128 */
    int32_t o2_off8, o2_env;                    /* OSC 2: its interval and fine tune (Q8), the filter envelope on its pitch (Q8 at the top) */
    int32_t env_cut, key_cut, vel_cut;          /* onto the cutoff: Q8 semitones at the envelope's top, per key, per 256 of velocity */
    int32_t lfo_pd, lfo_cut, lfo_pw, lfo_amp, wheel_q;
    int32_t hold_f, hold_a;                     /* the sustain levels, Q24 */
    int32_t age;                                /* VINTAGE as 0 .. 127 */
    int32_t gain_q12, boost_q12;                /* VOLUME: in the voices (to 0 dB), in the mixer (above) */
    int32_t trim_q12;                           /* TRIM: behind the track's soft stage (the mixer takes it) */
    int32_t o3_off8, loop_q;                    /* (LEAD) OSC 3's detune Q8, the feedback 0 .. 127 */
} part_t;
static part_t pt[NPART] = {
    {.p = &live_p[0], .last_pitch16 = 60 << 16, .lfo_seed = 0x2545F491u}, {.p = &live_p[1], .last_pitch16 = 60 << 16, .lfo_seed = 0x9E3779B9u},
    {.p = &live_p[2], .last_pitch16 = 60 << 16, .lfo_seed = 0x7F4A7C15u}, {.p = &live_p[3], .last_pitch16 = 60 << 16, .lfo_seed = 0x165667B1u}};

static inline uint32_t part_engine(uint32_t part) { return sp_engine(pt[part].p->v); }
/* the voice mode a track plays in: the LEAD is always MONO */
static inline uint32_t part_mode(uint32_t part)
{
    return part_engine(part) == EG_LEAD ? (uint32_t)PM_MONO : pt[part].p->v[SP_PLAY] % NPLAY;
}

/* the LFO's wave at a phase: every shape starts where a key-synced vibrato should (the triangle at zero, rising) */
static int32_t rw_lfo_wave(const part_t *g, uint32_t ph, uint32_t shape)
{
    int32_t s;
    switch (shape) {
    case LS_TRI:
        s = (int32_t)(ph + 0x40000000u) >> 15;  /* -65536 .. 65535, folded */
        return (s < 0 ? -s - 1 : s) - 32768;
    case LS_UP: return (int32_t)(ph >> 16) - 32768;
    case LS_DOWN: return 32767 - (int32_t)(ph >> 16);
    case LS_SQUARE: return ph >> 31 ? -32767 : 32767;
    case LS_STEPS: return (int32_t)g->lfo_next - 32768;
    default:                                    /* DRIFT: a straight line from one random value to the next */
        return (int32_t)g->lfo_was - 32768 + (int32_t)((((int32_t)g->lfo_next - (int32_t)g->lfo_was) * (int32_t)(ph >> 17)) >> 15);
    }
}

/* a stored value held inside its range (a byte from anywhere: a controller, an older save) */
static inline uint32_t sp_in(const uint8_t *sv, uint32_t p, uint32_t top) { return sv[p] > top ? top : sv[p]; }
static inline int32_t rw_db_q12(int32_t quarters)   /* a gain of n quarter decibels, Q12 */
{
    return rw_exp2(quarters * 2721) >> 2;       /* (65536 log2(10) / 80 a quarter) */
}

static void part_prepare(part_t *g)
{
    const uint8_t *sv = g->p->v;
    uint32_t before = g->lfo_ph, k;
    int32_t d, t;
    g->eng = sp_engine(sv);
    /* the LFO */
    g->lfo_ph += RW_LFO_STEP[sp_in(sv, SP_LFO_RATE, 200)];
    if (g->lfo_ph < before) { g->lfo_was = g->lfo_next; g->lfo_next = rw_noise(&g->lfo_seed); }
    g->lfo_val = rw_lfo_wave(g, g->lfo_ph, sv[SP_LFO_SHAPE]);
    /* the knobs that glide */
    g->cut_sm += ((sv[SP_CUTOFF] << 7) - g->cut_sm) >> 6;   /* (half a semitone a step) */
    g->res_sm += ((sv[SP_RESO] << 8) - g->res_sm) >> 6;
    t = ((ctl_bend * sv[SP_BEND] * 256) >> 13) << 8;   /* the wheel's range, Q16 semitones */
    g->bend_sm += (t - g->bend_sm) >> 4;
    if (g->bend_sm - t < 16 && t - g->bend_sm < 16) g->bend_sm = t;
    g->bend8 = (g->bend_sm + 128) >> 8;
    /* oscillators and mixer: the pulse's width in percent, the levels in half decibels */
    g->shape[0] = sv[SP_A_SHAPE] & 3u;
    g->shape[1] = sv[SP_B_SHAPE] & 3u;
    k = sp_in(sv, SP_A_WIDTH, 99); g->pw[0] = (k ? k : 1u) * 42949673u;
    k = sp_in(sv, SP_B_WIDTH, 99); g->pw[1] = (k ? k : 1u) * 42949673u;
    g->mix[0] = RW_LEVEL[sp_in(sv, SP_A_LEVEL, 100)];
    g->mix[1] = RW_LEVEL[sp_in(sv, SP_B_LEVEL, 100)];
    g->mix_noise = RW_LEVEL[sp_in(sv, SP_NOISE, 100)];
    g->push = rw_db_q12((int32_t)sp_in(sv, SP_PUSH, 96));   /* 0 .. 24 dB into the filter's input stage */
    g->o2_off8 = ((int32_t)sp_in(sv, SP_B_PITCH, 48) - 24) * 256 + ((int32_t)sv[SP_B_FINE] - 128);
    g->o2_env = ((int32_t)sp_in(sv, SP_B_SWEEP, 192) - 96) * 64;   /* a quarter of a semitone a step */
    g->sync = sv[SP_SYNC];
    g->xmod = sp_in(sv, SP_CROSS, 126);
    k = sp_in(sv, SP_GLIDE, 100);
    g->glide = k ? RW_GLIDE[k] : 0u;
    /* the filter: the resonance is the loop's gain, 0 .. 4.1 (Q10); the 12 dB filter takes it as its damping 2R (Q12) */
    g->kind = sv[SP_FILTER] % NFILTER;
    g->fb = (g->res_sm * 21) >> 8;
    g->damp = 8192 - 2 * g->fb;
    g->w_lo = g->w_band = g->w_hi = 0;
    switch (g->kind) {
    case FK_HIGH: g->w_hi = 128; break;
    case FK_BAND: g->w_band = 128; break;
    case FK_NOTCH: g->w_lo = g->w_hi = 128; break;
    case FK_BLEND: g->w_hi = (int32_t)sp_in(sv, SP_BLEND, 100) * 128 / 100; g->w_lo = 128 - g->w_hi; break;   /* low .. notch .. high */
    default: g->w_lo = 128; break;
    }
    g->env_cut = ((int32_t)sp_in(sv, SP_CONTOUR, 254) - 127) * 192;   /* 3/4 semitone a step */
    g->key_cut = (int32_t)sp_in(sv, SP_FOLLOW, 150) * 256 / 100;       /* percent of a semitone per key */
    g->vel_cut = (int32_t)sp_in(sv, SP_VEL_CUT, 100) * 163;            /* 100: 32 semitones from the softest key to the hardest */
    /* the LFO's ways: on the pitch 3 cents .. an octave, on the cutoff four times that, on the width up to a quarter of the cycle */
    g->lfo_pd = RW_DEPTH[sp_in(sv, SP_LFO_PITCH, 127)];
    g->lfo_cut = (int32_t)RW_DEPTH[sp_in(sv, SP_LFO_CUT, 127)] * 4;
    g->lfo_pw = (int32_t)sp_in(sv, SP_LFO_WIDTH, 100) * 328;
    g->lfo_amp = ((int32_t)sp_in(sv, SP_LFO_LEVEL, 100) * 127 + 50) / 100;
    g->wheel_q = sp_in(sv, SP_WHEEL, 127);      /* (the knob and the mod wheel are one value) */
    g->hold_f = (int32_t)sp_in(sv, SP_C_HOLD, 200) * (RW_ENV_ONE / 200);
    g->hold_a = (int32_t)sp_in(sv, SP_L_HOLD, 200) * (RW_ENV_ONE / 200);
    g->age = ((int32_t)sp_in(sv, SP_DRIFT, 100) * 127 + 50) / 100;
    /* VOLUME, a quarter of a decibel a step around 128: under it in the voices, over it in the mixer before the
     * track's soft stage (so a sound can be pushed into it); TRIM behind that stage */
    d = (int32_t)sp_in(sv, SP_LEVEL, 200);
    g->gain_q12 = !d ? 0 : d >= 128 ? 2500 : (2500 * rw_db_q12(d - 128)) >> 12;
    g->boost_q12 = d > 128 ? rw_db_q12(d - 128) : 4096;
    g->trim_q12 = rw_db_q12((int32_t)sp_in(sv, SP_TRIM, 48) - 24);
    if (g->eng == EG_LEAD) {                    /* (rw_lead.h) always the ladder, no sync, no X-MOD */
        g->kind = FK_LADDER;
        g->mix[2] = RW_LEVEL[sp_in(sv, SP_E1, 100)];
        g->o3_off8 = (int32_t)sp_in(sv, SP_E2, 64);   /* 0 .. +25 cents */
        g->loop_q = ((int32_t)sp_in(sv, SP_E3, 100) * 127 + 50) / 100;
    }
}

/* ---- the eight voices */
typedef struct {
    rw_osc_t osc[3];                            /* (the third: LEAD's) */
    uint32_t step[3], pw[2];                    /* this block's phase steps and pulse widths */
    uint32_t seed;                              /* its noise, its wandering */
    rw_env_t env_f, env_a;
    rw_sv_s sv; rw_sv_k svk;
    rw_lad_s lad; rw_lad_k ladk;
    int32_t loop, loop_dc;                      /* (LEAD) the output on its way back in, its DC */
    int32_t gain_from, gain_to;                 /* the amplifier over this block, Q15 */
    int32_t pitch16, goal16;                    /* Q16 semitones: where the glide is, where it goes */
    int32_t off8;                               /* its detune in a DUAL or UNISON, Q8 */
    int32_t left, right;                        /* Q12 */
    int32_t wander;                             /* VINTAGE: a slow random walk */
    uint32_t lfo_age;                           /* blocks since its key (the LFO's DELAY) */
    int32_t lfo_in;                             /* how far the LFO has faded in, Q15 */
    uint32_t born;                              /* the order the voices were taken in */
    uint8_t key, vel, down;                     /* down: a key, the arpeggiator or the sequencer holds it */
    uint8_t track;
    uint8_t tied;                               /* it belongs to its track's MONO / UNISON group */
} pvoice_t;
static pvoice_t pvc[NV];
static uint32_t pv_clock, pv_turn;              /* the counter behind `born`; whose turn it is in POLY */
static uint8_t pv_group[NPART][NV];             /* each track's group: its voices in the order of the detune / pan spread */
static uint32_t pv_group_n[NPART];

/* what makes the eight differ (VINTAGE scales it): tune in 1/256 semitone, cutoff in 1/256 semitone, envelope
 * times in 1/128; and where each stands between the speakers at full SPREAD, -64 .. 64 */
static const int16_t PV_OFF_TUNE[NV] = {-17, 9, 19, -12, 4, -21, 14, -6};
static const int16_t PV_OFF_CUT[NV] = {210, -340, 90, 300, -150, -260, 360, 40};
static const int8_t PV_OFF_TIME[NV] = {-9, 13, 5, -15, 11, -4, 16, -7};
static const int8_t PV_PLACE[NV] = {-28, 28, -48, 48, -14, 14, -60, 60};

#define PV_SILENT(v) ((v)->env_a.seg == RW_REST && !(v)->down)

/* ---- (0.15.9) the governor: the render must end inside its half-buffer, or the next half is skipped (the USB
 * stream then repeats a whole render, ~260 frames, and the headphones replay one). Measured on the FM-1 with HOLD and
 * the pedal: 117 % of the block, with half the renders lost for ten seconds. app_audio leaves the last render's time
 * in gov_us; over GOV_HI a voice is let go quickly (~20 ms, no click): first a released one, the quietest; then the
 * oldest one a key, the pedal or HOLD keeps. Never a MONO / UNISON voice, never the last one sounding. */
#define GOV_BLOCK_US (HALF_FRAMES * 1000000u / FS)
#define GOV_HI (GOV_BLOCK_US * 65u / 100u)
#define GOV_PANIC (GOV_BLOCK_US * 85u / 100u)
static volatile uint32_t gov_us, gov_cuts;
static uint32_t pv_shed;                        /* bit i: voice i is being let go by the governor */
static void pv_govern(void)
{
    static uint32_t rest;
    uint32_t i, pick = NV, n = 0, cls = 9, rank = 0, us = gov_us;
    if (rest) { rest--; if (us < GOV_PANIC) return; }
    if (us <= GOV_HI) return;
    for (i = 0; i < NV; i++) {
        const pvoice_t *v = &pvc[i];
        uint32_t c, r;
        if (PV_SILENT(v)) continue;
        n++;
        if (v->tied || (pv_shed >> i & 1u)) continue;
        if (!v->down) { c = 0; r = (uint32_t)v->env_a.lvl; }   /* released: the quietest first */
        else { c = 1; r = v->born; }                            /* kept: the oldest first */
        if (c < cls || (c == cls && r < rank)) { pick = i; cls = c; rank = r; }
    }
    if (pick == NV || n < 2u) return;
    pv_shed |= 1u << pick;
    pvc[pick].down = 0;
    gov_cuts++;
    rest = 2u;                                  /* its fade still costs: wait two halves before the next, unless past GOV_PANIC */
}

static void pv_place(pvoice_t *v, int32_t pan)  /* -64 .. 64 */
{
    uint32_t at = (uint32_t)(rw_lim(pan, -64, 64) + 64);
    v->left = RW_PAN[128u - at];
    v->right = RW_PAN[at];
}

static void pv_strike(pvoice_t *v, uint32_t track, uint32_t key, uint32_t vel, int32_t off8, int32_t pan)
{
    const uint8_t *pv = pt[track].p->v;
    v->track = (uint8_t)track;
    v->key = (uint8_t)key;
    v->vel = (uint8_t)vel;
    v->down = 1;
    v->born = ++pv_clock;
    pv_shed &= ~(1u << (uint32_t)(v - pvc));
    v->off8 = off8;
    v->goal16 = NOTE16(key);
    v->pitch16 = pv[SP_GLIDE] ? pt[track].last_pitch16 : v->goal16;
    v->env_f.seg = v->env_a.seg = RW_RISING;    /* (from the level they are at: no click on a stolen voice) */
    v->lfo_age = 0;
    v->lfo_in = pv[SP_LFO_WAIT] ? 0 : 32767;
    pv_place(v, pan);
}

/* the voice to take next. Every voice gets a class, the lowest class wins, inside a class the oldest (among the
 * silent ones in POLY: the next in turn, so a chord spreads over the eight).
 *   a group asking (MONO / UNISON): 0 its own voices, 1 silent, 2 released, 3 sounding and nobody's group, 4 another group's
 *   a single voice asking (POLY / DUAL): 1 silent, 2 released, 3 sounding, 4 another track's group while its key is down
 * so a held bass or lead is the last thing a chord cuts. `not`: voices already taken in this call */
static uint32_t pv_take(uint32_t track, uint32_t group, uint32_t not)
{
    uint32_t i, pick = 0, pick_class = 9, pick_rank = 0;
    for (i = 0; i < NV; i++) {
        const pvoice_t *v = &pvc[i];
        uint32_t cls, rank = v->born;
        if (not >> i & 1u) continue;
        if (group && v->tied && v->track == track) cls = 0;
        else if (PV_SILENT(v)) { cls = 1; if (!group) rank = (i + NV - pv_turn % NV) % NV; }
        else if (!v->down) cls = 2;
        else if (group) cls = v->tied ? 4 : 3;
        else cls = v->tied && v->track != track ? 4 : 3;
        if (cls < pick_class || (cls == pick_class && rank < pick_rank)) { pick = i; pick_class = cls; pick_rank = rank; }
    }
    if (!group) pv_turn = pick + 1u;
    return pick;
}

static uint32_t pv_group_size(uint32_t track)
{
    uint32_t m = part_mode(track);
    return m == PM_MONO ? 1u : m == PM_STACK ? (uint32_t)rw_lim(pt[track].p->v[SP_STACK], 1, (int32_t)NV) : 0u;
}

static void str_note_on(uint32_t p, uint32_t note, uint32_t vel);   /* the STRINGS engine (rw_strings.h) */
static void str_note_off(uint32_t p, uint32_t note);
static void str_release_part(uint32_t p);
static void str_key_up(uint32_t p, uint32_t note);
static void str_sustain_up(uint32_t p);
static int str_quiet(void);
static void dr_note_on(uint32_t p, uint32_t note, uint32_t vel);   /* the DRUMS engine (rw_drums.h) */
static void dr_release_part(uint32_t p);
static int dr_quiet(void);

/* a note starts on a track: to its engine */
static void rw_note_on(uint32_t track, uint32_t key, uint32_t vel)
{
    const uint8_t *pv = pt[track].p->v;
    uint32_t eng = part_engine(track), mode = part_mode(track), n, i, legato = 0;
    int32_t wide = (int32_t)sp_in(pv, SP_DETUNE, 252), spread = ((int32_t)sp_in(pv, SP_WIDE, 100) * 127 + 50) / 100;   /* the detune, 1/256 semitone */
    if (eng == EG_STRINGS) { str_note_on(track, key, vel); pt[track].last_pitch16 = NOTE16(key); return; }
    if (eng == EG_DRUMS) { dr_note_on(track, key, vel); return; }
    if (mode == PM_POLY) {
        i = pv_take(track, 0, 0);
        pv_strike(&pvc[i], track, key, vel, 0, (PV_PLACE[i] * spread) >> 7);
        pvc[i].tied = 0;
    } else if (mode == PM_PAIR) {
        uint32_t a = pv_take(track, 0, 0), b;
        pv_strike(&pvc[a], track, key, vel, -wide / 2, (-48 * spread) >> 7);
        pvc[a].tied = 0;
        b = pv_take(track, 0, 0);               /* (a is sounding now: never the first choice) */
        pv_strike(&pvc[b], track, key, vel, wide / 2, (48 * spread) >> 7);
        pvc[b].tied = 0;
    } else {
        n = pv_group_size(track);
        if (pv_group_n[track] == n) {           /* legato: the group is whole and one of its keys is still down */
            uint32_t whole = 1, held_down = 0;
            for (i = 0; i < n; i++) {
                const pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track != track || !v->tied) whole = 0;
                else if (v->down) held_down = 1;
            }
            legato = whole & held_down;
        }
        if (!legato) {
            uint32_t taken = 0;
            for (i = 0; i < pv_group_n[track]; i++) {   /* (what it had: let go; it may take them again) */
                pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track == track && v->tied) v->down = 0;
            }
            for (i = 0; i < n; i++) {
                pv_group[track][i] = (uint8_t)pv_take(track, 1, taken);
                taken |= 1u << pv_group[track][i];
            }
            pv_group_n[track] = n;
        }
        for (i = 0; i < n; i++) {               /* spread over the detune and the stereo width, end to end */
            pvoice_t *v = &pvc[pv_group[track][i]];
            int32_t off = n > 1u ? wide * (int32_t)(2u * i) / (int32_t)(n - 1u) - wide : 0;
            int32_t pan = n > 1u ? (((int32_t)(128u * i) / (int32_t)(n - 1u) - 64) * spread) >> 7 : 0;
            if (legato) {
                v->key = (uint8_t)key;
                v->goal16 = NOTE16(key);
                if (!pv[SP_GLIDE]) v->pitch16 = v->goal16;
                v->off8 = off;
                v->down = 1;
                pv_place(v, pan);
            } else
                pv_strike(v, track, key, vel, off, pan);
            v->tied = 1;
        }
    }
    pt[track].last_pitch16 = NOTE16(key);
    if (pv[SP_LFO_START] == LB_KEY && !legato) {   /* the first key of a chord starts the LFO over */
        for (i = 0; i < NV; i++)
            if (pvc[i].down && pvc[i].track == track && pvc[i].key != key) break;
        if (i == NV) pt[track].lfo_ph = 0;
    }
}

/* a note ends (the key, the arpeggiator, the sequencer). A group whose sounding key is let go while others are held
 * goes back to the last of those, legato */
static void rw_note_off(uint32_t track, uint32_t key, uint32_t from_arp)
{
    const uint8_t *pv = pt[track].p->v;
    uint32_t i, eng = part_engine(track), n = pv_group_size(track);
    str_note_off(track, key);                   /* (a STRINGS key if it is one - also after the engine was changed) */
    if (n && eng != EG_STRINGS && eng != EG_DRUMS && !from_arp && nheld[track] && pv[SP_ARP] == AR_OFF) {
        const pvoice_t *first = &pvc[pv_group[track][0]];
        if (pv_group_n[track] && first->down && first->track == track && first->tied && first->key == key) {
            for (i = 0; i < pv_group_n[track]; i++) {
                pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track != track || !v->tied) continue;   /* (another track took it meanwhile) */
                v->key = held[track][nheld[track] - 1u].note;
                v->goal16 = NOTE16(v->key);
                if (!pv[SP_GLIDE]) v->pitch16 = v->goal16;
            }
            pt[track].last_pitch16 = first->goal16;
        }
        return;
    }
    for (i = 0; i < NV; i++)                    /* (also a voice that still sounds from before another engine was chosen) */
        if (pvc[i].down && pvc[i].key == key && pvc[i].track == track) pvc[i].down = 0;
}

static void rw_notes_off_track(uint32_t track)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (pvc[i].track == track) pvc[i].down = 0;
    str_release_part(track);
    dr_release_part(track);
}
static void rw_notes_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) pvc[i].down = 0;
    for (i = 0; i < NPART; i++) { str_release_part(i); dr_release_part(i); }
}

/* a pulse width under the LFO (mod: the LFO x the depth's phase per unit): never narrower than 1/64 of the cycle */
static inline uint32_t pv_width(uint32_t base, int64_t mod)
{
    int64_t w = (int64_t)base + mod;
    const int64_t edge = 1 << 26;
    return (uint32_t)(w < edge ? edge : w > 0xFFFFFFFFll - edge ? 0xFFFFFFFFll - edge : w);
}

static void lead_control(pvoice_t *v, const part_t *g, int32_t p1);   /* (rw_lead.h) */

/* ---- one block of control for a voice: where its pitch, its filter and its amplifier stand for the next 16 frames */
static void pv_control(pvoice_t *v, uint32_t n)
{
    const part_t *g = &pt[v->track];
    const uint8_t *pv = g->p->v;
    int32_t age = g->age, stretch = (age * PV_OFF_TIME[n]) >> 7;
    int32_t lfo, env, pitch, vib, p1, p2, cut, level;
    /* glide: an RC towards the key */
    if (v->pitch16 != v->goal16) {
        int32_t way = v->goal16 - v->pitch16;
        if (!g->glide || (way > -64 && way < 64)) v->pitch16 = v->goal16;
        else v->pitch16 += (int32_t)(((int64_t)way * g->glide) >> 16);
    }
    rw_env_run(&v->env_f, pv[SP_C_RISE], pv[SP_C_FALL], g->hold_f, pv[SP_C_FADE], v->down, stretch);
    rw_env_run(&v->env_a, pv[SP_L_RISE], pv[SP_L_FALL], g->hold_a, pv[SP_L_FADE], v->down, stretch);
    if (pv_shed >> n & 1u) {                    /* (the governor) down ~1.2 dB a control block: -78 dB in ~20 ms */
        v->env_a.lvl -= (v->env_a.lvl >> 3) + 64;
        if (v->env_a.lvl < RW_ENV_FLOOR) { v->env_a.lvl = 0; v->env_a.seg = RW_REST; v->env_f.seg = RW_REST; pv_shed &= ~(1u << n); }
    }
    env = v->env_f.lvl >> 9;                    /* Q15 */
    /* the LFO as this voice has it: its own phase in SPREAD (an eighth of a cycle apart), fading in after DELAY */
    lfo = pv[SP_LFO_START] == LB_FAN ? rw_lfo_wave(g, g->lfo_ph + (n << 29), pv[SP_LFO_SHAPE]) : g->lfo_val;
    if (v->lfo_in < 32767) {
        uint32_t wait = RW_LFO_WAIT[sp_in(pv, SP_LFO_WAIT, 100)];
        if (v->lfo_age >= wait) {               /* the fade takes half the delay again */
            v->lfo_in += 32767 / (int32_t)(wait / 2u + 1u) + 1;
            if (v->lfo_in > 32767) v->lfo_in = 32767;
        }
        v->lfo_age++;
    }
    lfo = (lfo * v->lfo_in) >> 15;
    /* VINTAGE: a random walk that is pulled back to the middle */
    v->wander += (int32_t)(rw_noise(&v->seed) & 31u) - 16;
    v->wander -= v->wander >> 11;
    /* pitch, Q8 semitones */
    pitch = (v->pitch16 >> 8) + g->bend8 + ctl_tune8 + v->off8 + ((PV_OFF_TUNE[n] * age) >> 7) + ((v->wander * age) >> 10);
    pitch += (lfo * g->wheel_q * 4) >> 15;      /* the wheel: vibrato on both */
    vib = (lfo * g->lfo_pd) >> 15;
    p1 = pitch + (pv[SP_LFO_PITCH_ON] != ON_B ? vib : 0);
    p2 = pitch + (pv[SP_LFO_PITCH_ON] != ON_A ? vib : 0) + g->o2_off8 + (int32_t)(((int64_t)env * g->o2_env) >> 15);
    v->step[0] = rw_pitch(p1);
    v->step[1] = rw_pitch(p2);
    v->pw[0] = pv_width(g->pw[0], pv[SP_LFO_WIDTH_ON] != ON_B ? (int64_t)lfo * g->lfo_pw : 0);
    v->pw[1] = pv_width(g->pw[1], pv[SP_LFO_WIDTH_ON] != ON_A ? (int64_t)lfo * g->lfo_pw : 0);
    /* cutoff, Q8 semitones: the knob (8 semitones up: 0 is 13 Hz), the envelope, the key, the velocity, the LFO */
    cut = g->cut_sm + (8 << 8) + (int32_t)(((int64_t)env * g->env_cut) >> 15)
        + ((int32_t)v->key - 60) * g->key_cut + ((((int32_t)v->vel - 64) * g->vel_cut) >> 8)
        + (int32_t)(((int64_t)lfo * g->lfo_cut) >> 15) + ((lfo * g->wheel_q * 48) >> 15)
        + ((PV_OFF_CUT[n] * age) >> 7) + ((v->wander * age) >> 7);
    if (g->kind == FK_LADDER) rw_lad_set(&v->ladk, cut, g->fb, 1);
    else rw_sv_set(&v->svk, cut, g->damp);
    if (g->eng == EG_LEAD) lead_control(v, g, p1);
    /* the amplifier: envelope x velocity x tremolo x VOLUME */
    level = v->env_a.lvl >> 9;
    level = (level * (32767 - (((127 - (int32_t)v->vel) * VEL_AMT(sp_in(pv, SP_VEL_LEVEL, 100)) * 660) >> 8))) >> 15;   /* 100: the softest key is silent */
    level = (level * (32767 - (((32767 - lfo) * g->lfo_amp) >> 8))) >> 15;
    v->gain_from = v->gain_to;
    v->gain_to = (level * g->gain_q12) >> 12;
    ui_vlevel[n] = level;
    ui_vnote[n] = v->key;
}

/* ---- the 16 frames of a voice, added into its track's bus */
static void pv_render(pvoice_t *v, int32_t *out)
{
    const part_t *g = &pt[v->track];
    uint32_t i, s1 = v->step[0], s2 = v->step[1], pw1 = v->pw[0], pw2 = v->pw[1], sh1 = g->shape[0], sh2 = g->shape[1];
    uint32_t xmod = g->xmod, sync = g->sync, ladder = g->kind == FK_LADDER;
    int32_t m1 = g->mix[0], m2 = g->mix[1], mn = g->mix_noise, push = g->push;
    int32_t wl = g->w_lo, wb = g->w_band, wh = g->w_hi;
    int32_t gain = v->gain_from, slope = v->gain_to - v->gain_from, left = v->left, right = v->right;
    for (i = 0; i < RW_BLK; i++) {
        uint32_t s = s1;
        int32_t a, b, x, y;
        if (xmod) {                             /* X-MOD: OSC 2's wave bends OSC 1's step (never under a 16th of it) */
            int32_t bent = (int32_t)s1 + (int32_t)(s1 >> 8 > 0x200000u ? 0x200000u : s1 >> 8) * (((v->osc[1].late >> 8) * (int32_t)xmod) >> 6);
            s = bent < (int32_t)(s1 >> 4) ? s1 >> 4 : (uint32_t)bent;
        }
        a = rw_osc_run(&v->osc[0], s, pw1, sh1);
        if (sync && v->osc[0].ph < s && (s >> 15))   /* OSC 1 came round in this frame: OSC 2 starts over with it */
            b = rw_osc_reset(&v->osc[1], s2, pw2, sh2, v->osc[0].ph / (s >> 15));
        else
            b = rw_osc_run(&v->osc[1], s2, pw2, sh2);
        x = a * m1 + b * m2;
        if (mn) x += ((int32_t)rw_noise(&v->seed) - 32768) * mn;
        x = rw_into_filter((((x >> 10) >> 3) * push) >> 9);
        if (ladder)
            y = rw_lad_run(&v->ladk, &v->lad, x);
        else {
            int32_t lo, band, hi;
            rw_sv_run(&v->svk, &v->sv, x, &lo, &band, &hi);
            y = (lo * wl + band * wb + hi * wh) >> 7;
        }
        y = (rw_knee(y) * (gain + ((slope * (int32_t)i) >> 4))) >> 16;
        out[2u * i] += (y * left) >> 12;
        out[2u * i + 1u] += (y * right) >> 12;
    }
}

#include "rw_lead.h"                           /* the LEAD engine's voice */

/* one block of all the voices into the tracks' buses (bus[track] + the block's offset); returns the tracks that sound */
static uint32_t pv_run(int32_t (*bus_)[2u * HALF_FRAMES], uint32_t at)
{
    uint32_t i, used = 0;
    for (i = 0; i < NV; i++) {
        pvoice_t *v = &pvc[i];
        uint32_t t;
        if (PV_SILENT(v)) {
            if (ui_vlevel[i]) { ui_vlevel[i] = 0; v->gain_from = v->gain_to = 0; }
            continue;
        }
        t = v->track % NPART;
        used |= 1u << t;
        pv_control(v, i);
        if (pt[t].eng == EG_LEAD) lead_render(v, bus_[t] + 2u * at);
        else pv_render(v, bus_[t] + 2u * at);
    }
    return used;
}

static int pv_quiet(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (!PV_SILENT(&pvc[i])) return 0;
    return 1;
}

static void pv_init(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) {
        pvoice_t *v = &pvc[i];
        v->seed = 0x6C078965u * (i + 1u) + 0x3C6EF372u;
        v->osc[0].ph = rw_noise(&v->seed) << 16;   /* free-running oscillators: anywhere in their cycle */
        v->osc[1].ph = rw_noise(&v->seed) << 16;
        v->osc[2].ph = rw_noise(&v->seed) << 16;
        v->left = v->right = RW_PAN[64];
    }
    for (i = 0; i < NPART; i++) {
        pt[i].lfo_was = rw_noise(&pt[i].lfo_seed);
        pt[i].lfo_next = rw_noise(&pt[i].lfo_seed);
    }
}
