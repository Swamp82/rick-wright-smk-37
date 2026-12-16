/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - an FM-1 tribute instrument. This file is the instrument's panel: the keys, the buttons and knobs,
 * MIDI, the lights, and the loop that keeps the screen and the flash up to date.
 *
 *   rw_params.h     what a sound is made of                 rw_engine.h   notes, the clock, the arpeggiators
 *   rw_poly.h ..    the voices (POLY, LEAD, STRINGS, DRUMS) rw_mix.h      the mixer and the audio interrupt's call
 *   rw_fx.h         the effects, the limiter, the master    rw_seq.h      the loops (a phrase recorder)
 *   rw_scale.h      scale, chords, tunings                  rw_store.h    what survives a power-off
 *   rw_ui.h         colours, the prism, cards, the browser  rw_scene.h    pages drawn as scenes
 *   rw_pages.h      the pages                               rw_loops.h    the loops' screens and controls
 *   rw_backup.h     the backup over USB
 *   gen/rw_bank.h   the factory programs (firmware/bank/factory.txt)
 *
 * It stands on the platform it was forked with (OberVave 3.6.1 by zvenson, on Felucca by Leo Kuroshita): platform.c
 * and what it includes - the hardware layer, the loader, USB, MIDI, the display driver, the updater - and the host
 * simulator tests/host.c. See LICENSING.md.
 *
 * Integers only (no FPU, no 64-bit division). One core: the audio interrupt runs whole between two instructions of
 * this file's loop. */
static void app_idle(void);
#define LCD_IDLE() app_idle()                   /* (lcd.c: while a strip goes out) */
#include <stdint.h>
static void midi_rt(uint32_t st);
#define MIDI_RT_HOOK(st) midi_rt(st)            /* (usb.c, midi_uart.c: clock and transport as they arrive) */
#include "platform.c"
#include "rw_params.h"
#include "rw_old.h"
#include "rw_engine.h"
#include "rw_seq.h"
#include "rw_scale.h"
#include "rw_bank.h"
#include "rw_store.h"

/* ---- the render meter. One audio half is HALF_FRAMES frames = 5,804 us at 44.1 kHz and engine_audio must be done
 * well inside it. Measured with the platform's timer around engine_audio, so an interrupt of higher priority that
 * lands inside is counted, as it is for the deadline.
 *   mt_last   the last half, us                    mt_max    the largest of the last ~2 s (two 1 s windows)
 *   mt_avg    the mean of the last full window     mt_peak   the largest since power-on or the last reset
 *   mt_over   halves that took longer than the block
 * platform.c adds the whole interrupt (AU_ISR_MAX), AU_XRUN (the interrupt outlasted the block) and AU_LATE (it began
 * more than 1.25 blocks after the one before). SEL on the GLOBAL page resets them. */
#define MT_BLOCK_US (HALF_FRAMES * 1000000u / FS)
#define MT_WINDOW (FS / HALF_FRAMES)
static volatile uint32_t mt_last, mt_max, mt_avg, mt_peak, mt_over, mt_reset; static uint32_t t_win, h_peak, h_miss, h_late, h_isr;   /* (0.15.1) the meter's last 10 s window */
#ifdef RW_HOST                                 /* (tests/host.c has no audio interrupt to time) */
#define AU_XRUN 0u
#define AU_LATE 0u
#define AU_ISR_MAX 0u
#define au_meter_reset() ((void)0)
#ifdef HOST_US
#define MT_T0() HOST_US()
#define MT_US(t0) (HOST_US() - (t0))
#endif
#else
#define MT_T0() fm1_ticks()
#define MT_US(t0) ((fm1_ticks() - (t0)) / FM1_TICKS_PER_US)
#endif
static void app_audio(int32_t *out, uint32_t n)
{
#ifdef MT_T0
    static uint32_t w_max, w_prev, w_sum, w_n;
    uint32_t t0 = MT_T0(), us;
#endif
    engine_audio(out, n);
#ifndef RW_HOST
    au_sounding = eng_sounding;                 /* (for the interrupt's meter: a late start in silence is the flash's) */
#endif
#ifdef MT_T0
    us = MT_US(t0);
    if (mt_reset) { mt_reset = 0; mt_peak = mt_over = 0; w_max = w_prev = w_sum = w_n = 0; au_meter_reset(); }
    mt_last = us;
    gov_us = us;                                /* (0.15.9) the governor reads it (rw_poly.h) */
    if (us > w_max) w_max = us;
    if (us > mt_peak) mt_peak = us;
    if (us > MT_BLOCK_US) mt_over++;
    w_sum += us;
    if (++w_n >= MT_WINDOW) { mt_avg = w_sum / w_n; w_prev = w_max; w_max = w_sum = w_n = 0; }
    mt_max = w_max > w_prev ? w_max : w_prev;
#endif
}

static uint32_t slen(const char *s);
#include "rw_ui.h"
#include "rw_scene.h"
#include "rw_pages.h"
#include "rw_iris.h"
#include "rw_loops.h"

/* the backup over USB (rw_backup.h) and what it asks of the shell */
#ifndef RW_HOST
static void bk_flush(void)
{
    uint32_t i;
    for (i = 0; st_dirty && i < 16u; i++) { st_t = fm1_ms - 2000u; fm1_wdt_feed(); store_idle(1); }
}
static int bk_transport(void) { return sq_run != 0u; }
static void bk_hold(void) { sq_stop = 1; ctl_panic = 1; }
#endif
#include "rw_backup.h"

/* ---- MIDI clock and transport, as they arrive (maybe inside an interrupt: single words only). The tempo is the
 * time 24 clocks take, counted in rendered frames: a first guess after one quarter, so that a master which starts
 * its clock with PLAY leads from the second beat, then the mean of four quarters, taken only when it moved by more
 * than 0.3 % (the clock's jitter must not wobble the loops). The phase is the engine's (rw_engine.h engine_clock) */
static uint32_t clk_n, clk_t0;
static volatile uint32_t clk_last_ms;
static void midi_rt(uint32_t st)
{
    if (set.ext_off) return;
    if (st == 0xF8u) {
        ctl_ext_clocks++;
        if (!clk_n || fm1_ms - clk_last_ms > 250u) { clk_n = 0; clk_t0 = eng_frames; }
        clk_last_ms = fm1_ms;
        clk_n++;
        if (clk_n == 25u && !ctl_ext_quarter) {
            uint32_t q = eng_frames - clk_t0;
            if (q > FS / 5u && q < FS * 8u / 5u) ctl_ext_quarter = q;
        } else if (clk_n == 97u) {
            uint32_t q = (eng_frames - clk_t0) / 4u, d = q > ctl_ext_quarter ? q - ctl_ext_quarter : ctl_ext_quarter - q;
            if (q > FS / 5u && q < FS * 8u / 5u && (!ctl_ext_quarter || d * 1000u > 3u * q)) ctl_ext_quarter = q;
            clk_n = 1; clk_t0 = eng_frames;
        }
    } else if (st == 0xFAu || st == 0xFBu) { clk_n = 0; ctl_ext_clocks = 0; sq_start = 1; }
    else if (st == 0xFCu) sq_stop = 1;
}

/* ---- the keys and MIDI in */
static uint8_t cc_map[128];                     /* controller -> value of the sound + 1 */
static void cc_map_init(void)                   /* the table's own numbers; the rest in its order from 14 up */
{
    uint32_t i, next = 14;
    for (i = 0; i < NSP; i++) if (SPDEF[i].cc) cc_map[SPDEF[i].cc] = (uint8_t)(i + 1u);
    for (i = 0; i < NSP; i++) {
        if (SPDEF[i].cc) continue;
        while (next < 120u && (cc_map[next] || next == 64u)) next++;
        if (next < 120u) cc_map[next++] = (uint8_t)(i + 1u);
    }
}
static void chord_post(uint32_t t, uint32_t on, uint32_t note, uint32_t vel)   /* a key is one note, or the SCALE page's chord */
{
    uint8_t ch[4];
    uint32_t n = scale_chord(note, ch), i;
    for (i = 0; i < n; i++) note_post(t, on, ch[i], vel);
}
#define KEY0 53u                                /* key 0 is F3 */
#if BOARD_SMK37
#define KEY_VEL(k) (fm1_in.key_vel[SMK_KEY_F3 + (k)] ? fm1_in.key_vel[SMK_KEY_F3 + (k)] : 100u)   /* the SMK's keys have velocity */
#else
#define KEY_VEL(k) 100u                         /* (the FM-1's keys have no velocity) */
#endif
static uint8_t key_note[27], key_trk[27];
static uint32_t keys_prev;
/* (0.10) While HOME is held the keys play nothing: three of them are commands, by what is printed over the FM-1's
 * black keys (left to right: OP1 .. OP6, PIT, GLO, MONO, POLY, one bare). HOME by itself acts when it is let go, and
 * only if no key was pressed meanwhile (app_main) */
#define KEY_HOLD 1u                             /* F#3, "OP1": the track's HOLD */
#define KEY_LMUTE 3u                            /* (0.13) G#3, "OP2": the selected layer of the loop muted */
#define KEY_LSOLO 5u                            /* (0.13) A#3, "OP3": ... soloed */
#define KEY_CLICK 13u                           /* (0.13) F#4, "OP6": the click on or off */
#define KEY_MONO 20u                            /* C#5, "MONO" */
#define KEY_POLY 22u                            /* D#5, "POLY" */
static uint32_t key_cmd;                        /* the keys pressed under HOME: no note then, none when they are let go */
static uint32_t home_keys;                      /* a key was pressed since HOME went down */
static void home_key(uint32_t k)
{
    if (k == KEY_HOLD) { ctl_latch ^= 1u << TRK; say(ctl_latch >> TRK & 1u ? "HOLD ON" : "HOLD OFF"); }
    else if (k == KEY_LMUTE || k == KEY_LSOLO) lay_toggle(TRK, k == KEY_LSOLO);
    else if (k == KEY_CLICK) { set.click = set.click == CLICK_ON ? CLICK_OFF : CLICK_ON; set_changed(); say(set.click == CLICK_ON ? "CLICK ON" : "CLICK OFF"); }
    else if (k == KEY_MONO || k == KEY_POLY) {
        uint32_t e = sp_engine(cur()->v);
        if (e == EG_LEAD) say("LEAD: MONO ONLY");          /* (rw_poly.h part_mode: the LEAD is always MONO) */
        else if (e != EG_POLY) say(e == EG_STRINGS ? "STRINGS: POLY ONLY" : "DRUMS: POLY ONLY");   /* (every key sounds) */
        else { sound_set(TRK, SP_PLAY, k == KEY_MONO ? PM_MONO : PM_POLY); say(k == KEY_MONO ? "MONO" : "POLY"); }
    }
}
static void keys_in(void)
{
    static uint32_t home_was;
    uint32_t now = fm1_in.notes & 0x7FFFFFFu, diff = now ^ keys_prev, k, home = fm1_in.buttons >> BTN_HOME & 1u;
    if (home && !home_was) home_keys = 0;
    home_was = home;
    if (!diff) return;
    keys_prev = now;
    for (k = 0; k < 27u; k++) {
        uint32_t ch;
        if (!(diff >> k & 1u)) continue;
        if (now >> k & 1u) {
            if (home) { key_cmd |= 1u << k; home_keys = 1; home_key(k); continue; }
        } else if (key_cmd >> k & 1u) { key_cmd &= ~(1u << k); continue; }
        if (now >> k & 1u) {
            key_note[k] = (uint8_t)clampi((int32_t)KEY0 + 12 * set.oct + (int32_t)k, 0, 127);
            key_trk[k] = (uint8_t)TRK;
        }
        ch = set.midi_ch ? (set.midi_ch - 1u + key_trk[k]) & 15u : 0u;   /* out on the track's channel */
        if (now >> k & 1u) { chord_post(key_trk[k], 1, key_note[k], KEY_VEL(k)); midi_send(0x90u | ch, key_note[k], KEY_VEL(k)); }
        else { chord_post(key_trk[k], 0, key_note[k], 0); midi_send(0x80u | ch, key_note[k], 0); }
    }
}
/* MIDI CH ANY: everything plays the track under the keys. A channel: it plays that track too, and the next three
 * channels play tracks B, C and D whatever the panel is on */
static uint8_t mi_note_trk[128];                /* (0.15.3) the track a MIDI note began on, + 1: its release goes there
                                                 * too, as a key's does, even if the panel's track changed meanwhile
                                                 * (else the old track's notes were held for good) */
static void midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ch = (st & 15u) + 1u, kind = st & 0xF0u, t = TRK, own = 1;
        if (st >= 0xF0u) continue;
        if (set.midi_ch) {
            if (ch < set.midi_ch || ch >= set.midi_ch + NTRK) continue;
            if (ch != set.midi_ch) { t = ch - set.midi_ch; own = 0; }
        }
        if (kind == 0x90u && d2) {
            if (own) { mi_note_trk[d1 & 127u] = (uint8_t)(t + 1u); chord_post(t, 1, d1, d2); } else note_post(t, 1, d1, d2);
        } else if (kind == 0x80u || kind == 0x90u) {
            if (own) {
                uint32_t w = mi_note_trk[d1 & 127u];
                mi_note_trk[d1 & 127u] = 0;
                chord_post(w ? w - 1u : t, 0, d1, 0);
            } else note_post(t, 0, d1, 0);
        }
        else if (kind == 0xE0u) ctl_bend = (int32_t)(d1 | d2 << 7) - 8192;
        else if (kind == 0xC0u && d1 < NPROG) trk_load(t, d1);
        else if (kind == 0xB0u) {
            if (d1 == 7u) ctl_cc7 = d2;
            else if (d1 == 64u) ctl_pedal = d2 >= 64u;
            else if (d1 == 120u || d1 == 123u) ctl_panic = 1;
            else if (cc_map[d1]) {
                uint32_t p = cc_map[d1] - 1u;
                sound_set(t, p, ((int32_t)d2 * sp_def(live_p[t].v, p)->max + 63) / 127);
            }
        }
    }
}
#if BOARD_SMK37
#include "rw_smk.h"                             /* the SMK-37's wheels, velocity, outer keys, faders, < > */
#endif
static uint32_t idle_ok;
static void app_idle(void)                      /* while the screen is being sent: the notes go on */
{
    static uint32_t busy;
    if (!idle_ok || busy) return;
    busy = 1;
    keys_in();
    midi_in();
#if BOARD_SMK37
    rw_smk_poll();
#endif
    busy = 0;
}

/* ---- the buttons and the knobs outside the loops' page */
static void panel_buttons(uint32_t b)
{
    uint32_t nav = b & (1u << BTN_SEQ | 1u << BTN_EDIT | 1u << BTN_ENV | 1u << BTN_LFO | 1u << BTN_FX | 1u << BTN_GLO | 1u << BTN_ARP | 1u << BTN_SAVE);
    if (page == PG_BROWSER && nav) browser_close(1);   /* (leaving the browser by another page: what was heard stays) */
    if (b >> BTN_HOME & 1u) {
        if (page == PG_BROWSER) browser_close(0);
        else page = page == PG_PERFORM ? (uint32_t)PG_MIXER : (uint32_t)PG_PERFORM;
    }
    if (b >> BTN_SEQ & 1u) { page = PG_SEQ; sv = sv_main; }
    if (b >> BTN_EDIT & 1u) page = page >= PG_ENGINE && page < PG_FILTER2 ? page + 1u : (uint32_t)PG_ENGINE;
    if (b >> BTN_ENV & 1u) page = page == PG_FENV ? PG_AENV : PG_FENV;
    if (b >> BTN_LFO & 1u) page = page >= PG_LFO && page < PG_LFO2 ? page + 1u : (uint32_t)PG_LFO;
#if BOARD_SMK37
#define PG_FX_LAST PG_PHASER2                   /* (the SMK's phaser has two pages) */
#else
#define PG_FX_LAST PG_CHORUS
#endif
    if (b >> BTN_FX & 1u) page = page >= PG_DELAY && page < PG_FX_LAST ? page + 1u : (uint32_t)PG_DELAY;
    if (b >> BTN_GLO & 1u) page = page == PG_SCALE ? (uint32_t)PG_DRIVE : page >= PG_OUTPUT && page < PG_SCALE ? page + 1u : (uint32_t)PG_OUTPUT;
    if (b >> BTN_ARP & 1u) {
        if (page == PG_ARP) sound_set(TRK, SP_ARP, cur()->v[SP_ARP] ? AR_OFF : AR_UP);
        else page = PG_ARP;
    }
    if (b >> BTN_SAVE & 1u) { if (page == PG_SAVE) save_do(); else save_open(); }
    if (b >> BTN_SEL & 1u) {
        if (page == PG_BROWSER) browser_close(1);
        else if (page == PG_SAVE) sv_field ^= 1u;
        else if (page == PG_GLOBAL) { mt_reset = 1; h_peak = h_miss = h_late = h_isr = 0; t_win = fm1_ms; say("METER RESET"); }
        else if (page == PG_ARP) { ctl_latch ^= 1u << TRK; say(ctl_latch >> TRK & 1u ? "HOLD ON" : "HOLD OFF"); }   /* (0.10: the play page's is HOME + OP1) */
    }
}
static void panel_knobs(void)
{
    uint32_t i;
    int32_t e;
    if ((e = fm1_enc_take(ENC_PRESETS)) != 0 && page != PG_SAVE) {
        if (page != PG_BROWSER) browser_open();
        browser_show(br_step(br_slot, e));
    }
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        if (page == PG_BROWSER) browser_bank(e);
        else if (page == PG_SAVE) {
            if (!sv_field) sv_slot = (uint32_t)clampi((int32_t)sv_slot + e, (int32_t)NFACT, (int32_t)NPROG - 1);
            else sv_name[sv_cur] = (char)(32 + ((int32_t)sv_name[sv_cur] - 32 + e + 640) % 64);
        }
        else if (page == PG_MIXER) mix_row = (uint32_t)clampi((int32_t)mix_row + e, 0, 6);
        else { set.trk = (uint8_t)clampi((int32_t)set.trk + e, 0, (int32_t)NTRK - 1); set_changed(); }
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {
        if (page == PG_PERFORM) {               /* (0.10) the play page's sets of knobs; the engine is EDIT's first page */
            perf_set[TRK] = (uint8_t)clampi((int32_t)perf_set[TRK] + e, 0, (int32_t)NPERF - 1);
            say(PERF_NAME[sp_engine(cur()->v)][perf_set[TRK]]);
        }
        else if (page == PG_SAVE) { if (sv_field) sv_cur = (uint32_t)clampi((int32_t)sv_cur + e, 0, (int32_t)SOUND_NAME - 1); }
        else if (page >= PG_ENGINE && page <= PG_SCALE) page = (uint32_t)clampi((int32_t)page + e, PG_ENGINE, PG_SCALE);
    }
    for (i = 0; i < 4u; i++) {
        if (!(e = fm1_enc_take(ENC_KNOB1 + i))) continue;
        if (page == PG_MIXER) mix_turn(i, e);
        else if (page != PG_BROWSER && page != PG_SAVE) rd_turn(page, i, e);
    }
}
static void lights(void)
{
    static uint32_t prev = 0xFFFFFFFFu, glow_prev = 0xFFFFFFFFu, beats, beat_t;
    uint32_t lit = keys_prev, base = (uint32_t)((int32_t)KEY0 + 12 * set.oct), k, state = 0, glow, e = sp_engine(cur()->v);
    for (k = 0; k < NV; k++)                    /* the voices that sound, on their keys */
        if (ui_vlevel[k] > 300 && ui_vnote[k] >= base && ui_vnote[k] < base + 27u) lit |= 1u << (ui_vnote[k] - base);
    /* (0.11) the command keys show what they set: OP1 the track's HOLD; MONO or POLY how the sound is played - the
     * POLY engine's play mode (neither for PAIR and STACK), and for the others the one they always are (LEAD mono,
     * STRINGS and DRUMS every key). Dim under the notes; while HOME is held it is all the keys show, bright */
    if (ctl_latch >> TRK & 1u) state |= 1u << KEY_HOLD;
    if (set.click == CLICK_ON) state |= 1u << KEY_CLICK;                /* (0.13) and the selected layer: muted, soloed */
    if (lay_mute[TRK] >> (lay_sel[TRK] & 15u) & 1u) state |= 1u << KEY_LMUTE;
    if (lay_solo[TRK] >> (lay_sel[TRK] & 15u) & 1u) state |= 1u << KEY_LSOLO;
    if (e == EG_LEAD || (e == EG_POLY && cur()->v[SP_PLAY] == PM_MONO)) state |= 1u << KEY_MONO;
    else if (e != EG_POLY || cur()->v[SP_PLAY] == PM_POLY) state |= 1u << KEY_POLY;
    glow = state;
    if (fm1_in.buttons >> BTN_HOME & 1u) { lit = state; glow = 0; }
    if (glow != glow_prev) {
        if (glow_prev == 0xFFFFFFFFu)           /* (0.11) the fourteen buttons always glow: their names read in the dark; */
            for (k = 0; k < 14u; k++) fm1_led_key_glow(k, 1);   /* the one in use is lit over it */
        glow_prev = glow;
        for (k = 0; k < 27u; k++) fm1_led_key_glow(KEY_LED(k), glow >> k & 1u);
    }
    if (ui_sq_beats != beats) { beats = ui_sq_beats; beat_t = fm1_ms; }
    if (sq_run && fm1_ms - beat_t < 90u) lit |= 1u << 27;               /* PLAY flashes on the beat */
    if (cur()->v[SP_ARP] || page == PG_ARP) lit |= 1u << 28;
    if (set.oct < 0) lit |= 1u << 29;
    if (set.oct > 0) lit |= 1u << 30;
    if (sq_rec == RS_WRITING || (sq_rec == RS_ARMED && (fm1_ms / 250u) & 1u)) lit |= 1u << 31;
    if (lit != prev) {
        prev = lit;
        for (k = 0; k < 27u; k++) fm1_led_key(KEY_LED(k), lit >> k & 1u);
        fm1_led_key(BTN_PLAY, lit >> 27 & 1u);
        fm1_led_key(BTN_ARP, lit >> 28 & 1u);
        fm1_led_key(BTN_OCT_DOWN, lit >> 29 & 1u);
        fm1_led_key(BTN_OCT_UP, lit >> 30 & 1u);
        fm1_led_key(BTN_REC, lit >> 31 & 1u);
    }
    fm1_led_key(BTN_SEQ, page == PG_SEQ);
    fm1_led_key(BTN_HOME, page == PG_PERFORM);
    fm1_led_key(BTN_EDIT, page >= PG_ENGINE && page <= PG_FILTER2);
    fm1_led_key(BTN_ENV, page == PG_FENV || page == PG_AENV);
    fm1_led_key(BTN_LFO, page >= PG_LFO && page <= PG_LFO2);
    fm1_led_key(BTN_FX, page >= PG_DELAY && page <= PG_FX_LAST);
    fm1_led_key(BTN_GLO, page >= PG_DRIVE && page <= PG_SCALE);
    fm1_led_key(BTN_SAVE, page == PG_SAVE || (page == PG_SEQ && sv == SV_LIB) || lib_wait_on);
}

static void app_main(void)
{
    uint32_t t_meter = 0, t_draw = 0, converted;
    engine_init();
    cc_map_init();
    converted = (uint32_t)store_boot();
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    if (set.oct < -3 || set.oct > 3) set.oct = 0;
    if (set.midi_ch > 16u) set.midi_ch = 0;
    if (set.count_in > 2u) set.count_in = 1;
    if (set.quant > 100u) set.quant = 0;
    set_apply();
    ctl_panic = 0;
    rw_splash();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    if (converted) say("YOUR SOUNDS AND LOOPS: 0.8");

    for (;;) {
        uint32_t rel, b;
#ifdef RW_HOST                                 /* (the host's scripts: 'set <n> <value>'; 100 + n: value n of the sound) */
        if (host_set_at >= 100u && host_set_at < 100u + NSP) { sound_set(TRK, host_set_at - 100u, host_set_to); host_set_at = 99u; }
        if (host_set_at < 9u) {
            uint8_t *f[9] = {&set.m_vol, &set.m_dj, &set.m_drive, &set.m_comp, &set.dv_type, &set.dv_amt, &set.dv_tone, &set.dv_mix, &set.send[0][SEND_DRIVE]};
            *f[host_set_at] = host_set_at == 8u ? (uint8_t)(host_set_to * 100u / 127u) : host_set_to;
            host_set_at = 99u; set_apply();
        }
#endif
        if (backup_poll()) { platform_poll(); continue; }   /* a backup is being written back: nothing else runs */
        platform_poll();
        keys_in();
        midi_in();
#if BOARD_SMK37
        rw_smk_poll();
#endif
        loops_poll();
        if (ctl_ext_quarter && fm1_ms - clk_last_ms > 1000u) ctl_ext_quarter = 0;   /* the MIDI clock stopped coming */
        if (fm1_ms - t_meter >= 250u) {
            t_meter = fm1_ms;
            /* (0.15.1) the meter starts again every 10 s by itself; what it shows is the larger of the window now and
             * the one before, so a miss stays on the page 10 to 20 s and an old one no longer reddens it for good */
            uint32_t c_miss = mt_over + AU_XRUN, c_late = AU_LATE, c_isr = AU_ISR_MAX, c_peak = mt_peak;
            m_last = mt_last; m_avg = mt_avg; m_max = mt_max;
            mtr_peak = c_peak > h_peak ? c_peak : h_peak;
            m_miss = c_miss > h_miss ? c_miss : h_miss; m_late = c_late > h_late ? c_late : h_late; m_isr = c_isr > h_isr ? c_isr : h_isr;
            if (fm1_ms - t_win >= 10000u && !mt_reset) {
                t_win = fm1_ms; h_peak = c_peak; h_miss = c_miss; h_late = c_late; h_isr = c_isr; mt_reset = 1;
            }
            m_gr = (uint32_t)ui_out_gr; ui_out_gr = 65536;
        }

        b = fm1_input_edges(&rel);
        if ((b >> BTN_HOME & 1u) && !(fm1_in.buttons >> BTN_HOME & 1u)) home_keys = 0;   /* (a tap already over: keys_in never saw it down) */
        b &= ~(1u << BTN_HOME);                 /* (0.10) HOME acts when it is let go, unless a key was a command meanwhile */
        if ((rel >> BTN_HOME & 1u) && !home_keys) b |= 1u << BTN_HOME;
#if BOARD_SMK37
        rw_smk_buttons(b);
#endif
        if (b >> BTN_PLAY & 1u) tr_play();
        if (b >> BTN_REC & 1u) { rec_pressed(); tr_rec(); }
        if (b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) {
            set.oct = (int8_t)clampi(set.oct + (b >> BTN_OCT_UP & 1u ? 1 : -1), -3, 3);
            store_mark(ST_SET);
        }
        if (page == PG_SEQ) {
            uint32_t away = b & (1u << BTN_ENV | 1u << BTN_LFO | 1u << BTN_FX | 1u << BTN_ARP);
            if (away) panel_buttons(away); else loops_button(b, rel);
            if (page == PG_SEQ) loops_knobs();
        } else {
            panel_buttons(b);
            if (page != PG_SEQ) panel_knobs();
        }
        lights();

        idle_ok = 1;
        if (page == PG_PERFORM || page == PG_BROWSER || page == PG_SAVE) draw_classic();
        else if (fm1_ms - t_draw >= 30u) {
            t_draw = fm1_ms; ui_fresh = 1;
            if (page == PG_SEQ) draw_loops();
            else if (page == PG_MIXER) { mixer_meters(); scene_show(scene_mixer, EDIT_STRIPS, 5); }
            else scene_show(scene_edit, EDIT_STRIPS, 5);
        }
        idle_ok = 0;
#if defined(RW_USB_DIAG)
        {   /* (0.15.9-q2, diagnostic) the flash writes let through, and those with sound still at the output */
            int q = engine_quiet() && !sq_run && sq_rec == RS_OFF;
            if (q && st_dirty && fm1_ms - st_t >= 1500u) { st_wr++; if (eng_still <= 86u) st_loud++; }
            store_idle(q);
        }
#else
        store_idle(engine_quiet() && !sq_run && sq_rec == RS_OFF);
#endif   /* (0.11: an armed FREE loop stands, and will want its spare) */
    }
}
