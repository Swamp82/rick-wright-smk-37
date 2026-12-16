/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the sound (0.8): what a program is made of, and what every stored value means.
 *
 * A sound is NSP values of one byte and a name of ten characters, SOUND_BYTES in all. The table below is the one
 * place that knows a value's range, where it starts, how the panel writes it and which MIDI controller moves it;
 * the engines turn the values into what they compute with (rw_poly.h part_prepare, rw_fx.h rw_fx_set), by the laws
 * tools/rw_tables.py writes down in the unit the panel shows:
 *
 *   levels        half a decibel a step under 0 dB (0: off)          times     0.4 ms .. 16 s, 200 steps
 *   LEVEL, TRIM   a quarter of a decibel a step around 0 dB          cutoff    half a semitone a step from 13 Hz
 *   resonance     the loop's gain, 200 steps                         pitches   semitones; FINE in 1/256 semitone
 *   LFO depths    3 cents .. an octave, exponential (x 4 on cutoff)  rates     exponential, in Hz
 *
 * 0.2 - 0.7 kept the fork's table (OberVave's obv_params.h: its parameters, their order and their 0 .. 127 laws);
 * that file is gone. Sounds stored by those versions are read once and written back in this form (rw_old.h). */
#include "rw_tables.h"

enum {
    /* the engine and its own three values (EG_KNOB below says what they are) */
    SP_ENGINE, SP_E1, SP_E2, SP_E3,
    /* the sources */
    SP_A_SHAPE, SP_A_WIDTH, SP_A_LEVEL,
    SP_B_SHAPE, SP_B_WIDTH, SP_B_LEVEL, SP_B_PITCH, SP_B_FINE,
    SP_NOISE, SP_SYNC, SP_CROSS, SP_B_SWEEP,
    /* the filter */
    SP_CUTOFF, SP_RESO, SP_FILTER, SP_BLEND, SP_CONTOUR, SP_FOLLOW, SP_PUSH, SP_VEL_CUT, SP_VEL_LEVEL,
    /* the two envelopes: the filter's contour, the loudness */
    SP_C_RISE, SP_C_FALL, SP_C_HOLD, SP_C_FADE,
    SP_L_RISE, SP_L_FALL, SP_L_HOLD, SP_L_FADE,
    /* the LFO and the wheel */
    SP_LFO_SHAPE, SP_LFO_RATE, SP_LFO_WAIT, SP_LFO_START,
    SP_LFO_PITCH, SP_LFO_WIDTH, SP_LFO_CUT, SP_LFO_LEVEL, SP_LFO_PITCH_ON, SP_LFO_WIDTH_ON, SP_WHEEL,
    /* how it is played, where it stands */
    SP_PLAY, SP_STACK, SP_DETUNE, SP_GLIDE, SP_DRIFT, SP_WIDE, SP_BEND, SP_LEVEL, SP_TRIM,
    /* the arpeggiator */
    SP_ARP, SP_ARP_STEP, SP_ARP_RANGE, SP_ARP_GATE,
    /* the program's effects */
    SP_CHO_RATE, SP_CHO_DEPTH, SP_CHO_MIX,
    SP_ECHO_TIME, SP_ECHO_FB, SP_ECHO_TONE, SP_ECHO_MIX,
    SP_ROOM_TIME, SP_ROOM_DAMP, SP_ROOM_PRE, SP_ROOM_MIX,
    NSP
};
#define SP_FX_FIRST SP_CHO_RATE
#define NSPFX (NSP - SP_FX_FIRST)
#define SOUND_NAME 10u
#define SOUND_BYTES 80u                         /* NSP values, the name at NSP, the rest spare (zero) */
#if NSP + SOUND_NAME > SOUND_BYTES
#error "the sound outgrew SOUND_BYTES"
#endif
typedef struct { uint8_t v[SOUND_BYTES]; } sound_t;

#define NPROG 99u                               /* 1-48 the two song banks, 49-58 the drum kits, 59-99 the user's */
#define NFACT 58u
#define NSONG 48u

/* ---- the choices */
enum { EG_POLY, EG_LEAD, EG_STRINGS, EG_DRUMS, NENGINE };
enum { SH_OFF, SH_SAW, SH_PULSE, SH_BOTH };                           /* (a bit each: rw_dsp.h RW_SAW, RW_PULSE) */
enum { FK_LADDER, FK_LOW, FK_BAND, FK_HIGH, FK_NOTCH, FK_BLEND, NFILTER };   /* the 24 dB ladder; the 12 dB filter read four
                                                                       * ways, or anywhere between low and high (BLEND) */
enum { LS_TRI, LS_UP, LS_DOWN, LS_SQUARE, LS_STEPS, LS_DRIFT, NLSHAPE };
enum { LB_FREE, LB_KEY, LB_FAN, NLSTART };                           /* runs on; starts with a chord's first key; each voice its own phase */
enum { ON_BOTH, ON_A, ON_B, NON };
enum { PM_POLY, PM_MONO, PM_PAIR, PM_STACK, NPLAY };
enum { AR_OFF, AR_UP, AR_DOWN, AR_UPDOWN, AR_RANDOM, AR_PLAYED, NARP };
enum { ST_4, ST_8, ST_8T, ST_16, ST_16T, ST_32, ST_32T, NSTEP };       /* the arpeggiator's note values */
enum { ET_16, ET_8T, ET_8, ET_8D, ET_4, ET_4D, ET_2, NETIME };         /* the echo's */
static const char *const ENGINE_NAME[NENGINE] = {"POLY", "LEAD", "STRINGS", "DRUMS"};
static const char *const SHAPE_NAME[4] = {"OFF", "SAW", "PULSE", "SAW+PLS"};
static const char *const FILTER_NAME[NFILTER] = {"LADDER", "LOW 12", "BAND 12", "HIGH 12", "NOTCH", "BLEND"};
static const char *const LSHAPE_NAME[NLSHAPE] = {"TRI", "RAMP", "SAW", "SQUARE", "STEPS", "DRIFT"};
static const char *const LSTART_NAME[NLSTART] = {"FREE", "KEY", "FAN"};
static const char *const ON_NAME[NON] = {"BOTH", "OSC1", "OSC2"};
static const char *const PLAY_NAME[NPLAY] = {"POLY", "MONO", "PAIR", "STACK"};
static const char *const ARP_NAME[NARP] = {"OFF", "UP", "DOWN", "UP/DN", "RANDOM", "PLAYED"};
static const char *const STEP_NAME[NSTEP] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
static const uint8_t STEP_PER_QUARTER[NSTEP] = {1, 2, 3, 4, 6, 8, 12};
static const char *const ETIME_NAME[NETIME] = {"1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2"};
static const uint8_t ETIME_NUM[NETIME] = {1, 1, 1, 3, 1, 3, 2}, ETIME_DEN[NETIME] = {4, 3, 2, 4, 1, 2, 1};   /* of a quarter */
static const char *const ONOFF_NAME[2] = {"OFF", "ON"};
#define DR_NKIT 5u
static const char *const DR_KIT_NAME[DR_NKIT] = {"TIME", "SPEAK", "NUMB", "SHINE", "ONE"};

/* ---- how the panel writes a value */
enum {
    U_NUM,                                      /* the number */
    U_PCT,                                      /* 0 .. max as 0 .. 100 % */
    U_PER,                                      /* the number, a percentage */
    U_NAME,                                     /* one of `names` */
    U_LEVEL,                                    /* OFF, then dB under 0: half a decibel a step, max = 0 dB */
    U_QDB,                                      /* dB around `zero`, a quarter a step (0 with zero 128: OFF) */
    U_TIME, U_GLIDE, U_RATE, U_WAIT,            /* by the tables: ms / s, Hz */
    U_CUT,                                      /* Hz / kHz */
    U_SEMI,                                     /* semitones around `zero` */
    U_QSEMI, U_ESEMI,                           /* semitones around `zero`, a quarter / an eighth a step */
    U_FINE,                                     /* cents around `zero`, 1/256 semitone a step */
    U_SIGNED,                                   /* the number around `zero` */
    U_BIPCT,                                    /* -100 .. +100 % around `zero` */
    U_DEPTH,                                    /* the LFO on a pitch: cents, then semitones (x `zero` if set) */
    U_PRE,                                      /* the room's pre-delay: 41 frames a step, in ms */
    U_CHORUS, U_ETONE, U_ROOM,                  /* Hz; Hz or OPEN; seconds */
    U_OCT,                                      /* octaves */
};
typedef struct {
    const char *label;                          /* 8 characters at most */
    uint8_t max, def, unit, zero;
    uint8_t cc;                                 /* its MIDI controller; 0: the next free one from 14 up, in table order */
    const char *const *names;
} spdef_t;
static const spdef_t SPDEF[NSP] = {
    [SP_ENGINE] = {"ENGINE", NENGINE - 1, EG_POLY, U_NAME, 0, 0, ENGINE_NAME},
    [SP_E1] = {"-", 100, 0, U_NUM, 0, 0, 0},    /* (label, range and start per engine: EG_KNOB) */
    [SP_E2] = {"-", 100, 0, U_NUM, 0, 0, 0},
    [SP_E3] = {"-", 100, 0, U_NUM, 0, 0, 0},
    [SP_A_SHAPE] = {"WAVE", 3, SH_SAW, U_NAME, 0, 0, SHAPE_NAME},
    [SP_A_WIDTH] = {"PW", 99, 50, U_PER, 0, 0, 0},
    [SP_A_LEVEL] = {"LEVEL", 100, 95, U_LEVEL, 0, 0, 0},
    [SP_B_SHAPE] = {"WAVE", 3, SH_SAW, U_NAME, 0, 0, SHAPE_NAME},
    [SP_B_WIDTH] = {"PW", 99, 50, U_PER, 0, 0, 0},
    [SP_B_LEVEL] = {"LEVEL", 100, 92, U_LEVEL, 0, 0, 0},
    [SP_B_PITCH] = {"SEMI", 48, 24, U_SEMI, 24, 0, 0},
    [SP_B_FINE] = {"FINE", 255, 140, U_FINE, 128, 0, 0},
    [SP_NOISE] = {"NOISE", 100, 0, U_LEVEL, 0, 0, 0},
    [SP_SYNC] = {"SYNC", 1, 0, U_NAME, 0, 0, ONOFF_NAME},
    [SP_CROSS] = {"X-MOD", 126, 0, U_PCT, 0, 0, 0},
    [SP_B_SWEEP] = {"ENV>B", 192, 96, U_QSEMI, 96, 0, 0},
    [SP_CUTOFF] = {"CUTOFF", 254, 160, U_CUT, 0, 74, 0},
    [SP_RESO] = {"RESO", 200, 31, U_PCT, 0, 71, 0},
    [SP_FILTER] = {"TYPE", NFILTER - 1, FK_LADDER, U_NAME, 0, 0, FILTER_NAME},
    [SP_BLEND] = {"BLEND", 100, 0, U_PER, 0, 0, 0},
    [SP_CONTOUR] = {"ENV AMT", 254, 180, U_BIPCT, 127, 0, 0},
    [SP_FOLLOW] = {"KEY TRK", 150, 50, U_PER, 0, 0, 0},
    [SP_PUSH] = {"DRIVE", 96, 0, U_QDB, 0, 0, 0},
    [SP_VEL_CUT] = {"VEL>FLT", 100, 31, U_PER, 0, 0, 0},
    [SP_VEL_LEVEL] = {"VEL>AMP", 100, 47, U_PER, 0, 0, 0},
    [SP_C_RISE] = {"ATTACK", 200, 34, U_TIME, 0, 0, 0},
    [SP_C_FALL] = {"DECAY", 200, 107, U_TIME, 0, 0, 0},
    [SP_C_HOLD] = {"SUSTAIN", 200, 63, U_PCT, 0, 0, 0},
    [SP_C_FADE] = {"RELEASE", 200, 93, U_TIME, 0, 0, 0},
    [SP_L_RISE] = {"ATTACK", 200, 19, U_TIME, 0, 73, 0},
    [SP_L_FALL] = {"DECAY", 200, 107, U_TIME, 0, 0, 0},
    [SP_L_HOLD] = {"SUSTAIN", 200, 157, U_PCT, 0, 0, 0},
    [SP_L_FADE] = {"RELEASE", 200, 93, U_TIME, 0, 72, 0},
    [SP_LFO_SHAPE] = {"SHAPE", NLSHAPE - 1, LS_TRI, U_NAME, 0, 0, LSHAPE_NAME},
    [SP_LFO_RATE] = {"RATE", 200, 114, U_RATE, 0, 0, 0},
    [SP_LFO_WAIT] = {"DELAY", 100, 0, U_WAIT, 0, 0, 0},
    [SP_LFO_START] = {"PHASE", NLSTART - 1, LB_FREE, U_NAME, 0, 0, LSTART_NAME},
    [SP_LFO_PITCH] = {"PITCH", 127, 0, U_DEPTH, 0, 0, 0},
    [SP_LFO_WIDTH] = {"PWM", 100, 0, U_PER, 0, 0, 0},
    [SP_LFO_CUT] = {"FILTER", 127, 0, U_DEPTH, 4, 0, 0},
    [SP_LFO_LEVEL] = {"AMP", 100, 0, U_PER, 0, 0, 0},
    [SP_LFO_PITCH_ON] = {"PITCH>", NON - 1, ON_BOTH, U_NAME, 0, 0, ON_NAME},
    [SP_LFO_WIDTH_ON] = {"PWM>", NON - 1, ON_BOTH, U_NAME, 0, 0, ON_NAME},
    [SP_WHEEL] = {"MOD DPT", 127, 0, U_PCT, 0, 1, 0},
    [SP_PLAY] = {"MODE", NPLAY - 1, PM_POLY, U_NAME, 0, 0, PLAY_NAME},
    [SP_STACK] = {"VOICES", 8, 4, U_NUM, 0, 0, 0},
    [SP_DETUNE] = {"DETUNE", 252, 14, U_FINE, 0, 0, 0},
    [SP_GLIDE] = {"GLIDE", 100, 0, U_GLIDE, 0, 5, 0},
    [SP_DRIFT] = {"VINTAGE", 100, 24, U_PER, 0, 0, 0},
    [SP_WIDE] = {"SPREAD", 100, 47, U_PER, 0, 0, 0},
    [SP_BEND] = {"BEND", 24, 2, U_NUM, 0, 0, 0},
    [SP_LEVEL] = {"VOLUME", 200, 128, U_QDB, 128, 0, 0},
    [SP_TRIM] = {"TRIM", 48, 24, U_QDB, 24, 0, 0},
    [SP_ARP] = {"ARP", NARP - 1, AR_OFF, U_NAME, 0, 0, ARP_NAME},
    [SP_ARP_STEP] = {"DIV", NSTEP - 1, ST_16, U_NAME, 0, 0, STEP_NAME},
    [SP_ARP_RANGE] = {"OCTAVES", 4, 1, U_OCT, 0, 0, 0},
    [SP_ARP_GATE] = {"GATE", 100, 51, U_PER, 0, 0, 0},
    [SP_CHO_RATE] = {"RATE", 100, 51, U_CHORUS, 0, 0, 0},
    [SP_CHO_DEPTH] = {"DEPTH", 100, 39, U_PER, 0, 0, 0},
    [SP_CHO_MIX] = {"MIX", 100, 0, U_PER, 0, 0, 0},
    [SP_ECHO_TIME] = {"TIME", NETIME - 1, ET_8D, U_NAME, 0, 0, ETIME_NAME},
    [SP_ECHO_FB] = {"FEEDBACK", 194, 76, U_PCT, 0, 0, 0},
    [SP_ECHO_TONE] = {"TONE", 100, 61, U_ETONE, 0, 0, 0},
    [SP_ECHO_MIX] = {"MIX", 100, 0, U_PER, 0, 0, 0},
    [SP_ROOM_TIME] = {"DECAY", 127, 36, U_ROOM, 0, 0, 0},
    [SP_ROOM_DAMP] = {"DAMPING", 100, 47, U_PER, 0, 0, 0},
    [SP_ROOM_PRE] = {"PREDELAY", 127, 20, U_PRE, 0, 0, 0},
    [SP_ROOM_MIX] = {"MIX", 100, 0, U_PER, 0, 0, 0},
};

/* what SP_E1 .. SP_E3 are in each engine */
static const spdef_t EG_KNOB[NENGINE][3] = {
    [EG_POLY] = {{"-", 0, 0, U_NUM, 0, 0, 0}, {"-", 0, 0, U_NUM, 0, 0, 0}, {"-", 0, 0, U_NUM, 0, 0, 0}},
    [EG_LEAD] = {{"OSC 3", 100, 92, U_LEVEL, 0, 0, 0},      /* the third oscillator, an octave below */
                 {"O3 TUNE", 64, 12, U_FINE, 0, 0, 0},      /* its detune upwards, to 25 cents */
                 {"FEEDBK", 100, 0, U_PER, 0, 0, 0}},       /* the output fed back into the mixer */
    [EG_STRINGS] = {{"8 FT", 100, 95, U_LEVEL, 0, 0, 0}, {"4 FT", 100, 88, U_LEVEL, 0, 0, 0},   /* the two registers */
                    {"ENSEMBLE", 100, 100, U_PER, 0, 0, 0}},   /* 0: dry */
    [EG_DRUMS] = {{"KIT", DR_NKIT - 1, 0, U_NAME, 0, 0, DR_KIT_NAME},
                  {"TUNE", 192, 96, U_ESEMI, 96, 0, 0},     /* +-12 semitones, an eighth a step */
                  {"DECAY", 16, 8, U_SIGNED, 8, 0, 0}},     /* the decays, +-8 steps of 1.26 */
};
/* VEL>AMP as the engines read it. On the SMK-37 (keys with velocity) it counts twice, to 100 %: the sounds were made
 * on the FM-1, whose keys play 100 always, and at the usual 47 % the softest key was only ~5 dB under the hardest */
#if BOARD_SMK37
#define VEL_AMT(a) ((int32_t)(a) * 2 > 100 ? 100 : (int32_t)(a) * 2)
#else
#define VEL_AMT(a) ((int32_t)(a))
#endif
static inline uint32_t sp_engine(const uint8_t *sv) { return sv[SP_ENGINE] < NENGINE ? sv[SP_ENGINE] : (uint32_t)EG_POLY; }
/* (0.12) What STRINGS reads of the common values, beside its three, TONE (CUTOFF), ATTACK and RELEASE, VEL>AMP,
 * the LFO's vibrato and the wheel, BEND, VOLUME and TRIM:
 *   SUSTAIN (L_HOLD) and DECAY (L_FALL)   each key's level falls to SUSTAIN while it is held (to 0.11: it stayed full)
 *   DRIVE (PUSH)                          a soft stage after the tone filter, before the ensemble; its level given back
 *   BRIGHT (BLEND)                        a shelf above 3 kHz, +-6 dB, beside TONE
 *   LFO > TONE (LFO_CUT)                  the sound's LFO on the tone filter's corner
 *   DETUNE (DETUNE)                       the 4' register against the 8', to 25 cents sharp
 *   ENS SPD (DRIFT)                       the ensemble's two modulations, a quarter to four times their rate
 * Three of them have another range here than in the other engines (STR_KNOB). Where each starts is where STRINGS
 * sounded to 0.11 (STR_START_*, which tools/rw_bank.py reads too): the engine's start (sp_engine_start), the factory
 * bank's STRINGS programs and a STRINGS sound stored by 0.11 and before (rw_store.h) all get these, because what
 * those bytes held was another engine's and STRINGS never read it */
#define STR_START_L_HOLD 200u
#define STR_START_PUSH 0u
#define STR_START_BLEND 24u
#define STR_START_LFO_CUT 0u
#define STR_START_DETUNE 0u
#define STR_START_DRIFT 50u
static const spdef_t STR_KNOB[3] = {
    {"BRIGHT", 48, STR_START_BLEND, U_QDB, 24, 0, 0},
    {"DETUNE", 64, STR_START_DETUNE, U_FINE, 0, 0, 0},
    {"ENS SPD", 100, STR_START_DRIFT, U_SIGNED, 50, 0, 0},
};
/* a value's entry for this sound: the table's, or the engine's for its three (and STRINGS' other three) */
static inline const spdef_t *sp_def(const uint8_t *sv, uint32_t p)
{
    if (p >= SP_E1 && p <= SP_E3) return &EG_KNOB[sp_engine(sv)][p - SP_E1];
    if (sp_engine(sv) == EG_STRINGS) {
        if (p == SP_BLEND) return &STR_KNOB[0];
        if (p == SP_DETUNE) return &STR_KNOB[1];
        if (p == SP_DRIFT) return &STR_KNOB[2];
    }
    return &SPDEF[p];
}
static inline void sp_strings_start(uint8_t *sv)
{
    sv[SP_L_HOLD] = STR_START_L_HOLD; sv[SP_PUSH] = STR_START_PUSH; sv[SP_BLEND] = STR_START_BLEND;
    sv[SP_LFO_CUT] = STR_START_LFO_CUT; sv[SP_DETUNE] = STR_START_DETUNE; sv[SP_DRIFT] = STR_START_DRIFT;
}
/* The engine was changed: the new engine starts from its own starting voice. (0.9.3) To 0.9.2 only the engine's three
 * values started afresh, and the rest of the sound stayed as the other engine had it: a LEAD's low CUTOFF, which its
 * contour opens, left STRINGS (which has no contour) dull and 20 dB down. Now everything that makes the voice goes
 * where INIT has it - the sources, the filter and DRIVE, both envelopes, the LFO and the wheel, how it is played,
 * VOLUME and TRIM (SP_E1 .. SP_TRIM) - so every engine comes in at the level it has from INIT, whatever the program
 * was. What stays: the arpeggiator, the program's effects (chorus, echo, room) and the name; the mixer is not the
 * sound's. A kit starts at the factory kits' TONE (128: drum and noise in balance) and at their loudness (VOLUME 140) */
#define DR_START_TONE 128u
#define DR_START_LEVEL 140u
static inline void sp_engine_start(uint8_t *sv)
{
    uint32_t i, e = sp_engine(sv);
    for (i = SP_E1; i <= SP_TRIM; i++) sv[i] = i <= SP_E3 ? EG_KNOB[e][i - SP_E1].def : SPDEF[i].def;
    if (e == EG_DRUMS) { sv[SP_CUTOFF] = DR_START_TONE; sv[SP_LEVEL] = DR_START_LEVEL; }
    if (e == EG_STRINGS) sp_strings_start(sv);  /* (0.12) */
}
/* (0.9.2) STRINGS and DRUMS sound SP_LIFT quarter decibels louder at the same VOLUME than they did to 0.9.1 (see
 * rw_strings.h, rw_drums.h). A sound of those engines stored by 0.8 .. 0.9.1 has it taken off its VOLUME once, so it
 * sounds as it was saved (a VOLUME under SP_LIFT stops at 1: such a sound, 26 dB down and more, comes out louder) */
#define SP_LIFT 24
static void sound_unlift(sound_t *s)
{
    uint32_t e = sp_engine(s->v), d = s->v[SP_LEVEL];
    if ((e == EG_STRINGS || e == EG_DRUMS) && d) s->v[SP_LEVEL] = (uint8_t)(d > SP_LIFT ? d - SP_LIFT : 1u);
}
/* (0.9.3) STRINGS' TONE (CUTOFF: the corner of its one low-pass, no contour) took the level with it: 12 dB down at
 * 100, 4 dB up at 254 against INIT's 160 (a chord in the middle of the keyboard, K-weighted; A-weighted -18 and +7).
 * The engine now gives back most of it, by this many quarter decibels (a point every 20 steps of TONE, a line
 * between; 0 at 160): TONE changes the colour more than the level. Under 80 the corner is under the notes themselves
 * and the sound still goes away. A STRINGS sound stored by 0.9.2 and before has the same taken off its VOLUME once
 * (rw_store.h), so it sounds as it was saved (VOLUME stops at 1 and at 200) */
static const int8_t STR_TONE_Q[14] = {48, 48, 48, 48, 48, 44, 28, 12, 0, -8, -14, -18, -20, -22};
static inline int32_t str_tone_q(uint32_t c)
{
    uint32_t i = c / 20u, f = c % 20u;
    return ((int32_t)STR_TONE_Q[i] * (int32_t)(20u - f) + (int32_t)STR_TONE_Q[i + 1u] * (int32_t)f + 20 * 64 + 10) / 20 - 64;
}
static void sound_untone(sound_t *s)
{
    int32_t d = s->v[SP_LEVEL];
    if (sp_engine(s->v) != EG_STRINGS || !d) return;
    d -= str_tone_q(s->v[SP_CUTOFF] > 254u ? 254u : s->v[SP_CUTOFF]);
    s->v[SP_LEVEL] = (uint8_t)(d < 1 ? 1 : d > 200 ? 200 : d);
}
/* (0.12) a STRINGS sound stored by 0.11 and before: what STRINGS now reads starts where it sounded (see above) */
static void sound_strings12(sound_t *s) { if (sp_engine(s->v) == EG_STRINGS) sp_strings_start(s->v); }
static void sound_init(sound_t *s)              /* INIT: every value where the table starts it, the name blank */
{
    uint32_t i;
    for (i = 0; i < NSP; i++) s->v[i] = SPDEF[i].def;
    for (; i < NSP + SOUND_NAME; i++) s->v[i] = ' ';
    for (; i < SOUND_BYTES; i++) s->v[i] = 0;
}

/* ---- a value as text: the number into `num` (12 characters at most), its unit returned ("" if none) */
static char *sp_put(char *s, uint32_t v)        /* v in decimal at s; the end */
{
    char t[10];
    uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *s++ = t[--n];
    *s = 0;
    return s;
}
static char *sp_put_tenths(char *s, uint32_t v10)   /* v10 / 10 with one decimal */
{
    s = sp_put(s, v10 / 10u);
    *s++ = '.';
    return sp_put(s, v10 % 10u);
}
static char *sp_put_word(char *s, const char *w)
{
    while (*w) *s++ = *w++;
    *s = 0;
    return s;
}
static const char *sp_text(const uint8_t *sv, uint32_t p, uint32_t v, char *num)
{
    const spdef_t *d = sp_def(sv, p);
    char *s = num;
    int32_t q;
    *s = 0;
    if (v > d->max) v = d->max;
    switch (d->unit) {
    case U_PCT: sp_put(s, d->max ? (v * 100u + d->max / 2u) / d->max : 0u); return "%";
    case U_PER: sp_put(s, v); return "%";
    case U_NAME: sp_put_word(s, d->names[v]); return "";
    case U_LEVEL:
        if (!v) { sp_put_word(s, "OFF"); return ""; }
        q = (int32_t)(d->max - v) * 5;          /* tenths of a dB under 0 */
        if (q) *s++ = '-';
        sp_put_tenths(s, (uint32_t)q);
        return "DB";
    case U_QDB:
        if (!v && d->zero > 100u) { sp_put_word(s, "OFF"); return ""; }
        q = ((int32_t)v - (int32_t)d->zero) * 25;   /* hundredths */
        if (q < 0) { *s++ = '-'; q = -q; } else if (q && d->zero) *s++ = '+';
        sp_put_tenths(s, (uint32_t)(q + 2) / 10u);
        return "DB";
    case U_TIME: {
        uint32_t t = RW_TIME_MS10[v];
        if (t < 100u) { sp_put_tenths(s, t); return "MS"; }
        if (t < 10000u) { sp_put(s, (t + 5u) / 10u); return "MS"; }
        s = sp_put(s, t / 10000u); *s++ = '.'; t = (t % 10000u) / 100u; if (t < 10u) *s++ = '0'; sp_put(s, t);
        return "S";
    }
    case U_GLIDE: case U_WAIT: {
        uint32_t t = d->unit == U_GLIDE ? RW_GLIDE_MS[v] : (uint32_t)RW_LFO_WAIT[v] * RW_BLK * 1000u / 44100u;
        if (!v) { sp_put_word(s, "OFF"); return ""; }
        if (t < 1000u) { sp_put(s, t); return "MS"; }
        s = sp_put(s, t / 1000u); *s++ = '.'; t = (t % 1000u) / 10u; if (t < 10u) *s++ = '0'; sp_put(s, t);
        return "S";
    }
    case U_RATE: case U_CHORUS: {
        uint32_t h = d->unit == U_RATE ? RW_LFO_CHZ[v] : RW_CHO_CHZ[v];
        if (h >= 1000u) sp_put_tenths(s, h / 10u);
        else { s = sp_put(s, h / 100u); *s++ = '.'; h %= 100u; if (h < 10u) *s++ = '0'; sp_put(s, h); }
        return "HZ";
    }
    case U_CUT: case U_ETONE: {
        uint32_t h = d->unit == U_CUT ? RW_CUT_HZ[v] : RW_ECHO_HZ[v];
        if (d->unit == U_ETONE && v >= 100u) { sp_put_word(s, "OPEN"); return ""; }
        if (h < 1000u) { sp_put(s, h); return "HZ"; }
        sp_put_tenths(s, h / 100u);
        return "KHZ";
    }
    case U_SEMI: case U_SIGNED:
        q = (int32_t)v - (int32_t)d->zero;
        if (q < 0) { *s++ = '-'; q = -q; } else if (q) *s++ = '+';
        sp_put(s, (uint32_t)q);
        return d->unit == U_SEMI ? "SEMI" : "";
    case U_QSEMI: case U_ESEMI:
        q = ((int32_t)v - (int32_t)d->zero) * (d->unit == U_QSEMI ? 250 : 125);   /* thousandths of a semitone */
        if (q < 0) { *s++ = '-'; q = -q; } else if (q) *s++ = '+';
        s = sp_put(s, (uint32_t)q / 1000u);
        q = (q % 1000) / 10;                    /* (hundredths: .12 for an eighth) */
        if (q) { *s++ = '.'; if (q < 10) *s++ = '0'; s = sp_put(s, (uint32_t)(q % 10 ? q : q / 10)); }
        return "SEMI";
    case U_FINE:
        q = (((int32_t)v - (int32_t)d->zero) * 1000) / 256;   /* tenths of a cent */
        if (q < 0) { *s++ = '-'; q = -q; } else if (q && d->zero) *s++ = '+';
        sp_put_tenths(s, (uint32_t)q);
        return "CENT";
    case U_BIPCT:
        q = (((int32_t)v - (int32_t)d->zero) * 100) / (int32_t)d->zero;
        if (q < 0) { *s++ = '-'; q = -q; } else if (q) *s++ = '+';
        sp_put(s, (uint32_t)q);
        return "%";
    case U_DEPTH: {
        uint32_t c = (uint32_t)RW_DEPTH[v] * (d->zero ? d->zero : 1u) * 100u / 256u;   /* cents */
        if (!v) { sp_put_word(s, "OFF"); return ""; }
        if (c < 100u) { sp_put(s, c); return "CENT"; }
        sp_put_tenths(s, c / 10u);
        return "SEMI";
    }
    case U_PRE: sp_put_tenths(s, (v * 9297u + 500u) / 1000u); return "MS";
    case U_ROOM: sp_put_tenths(s, RW_ROOM_DS[v]); return "S";
    case U_OCT: sp_put(s, v); return "OCT";
    default: sp_put(s, v); return "";
    }
}
