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
