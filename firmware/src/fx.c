/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST insert, then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix. */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 at 40 BPM fits */
#define CHO_LEN 2048u
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
static int16_t rev_comb[1116 + 1188 + 1277 + 1356] __attribute__((section(".pool")));
static union {                          /* ROOM's allpasses; SPRING's allpass chain (int32: no clamps) */
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 2 HALL) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
    uint16_t hl_p;                       /* HALL: the ring's pointer (counts down: hl_at) */
    int32_t hl_lpl, hl_lpr;              /* .. the two halves' damping low-passes */
    uint32_t hl_ph;                      /* .. the tank allpasses' slow modulation */
#if BOARD_SMK37
    int32_t wg_len;                      /* TUBE, STRING (ESPER): the loop's length, Q8 (glides; 0: not set yet) */
#endif
} fx;

/* HALL (G_RTYPE 2, GHOULBOX): J. Dattorro's figure-eight tank ("Effect Design, Part 1", JAES 1997): a pre-delay
 * (longer with SIZE: a bigger room answers later), four input allpasses (diffusion), then two halves that feed
 * each other: a modulated allpass (the slow wobble keeps a long tail from ringing metallic), a delay, the
 * damping low-pass (DAMP), the decay gain (SIZE), a second allpass and delay. Lines 1.33 x Dattorro's (his
 * 29.8 kHz lengths x 1.48 at 44.1 kHz would not fit). Seven taps, his left output: the bus is mono.
 * No RAM of its own: the back half of the delay line, dly_buf[DLY_LEN / 2 ..]; while HALL runs, the delay
 * keeps the front half (1/4 at 80 BPM fits, 0.74 s). Every multiply in the loop rounds towards 0 (hl_mul):
 * floors would feed the tank an offset for ever.
 * All thirteen lines share one ring of 32768 and one pointer that counts down a sample at a time (as the
 * Lexicon and FV-1 reverbs do): line k writes at hl_p + HL_B[k] and reads d samples back at hl_p + HL_B[k] + d,
 * both masked: no index per line, no wrap test. A line's region is its longest delay + 1 (its write slot). */
enum { H_PRE, H_I1, H_I2, H_I3, H_I4, H_AL, H_D1L, H_APL, H_D2L, H_AR, H_D1R, H_APR, H_D2R, H_N };
static const uint16_t HL_D[H_N] = {2792, 189, 142, 504, 368, 917, 5922, 2394, 4948, 1231, 5609, 3532, 4207};
#define HL_B_PRE 0u                      /* the lines' bases in the ring (the sums of the regions before) */
#define HL_B_I1 2793u
#define HL_B_I2 2983u
#define HL_B_I3 3126u
#define HL_B_I4 3631u
#define HL_B_AL 4000u
#define HL_B_D1L 4918u
#define HL_B_APL 10841u
#define HL_B_D2L 13236u
#define HL_B_AR 18185u
#define HL_B_D1R 19417u
#define HL_B_APR 25027u
#define HL_B_D2R 28560u
#define HL_MASK (DLY_LEN / 2u - 1u)
#define HL_AL 894u                       /* the modulated allpasses' centre delays, +-HL_EXC (their lines: +23) */
#define HL_AR 1208u
#define HL_EXC 21
#define hl_buf (dly_buf + DLY_LEN / 2u)
_Static_assert(HL_B_D2R + 4207u + 1u == DLY_LEN / 2u, "HALL's lines fill the back half of dly_buf");

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*). */
#if BOARD_SMK37
#define REV_SIZE() clamp(song.g[G_RSIZE], 0, 127)   /* ESPER: SIZE past 127 is TUBE / STRING's (rev_wave); the others stay at their top */
#else
#define REV_SIZE() song.g[G_RSIZE]
#endif
#if BOARD_SMK37
/* ESPER: fader bank E's DIST and REV (main.c smk_faders) scale every track's DIST and REV send, 0..127 (127: as set);
 * the tracks' own values stay as they are (projects, presets): full at power-on, not saved */
static volatile uint8_t esper_dist = 127, esper_rev = 127;
#define ESPER_DIST(v) (((v) * (int32_t)esper_dist + 63) / 127)
#define ESPER_REV(v) (((v) * (int32_t)esper_rev + 63) / 127)
#endif
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
#if BOARD_SMK37
    int32_t d = ESPER_DIST(t->p[P_DIST]), i, g, k, mk, bias = 2400, b0;
#else
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0;
#endif
    if (!d)
        return;                                         /* states kept: switching on does not click */
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = 32000 - d * 95;                                  /* tone: transparent at low drive .. ~3 kHz, Q15 */
    mk = 30000 - d * 120;                                /* make-up */
#if BOARD_SMK37
    int32_t xl = 230000;
    if (d > 127) {                                       /* ESPER: past 100 %: ~9x .. ~18x, the tone opening again */
        k = 32000 - 127 * 95 + (d - 127) * 150;          /* (~3 kHz .. ~8 kHz: fizz) and the bias up to ~34000, past */
        mk = 30000 - 127 * 120;                          /* the clip's knee: the clipper starves, quiet parts gate */
        bias = 2400 + (d - 127) * 500;                   /* out, one side folds flat: a sputtering, rectified fuzz */
        xl = (0x7FFFFFFF / g) << 2;                      /* ((x >> 2) * g in 32 bits; the clip is flat out there) */
        if (xl > 230000)
            xl = 230000;
    }
#endif
    b0 = softclip(bias);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
#if BOARD_SMK37
        x = clamp(x - t->dist_hp, -xl, xl);
#else
        x = clamp(x - t->dist_hp, -230000, 230000);         /* (x >> 2) * g fits 32 bits; the clip is flat out there */
#endif
        y = softclip((((x >> 2) * g) >> 10) + bias) - b0;   /* >> 2 first: no overflow for loud poly */
        t->dist_lp1 += mulq15(y - t->dist_lp1, k);         /* two poles: tames the fizz */
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k);
        b[i] = mulq15(t->dist_lp2, mk);
    }
}

#if BOARD_SMK37
/* ESPER: FOLD, a track's insert after DIST (Felucca 1.5's reserved INSERT ids, whose stored defaults are FOLD 0: off,
 * every project before plays as it did). Rebuilt 2026-11-21 for the first few folds, heard in space, as the volca's:
 *   FOLD  (P_ITYPE)  a sine folder's drive: 1 a soft round saturation, ~65 % the first fold over, 100 % two, 150 %
 *                    four (2026-11-21: spread out, so each fold comes in slowly). The knob glides (~45 ms), from
 *                    nothing when FOLD comes on; the heavier the fold, the further away it sounds (a low-pass
 *                    following the drive: the new folds' top end comes in dim). Its input is the sound at its own level (an envelope follower's: fast up, ~190 ms down), so
 *                    the knob folds a quiet note as a loud one; and as a note dies away under a held envelope it
 *                    unfolds, as a struck drum does. Out at the sound's level: FOLD does not make it louder
 *   BIAS  (P_ED_FX)  the input pushed off centre: one side folds first (the even harmonics, a hollow, reedy fold)
 *   SPACE (P_IC)     the fold in stereo: the left folded with the bias and the drive one way, the right the other, so
 *                    each ear hears its own harmonics (L - R the side, around the track's pan). It takes the second
 *                    ear once round the first: to ~64 away from it (its fold the more apart, and with the motion its
 *                    sweep sliding behind the left's: a quarter turn at ~32, the folds circling the head; opposite at
 *                    64); then on round, rising: its fold given the sound an octave up (rectified), its sweep coming
 *                    back in step, at 127 in step but above. 0: mono, as the track
 *   BODY  (P_IA)     a waveguide after the fold (the volca's resonator): -, a TUBE (inverted at its end: hollow, an
 *                    octave down, the odd partials); +, a STRING (bright, ringing); how far, how long it rings
 *   RATE, DEPTH      FOLD's own motion: a sine sweeping the drive, +-32 at most and gentle low down (DEPTH squared)
 *                    (P_FRATE, P_FDEPTH; with SPACE, the right ear's behind the left's, as far round as SPACE puts it)
 *   TUNE  (P_IB)     the waveguide's pitch, ~55 Hz .. ~1.8 kHz (5 octaves; 64 ~ 310 Hz)
 *   MIX   (P_IMIX)   the dry / the folded
 * Its state a track's. fold_dph / fold_sine are the scene's too (esper_scene.c: the fold drawn as it is heard) */
#define FOLD_WG 1024u                            /* the waveguide's line (int16, the sound / 2): ~43 Hz at the longest */
static int32_t fold_dc[NPART], fold_dcs[NPART], fold_env[NPART], fold_wz[NPART], fold_fs[NPART], fold_lz[NPART], fold_lzs[NPART];
static uint32_t fold_ph[NPART], fold_wp[NPART];
static int16_t fold_now[NPART];                  /* each track's FOLD this block, the motion in it (for the scene) */
static int16_t fold_wg[NPART][FOLD_WG] __attribute__((section(".pool")));   /* (zero-initialised; off .bss: RAM is tight) */
static int32_t fold_side[CTL];                   /* the block's side (L - R) / 2 when SPACE is up (fold_wide) */
static uint8_t fold_wide;
static int32_t fold_dph(int32_t f)               /* FOLD 0..190 -> the drive, Q8 quarter-waves at the input's peak (1 x
                                                  * 256: just to the top; 3: folded once over; 5.5 at 100 %, 8.9 at 150 %) */
{
    f = clamp(f, 0, 190);
    return f <= 127 ? 163 + 1237 * f * f / 16129 : 1400 + (f - 127) * 14;
}
static inline int32_t fold_ws(int32_t w)        /* SPACE 0..127 -> how far apart the ears' folds are: out to 64, back */
{
    return w <= 64 ? w * 2 : (127 - w) * 2;
}
static inline int32_t fold_up(int32_t xn, int32_t e)   /* the second ear's input past SPACE 64: towards the sound an
                                                  * octave up (2|x| - the peak), e Q8 */
{
    int32_t xo = clamp(2 * (xn < 0 ? -xn : xn) - 16384, -24576, 24576);
    return xn + (((xo - xn) * e) >> 8);
}
static inline int32_t fold_sine(int32_t xn, int32_t dph, int32_t bias)   /* xn Q14 (+-16384 the peak) -> Q14 */
{
    return osc_sine((uint32_t)(((xn * dph) >> 8) + bias) << 16) >> 1;   /* (wraps: a sine folds for ever) */
}
static int32_t fold_wlen(int32_t tune)           /* TUNE 0..127 -> the waveguide's length, Q8 samples (55 Hz .. 1.76 kHz) */
{
    int32_t o = clamp(tune, 0, 127) * 1280 / 127, fr = o & 255, l = (802 << 8) >> (o >> 8);   /* (5 octaves, Q8) */
    return l - (int32_t)(((int64_t)l * (168 * fr - (40 * fr * fr >> 8))) >> 16);   /* x 2^-frac (to 0.3 %) */
}
static void track_fold(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t k = (uint32_t)(t - trk) % NPART, i;
    int32_t f = t->p[P_ITYPE], d = t->p[P_FDEPTH], w = clamp(t->p[P_IC], 0, 127), body = t->p[P_IA];
    int32_t fl = f, fr, dl, dr, bias = t->p[P_ED_FX] * 128, bl, br, mix = t->p[P_IMIX] * 258, m = 0;
    int32_t *env = &fold_env[k], fb = body * 497, wl = 0, wi = 0, wf = 0, wdamp = body < 0 ? 15000 : 22000, mq = 0, dk, ws, e;
    int16_t *wg = fold_wg[k];
    fold_wide = 0;
    if (f <= 0) {
        fold_now[k] = 0;
        fold_fs[k] = 0;                          /* (on again: glides in from nothing) */
        return;
    }
    fold_fs[k] += ((f << 8) - fold_fs[k]) >> 6;  /* the knob glides: ~45 ms (a block a step) */
    f = (fold_fs[k] + 128) >> 8;
    if (d > 0) {                                 /* the motion: +-32 at DEPTH 127, gentle low down */
        int32_t dd = d * d / 127;
        fold_ph[k] += LFO_INC[t->p[P_FRATE] & 127];
        m = ((osc_sine(fold_ph[k]) * dd) >> 15) / 4;
        mq = ((osc_sine(fold_ph[k] + (uint32_t)w * 33818640u) * dd) >> 15) / 4;   /* (the right ear's: SPACE x 360
                                                  * degrees behind: once round) */
    }
    fl = clamp(f + m, 0, 190);
    fr = clamp(f + (d > 0 ? mq : 0), 0, 190);
    fold_now[k] = (int16_t)(fl > 0 ? fl : 1);
    ws = fold_ws(w), e = w > 64 ? (w - 64) * 4 : 0;
    dl = fold_dph(fl) * (512 + ws) >> 9;         /* (apart: +-25 % drive, +-45 degrees of bias, at SPACE 64) */
    dr = fold_dph(fr) * (512 - ws) >> 9;
    dk = (int32_t)(32767 * 768 / (dl > dr ? (dl > 768 ? dl : 768) : (dr > 768 ? dr : 768)));   /* the distance: open to the
                                                  * first fold, ~5 kHz at 100 %, ~3 kHz at 150 % (one pole) */
    bl = bias + ws * 64, br = bias - ws * 64;
    if (fb) {
        wl = fold_wlen(t->p[P_IB]);
        wi = wl >> 8, wf = wl & 255;
    }
    fold_wide = w > 0;
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -2000000, 2000000), a = x < 0 ? -x : x, den, xn, y, s = 0;
        if (a << 8 > *env)                       /* (Q8: a quiet note's release as smooth as a loud one's) */
            *env += ((a << 8) - *env) >> 4;
        else
            *env -= (*env >> 13) + (*env > 0);
        den = *env > (600 << 8) ? *env >> 8 : 600;   /* (no lift for the noise of a silence) */
        xn = clamp((int32_t)(((int64_t)x * (int32_t)((1u << 30) / (uint32_t)den)) >> 16), -24576, 24576);   /* x / den, Q14 */
        y = fold_sine(xn, dl, bl);
        if (w) {
            int32_t yr = fold_sine(e ? fold_up(xn, e) : xn, dr, br);
            s = (y - yr) >> 1;
            y = (y + yr) >> 1;
        }
        if (dk < 32767)                          /* the distance */
            y = fold_lz[k] += mulq15(y - fold_lz[k], dk), s = fold_lzs[k] += mulq15(s - fold_lzs[k], dk);
        y = (int32_t)(((int64_t)y * den) >> 14);  /* (back to the sound's level) */
        s = (int32_t)(((int64_t)s * den) >> 14);
        if (fb) {                                /* BODY: the waveguide */
            uint32_t p = (fold_wp[k] - (uint32_t)wi) & (FOLD_WG - 1u), q = (p - 1u) & (FOLD_WG - 1u);
            int32_t r = (wg[p] * 2 * (256 - wf) + wg[q] * 2 * wf) >> 8, v;
            fold_wz[k] += mulq15(r - fold_wz[k], wdamp);
            v = clamp(y + mulq15(fold_wz[k], fb), -65534, 65534);
            wg[fold_wp[k]] = (int16_t)(v >> 1);
            fold_wp[k] = (fold_wp[k] + 1u) & (FOLD_WG - 1u);
            y = v - mulq15(v, (fb < 0 ? -fb : fb) * 3 / 5);   /* (its make-up: as loud, ringing or not) */
        }
        fold_dc[k] += (y - fold_dc[k]) >> 9;     /* (BIAS's offset out) */
        y -= fold_dc[k];
        fold_dcs[k] += (s - fold_dcs[k]) >> 9;
        fold_side[i] = mulq15(s - fold_dcs[k], mix);
        b[i] = x + mulq15(y - x, mix);
    }
}
#endif

/* master: peak limiter in front of the soft clipper. Fast attack (~0.1 ms),
 * ~150 ms release, threshold where tanh is still nearly linear, so chords
 * get quieter instead of crushed. */
#define LIM_T 18000
static int32_t lim_env = LIM_T;
/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - (d << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += ((m - sb_lp1) * 692) >> 15;
    sb_lp2 += ((sb_lp1 - sb_lp2) * 692) >> 15;
    sb_lp3 += ((sb_lp2 - sb_lp3) * 692) >> 15;
    sb_lp4 += ((sb_lp3 - sb_lp4) * 692) >> 15;
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += (t - sb_h1) >> 5;
    u = t - sb_h1;
    sb_h2 += (u - sb_h2) >> 5;
    u -= sb_h2;
    sb_hl += (u - sb_hl) >> 3;
    return sb_hl + (sb_hl >> 1);      /* x1.5 (#180: x3 peaked at 1.5 .. 3.5 x a full-scale kick, the limiter */
}                                     /* pulled the mix down up to 16 dB on each hit and the buzz took over) */

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (fx_lowcut) {                  /* two one-pole high-passes, error feedback as dc_block (the */
        uint32_t sh = fx_lowcut == 2u ? 5u : 6u;    /* rounded step stopped at |x - lc| < 32: an offset) */
        int32_t b = fx_lowcut == 2u ? spk_bass((*l + *r) >> 1) : 0;
        *l = lowcut1(*l, &lc_l1, &lce[0], sh);
        *l = lowcut1(*l, &lc_l2, &lce[1], sh) + b;
        *r = lowcut1(*r, &lc_r1, &lce[2], sh);
        *r = lowcut1(*r, &lc_r2, &lce[3], sh) + b;
    }
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env)
        lim_env += (a - lim_env) >> 2;
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> 12) + 1;
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* < 32768 */
        *l = ((*l >> 4) * g) >> 11;                      /* >> 4 first: |l| may be far above Q15 */
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = softclip(*l);
    *r = softclip(*r);
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    return song.g[G_CLOCK] && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

#include "perform.c"                                 /* the FX hold layer's effects (the master) */
#include "tape.c"                                    /* GHOULBOX: TAPE / CRSH on the mix, before MASTER */
#include "ambience.c"                                /* GHOULBOX: the ambience (AMB, CRKL) into the mix */
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

#if BOARD_SMK37
static uint32_t delay_samples(void)             /* ESPER: TIME's length (params.c dtime_r14); the line holds it at half
                                                 * rate: twice its slots (HALL: the front half) */
{
    uint64_t s = ((uint64_t)beat_samples() * dtime_r14(song.g[G_DTIME])) >> 14;
    uint32_t len = (fx.rtype == 2u ? DLY_LEN / 2u : DLY_LEN) * 2u - 2400u;   /* (room for the right ear's tap) */
    return s < 64u ? 64u : s >= len ? len - 1u : (uint32_t)s;
}
#else
static uint32_t delay_samples(void)
{
    uint32_t s = div_samples((uint32_t)song.g[G_DTIME]), len = fx.rtype == 2u ? DLY_LEN / 2u : DLY_LEN;
    return s < 16u ? 16u : s >= len ? len - 1u : s;
}
#endif

/* ROOM (G_RTYPE 0): 4 damped combs + 2 allpasses (Freeverb-like, mono), added to out */
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + REV_SIZE() * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    for (i = 0; i < n; i++) {
        int32_t a = 0;
        int16_t *c = rev_comb;
        int32_t in = mulq15(rev_in[i], 2580);           /* 1/8 at -4 dB: level as before the allpass fix */
        for (k = 0; k < 4u; k++) {
            int32_t o = c[fx.comb_i[k]];
            fx.comb_lp[k] = o + mulq15(fx.comb_lp[k] - o, 32767 - damp);
            c[fx.comb_i[k]] = (int16_t)clamp(in + mulq15(fx.comb_lp[k], size), -32768, 32767);
            if (++fx.comb_i[k] >= REV_COMB[k])
                fx.comb_i[k] = 0;
            a += o;
            c += REV_COMB[k];
        }
        c = rev_ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[fx.ap_i[k]];
            int32_t v = a + (o >> 1);
            c[fx.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
            a = o - a;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++fx.ap_i[k] >= REV_AP[k])
                fx.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
}

/* SPRING (see the top), added to out */
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)REV_SIZE();
    int32_t g = 19661 + (int32_t)s * 85;                /* the loop's gain: 0.6 .. 0.93 */
    int32_t kl = 26000 - song.g[G_RDAMP] * 160;         /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -256, 256);   /* SIZE glides (a sample a block at most) */
    L = fx.sp_size >> 8;
    fx.sp_ph += 2u * LFO_INC[24];                       /* the wobble: a slow sine, 1.5 samples deep */
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * 3) >> 8);   /* the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);
        o = fx.sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;           /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {                   /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = (x - ap[j + k]) * SP_A;         /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}

#if BOARD_SMK37
/* TUBE and STRING (G_RTYPE 3, 4, ESPER: after the Korg volca drum's waveguide resonator): one waveguide, a delay
 * line closed into a loop, mono like the other buses, in the ROOM's own buffers (no RAM of its own: the line in
 * rev_comb, STRING's allpasses in rev_u.sp). What the bus sends excites it; it rings at the loop's pitch.
 *   TUNE (G_RTUNE) the loop's length, 4000 samples (11 Hz: 90 ms, a slap-back echo, delay-like) at 0 down to 8
 *        (5.5 kHz) at 127, 9 octaves, exponential; it glides (a sample a block at most at the bottom, faster
 *        at the top) so a turn while it rings bends the ring
 *   SIZE (G_RSIZE) DECAY: the ring time, 50 ms .. 4 s at every TUNE (a knock .. a long ring)
 *   DAMP (G_RDAMP) BODY: TUBE: the loop's low-pass, bright (0) .. dark, hollow (127); STRING: the stiffness, four
 *        first-order allpasses in the loop (0: none, a plain plucked string .. 127: inharmonic, bell, metal) and
 *        the low-pass a little brighter
 * TUBE's loop inverts (a tube closed at one end: the odd harmonics, the hollow body), STRING's does not (all the
 * harmonics). A DC block in the loop (no offset ever held). Every product rounds towards 0, as SPRING's. */
#define WG_N 4u                                          /* STRING's allpasses */
static uint32_t wg_exp2(uint32_t x)                     /* 2^(x / 4096) for the fraction of x, Q16 (cubic: 0.01 %) */
{
    uint32_t f = x & 4095u;
    return 65536u + ((f * (45594u + ((f * (14851u + ((f * 5092u) >> 12))) >> 12))) >> 12);
}
static int32_t wg_len_q8(int32_t t)                      /* TUNE 0..127 -> the loop's length in samples, Q8 */
{
    uint32_t x = (uint32_t)clamp(t, 0, 127) * 9u * 4096u / 127u;          /* 4000 x 2^-(9 t / 127) */
    return (int32_t)((((4000u << 8) >> (x >> 12)) << 12) / (wg_exp2(x) >> 4));   /* (Q12 over Q12: in 32 bits) */
}
static __attribute__((noinline)) void rev_wave(uint32_t string, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t s = song.g[G_RSIZE], b = song.g[G_RDAMP], L, f, g, kl, ka, len, d;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    g = 0;
    kl = string ? 30000 - b * 70 : 30000 - b * 200;      /* the loop's low-pass, Q15 */
    ka = string ? (b * 2600) / 127 : 0;                  /* STRING's allpass coefficient, Q12 (0 .. 0.63) */
    len = wg_len_q8(song.g[G_RTUNE]);
    if (!fx.wg_len)
        fx.wg_len = len;
    d = fx.wg_len >> 4;                                  /* the glide: 1/16 of the length a block at most */
    if (d < 256)
        d = 256;
    fx.wg_len += clamp(len - fx.wg_len, -d, d);
    {   /* DECAY as a ring time, the same at every TUNE: T60 = 50 ms x 2^(6.3 SIZE / 127) (50 ms .. 4 s); the loop's
         * gain a pass g = 10^(-3 L / (fs T60)) = 2^-y, y = L log2(1000) / (fs T60) = L x 926 / T60 ms (Q12) */
        uint32_t e = (uint32_t)clamp(s, 0, 127) * 6u * 4096u / 127u + (uint32_t)clamp(s, 0, 127) * 1229u / 127u;
        uint32_t t = ((50u << (e >> 12)) * wg_exp2(e)) >> 16, y;
        y = (uint32_t)(fx.wg_len >> 8) * 926u / (t | 1u);
        if (y >= 14u * 4096u)
            y = 14u * 4096u - 1u;
        g = (int32_t)(((32767u << 14) >> (y >> 12)) / (wg_exp2(y) >> 2));
        if (g > 32700)
            g = 32700;
        if (s > 127)                                     /* past 100 %: the loop's gain over 1 (to x1.05): it rings */
            g = 32768 + (s - 127) * 50;                  /* by itself and grows into the soft clip below, a drone at */
    }                                                    /* the loop's pitch (TUNE plays it, DAMP colours it) */
    L = fx.wg_len >> 8;
    f = fx.wg_len & 255;
    if (string)                                          /* (each allpass delays ~(1 - a) / (1 + a) at low notes) */
        L -= (int32_t)(WG_N * (4096u - (uint32_t)ka)) / (uint32_t)(4096 + ka);
    if (L < 2)
        L = 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w;
        int32_t r0 = ln[(wp - (uint32_t)L) & SP_MASK], r1 = ln[(wp - (uint32_t)L - 1u) & SP_MASK];
        int32_t r = r0 + (((r1 - r0) * f) >> 8), x, o, v;
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);            /* the loop's low-pass */
        o = fx.sp_lp * g;
        o = (o + ((o >> 31) & 32767)) >> 15;             /* the decay, towards 0 */
        if (!string)
            o = -o;                                      /* TUBE: the closed end inverts */
        if (ka)
            for (k = 0; k < WG_N; k++) {                 /* STRING's stiffness: y = a (x - y1) + x1 */
                v = (o - ap[2u * k + 1u]) * ka;
                x = ((v + ((v >> 31) & 4095)) >> 12) + ap[2u * k];
                ap[2u * k] = o;
                ap[2u * k + 1u] = x;
                o = x;
            }
        x = mulq15(rev_in[i], 2580) + o;                 /* the excitation into the loop */
        v = x - fx.sp_hp + fx.sp_he;                     /* the DC block, its remainder kept (as SPRING's low cut) */
        fx.sp_he = v & 255;
        fx.sp_hp += v >> 8;
        x -= fx.sp_hp;
        ln[wp & SP_MASK] = (int16_t)(s > 127 ? softclip(x) : clamp(x, -32768, 32767));   /* (ESPER: a runaway saturates) */
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += r * 6;                                 /* (as loud as SPRING about) */
    }
}
#endif

/* HALL (see the top) */
static inline int32_t hl_mul(int32_t a, int32_t g)      /* a * g / 32768 towards 0 (|a| <= 32768) */
{
    int32_t v = a * g;
    return (v + ((v >> 31) & 32767)) >> 15;
}
#define hl_at(base, d) hl_buf[(p + (base) + (d)) & HL_MASK]        /* d samples back (1 .. HL_D) */
#define hl_put(base, v) (hl_buf[(p + (base)) & HL_MASK] = (int16_t)clamp((v), -32768, 32767))
static inline int32_t hl_ap(uint32_t p, uint32_t base, uint32_t len, int32_t x, int32_t g)   /* allpass, g Q15 */
{
    int32_t o = hl_at(base, len), w = clamp(x - hl_mul(o, g), -32768, 32767);
    hl_buf[(p + base) & HL_MASK] = (int16_t)w;
    return o + hl_mul(w, g);
}
static inline int32_t hl_apmod(uint32_t p, uint32_t base, int32_t x, int32_t g, int32_t dq8)   /* .. at a moving delay (Q8) */
{
    uint32_t d = (uint32_t)dq8 >> 8;
    int32_t o0 = hl_at(base, d), o1 = hl_at(base, d + 1u), o = o0 + (((o1 - o0) * (dq8 & 255)) >> 8);
    int32_t w = clamp(x - hl_mul(o, g), -32768, 32767);
    hl_buf[(p + base) & HL_MASK] = (int16_t)w;
    return o + hl_mul(w, g);
}

/* HALL's decay gain (Q15) for SIZE 0..127, applied twice in each half of the tank (a half's loop: ~0.32 s), so
 * the low notes' RT60 (where the damping does not reach) = 0.48 s / -log10(g). SIZE sets that RT60 on an
 * exponential curve, 1.5 s at 0 to 12 s at 127 (x 2 every 42 steps: even to the ear); DAMP shortens the highs.
 * HL_G: g at SIZE 0, 8 .. 120, 127 (g = 10^(-0.4815 / RT60)), linear between. */
static const uint16_t HL_G[17] = {15648, 17134, 18554, 19896, 21153, 22320, 23398, 24385, 25286, 26104, 26843,
                                  27508, 28106, 28640, 29118, 29543, 29876};
static int32_t hall_decay(int32_t size)
{
    uint32_t k = (uint32_t)size >> 3, f = (uint32_t)size & 7u;
    return HL_G[k] + (((int32_t)HL_G[k + 1u] - (int32_t)HL_G[k]) * (int32_t)f >> 3);
}

static __attribute__((noinline)) void rev_hall(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, s = (uint32_t)REV_SIZE(), p = fx.hl_p;
    uint32_t pd = 1u + ((s * (HL_D[H_PRE] - 1u)) >> 7);   /* pre-delay: 0 .. 63 ms */
    int32_t g = hall_decay((int32_t)s), kd = 32767 - song.g[G_RDAMP] * 220;   /* damping: open .. ~1 kHz */
    int32_t m = (osc_sine(fx.hl_ph) * HL_EXC) >> 7, m2 = (osc_sine(fx.hl_ph + 0x40000000u) * HL_EXC) >> 7;
    int32_t dl = (int32_t)(HL_AL << 8) + m, dr = (int32_t)(HL_AR << 8) + m2, lpl = fx.hl_lpl, lpr = fx.hl_lpr;
    fx.hl_ph += LFO_INC[20];                            /* ~0.5 Hz, stepped per block */
    for (i = 0; i < n; i++, p--) {
        int32_t x = clamp(mulq15(rev_in[i], 2580), -32768, 32767), el, er, a, o;
        a = hl_at(HL_B_PRE, pd);
        hl_put(HL_B_PRE, x);
        a = hl_ap(p, HL_B_I1, 189u, a, 24576);          /* input diffusion 0.75, 0.75, 0.625, 0.625 */
        a = hl_ap(p, HL_B_I2, 142u, a, 24576);
        a = hl_ap(p, HL_B_I3, 504u, a, 20480);
        a = hl_ap(p, HL_B_I4, 368u, a, 20480);
        el = hl_at(HL_B_D2L, 4948u);                    /* the halves' ends, before either writes */
        er = hl_at(HL_B_D2R, 4207u);
        /* left half, fed by the right: decay diffusion 1 (-0.7, moving), delay, damping, decay, diffusion 2 (0.5) */
        o = hl_at(HL_B_D1L, 5922u);
        hl_put(HL_B_D1L, hl_apmod(p, HL_B_AL, clamp(a + hl_mul(er, g), -32768, 32767), -22938, dl));
        lpl = hl_mul(o, kd) + hl_mul(lpl, 32768 - kd);   /* (each term towards 0: no dead band to stick in) */
        hl_put(HL_B_D2L, hl_ap(p, HL_B_APL, 2394u, hl_mul(lpl, g), 16384));
        /* right half, fed by the left */
        o = hl_at(HL_B_D1R, 5609u);
        hl_put(HL_B_D1R, hl_apmod(p, HL_B_AR, clamp(a + hl_mul(el, g), -32768, 32767), -22938, dr));
        lpr = hl_mul(o, kd) + hl_mul(lpr, 32768 - kd);   /* (each term towards 0: no dead band to stick in) */
        hl_put(HL_B_D2R, hl_ap(p, HL_B_APR, 3532u, hl_mul(lpr, g), 16384));
        /* Dattorro's left output taps (x 1.33): the bus is mono; x 4: ROOM's level */
        o = hl_at(HL_B_D1R, 354u) + hl_at(HL_B_D1R, 3955u) - hl_at(HL_B_APR, 2544u) + hl_at(HL_B_D2R, 2655u)
          - hl_at(HL_B_D1L, 2647u) - hl_at(HL_B_APL, 249u) - hl_at(HL_B_D2L, 1418u);
        out[i] += o << 2;
    }
    fx.hl_p = (uint16_t)p;
    fx.hl_lpl = lpl;
    fx.hl_lpr = lpr;
}

/* HALL's half of the delay line and its states to silence */
static void hall_clear(void)
{
    uint32_t i, *p = (uint32_t *)(void *)hl_buf;
    for (i = 0; i < DLY_LEN / 4u; i++)
        p[i] = 0;
    fx.hl_lpl = fx.hl_lpr = 0;
}

/* the reverb's buffers and states to silence (the model changed) */
static void rev_clear(void)
{
    uint32_t i;
    for (i = 0; i < sizeof rev_comb / 2u; i++)
        rev_comb[i] = 0;
    for (i = 0; i < sizeof rev_u.ap / 2u; i++)          /* (int16: 997 of them, an odd count the int32 view misses one of) */
        rev_u.ap[i] = 0;
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
#if BOARD_SMK37
    fx.wg_len = 0;
#endif
}

static void rev_run(uint32_t model, const int32_t *rev_in, int32_t *out, uint32_t n)   /* G_RTYPE's model */
{
#if BOARD_SMK37
    if (model >= 3u)
        rev_wave(model == 4u, rev_in, out, n);
    else
#endif
    if (model == 2u)
        rev_hall(rev_in, out, n);
    else if (model)
        rev_spring(rev_in, out, n);
    else
        rev_room(rev_in, out, n);
}

static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */

#if BOARD_SMK37
static int32_t dly_cur, dly_wh, dly_side[CTL];          /* ESPER: the length gliding (Q8), the half-rate write's held
                                                          * sample, the echoes' side (the right ear's tap: L - R) */
static uint8_t dly_par;
#define DLY_AP1 223u
#define DLY_AP2 317u
static int16_t dly_ap[DLY_AP1 + DLY_AP2];               /* .. the loop's diffusion: two allpasses */
static uint16_t dly_api[2];
static inline int32_t dly_allpass(int16_t *buf, uint32_t len, uint16_t *ix, int32_t x, int32_t g)
{
    int32_t z = buf[*ix], v = clamp(x - mulq15(z, g), -32768, 32767);
    buf[*ix] = (int16_t)v;
    if (++*ix >= len)
        *ix = 0;
    return z + mulq15(v, g);
}
static inline int32_t dly_read(int32_t dq8, uint32_t dm)   /* dq8 samples back (Q8, full rate), between the slots */
{
    uint32_t r = ((fx.dly_w - 1u) << 8) + (dly_par ? 128u : 0u) - ((uint32_t)dq8 >> 1), p = (r >> 8) & dm;
    int32_t c0 = dly_buf[p], c1 = dly_buf[(p + 1u) & dm];
    return c0 + (((c1 - c0) * (int32_t)(r & 255u)) >> 8);
}
static int32_t dly_thp, dly_env, dly_off;               /* ESPER, DELAY 2 (fx_buses): THIN's state, DUCK's envelope, */
static uint32_t dly_wph, dly_fph;                       /* WOW's offset (Q8) and its two sines */

/* ESPER, CHORUS's ring (2026-11-21): TYPE CHORUS (as before: one tap, 9..26 ms), FLANGE (one tap, 0.3..4.6 ms: combs
 * that sweep), ENSEMBLE (three taps a third of a cycle apart, a faster shimmer on them: a string machine's); FDBK the
 * first tap fed back into the line (up to x0.89: a flanger's ring); ENV the sends' level deepening the sweep; THIN a
 * one-pole low cut into it; TONE a one-pole high cut out of it; LEVEL its return. All at their defaults: the chorus as
 * it was, bit for bit (fx_buses' own code runs). cho_tap0 etc: the scene's too (esper_scene.c) */
static struct { int32_t type, fb, env, tc, lc, lvl; } cs;
static int32_t cho_env, cho_thp, cho_lp, cho_last, cho_tap[3];   /* (cho_tap: each tap's delay now, samples; the scene) */
static uint32_t cho_ph2;
static int cho_setup(void)                      /* this block's: 1 when the ring is past its defaults */
{
    int32_t thin = song.g[G_CTHIN], tone = song.g[G_CTONE];
    cs.type = clamp(song.g[G_CTYPE], 0, 2);
    cs.fb = song.g[G_CFDBK] * 230;
    cs.env = song.g[G_CENV];
    cs.tc = thin ? 60 + thin * thin / 6 : 0;
    cs.lc = tone >= 127 ? 0 : 900 + tone * tone * 2;
    cs.lvl = song.g[G_CLVL] * 258;
    cho_ph2 += LFO_INC[90];
    return cs.type || cs.fb || cs.env || cs.tc || cs.lc || song.g[G_CLVL] < 127;
}
static inline int32_t cho_read(uint32_t r)      /* the line r (Q8) samples back */
{
    uint32_t ri = r >> 8;
    int32_t f = (int32_t)(r & 255u), c0 = cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)];
    int32_t c1 = cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)];
    return c0 + (((c1 - c0) * f) >> 8);
}
static int32_t cho_ring(int32_t in, int32_t cdepth, uint32_t cinc)   /* a sample: the chorus's wet (as fx_buses adds it) */
{
    int32_t a = in < 0 ? -in : in, d = cdepth, y, k;
    uint32_t r;
    cho_env += (a - cho_env) >> (a > cho_env ? 5 : 12);
    if (cs.env)                                  /* ENV */
        d += clamp((cho_env >> 6) * cs.env >> 6, 0, 762);
    if (cs.tc) {                                 /* THIN */
        cho_thp += mulq15(in - cho_thp, cs.tc);
        in -= cho_thp;
    }
    cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp((in >> 1) + mulq15(cho_last, cs.fb), -32768, 32767);
    fx.cho_ph += cinc;
    if (cs.type == 1) {                          /* FLANGE */
        r = (12u << 8) + (uint32_t)((osc_sine(fx.cho_ph) + 32768) * (d >> 2) >> 8);
        y = cho_last = cho_read(r);
        cho_tap[0] = (int32_t)(r >> 8), cho_tap[1] = cho_tap[2] = 0;
    } else if (cs.type == 2) {                   /* ENSEMBLE */
        int32_t sh = (osc_sine(cho_ph2) * (d >> 3)) >> 15, s = 0;
        for (k = 0; k < 3; k++) {
            r = (400u << 8) + (uint32_t)clamp((((osc_sine(fx.cho_ph + (uint32_t)k * 0x55555555u) + 32768) * (d * 2 / 3)) >> 8) + sh * 256, 0, 1500 << 8);
            cho_tap[k] = (int32_t)(r >> 8);
            y = cho_read(r);
            if (!k)
                cho_last = y;
            s += y;
        }
        y = (s * 21845) >> 15;
    } else {                                     /* CHORUS */
        r = (400u << 8) + (uint32_t)((osc_sine(fx.cho_ph) + 32768) * d >> 8);
        y = cho_last = cho_read(r);
        cho_tap[0] = (int32_t)(r >> 8), cho_tap[1] = cho_tap[2] = 0;
    }
    fx.cho_w++;
    y <<= 1;
    if (cs.lc)                                   /* TONE */
        y = cho_lp += mulq15(y - cho_lp, cs.lc);
    return song.g[G_CLVL] >= 127 ? y : mulq15(y, cs.lvl);
}
/* ESPER, REVERB 2 (2026-11-21), round whichever model runs: into it a low cut (THIN, one pole, up to ~600 Hz) and a
 * pre-delay (PRE, 0..92 ms, a line of its own in the pool); out of it a gate (GATE: once the sends fall quiet the tail
 * is held a while, ~0.6 s at 1 .. ~20 ms at 127, then shut in ~5 ms) and its return level (LEVEL, 127 as before).
 * rv_env, rv_gate: the scene's too (esper_scene.c) */
#define RV_PRE 4096u
static int16_t rv_pre[RV_PRE] __attribute__((section(".pool")));
static uint16_t rv_pw;
static int32_t rv_in[CTL], rv_out[CTL], rv_thp, rv_env, rv_gate = 32767, rv_oenv;   /* (rv_oenv: the tail's level) */
static uint32_t rv_hold;
static const int32_t *rev_pre(const int32_t *rev_in, uint32_t n)   /* the input, thinned and delayed */
{
    int32_t thin = song.g[G_RTHIN], tc = thin ? 60 + thin * thin / 6 : 0;
    uint32_t pre = (uint32_t)clamp(song.g[G_RPRE], 0, 127) * 32u, i;
    if (!thin && !pre)
        return rev_in;
    for (i = 0; i < n; i++) {
        int32_t x = rev_in[i];
        if (tc) {
            rv_thp += mulq15(x - rv_thp, tc);
            x -= rv_thp;
        }
        if (pre) {
            rv_pre[rv_pw & (RV_PRE - 1u)] = (int16_t)clamp(x >> 2, -32768, 32767);   /* (/4: the sends' headroom) */
            x = rv_pre[(rv_pw - pre) & (RV_PRE - 1u)] * 4;
            rv_pw++;
        }
        rv_in[i] = x;
    }
    return rv_in;
}
static void rev_post(const int32_t *rev_in, int32_t *wet, uint32_t n)   /* rv_out (gated, at LEVEL) into wet */
{
    int32_t gate = song.g[G_RGATE], lvl = song.g[G_RLVL] * 258;
    uint32_t i, hold = gate ? 900u + (uint32_t)(127 - gate) * 200u : 0u;
    for (i = 0; i < n; i++) {
        int32_t a = rev_in[i] < 0 ? -rev_in[i] : rev_in[i], y = rv_out[i];
        rv_env += (a - rv_env) >> (a > rv_env ? 3 : 10);
        if (gate) {
            if (rv_env > 600)
                rv_hold = hold;
            else if (rv_hold)
                rv_hold--;
            rv_gate += rv_hold ? (32767 - rv_gate) >> 4 : -(rv_gate >> 8) - (rv_gate > 0);
            y = mulq15(y, rv_gate);
        } else
            rv_gate = 32767;
        y = lvl >= 32766 ? y : mulq15(y, lvl);
        rv_oenv += ((y < 0 ? -y : y) - rv_oenv) >> 9;
        wet[i] += y;
    }
}
#endif

/* process the three buses for one block; sends in, wet stereo-equal out */
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    uint32_t i, dl = delay_samples(), dm = fx.rtype == 2u ? DLY_LEN / 2u - 1u : DLY_LEN - 1u;   /* HALL: front half */
#if BOARD_SMK37
    /* ESPER: FDBK as before up to 120 (x0.84); 121..127 up to x1 (100 %), 128..160 past it (x1.31): a runaway. From
     * 121 the loop goes through the soft clip instead of the clamp: it grows into a saturated drone, not a hard
     * square, and the master's limiter is after it */
    int32_t fv = song.g[G_DFDBK], hot = fv > 120;
    int32_t fb = fv <= 120 ? fv * 230 : fv <= 127 ? 27600 + (fv - 120) * 738 : 32768 + (fv - 127) * 312;
    int32_t col = 2000 + song.g[G_DCOLOR] * 240;
    static int32_t dly_hp;                              /* the runaway's low cut (~27 Hz): no sub, no offset held */
    /* ESPER, DELAY 2 (2026-11-21): WOW the read point wobbling (a slow sine and a little flutter, up to ~6 ms: the
     * echoes' pitch bends), THIN a one-pole low cut in the loop (each echo thinner, up to ~450 Hz), GRIT the loop
     * driven into the soft clip and its low bits dropped (each echo dirtier), DUCK the echoes pushed down while the
     * sends play (an envelope of them, fast up, ~0.3 s down) */
    int cx = cho_setup();                               /* (CHORUS's ring: any knob off its default) */
    int32_t wow = song.g[G_DWOW], thin = song.g[G_DTHIN], grit = song.g[G_DGRIT], duck = song.g[G_DDUCK];
    int32_t tc = thin ? 40 + thin * thin / 8 : 0, gg = 256 + grit * 12, gsh = grit >> 4, off0 = dly_off, off1, dg;
    if (fv > 127 && col > 3700)                         /* past 100 %: the loop darkens to ~800 Hz at 160 whatever */
        col -= (col - 3700) * (fv - 127) / 33;          /* COLOR says: a murky dub swell, not a screech */
    dly_wph += LFO_INC[30], dly_fph += LFO_INC[84];
    off1 = wow ? (int32_t)(((int64_t)(osc_sine(dly_wph) + (osc_sine(dly_fph) >> 3)) * wow * 470) >> 15) : 0;   /* (Q8) */
    if ((uint32_t)(off1 < 0 ? -off1 : off1) >> 8 >= dl - 16u || dl + 2700u >= 2u * dm)
        off1 = 0;                                       /* (a delay too short or too long to wobble: still) */
    dly_off = off1;
    dg = (off1 - off0) / (int32_t)(n ? n : 1u);
#else
    int32_t fb = song.g[G_DFDBK] * 230, col = 2000 + song.g[G_DCOLOR] * 240;
#endif
    int32_t dmix = song.g[G_DMIX] * 258;
    int32_t cdepth = song.g[G_CDEPTH] * 6, rt;
#if BOARD_SMK37
    /* ESPER (2026-11-21): the delay deeper. The length glides to TIME's (~0.2 s: turned, the echoes bend as a tape's);
     * the right ear's tap later by a sixteenth of it (to ~30 ms), WOW the other way: the echoes wide; the loop
     * diffused, the more the more FDBK (each repeat a little more of a cloud), its ~12 ms taken off the read so the
     * echoes stay in time (from TIME ~50 ms: shorter, none) */
    int32_t dfu = dl >= 2400u, dg2 = dfu ? (fv > 127 ? 127 : fv) * 110 : 0;
    int32_t dtarget = (int32_t)(dl - (dfu ? DLY_AP1 + DLY_AP2 : 0u)) << 8, dsp;
    if (!dly_cur)
        dly_cur = dtarget;
    dsp = dly_cur >> 4 < (1300 << 8) ? dly_cur >> 4 : 1300 << 8;
#endif
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    for (i = 0; i < n; i++) {
        int32_t y = 0, x, r;
        /* chorus: modulated short delay, 5..15 ms */
#if BOARD_SMK37
        if (cx) {                                       /* ESPER: CHORUS's ring past its defaults (cho_ring) */
            y += cho_ring(cho_in[i], cdepth, cinc);
            goto delay;
        }
#endif
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
        fx.cho_ph += cinc;
        r = (400 << 8) + ((osc_sine(fx.cho_ph) + 32768) * cdepth >> 8);   /* Q8 delay: read between samples */
        {
            uint32_t ri = (uint32_t)r >> 8;
            int32_t f = r & 255, c0 = cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)];
            int32_t c1 = cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)];
            y += (c0 + (((c1 - c0) * f) >> 8)) << 1;
        }
        fx.cho_w++;
#if BOARD_SMK37
    delay:
#endif
        /* delay with a low-passed feedback */
#if BOARD_SMK37
        {
            int32_t wo = off0 + dg * (int32_t)i, xr;
            dly_cur += (dtarget - dly_cur) >> 13;       /* (the glide) */
            x = dly_read(dly_cur + wo, dm);             /* the left ear's tap, the loop's */
            xr = dly_read(dly_cur + dsp - wo, dm);      /* the right ear's */
            fx.dly_lp += mulq15(x - fx.dly_lp, col);
            {
            int32_t fbs = fx.dly_lp, w, a = dly_in[i] < 0 ? -dly_in[i] : dly_in[i], g;
            if (tc) {                                   /* THIN */
                dly_thp += mulq15(fbs - dly_thp, tc);
                fbs -= dly_thp;
            }
            w = (dly_in[i] >> 1) + mulq15(fbs, fb);
            if (hot) {
                dly_hp += (w - dly_hp) >> 8;
                w = softclip(w - dly_hp);
            }
            if (grit) {                                 /* GRIT: driven, clipped, brought back down (a loop no
                                                         * louder than before: dirtier, not a runaway), bits dropped */
                w = (softclip((int32_t)(((int64_t)w * gg) >> 8)) << 8) / gg;
                w = (w >> gsh) << gsh;
            }
            if (dfu) {                                  /* the diffusion */
                w = dly_allpass(dly_ap, DLY_AP1, &dly_api[0], w, dg2);
                w = dly_allpass(dly_ap + DLY_AP1, DLY_AP2, &dly_api[1], w, dg2);
            }
            w = clamp(w, -32768, 32767);
            if (dly_par) {                              /* (half rate: a slot for two samples, their mean) */
                dly_buf[fx.dly_w & dm] = (int16_t)((dly_wh + w) >> 1);
                fx.dly_w++;
            } else
                dly_wh = w;
            dly_par ^= 1u;
            dly_env += (a - dly_env) >> (a > dly_env ? 4 : 13);
            g = duck ? 32767 - clamp((clamp(dly_env, 0, 1000000) * duck) >> 5, 0, 31000) : 32767;   /* DUCK */
            y += mulq15(mulq15(x + xr, dmix), g);
            dly_side[i] = mulq15(mulq15(x - xr, dmix), g);
            }
        }
#else
        x = dly_buf[(fx.dly_w - dl) & dm];
        fx.dly_lp += mulq15(x - fx.dly_lp, col);
        dly_buf[fx.dly_w & dm] =
            (int16_t)clamp((dly_in[i] >> 1) + mulq15(fx.dly_lp, fb), -32768, 32767);
        fx.dly_w++;
        y += mulq15(x << 1, dmix);
#endif
        wet[i] = y;
    }
    #if BOARD_SMK37
    rt = song.g[G_RTYPE] >= 0 && song.g[G_RTYPE] <= 4 ? song.g[G_RTYPE] : 0;   /* (ESPER: + TUBE, STRING) */
#else
    rt = song.g[G_RTYPE] >= 0 && song.g[G_RTYPE] <= 2 ? song.g[G_RTYPE] : 0;
#endif
#if BOARD_SMK37
    rev_in = rev_pre(rev_in, n);                        /* ESPER: REVERB 2's THIN and PRE */
#endif
    if (rt != fx.rtype) {                               /* the model changed: the old one's block fades out, */
        int32_t *t = part_buf, g = 65536, d = 65536 / (int32_t)n;   /* its buffers are cleared, the new */
        for (i = 0; i < n; i++)                                     /* one starts from silence */
            t[i] = 0;
        rev_run(fx.rtype, rev_in, t, n);
        for (i = 0; i < n; i++, g -= d)
            wet[i] += mulq16(t[i], (uint32_t)g);
        rev_clear();
        if (fx.rtype == 2u || rt == 2)                  /* HALL's half: the delay's own again, or HALL's from */
            hall_clear();                               /* silence (no old tail or old echoes replayed) */
        fx.rtype = (uint8_t)rt;
        return;
    }
#if BOARD_SMK37
    for (i = 0; i < n; i++)                             /* ESPER: the model into rv_out, then GATE and LEVEL */
        rv_out[i] = 0;
    rev_run((uint32_t)rt, rev_in, rv_out, n);
    rev_post(rev_in, wet, n);
#else
    rev_run((uint32_t)rt, rev_in, wet, n);
#endif
}

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> SLICER -> level / pan / sends -> buses -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL], mix_l[CTL], mix_r[CTL];

/* SPREAD (#148): a POLY or UNISON part whose SPRD is above 0. Its voices start left and right of PAN in turn (voice.c
 * voice_start; UNISON's detuned voices alternate), at PAN -/+ SPRD / 2 (SPRD 127: hard left and right), with the pan
 * law PAN has (the far side down, the near one as it is). track_render gives every voice (b, as always) and the left
 * ones (spread_buf); here d = left - right, the side signal, so for a pair of pans L = b (gla + glb) / 2 + d (gla - glb)
 * / 2 (R alike): the mono sum is b's, the level of a centre pan less by SPRD / 256 at most. b goes through DIST, the
 * SLICER and the FX layer's mute key as always; d gets the SLICER's gate and the mute's ramp (slicer_track_sd,
 * perf_mute_sd) and passes DIST by (the spread of a distorted chord is its voices' clean difference). The sends
 * take b, mono, as before. SPRD 0, MONO or LEGATO: mix_part's own loop, bit for bit as before. The cost: a block's
 * clear and sum of spread_buf, the side and a wider mix loop, per part; per voice none (it picks its buffer) */
#if BOARD_SMK37
/* ESPER: a track's LEVEL with its sound's trim (esper_trim.h: every factory preset and kit about as loud as the others
 * of its kind; a user preset's sound its engine's median), to +7.5 dB at most (LEVEL 127's: the mix's headroom) */
#include "esper_trim.h"
static int32_t trk_lvl(const track_t *t)
{
    uint32_t e = t->eng_req % NENGINES, o = ESPER_PTRIM_OFS[e] + t->preset;
    int32_t g = t->user || o >= ESPER_PTRIM_OFS[e + 1] ? ESPER_ETRIM[e] : ESPER_PTRIM[o];
    int32_t l = (LEVEL_Q12[t->p[P_LEVEL] & 127] * g) >> 12;
    return l > 9713 ? 9713 : l;
}
#else
#define trk_lvl(t) LEVEL_Q12[(t)->p[P_LEVEL] & 127]
#endif
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n)
{
    int32_t *d = spread_buf;
    uint32_t i;
    int32_t lvl = trk_lvl(t), pan = t->p[P_PAN], s = (t->p[P_SPRD] + 1) >> 1;
    int32_t pa = clamp(pan - s, -64, 63), pb = clamp(pan + s, -64, 63);
    int32_t gla = 4096 - (pa > 0 ? pa * 64 : 0), gra = 4096 + (pa < 0 ? pa * 64 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb * 64 : 0), grb = 4096 + (pb < 0 ? pb * 64 : 0);
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
#if BOARD_SMK37
    int32_t c = t->p[P_CHOR] * 258, dl = t->p[P_DLY] * 258, r = ESPER_REV(t->p[P_REV]) * 258, pk = t->peak;
#else
    int32_t c = t->p[P_CHOR] * 258, dl = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
#endif
    int32_t xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    for (i = 0; i < n; i++)
        d[i] = (d[i] << 1) - b[i];                      /* left - right */
    track_dist(t, b, n);
#if BOARD_SMK37
    track_fold(t, b, n);                                /* ESPER: FOLD after DIST */
#endif
    slicer_track_sd(t, b, d, n);
    if ((pf.mute >> (t - trk)) & 1u)
        perf_mute_sd((uint32_t)(t - trk), b, d, n);
    for (i = 0; i < n; i++) {
        int32_t x = ((b[i] >> 2) * lvl) >> 10, a = x < 0 ? -x : x, y = ((d[i] >> 2) * lvl) >> 10;
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            send_c[i] += mulq15(xs, c);
        if (dl)
            send_d[i] += mulq15(xs, dl);
        if (r)
            send_r[i] += mulq15(xs, r);
        mix_l[i] += ((x * glm) >> 12) + ((y * gld) >> 12);
        mix_r[i] += ((x * grm) >> 12) + ((y * grd) >> 12);
#if BOARD_SMK37
        if (fold_wide && !((pf.mute >> (t - trk)) & 1u)) {   /* ESPER: FOLD's SPACE, its side (L - R) / 2 */
            int32_t z = ((fold_side[i] >> 2) * lvl) >> 10;
            mix_l[i] += z, mix_r[i] -= z;
        }
#endif
    }
    t->peak = pk;
}

/* one synth part into the dry mix and the sends; a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
#if BOARD_SMK37
/* ESPER: the drum track with an image (eng_drumx.c dk_img: a lane panned or sending): b is the mid (through DIST, the
 * SLICER, the mute as always), dk_side the side (L = mid + side, R = mid - side), passing DIST by as SPREAD's does;
 * the track's own sends take b as before, and each lane's feeds (dk_frev, dk_fdly) go to REVERB and DELAY at the
 * track's LEVEL on top (the E fader's REV scales them as the track's) */
static __attribute__((noinline)) void mix_drums(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t i;
    int32_t lvl = trk_lvl(t), pan = t->p[P_PAN];
    int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
    int32_t c = t->p[P_CHOR] * 258, dl = t->p[P_DLY] * 258, r = ESPER_REV(t->p[P_REV]) * 258, pk = t->peak;
    int32_t xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    track_dist(t, b, n);
#if BOARD_SMK37
    track_fold(t, b, n);                                /* ESPER: FOLD after DIST */
#endif
    slicer_track_sd(t, b, dk_side, n);
    if ((pf.mute >> (t - trk)) & 1u)
        perf_mute_sd((uint32_t)(t - trk), b, dk_side, n);
    for (i = 0; i < n; i++) {
        int32_t x = ((b[i] >> 2) * lvl) >> 10, a = x < 0 ? -x : x, y = ((dk_side[i] >> 2) * lvl) >> 10;
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            send_c[i] += mulq15(xs, c);
        if (dl)
            send_d[i] += mulq15(xs, dl);
        if (r)
            send_r[i] += mulq15(xs, r);
        send_d[i] += clamp(((dk_fdly[i] >> 2) * lvl) >> 10, -1000000, 1000000);
        send_r[i] += ESPER_REV(clamp(((dk_frev[i] >> 2) * lvl) >> 10, -1000000, 1000000));
        mix_l[i] += ((x + y) * gl) >> 12;
        mix_r[i] += ((x - y) * gr) >> 12;
        if (fold_wide && !((pf.mute >> (t - trk)) & 1u)) {   /* ESPER: FOLD's SPACE, its side (L - R) / 2 */
            int32_t z = ((fold_side[i] >> 2) * lvl) >> 10;
            mix_l[i] += z, mix_r[i] -= z;
        }
    }
    t->peak = pk;
}
#endif
static void mix_part(track_t *t, uint32_t n)
{
    int32_t *b = part_buf;
    uint32_t i;
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
#if BOARD_SMK37
    if (t->eng_req % NENGINES == ENGI_DRUM) {           /* ESPER: the drum lanes' image and feeds, from silence */
        for (i = 0; i < n; i++)
            dk_side[i] = dk_frev[i] = dk_fdly[i] = 0;
        dk_img = 0;
    }
#endif
    spread_on = t->p[P_SPRD] > 0 && (trk_vmode(t) == V_POLY || trk_vmode(t) == V_UNISON);   /* (SPREAD, mix_spread) */
    if (track_render(t, b, n))
        t->tail = 16;                                   /* blocks of DIST state to run out after the last voice */
    else if ((!t->tail || !t->p[P_DIST] || !--t->tail) && !slicer_busy(t)) {
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (mod.on)
            mod_end(t);
        return;
    }
#if BOARD_SMK37
    if (dk_img && t->eng_req % NENGINES == ENGI_DRUM)
        mix_drums(t, b, n);
    else
#endif
    if (spread_on)
        mix_spread(t, b, n);
    else {
        int32_t lvl = trk_lvl(t), pan = t->p[P_PAN];
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
#if BOARD_SMK37
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = ESPER_REV(t->p[P_REV]) * 258, pk = t->peak;
#else
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
#endif
        int32_t xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        track_dist(t, b, n);
#if BOARD_SMK37
        track_fold(t, b, n);                            /* ESPER: FOLD after DIST */
#endif
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        if ((pf.mute >> (t - trk)) & 1u)
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer */
        for (i = 0; i < n; i++) {
            int32_t x = ((b[i] >> 2) * lvl) >> 10, a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                send_c[i] += mulq15(xs, c);
            if (d)
                send_d[i] += mulq15(xs, d);
            if (r)
                send_r[i] += mulq15(xs, r);
            mix_l[i] += (x * gl) >> 12;
            mix_r[i] += (x * gr) >> 12;
#if BOARD_SMK37
            if (fold_wide && !((pf.mute >> (t - trk)) & 1u)) {   /* ESPER: FOLD's SPACE, its side (L - R) / 2 */
                int32_t z = ((fold_side[i] >> 2) * lvl) >> 10;
                mix_l[i] += z, mix_r[i] -= z;
            }
#endif
        }
        t->peak = pk;
    }
    if (mod.on)
        mod_end(t);                                     /* the stored values back */
}

/* the HOME oscilloscope (ui_graph.c graph_scope): every other sample of the left channel. MENU > DISPLAY > SCOPE (1.2,
 * Discussion #165): OUT (0, the default) what goes out, after MASTER (audio.c audio_block, before the click); MIX the
 * mix before MASTER (and before the FX layer, SPEAKER EQ and the limiter), at the level MASTER at its top gives, so its
 * size does not follow the volume. The click is in neither */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)                         /* (((x >> 2) * MASTER_FULL) >> 10 is x) */
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
}

/* the master with the FX layer's effects between its level and master_out (perform.c) */
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++) {
#if BOARD_SMK37
        mix_l[i] += wet[i] + dly_side[i];               /* ESPER: the echoes wide */
        mix_r[i] += wet[i] - dly_side[i];
#else
        mix_l[i] += wet[i];
        mix_r[i] += wet[i];
#endif
    }
    tape_block(mix_l, mix_r, n);                        /* GHOULBOX: TAPE / CRSH, before MASTER */
    for (i = 0; i < n; i++) {
        mix_l[i] = ((mix_l[i] >> 2) * mg) >> 10;
        mix_r[i] = ((mix_r[i] >> 2) * mg) >> 10;
    }
    perf_block(mix_l, mix_r, n);
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

#if BOARD_SMK37
/* ESPER: each track's own scope, behind the ring (esper_ring.c): every 4th sample of what the track adds to the mix
 * (left), ESPER_SCN of them per track, written together (esper_sw). The UI reads them unlocked: a torn read is a frame
 * of a wave */
#define ESPER_SCN 128u
#define ESPER_TAPN (HALF_FRAMES / 4u)
static int16_t esper_scope[NPART][ESPER_SCN];
static volatile uint32_t esper_sw;
#endif
static void mix_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    int perf;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
    events_block(n);
    perf = perf_begin(n);                               /* the FX hold layer at work (perform.c) */
#if BOARD_SMK37
    {
        uint32_t k, m = n / 4u < ESPER_TAPN ? n / 4u : ESPER_TAPN;
        int32_t before[ESPER_TAPN];
        for (i = 0; i < NPART; i++) {
            for (k = 0; k < m; k++)
                before[k] = mix_l[4u * k];
            mix_part(&trk[i], n);
            for (k = 0; k < m; k++)
                esper_scope[i][(esper_sw + k) & (ESPER_SCN - 1u)] = (int16_t)clamp(mix_l[4u * k] - before[k], -32767, 32767);
        }
        esper_sw += m;
    }
#else
    for (i = 0; i < NPART; i++)
        mix_part(&trk[i], n);
#endif
    amb_block(mix_l, mix_r, send_r, n);                 /* GHOULBOX: the ambience, with the tracks (no track's) */
    if (perf)
        perf_pre(mix_l, mix_r, send_d, send_r, n);
    fx_buses(send_c, send_d, send_r, wet, n);
    if (scope_mix)
        scope_take_mix(n);
    if (perf) {
        perf_master(out, n);
        return;
    }
    for (i = 0; i < n; i++) {
#if BOARD_SMK37
        mix_l[i] += wet[i] + dly_side[i];               /* ESPER: the echoes wide */
        mix_r[i] += wet[i] - dly_side[i];
#else
        mix_l[i] += wet[i];
        mix_r[i] += wet[i];
#endif
    }
    tape_block(mix_l, mix_r, n);                        /* GHOULBOX: TAPE / CRSH, before MASTER */
    for (i = 0; i < n; i++) {
        int32_t l = ((mix_l[i] >> 2) * mg) >> 10;
        int32_t r = ((mix_r[i] >> 2) * mg) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}
