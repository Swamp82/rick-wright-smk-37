/* SPDX-License-Identifier: GPL-3.0-only
 * The SMK-37's two wheels for Rick Wright (BOARD_SMK37 only). After OberVave's obv_smk.h smk_wheels (zvenson):
 * the FM-1 has no wheels, so on the SMK nothing read them. Pitch = ctl_bend (as a MIDI bend; the sound's BEND
 * range applies), mod = the sound's MOD DPT (as MIDI CC 1). Each is sent only when it changes, so a MIDI bend or
 * CC 1 from the computer still works while the wheels rest, and loading a sound does not overwrite its MOD DPT. */
#include "smk_wheel.h"

static void rw_smk_wheels(void)
{
    enum { DEAD = 12, MOD_LO = 485, MOD_HI = 615 };
    static smk_pw_t pw;
    static int32_t mlo, mhi, last_b = 0x7FFFFFFF, last_m = -1;
    int32_t m = fm1_in.wheel[1], mw, b, span;
    if (fm1_in.frames < 300u)                   /* (the readings settle) */
        return;
    if (!mhi) {
        mlo = m < MOD_LO ? m : MOD_LO;
        mhi = m > MOD_HI ? m : MOD_HI;
    }
    if (m < mlo) mlo = m;
    if (m > mhi) mhi = m;
    span = mhi - mlo - DEAD > 1 ? mhi - mlo - DEAD : 1;
    mw = mhi - m <= DEAD ? 0 : (mhi - m - DEAD) * 127 / span;   /* up = lower raw */
    if (mw < 0) mw = 0;
    if (mw > 127) mw = 127;
    b = smk_pw_bend(&pw, fm1_in.wheel[0], fm1_ms) * 8192 / (SMK_PW_ST * 4096);   /* -> the MIDI bend's -8192..8191 */
    if (b < -8192) b = -8192;
    if (b > 8191) b = 8191;
    if (b != last_b) { last_b = b; ctl_bend = b; }
    if (last_m < 0) last_m = mw;                /* the first reading: where the wheel rests, not a move */
    else if (mw != last_m) { last_m = mw; sound_set(TRK, SP_WHEEL, (uint32_t)mw * sp_def(live_p[TRK].v, SP_WHEEL)->max / 127u); }
}

/* ---- the keys: velocity (the unit's factory curves, hal/smk_input.h) and the 10 outer keys (C3-E3, G#5-C6) */
static uint8_t rw_ext_note[FM1_NKEY], rw_ext_trk[FM1_NKEY];
static void rw_smk_outer_keys(void)
{
    int32_t e;
    while ((e = smk_extkey_take()) >= 0) {      /* keybed key << 8 | velocity, 0 = release */
        uint32_t kk = ((uint32_t)e >> 8) % FM1_NKEY, vel = (uint32_t)e & 0xFFu, ch;
        if (vel) {
            rw_ext_note[kk] = (uint8_t)clampi((int32_t)KEY0 + 12 * set.oct + (int32_t)kk - (int32_t)SMK_KEY_F3, 1, 127);
            rw_ext_trk[kk] = (uint8_t)TRK;
            ch = set.midi_ch ? (set.midi_ch - 1u + rw_ext_trk[kk]) & 15u : 0u;
            chord_post(rw_ext_trk[kk], 1, rw_ext_note[kk], vel);
            midi_send(0x90u | ch, rw_ext_note[kk], vel);
        } else if (rw_ext_note[kk]) {
            ch = set.midi_ch ? (set.midi_ch - 1u + rw_ext_trk[kk]) & 15u : 0u;
            chord_post(rw_ext_trk[kk], 0, rw_ext_note[kk], 0);
            midi_send(0x80u | ch, rw_ext_note[kk], 0);
            rw_ext_note[kk] = 0;
        }
    }
}

/* ---- the 4 faders, three banks (FADER BANK steps A > B > C; its LED lit on B and C):
 *   A  the track's sound: CUTOFF, RESO, ENV AMT, RELEASE
 *   B  the four tracks' levels (the mixer's LEVEL row, 0 dB at 80 %)
 *   C  the effects: the track's sound's CHORUS, ECHO and ROOM mix, and the PHASER's depth (rw_phaser.h)
 * A fader acts only once it moves (also after a bank change), so nothing jumps; the toast shows what it set */
static uint32_t rw_fbank;
static uint8_t rw_fad_base[4] = {0xFF, 0xFF, 0xFF, 0xFF}, rw_fad_live[4];
static char rw_fad_msg[24];
static const uint8_t RW_FAD_P[2][4] = {{SP_CUTOFF, SP_RESO, SP_CONTOUR, SP_L_FADE}, {SP_CHO_MIX, SP_ECHO_MIX, SP_ROOM_MIX, 0}};
static const char *const RW_FX_NAME[3] = {"CHORUS", "ECHO", "ROOM"};
static const char *const RW_BANK_NAME[3] = {"FADERS: SOUND", "FADERS: TRACK LEVELS", "FADERS: EFFECTS"};
static void rw_smk_faders(void)
{
    uint32_t i;
    if (fm1_in.frames < 300u)
        return;
    for (i = 0; i < 4u; i++) {
        uint32_t v = fm1_in.fader[i], pct;
        if (rw_fad_base[i] == 0xFFu) { rw_fad_base[i] = (uint8_t)v; continue; }
        if (!rw_fad_live[i]) {
            if ((v > rw_fad_base[i] ? v - rw_fad_base[i] : rw_fad_base[i] - v) < 3u) continue;   /* (not moved yet) */
            rw_fad_live[i] = 1;
        } else if (v == rw_fad_base[i]) continue;
        rw_fad_base[i] = (uint8_t)v;
        pct = (v * 100u + 63u) / 127u;
        rw_fad_msg[0] = 0;
        if (rw_fbank == 2u && i == 3u) {        /* the phaser: not a value of the sound */
            set.ph[PH_DEPTH] = (uint8_t)v;
            set_changed();
            scat(rw_fad_msg, "PHASER");
        } else if (rw_fbank != 1u) {
            uint32_t p = RW_FAD_P[rw_fbank ? 1 : 0][i];
            sound_set(TRK, p, (int32_t)((v * sp_def(live_p[TRK].v, p)->max + 63u) / 127u));
            scat(rw_fad_msg, rw_fbank ? RW_FX_NAME[i] : sp_def(live_p[TRK].v, p)->label);   /* (the three are all "MIX") */
        } else {
            set.level[i] = (uint8_t)pct;
            set_changed();
            scat(rw_fad_msg, "TRACK "); rw_fad_msg[6] = (char)('A' + i); rw_fad_msg[7] = 0;
        }
        scat(rw_fad_msg, " "); fmt_u(rw_fad_msg + slen(rw_fad_msg), pct); scat(rw_fad_msg, "%");
        say(rw_fad_msg);
    }
}

/* ---- the extra buttons: < > step the sound browser as PRESETS does (heard at once, SEL keeps it), FADER BANK */
static void rw_smk_buttons(uint32_t b)
{
    uint32_t i;
    if (b >> BTN_FADER_BANK & 1u) {
        rw_fbank = (rw_fbank + 1u) % 3u;
        for (i = 0; i < 4u; i++) { rw_fad_base[i] = fm1_in.fader[i]; rw_fad_live[i] = 0; }
        say(RW_BANK_NAME[rw_fbank]);
    }
    fm1_led_key(BTN_FADER_BANK, rw_fbank != 0u);
    if ((b & (1u << BTN_LEFT | 1u << BTN_RIGHT)) && page != PG_SAVE) {
        if (page != PG_BROWSER) browser_open();
        browser_show(br_step(br_slot, b >> BTN_RIGHT & 1u ? 1 : -1));
    }
}

/* everything the SMK adds that runs with the keys (main loop and while the screen is sent) */
static void rw_smk_poll(void)
{
    rw_smk_wheels();
    rw_smk_outer_keys();
    rw_smk_faders();
}
