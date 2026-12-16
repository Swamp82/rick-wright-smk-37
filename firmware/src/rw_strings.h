/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the STRINGS engine: a string ensemble in the manner of the Solina / ARP String Ensemble, written
 * from scratch. Since 0.7 its pitch and its filter's corner are rw_dsp.h's; its envelope curves are rw_tables.h's
 * since 0.6.
 *
 *   divide-down      twelve master oscillators (one per pitch class) per track, as a top-octave divider board. Every
 *                    key is one of them divided by octaves, so all the octaves of a note are phase-locked, and EVERY
 *                    key sounds: there is no voice count (0.2; 0.1 had twelve keys per track)
 *   how it is made   the sum of all the keys' sawtooths is built as its derivative and integrated once. Between two
 *                    wraps a sawtooth is a ramp, so the sum of them all is one ramp whose slope is known per control
 *                    block; a wrap is a step down, added where it falls (two-sample polyBLEP). Per sample the work
 *                    is one phase per pitch class and one integrator, whatever the number of keys; a key costs its
 *                    envelope and two weights per control block, and its wraps. The octaves of a pitch class wrap
 *                    together, so one test (the highest octave that sounds) finds them all
 *   keying           paraphonic, as the original: each key has its own attack / release (the patch's AMP ENV attack
 *                    and release), 8' and 4' registers (levels X1 and X2)
 *   summing          (0.3) the sum of the keys x about 1 / sqrt(how many sound): see str_render
 *   tone             the sum through one 12 dB low-pass (CUTOFF) and a fixed 110 Hz high-pass
 *   ensemble         one delay line, three taps modulated by two three-phase LFOs (0.63 Hz and 6.1 Hz, the taps
 *                    120 degrees apart): the BBD chorus that makes the sound. X3 fades from dry to the three taps;
 *                    tap 1 left, tap 3 right, tap 2 in the middle
 *
 * The delay and LFO figures are the usual published description of that ensemble circuit (three bucket-brigade lines
 * of a few ms, a slow and a fast three-phase modulation), chosen by ear; nothing here is copied from another program.
 * Fixed point, integers only; the lines are int32 in .pool (1 KiB per track), the keys 1 KiB per track in RAM.
 *
 * (0.12) Six more values (rw_params.h says which bytes), each costing nothing where it starts:
 *   SUSTAIN, DECAY   a held key's level falls to SUSTAIN: one more branch of the envelope, per key and block
 *   DETUNE           the 4' register gets twelve masters of its own, DETUNE sharp of the 8' ones: the dividers'
 *                    work twice (only then). At 0 both registers are on the one board again, phase-locked
 *   ENS SPD          the two modulations' rates x 1/4 .. 4; above 1 the slow one's depth falls as the square root,
 *                    so its pitch wobble grows as the square root, not as the rate
 *   LFO > TONE       the sound's LFO (the one of the vibrato) on the tone filter's corner, per block
 *   BRIGHT, DRIVE    once per sample after the tone filter, before the ensemble (so on one signal, not on two
 *                    sides): a shelf above 3 kHz of +-6 dB; K tanh(x g / K) with g up to 24 dB, K 4 .. 1 (a chord
 *                    of every key peaks at 0.9). (0.12.1) The level behind it is held at the level before it,
 *                    both measured: see str_render */
#define STR_NOTES 128u
#define STR_DLEN 256u                           /* samples, a power of two: 5.8 ms */
#define STR_BASE_Q8 (176 << 8)                  /* the taps' rest delay: 4.0 ms */
#define STR_SLOW_Q8 (53 << 8)                   /* +-1.2 ms at 0.63 Hz */
#define STR_FAST_Q8 (5 << 8)                    /* +-0.11 ms at 6.1 Hz */
#define STR_SLOW_INC 981700u                    /* per control block (CTL frames): 2^32 * 0.63 * CTL / FS */
#define STR_FAST_INC 9505400u                   /* 6.1 Hz */
#define STR_TAIL 20u                            /* control blocks the line rings after the last key */
#define STR_GATE 1u                             /* strkey_t.fl: the key (or the pedal, the arp, the sequencer) holds it */
#define STR_PHYS 2u                             /* the key itself is down (the pedal's release leaves these) */
#define STR_ATT 4u                              /* the envelope rises (else: it holds at full, or falls with no gate) */
#define STR_YSH 4                               /* the integrator works at 16 x the output's scale */
#define STR_OCT 12u                             /* octaves of a pitch class (MIDI 0..127 and the 4' above) */
#define STR_DET_Q8 192                          /* (0.12.1) DETUNE: this much of the registers' cross term given back (measured) */

typedef struct {
    int32_t level;                              /* the envelope, Q24 */
    int16_t amp;                                /* level x velocity at the last block's end, Q15 */
    uint8_t vel, fl;
} strkey_t;
typedef struct {
    strkey_t k[STR_NOTES];
    uint32_t act[STR_NOTES / 32u];              /* bit n: key n sounds (held, or still falling) */
    uint32_t top[2][12], inc[2][12], rinv[2][12];   /* the master oscillators at octave 0 (MIDI 0..11); rinv = 2^35 / inc.
                                                 * (0.12) [1]: the 4' register's own, while DETUNE is not 0 */
    uint8_t omax[2][12];                        /* the highest octave each may be shifted to (below ~16 kHz) */
    uint8_t split;                              /* the 4' register was on its own masters in the last block */
    int32_t p8[2][12];                          /* (0.12.1) the pitch each master's step was worked out for (Q8 semitones) */
    int32_t sh;                                 /* BRIGHT's low-pass */
    int64_t ei, eo;                             /* (0.12.1) DRIVE's level meters: the power before and behind the soft stage */
    int32_t mk;                                 /* and the gain that makes them one (Q12; 0: not yet) */
    uint32_t lfo_s, lfo_f, w, tail;
    int32_t d[3];                               /* the taps' delays now, Q8 samples */
    int32_t lp1, lp2, hp;
    int32_t y, yf;                              /* the integrator (leaky, 7 Hz) and its fraction (Q7) */
    int32_t nf16, comp;                         /* (0.3) how many keys sound, followed (Q16), and the gain it gives (Q12) */
    int32_t gain;                               /* (0.9.3) the output's gain now (it follows VOLUME and TONE in a few blocks); 0: not yet */
    int32_t dcar, ccar, cprev, scar;            /* the last sample's step, its correction so far, the correction of the
                                                 * one before, the last block's slope: the output runs one sample behind */
} strpart_t;
static strpart_t strp[NPART];
static int32_t str_line[NPART][STR_DLEN] __attribute__((section(".pool")));
static int32_t str_wt[2][12][STR_OCT];          /* (scratch, one track at a time) each divider's weight this block; all 0 between blocks */

/* a sine for the LFOs: the parabola through the same zeros and peaks, +-32768 */
static inline int32_t rw_sin(uint32_t ph)
{
    int32_t x = (int32_t)ph >> 16, a = x < 0 ? -x : x;
    return (x * (32768 - a)) >> 13;
}

static void str_note_on(uint32_t p, uint32_t note, uint32_t vel)
{
    strpart_t *s = &strp[p];
    strkey_t *q = &s->k[note & 127u];
    q->vel = (uint8_t)vel;
    q->fl = STR_GATE | STR_PHYS | STR_ATT;      /* (from the level it has: a key struck again does not click) */
    s->act[(note & 127u) >> 5] |= 1u << (note & 31u);
}

static void str_note_off(uint32_t p, uint32_t note)
{
    strp[p].k[note & 127u].fl &= (uint8_t)~(STR_GATE | STR_PHYS | STR_ATT);
}

static void str_key_up(uint32_t p, uint32_t note)   /* the key went up; the pedal or HOLD may still keep the note */
{
    strp[p].k[note & 127u].fl &= (uint8_t)~STR_PHYS;
}

static void str_sustain_up(uint32_t p)          /* the pedal / HOLD let go: every note no key holds */
{
    strpart_t *s = &strp[p];
    uint32_t n;
    for (n = 0; n < STR_NOTES; n++)
        if ((s->act[n >> 5] >> (n & 31u) & 1u) && !(s->k[n].fl & STR_PHYS)) s->k[n].fl &= (uint8_t)~(STR_GATE | STR_ATT);
}

static void str_release_part(uint32_t p)
{
    strpart_t *s = &strp[p];
    uint32_t n;
    for (n = 0; n < STR_NOTES; n++)
        if (s->act[n >> 5] >> (n & 31u) & 1u) s->k[n].fl = 0;
}

static uint32_t str_keys(uint32_t p)            /* how many keys sound (the screen) */
{
    uint32_t n, c = 0, m;
    for (n = 0; n < STR_NOTES / 32u; n++)
        for (m = strp[p].act[n]; m; m &= m - 1u) c++;
    return c;
}

static int str_quiet(void)
{
    uint32_t p;
    for (p = 0; p < NPART; p++)
        if (strp[p].tail || strp[p].act[0] || strp[p].act[1] || strp[p].act[2] || strp[p].act[3]) return 0;
    return 1;
}

static uint32_t str_isqrt(uint32_t v)           /* the integer square root, v < 2^24 */
{
    uint32_t r = 0, bit = 1u << 22;
    for (; bit; bit >>= 2) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
    }
    return r;
}

/* one control block (CTL frames) of track p's strings into its bus; 0: silent, nothing added */
static int str_render(uint32_t p, int32_t *out)
{
    strpart_t *s = &strp[p];
    const part_t *g = &pt[p];
    const uint8_t *pv = g->p->v;
    int32_t acc[CTL], drop[CTL], corr[CTL + 1u], l8, l4, velk = VEL_AMT(sp_in(pv, SP_VEL_LEVEL, 100)), mod, G, ens, gain, t[3], dd[3], *line = str_line[p];
    int32_t jump = 0, slope = 0, ka, kr, kd, hold, det, bright, push, pre = 4096, knee = 16384, cut;
    uint32_t i, k, n, wd, pcs = 0, on = g->eng == EG_STRINGS, split, merge, b, spd;
    int32_t nsum = 0, c0, dc;
    uint64_t ein = 0, eout = 0;
    uint32_t mph = (s->w >> 4) & 3u;
    uint8_t olo[2][12], ohi[2][12];             /* each row's lowest and highest octave with a key in it; olo 255: none */
    if (s->act[0] | s->act[1] | s->act[2] | s->act[3]) s->tail = STR_TAIL;
    else if (!s->tail) { s->nf16 = 0; s->comp = 4096; s->gain = 0; s->ei = s->eo = s->mk = 0; return 0; }
    else s->tail--;
    /* the master oscillators' pitch: bend, tune, the LFO's vibrato and the wheel's, all keys together */
    mod = g->bend8 + ctl_tune8 + ((g->lfo_val * g->lfo_pd) >> 15) + ((g->lfo_val * g->wheel_q * 4) >> 15);
    l8 = RW_LEVEL[sp_in(pv, SP_E1, 100)];    /* the registers' levels, 1008 = 0 dB */
    l4 = RW_LEVEL[sp_in(pv, SP_E2, 100)];
    ka = (int32_t)RW_RISE[sp_in(pv, SP_L_RISE, 200)]; kr = (int32_t)RW_FALL[sp_in(pv, SP_L_FADE, 200)];
    kd = (int32_t)RW_FALL[sp_in(pv, SP_L_FALL, 200)];
    hold = (int32_t)sp_in(pv, SP_L_HOLD, 200);
    hold = hold >= 200 ? RW_ENV_ONE : hold * (RW_ENV_ONE / 200);
    det = (int32_t)sp_in(pv, SP_DETUNE, 64);    /* Q8 semitones */
    split = det != 0;
    merge = !split && s->split;
    if (split && !s->split) for (k = 0; k < 12u; k++) s->top[1][k] = s->top[0][k];   /* (they part from where they are: no step) */
    s->split = (uint8_t)split;
    /* the keys: each one's envelope, then its two registers into the weights of its pitch class's dividers. A level
     * that moved is a step of the sum where the sawtooth stands now: it goes into the slope, spread over the block */
    for (wd = 0; wd < STR_NOTES / 32u; wd++) {
        uint32_t m = s->act[wd];
        for (n = wd * 32u; m; m >>= 1, n++) {
            strkey_t *q;
            uint32_t pc, o8, o4;
            int32_t a1, da;
            if (!(m & 1u)) continue;
            q = &s->k[n];
            if (!on) q->fl = 0;                 /* (the track's engine changed under a held key) */
            if (q->fl & STR_ATT) {              /* the envelope: the voices' attack and release curves (rw_tables.h) */
                q->level += (int32_t)(((int64_t)(RW_ENV_ONE + (RW_ENV_ONE * 3 >> 3) - q->level) * ka) >> 24);
                if (q->level >= RW_ENV_ONE) { q->level = RW_ENV_ONE; q->fl &= (uint8_t)~STR_ATT; }
            } else if (!(q->fl & STR_GATE)) {
                q->level += (int32_t)(((int64_t)(0 - q->level) * kr) >> 24) - 32;
                if (q->level < RW_ENV_FLOOR) { q->level = 0; s->act[wd] &= ~(1u << (n & 31u)); }
            } else if (q->level > hold) {       /* (0.12) held: down to SUSTAIN, as the voices' envelope falls */
                q->level += (int32_t)(((int64_t)(hold - q->level) * kd) >> 24) - 16;
                if (q->level <= hold + 64) q->level = hold;
            } else if (q->level < hold) {       /* (SUSTAIN was turned up under the key) */
                q->level += ((hold - q->level) >> 4) + 1;
                if (q->level > hold) q->level = hold;
            }
            a1 = ((q->level >> 9) * (velk ? 32767 - (((127 - (int32_t)q->vel) * velk * 660) >> 8) : 32767)) >> 15;
            nsum += a1;
            da = a1 - q->amp;
            q->amp = (int16_t)a1;
            o8 = (n * 43u) >> 9;                /* n / 12 */
            pc = n - o8 * 12u;
            if (!(pcs >> pc & 1u)) {            /* the first key of this pitch class: its master (its two), its row */
                pcs |= 1u << pc;
                for (b = 0; b <= split; b++) {
                    int32_t p8 = (int32_t)(60u + pc) * 256 + (tun16[60u + pc] >> 8) + mod + (b ? det : 0);
                    uint32_t inc, o = 0;
                    olo[b][pc] = 255u;
                    if (p8 == s->p8[b][pc] && s->inc[b][pc]) continue;   /* (0.12.1) the pitch stands: so does its step */
                    s->p8[b][pc] = p8;
                    inc = rw_pitch(p8) >> 5;
                    if (inc < 4096u) inc = 4096u;
                    if (inc != s->inc[b][pc]) {
                        s->inc[b][pc] = inc;
                        s->rinv[b][pc] = 0x80000000u / (inc >> 4);
                        while (o < STR_OCT - 1u && (inc << o) < 0x30000000u) o++;   /* above ~16 kHz: an octave down, as an organ folds back */
                        s->omax[b][pc] = (uint8_t)o;
                    }
                }
            }
            o4 = o8 + 1u;
            if (o8 > s->omax[0][pc]) o8 = s->omax[0][pc];
            if (o4 > s->omax[split][pc]) o4 = s->omax[split][pc];
            str_wt[0][pc][o8] += (a1 * l8 * 3) >> 9;   /* a key at full level: 3/4 of a poly voice per register, x 16 */
            str_wt[split][pc][o4] += (a1 * l4 * 3) >> 9;
            /* (0.12.1) the keys come in rising order and so do their octaves: a row's first one is its lowest, its
             * last one its highest (the 4' after the 8' of the same key) */
            if (olo[0][pc] == 255u) olo[0][pc] = (uint8_t)o8;
            ohi[0][pc] = (uint8_t)o8;
            if (olo[split][pc] == 255u) olo[split][pc] = (uint8_t)o4;
            ohi[split][pc] = (uint8_t)o4;
            if (da) {
                uint32_t ph = s->top[0][pc], p4 = s->top[split][pc];
                jump += (((da * l8 * 3) >> 9) * (((int32_t)((ph << o8) >> 16) - 32768) >> 2)) >> 13;
                jump += (((da * l4 * 3) >> 9) * (((int32_t)((p4 << o4) >> 16) - 32768) >> 2)) >> 13;
            }
            if (merge)                          /* DETUNE back to 0: the 4' steps from its own master's sawtooth to the 8' one's */
                jump += ((((a1 - da) * l4 * 3) >> 9) * (((int32_t)((s->top[0][pc] << o4) >> 16) - (int32_t)((s->top[1][pc] << o4) >> 16)) >> 2)) >> 13;
        }
    }
    for (i = 1; i < CTL; i++) drop[i] = corr[i] = 0;
    drop[0] = 0;
    corr[0] = s->ccar;                          /* (the last block's last sample: a wrap at this block's start still corrects it) */
    corr[CTL] = 0;
    /* the dividers: per pitch class one phase; where its highest sounding octave wraps, the lower ones that wrap with
     * it are found by their bits, and the step of them all goes in at once */
    for (b = 0; b <= split; b++)
    for (k = 0; k < 12u; k++) {
        uint32_t ph, inc, incs, lo = 0, hi = STR_OCT - 1u, o, rinv, mask;
        int32_t suf[STR_OCT], run = 0;
        if (!(pcs >> k & 1u) || olo[b][k] == 255u) continue;
        lo = olo[b][k]; hi = ohi[b][k];
        inc = s->inc[b][k]; ph = s->top[b][k]; rinv = s->rinv[b][k];
        for (o = hi + 1u; o-- > lo; ) {
            int32_t w = str_wt[b][k][o];
            str_wt[b][k][o] = 0;                /* (0.12.1) read once: left clear for the next block, the next track */
            run += 2 * w;                       /* a wrap of octave o: a step of twice its weight, with all above it */
            suf[o] = run;
            if (w) slope += (int32_t)(((int64_t)w * (int32_t)(inc << o)) >> 24);   /* the ramp: weight x 2 inc / 2^32, Q7 */
        }
        incs = inc << hi;
        mask = 0xFFFFFFFFu >> hi;
        /* (0.12.1) no wrap in this block (most blocks, most pitch classes: the highest key's period is longer than
         * a block's 16 samples from 2.7 kHz down): the phase's sixteen steps at once, nothing else to do */
        if (incs < 0x08000000u && (uint32_t)(ph << hi) < (uint32_t)(0u - CTL * incs)) { s->top[b][k] = ph + CTL * inc; continue; }
        for (i = 0; i < CTL; i++) {
            ph += inc;
            if ((uint32_t)(ph << hi) < incs) {
                int32_t S, t15, tt, uu;
                o = hi;
                while (o > lo && (uint32_t)(ph << (o - 1u)) < (inc << (o - 1u))) o--;
                S = suf[o];
                t15 = (int32_t)((((ph & mask) >> 5) * rinv) >> 15);   /* how far past the wrap this sample is, Q15 */
                if (t15 > 32767) t15 = 32767;
                tt = (t15 * t15) >> 15;
                uu = ((32767 - t15) * (32767 - t15)) >> 15;
                drop[i] += S;
                corr[i] -= (int32_t)(((int64_t)S * tt) >> 16);       /* the sample before: - S t^2 / 2 */
                corr[i + 1u] += (int32_t)(((int64_t)S * uu) >> 16);  /* this one: + S (1 - t)^2 / 2 */
            }
        }
        s->top[b][k] = ph;
    }
    slope += jump << 3;                         /* (the levels' steps, over CTL = 16 samples, Q7) */
    {   /* the integrator. Sample j of this block is the one before sample j of the phases above (so its correction is
         * whole): its ramp, its step, and the correction's change go in together, and the leak (the 7 Hz that keeps
         * the rounding from walking off) works on the corrected sum - on the steps alone it would shift them against
         * their corrections and bring the aliasing back */
        int32_t y = s->y, f = s->yf, cp = s->cprev, sl = s->scar, dp = s->dcar;
        for (i = 0; i < CTL; i++) {
            f += sl;
            y += (f >> 7) - dp + (corr[i] - cp);
            f &= 127;
            y -= y >> 10;
            cp = corr[i];
            dp = drop[i];
            sl = slope;
            acc[i] = y >> STR_YSH;
        }
        s->y = y; s->yf = f; s->cprev = cp; s->dcar = dp; s->ccar = corr[CTL]; s->scar = slope;
    }
    /* tone: CUTOFF as the low-pass's corner (the slewed value the voices use), Q11 */
    {
        int32_t gg;
        cut = g->cut_sm + 8 * 256;
        if (g->lfo_cut) cut = clampi(cut + (int32_t)(((int64_t)g->lfo_val * g->lfo_cut) >> 15), 8 * 256, (254 << 7) + 8 * 256);   /* (0.12) LFO > TONE */
        gg = rw_tang(cut);
        G = (int32_t)(((uint32_t)gg << 11) / (uint32_t)(4096 + gg));
    }
    /* the ensemble's three taps: where they are at the end of this block. (0.12) ENS SPD: the rates x 1/4 .. 4 */
    spd = sp_in(pv, SP_DRIFT, 100);
    {
        int32_t f = spd == STR_START_DRIFT ? 4096 : rw_db_q12(((int32_t)spd - (int32_t)STR_START_DRIFT) * 48 / 50);
        s->lfo_s += (uint32_t)(((uint64_t)STR_SLOW_INC * (uint32_t)f) >> 12);
        s->lfo_f += (uint32_t)(((uint64_t)STR_FAST_INC * (uint32_t)f) >> 12);
    }
    {
        int32_t slow = spd > STR_START_DRIFT ? ((STR_SLOW_Q8 >> 8) * 4096) / rw_db_q12(((int32_t)spd - (int32_t)STR_START_DRIFT) * 24 / 50) : STR_SLOW_Q8 >> 8;
    for (k = 0; k < 3u; k++) {
        uint32_t off = k * 0x55555555u;         /* 120 degrees */
        int32_t target = STR_BASE_Q8 + ((rw_sin(s->lfo_s + off) * slow) >> 7)
                       + ((rw_sin(s->lfo_f + off) * (STR_FAST_Q8 >> 8)) >> 7);
        if (!s->d[k]) s->d[k] = target;         /* (the first block) */
        dd[k] = (target - s->d[k]) / (int32_t)CTL;
    }
    }
    ens = ((int32_t)sp_in(pv, SP_E3, 100) * 127 + 50) / 100;
    bright = rw_db_q12((int32_t)sp_in(pv, SP_BLEND, 48) - (int32_t)STR_START_BLEND) - 4096;   /* the shelf's gain - 1, Q12; 0: none */
    if (sp_in(pv, SP_BLEND, 48) == STR_START_BLEND) bright = 0;
    push = (int32_t)sp_in(pv, SP_PUSH, 96);
    if (push) {                                 /* K tanh(x g / K): K from 4 (almost straight) at the bottom to 1 from DRIVE 8 dB up */
        knee = 16384 - (push < 32 ? push : 32) * 384;
        pre = (int32_t)(((uint32_t)rw_db_q12(push) << 12) / (uint32_t)knee);   /* (under 2^28: 24 dB is 15.9 x 4096) */
    } else s->ei = s->eo = s->mk = 0;
    /* (0.9.2) SP_LIFT (6 dB) over the other engines' level at the same VOLUME: the keys' sum with its chord
     * compensation left a sound switched to STRINGS that much quieter than as a LEAD or POLY. A stored STRINGS sound
     * had SP_LIFT taken off its VOLUME (rw_store.h) and sounds as it did */
    /* (0.9.3) and what TONE would take from the level, given back (rw_params.h str_tone_q) */
    /* (0.12.1) DRIVE: the level behind the soft stage is brought back to the level before it, both measured (see the
     * loop below) - whatever TONE, the number of keys and their levels send into it. Until the meters have something:
     * DRIVE itself, which is what the soft stage adds to a sound too low to bend */
    gain = (g->gain_q12 * rw_db_q12(SP_LIFT + str_tone_q(sp_in(pv, SP_CUTOFF, 254)))) >> 12;
    if (push) gain = (gain * (s->mk ? s->mk : rw_db_q12(-push))) >> 12;
    /* (0.12.1) DETUNE: the 4' on its own masters adds to the 8' as two sounds, not as one (its partials no longer
     * stand on the 8' register's even ones): the power lost, l8 l4 / (l8^2 + l4^2) of it by the registers' levels,
     * given back */
    if (split && (l8 | l4)) {
        uint32_t r = (uint32_t)(l8 * l4 * STR_DET_Q8) / (uint32_t)(l8 * l8 + l4 * l4);   /* Q8 */
        gain = (gain * (int32_t)(str_isqrt((4096u + (r << 4)) << 10) << 1)) >> 12;
    }
    if (s->gain > 0 && gain > 0) {              /* (a turned knob: a quarter of the way a block, no step) */
        int32_t dg = gain - s->gain;
        if (dg > 7 || dg < -7) gain = s->gain + dg / 4;
    }
    s->gain = gain;
    /* (0.3) the keys' sum is taken down by about the square root of how many sound (n^-3/8: keys that are not
     * octaves of each other add as the square root by themselves, and with the full square root a chord came out no
     * louder than one key): a chord is fuller than a note, not as many times louder. One key 0 dB, 3 keys -3.6 dB,
     * 6 -5.8, 12 -8.1, 27 -10.7. The count is the keys' levels added up (a soft or a rising key counts less), followed fast
     * upwards (12 ms) and slowly down (1.5 s) so a chord's release keeps its shape; never under one key */
    {
        int32_t tg = nsum << 1, nn;             /* Q16: one key at full level = 65534 */
        uint32_t r;
        if (tg > s->nf16) s->nf16 += ((tg - s->nf16) >> 5) + 1;
        else s->nf16 -= ((s->nf16 - tg) >> 12) + (s->nf16 > tg);
        nn = s->nf16 < 65536 ? 65536 : s->nf16;
        r = str_isqrt((uint32_t)nn);            /* n^1/2, Q8: 256 .. 2897 */
        r = str_isqrt(r << 8);                  /* n^1/4, Q8: 256 .. 861 */
        r = (r * str_isqrt(r << 8)) >> 8;       /* n^3/8, Q8: 256 .. 1580 */
        c0 = s->comp ? s->comp : 4096;
        s->comp = (int32_t)(4096u * 256u / r);
        dc = s->comp - c0;
    }
    for (i = 0; i < CTL; i++) {
        int32_t x = clampi((int32_t)(((int64_t)acc[i] * (c0 + ((dc * (int32_t)i) >> 4))) >> 12), -262144, 262143), l, r;
        s->lp1 += ((x - s->lp1) * G) >> 11;
        s->lp2 += ((s->lp1 - s->lp2) * G) >> 11;
        s->hp += (s->lp2 - s->hp) >> 6;
        x = s->lp2 - s->hp;
        if (bright) {                           /* (0.12) BRIGHT: what is above 3 kHz, more or less of it */
            s->sh += ((x - s->sh) * 713) >> 11;
            x += (int32_t)(((int64_t)(x - s->sh) * bright) >> 12);
        }
        if (push) {                             /* DRIVE; every fourth sample (another one each block) goes into the two meters */
            int32_t a = x;
            x = (rw_tanh(clampi((int32_t)(((int64_t)x * pre) >> 12), -131071, 131071)) * (knee >> 4)) >> 8;
            if ((i & 3u) == mph) { ein += (uint64_t)((int64_t)a * a); eout += (uint64_t)((int64_t)x * x); }
        }
        line[s->w & (STR_DLEN - 1u)] = x;
        for (k = 0; k < 3u; k++) {
            uint32_t pos = (s->w << 8) - (uint32_t)s->d[k], ix = (pos >> 8) & (STR_DLEN - 1u);
            int32_t a = line[ix], b = line[(ix + 1u) & (STR_DLEN - 1u)];
            t[k] = a + (((b - a) * (int32_t)(pos & 255u)) >> 8);
            s->d[k] += dd[k];
        }
        s->w++;
        l = ((t[0] + (t[1] >> 1)) * 171) >> 8;  /* (x 2/3: three taps' worth on two sides) */
        r = ((t[2] + (t[1] >> 1)) * 171) >> 8;
        l = (x * (127 - ens) + l * ens) >> 7;
        r = (x * (127 - ens) + r * ens) >> 7;
        out[2u * i] += (int32_t)(((int64_t)clampi(l, -262144, 262143) * gain) >> 12);
        out[2u * i + 1u] += (int32_t)(((int64_t)clampi(r, -262144, 262143) * gain) >> 12);
    }
    if (push) {                                 /* the two levels over ~12 ms, and the gain the next block takes */
        uint64_t a, b;
        s->ei += ((int64_t)ein - s->ei) >> 5;
        s->eo += ((int64_t)eout - s->eo) >> 5;
        a = (uint64_t)s->ei; b = (uint64_t)s->eo;
        if (a >= (1u << 16) && b >= (1u << 16)) {   /* (under -66 dB: as it was) */
            uint32_t q;
            while ((a | b) >> 24) { a >>= 8; b >>= 8; }
            while ((a | b) >= 65536u) { a >>= 1; b >>= 1; }
            if (a > b * 4u) a = b * 4u;         /* (+6 dB .. -27 dB is all it ever takes) */
            q = ((uint32_t)a << 16) / (b ? (uint32_t)b : 1u);   /* Q16 */
            if (q < 128u) q = 128u;
            s->mk = (int32_t)(str_isqrt(q << 4) << 2);
        }
    }
    return 1;
}
