/* SPDX-License-Identifier: GPL-3.0-only */
/* The SMK-37's phaser (BOARD_SMK37): a stereo phaser on the dry mix, before the effects' returns (the echo's and the
 * room's tails are not swept). 2 .. 12 first-order all-passes a side, their corner swept by one slow sine (the right
 * side SPREAD behind the left), the output fed back (FEEDBACK). COLOR, as the colour switch of the classic phaser
 * pedals: much more regeneration and a wider, lower sweep - the throaty, resonant swoosh. DEPTH mixes it in: at the
 * top dry and swept are half and half, where the notches go deepest. Integers only; the corners are worked out
 * every 16 frames. Its settings: the PHASER and PHASER + pages (FX), fader 4 of bank C, kept with the settings
 * (rw_pages.h ph_apply). */
#define PH_STAGES 12u                           /* at most */
static volatile uint32_t ctl_ph_depth;          /* 0 .. 127 */
static volatile uint32_t ctl_ph_step = 34087u;  /* the sweep: 2^32 x Hz / 44100 */
static volatile int32_t ctl_ph_fb = 13107;      /* feedback, Q15 (COLOR's added in the interrupt) */
static volatile uint32_t ctl_ph_n = 6u;         /* stages in use */
static volatile uint32_t ctl_ph_color;          /* 1: COLOR on */
static volatile uint32_t ctl_ph_spread = 0x40000000u;   /* the right side's sweep behind the left, of a turn */
static uint32_t ph_lfo;
static int32_t ph_z[2][PH_STAGES], ph_last[2], ph_mix;   /* ph_mix: the depth now, Q15, glides to the asked one */

static inline __attribute__((always_inline)) int32_t ph_mul(int32_t a, int32_t x) { return (int32_t)(((int64_t)a * x) >> 15); }
static int32_t ph_coef(uint32_t phase, uint32_t color)   /* the all-passes' coefficient for the sweep at this phase, Q15 */
{
    int32_t u = rw_sine(phase) + 2048, w;       /* 0 .. 4096 */
    if (color) w = (rw_exp2(u * 67) * 350) >> 14;   /* 150 Hz x 2^(4.2 u / 4096): to ~2.7 kHz */
    else w = (rw_exp2(u * 56) * 514) >> 14;     /* 220 Hz x 2^(3.5 u / 4096): to ~2.5 kHz. (w = pi f / fs, Q15) */
    return ((32768 - w) << 15) / (32768 + w);   /* (1 - w) / (1 + w) */
}
static void rw_phaser(int32_t *out, uint32_t n)
{
    int32_t want = (int32_t)ctl_ph_depth * 258, a[2], fb = ctl_ph_fb;   /* 127 -> 32766 */
    uint32_t i, j, c, s, ns = ctl_ph_n < PH_STAGES ? ctl_ph_n : PH_STAGES, step = ctl_ph_step, color = ctl_ph_color;
    if (!want && !ph_mix) {
        for (c = 0; c < 2u; c++) { ph_last[c] = 0; for (s = 0; s < PH_STAGES; s++) ph_z[c][s] = 0; }
        return;
    }
    if (color) fb += 16384;                     /* COLOR: the regeneration up by half */
    if (fb > 30000) fb = 30000;                 /* (0.92 at most: it rings, it does not run away) */
    for (i = 0; i < n; i += 16u) {
        a[0] = ph_coef(ph_lfo, color);
        a[1] = ph_coef(ph_lfo + ctl_ph_spread, color);
        ph_lfo += step * 16u;
        ph_mix += (want - ph_mix) / 8;
        if (ph_mix < 16 && !want) ph_mix = 0;
        for (j = i; j < i + 16u && j < n; j++)
            for (c = 0; c < 2u; c++) {
                int32_t dry = out[2u * j + c], x = dry + ph_mul(fb, ph_last[c]);
                for (s = 0; s < ns; s++) {   /* y = -a x + z, z = x + a y: (z^-1 - a) / (1 - a z^-1) */
                    int32_t y = ph_z[c][s] - ph_mul(a[c], x);
                    ph_z[c][s] = x + ph_mul(a[c], y);
                    x = y;
                }
                ph_last[c] = x;
                out[2u * j + c] = dry + (int32_t)(((int64_t)(x - dry) * ph_mix) >> 16);
            }
    }
}
