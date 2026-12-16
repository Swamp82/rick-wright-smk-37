/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the mixer and the audio interrupt's one call (engine_audio).
 *
 * A track: its voices into its own bus; the program's boost (LEVEL above 0 dB), the soft stage (rw_fx.h), the fader
 * (with the program's TRIM), the pan; after the fader, both sides as one, into four sends: chorus, echo, room, drive.
 * The fader is in half decibels around 80 (0 dB; 0 is off), the pan a balance (the far side falls in a straight line,
 * the near side stays), a send 0 .. 100 %. The main loop works the gains out (mix_set) and the interrupt glides to them
 * over one half-buffer. The effects are each program's own and there is one chain: its returns stand at the largest
 * MIX among the four programs, every track is sent in by its own MIX against that, and the chain's times and tones
 * are those of the track the panel is on. */
enum { SEND_CHORUS, SEND_ECHO, SEND_ROOM, SEND_DRIVE, NSEND };
static volatile int32_t mx_gain[NTRK] = {4096, 4096, 4096, 4096};   /* the fader, Q12 */
static volatile int32_t mx_left[NTRK] = {4096, 4096, 4096, 4096}, mx_right[NTRK] = {4096, 4096, 4096, 4096};
static volatile uint16_t mx_send[NSEND][NTRK] = {{256, 256, 256, 256}, {256, 256, 256, 256}, {256, 256, 256, 256}, {0, 0, 0, 0}};   /* Q8 */
static void mix_set(uint32_t t, uint32_t level, int32_t pan, const uint8_t *send)   /* level 0 .. 100, pan -50 .. 50, send[NSEND] 0 .. 100 */
{
    uint32_t i;
    mx_gain[t] = level ? rw_db_q12(((int32_t)level - 80) * 2) : 0;
    mx_left[t] = pan > 0 ? 4096 * (50 - pan) / 50 : 4096;
    mx_right[t] = pan < 0 ? 4096 * (50 + pan) / 50 : 4096;
    for (i = 0; i < NSEND; i++) mx_send[i][t] = (uint16_t)((send[i] > 100u ? 100u : send[i]) * 256u / 100u);
}

static int32_t bus[NTRK][2u * HALF_FRAMES], snd[NSEND][HALF_FRAMES];
static int32_t mono[HALF_FRAMES] __attribute__((section(".pool")));
static int32_t fad_now[NTRK], boost_now[NTRK] = {4096, 4096, 4096, 4096};
static uint16_t prog_share[NTRK][3];            /* a program's own MIX against the return's level, Q8 */
static volatile int32_t ui_out_gr = 65536;      /* the smallest gain the output's limiter used, Q16 (the screen takes it) */
static volatile uint32_t ui_trk_peak[NTRK];     /* each track's peak after its fader (the mixer's meters take it) */
static uint32_t eng_sounding;
static volatile uint32_t eng_still;             /* (0.15.9) halves in a row the output stayed under -62 dBFS */
static int32_t vol_q12;
static inline int32_t mix_fit(int64_t v) { return v > 1000000 ? 1000000 : v < -1000000 ? -1000000 : (int32_t)v; }

#if BOARD_SMK37
#include "rw_phaser.h"                          /* the SMK's phaser on the dry mix */
#endif
static void engine_audio(int32_t *out, uint32_t n)
{
    static const uint8_t MIXP[3] = {SP_CHO_MIX, SP_ECHO_MIX, SP_ROOM_MIX};
    uint32_t at, i, t, k, used = 0, open = 0;
    uint8_t top[3];
    for (k = 0; k < 3u; k++) {
        top[k] = 0;
        for (t = 0; t < NTRK; t++) if (live_p[t].v[MIXP[k]] > top[k]) top[k] = live_p[t].v[MIXP[k]];
        for (t = 0; t < NTRK; t++) prog_share[t][k] = (uint16_t)(live_p[t].v[MIXP[k]] == top[k] ? 256u : (uint32_t)live_p[t].v[MIXP[k]] * 256u / top[k]);
    }
    rw_fx_set(&live_p[ctl_fx_trk % NTRK], top, tempo_quarter());
    vol_q12 = (int32_t)((ctl_cc7 * ctl_cc7) >> 2);
    for (t = 0; t < NTRK; t++) for (i = 0; i < 2u * n; i++) bus[t][i] = 0;
    for (k = 0; k < NSEND; k++) for (i = 0; i < n; i++) snd[k][i] = 0;
    pv_govern();                                /* (0.15.9) over budget: let a voice go */
    for (at = 0; at < n; at += CTL) {
        engine_notes();
        engine_clock();
        for (t = 0; t < NTRK; t++) part_prepare(&pt[t]);
        used |= pv_run(bus, at);
        for (t = 0; t < NTRK; t++) {
            if (str_render(t, bus[t] + 2u * at)) used |= 1u << t;
            if (dr_render(t, bus[t] + 2u * at)) used |= 1u << t;
        }
    }
    eng_sounding = used;
    for (t = 0; t < NTRK; t++) {
        int32_t want = (int32_t)(((int64_t)mx_gain[t] * pt[t].trim_q12) >> 12), g0 = fad_now[t], b0 = boost_now[t], bw = pt[t].boost_q12;
        int32_t gl = mx_left[t], gr = mx_right[t], g, dg, b, db;
        uint32_t pk = 0;
        if (!(used >> t & 1u)) { fad_now[t] = want; boost_now[t] = bw; continue; }
        fad_now[t] += (want - g0) / 2; boost_now[t] += (bw - b0) / 2;
        g = g0 << 8; dg = ((fad_now[t] - g0) << 8) / (int32_t)n;
        b = b0 << 8; db = ((boost_now[t] - b0) << 8) / (int32_t)n;
        if (b0 != 4096 || boost_now[t] != 4096)
            for (i = 0; i < n; i++, b += db) {
                bus[t][2u * i] = mix_fit(((int64_t)bus[t][2u * i] * (b >> 8)) >> 12);
                bus[t][2u * i + 1u] = mix_fit(((int64_t)bus[t][2u * i + 1u] * (b >> 8)) >> 12);
            }
#ifdef RW_HOST
        for (i = 0; i < 2u * n; i++) { int32_t a = bus[t][i] < 0 ? -bus[t][i] : bus[t][i]; if (a > host_pre_pk[t]) host_pre_pk[t] = a; }
#endif
        for (i = 0; i < n; i++, g += dg) {
            int32_t l = rw_track_knee(bus[t][2u * i]), r = rw_track_knee(bus[t][2u * i + 1u]);
            uint32_t al, ar;
            l = (int32_t)(((int64_t)l * (g >> 8) >> 12) * gl >> 12);
            r = (int32_t)(((int64_t)r * (g >> 8) >> 12) * gr >> 12);
            al = (uint32_t)(l < 0 ? -l : l); ar = (uint32_t)(r < 0 ? -r : r);
            if (al > pk) pk = al;
            if (ar > pk) pk = ar;
            out[2u * i] += l; out[2u * i + 1u] += r;
            mono[i] = (l + r) >> 1;
        }
        for (k = 0; k < NSEND; k++) {
            int32_t s = mx_send[k][t];
            if (k < 3u && prog_share[t][k] != 256u) s = (s * prog_share[t][k]) >> 8;
            if (!s) continue;
            open |= 1u << k;
            if (s == 256) for (i = 0; i < n; i++) snd[k][i] += mono[i];
            else for (i = 0; i < n; i++) snd[k][i] += (mono[i] * s) >> 8;
        }
        if (pk > ui_trk_peak[t]) ui_trk_peak[t] = pk;
    }
    for (i = 0; i < 2u * n; i++)                /* MIDI volume and the output's soft stage */
        out[i] = rw_tanh((clampi(out[i], -262144, 262143) >> 2) * vol_q12 >> 10);
    for (k = 0; k < NSEND; k++)
        if (open >> k & 1u)
            for (i = 0; i < n; i++) snd[k][i] = rw_fit16((clampi(snd[k][i], -262144, 262143) >> 2) * vol_q12 >> 10);
#if BOARD_SMK37
    rw_phaser(out, n);                          /* before the returns: the tails are not swept */
#endif
    rw_fx_run(out, snd[SEND_CHORUS], snd[SEND_ECHO], snd[SEND_ROOM], n);
    if ((open >> SEND_DRIVE & 1u) || (uint32_t)(dv_tone_z + 8) > 16u) rw_send_drive(out, snd[SEND_DRIVE], n);
    else rw_drive_rest();
    if (used || echo_on || rv_on) {
        int32_t low = rw_limit(&rw_out_lim, out, n, RW_OUT_TOP);
        if (low < ui_out_gr) ui_out_gr = low;
#ifdef RW_HOST
        if (low < host_gr[0]) host_gr[0] = low;
#endif
    } else rw_lim_rest(&rw_out_lim);
    rw_master(out, n);
    {   /* (0.15.9) how long the output itself has been silent: a flash write stops the interrupts (the USB stream too, and
         * the computer then plays what it had a quarter second before), so it waits for the echo's and the room's tails */
        int32_t pk = 0;
        for (i = 0; i < 2u * n; i++) { int32_t a = out[i] < 0 ? -out[i] : out[i]; if (a > pk) pk = a; }
        if (pk > 24) eng_still = 0; else if (eng_still < 0xFFFFu) eng_still++;
    }
    for (i = 0; i < n && click_level; i++) {    /* the click: after everything, never in a send */
        int32_t c;
        click_phase += click_step;
        c = click_phase & 0x80000000u ? click_level : -click_level;
        out[2u * i] += c; out[2u * i + 1u] += c;
        click_level -= (click_level >> 8) + 1;
        if (click_level < 64) click_level = 0;
    }
}
