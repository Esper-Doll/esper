/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * JIANT (FELUCCA TONIC): DRUM-X, after the idea of Sonic Charge's Microtonic (a tuned oscillator with a pitch
 * envelope and FM, a filtered noise generator, their envelopes, two patches and a MORPH between them), built anew
 * small and in fixed point for the FM-1. */
/* A DRUM-X sound (a lane of a kit) is dx_lane_t, 11 bytes: the mode and five values for each of its patches A and B:
 *   PITCH  the oscillator, MIDI 24..119 (33 Hz .. 7.9 kHz), 3/4 semitone a step
 *   PMOD   the pitch envelope: up to +4 octaves at the hit, falling with a sixth of the decay's tau (1..40 ms)
 *   DECAY  the amplitude's tau, 3 ms .. 1.5 s (exponential)
 *   NOISE  the mix: 0 the oscillator only .. 127 the noise only
 *   COLOR  the oscillator's FM index (SINE: its drive) and the noise filter's cutoff (30 Hz .. 16 kHz)
 * The mode: the oscillator (SINE, FM at 1:1, METAL at 1:1.47, BELL at 1:2.76), the noise filter (LP, BP, HP), the
 * noise's envelope (as the oscillator's, or SNAP: a quarter of its tau); (JIANT 0.4, the mode's free bits 5..7) the
 * pitch modulation, as Microtonic's: DECAY (the envelope above), LONG (its tau half the decay's, up to 250 ms: the
 * 808 boom), NOISE (a random pitch each block, scaled by the envelope: glitch, grit), SINE (a sine at 1/8 of the
 * pitch, scaled by the envelope: wobble, laser); and DRIVE (the oscillator x3 into a soft clip: dense kicks, fat toms).
 * MORPH (0 A .. 127 B) mixes the two patches value by value, read every block: it may move while a hit rings.
 * Envelopes per block (Q30 values, Q16 factors, dv_kb), ramped linearly inside it; the pitch ramps too. A hit
 * that has rung out (-84 dB) stops computing (live 0) and writes zeros. Only 32-bit products. */
enum { DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_RIM, DV_BELL, DV_NLANE };   /* the kit's lanes */
#define DX_FM_MAX 190     /* ESPER: FM ENV 0..190, 150 %: past 127 the index climbs 4x as fast (to 3x at 190) */
#define DX_FOLD_MAX 190   /* ESPER: FOLD 0..190, 150 % (127: 100 %, JIANT's top; a user preset keeps a byte, v + 64) */
enum { DXW_SINE, DXW_FM, DXW_METAL, DXW_BELL };
enum { DXF_LP, DXF_BP, DXF_HP };
#define DX_MODE(w, f, snap) ((uint8_t)((w) | (f) << 2 | (snap) << 4))
enum { DXM_DECAY, DXM_LONG, DXM_NOISE, DXM_SINE };       /* (JIANT 0.4) the pitch modulation: mode bits 5..6 */
#define DX_DRIVE 0x80u                                   /* .. the oscillator driven: bit 7 */
enum { DXP_PITCH, DXP_PMOD, DXP_DECAY, DXP_NOISE, DXP_COLOR, DXP_N };
typedef struct {
    uint8_t mode;
    uint8_t a[DXP_N], b[DXP_N];                          /* 0..127 */
} dx_lane_t;
typedef struct {                                         /* a hit */
    uint32_t ph, ph2, inc;                               /* the phases; the last block's end increment */
    int32_t ea, en, ep;                                  /* amplitude, noise (Q30), pitch (Q15) envelopes */
    int32_t ic1, ic2, rng;                               /* the noise filter's state, the noise */
    int32_t mo;                                          /* WARP: the modulator's last output (its feedback) */
    uint32_t ph3;                                        /* (JIANT 0.4) the SINE pitch modulation's phase */
    int32_t lp;                                          /* (JIANT 0.5) the output's one-pole low-pass state */
    int32_t hl;                                          /* (0.6.17) the last half-rate sample (dx_run's upsampling) */
    int32_t b1, b2;                                      /* (0.6.36) TONE's band-pass state */
    uint32_t ph4;                                        /* (0.6.49) LAYER's oscillator phase */
    uint8_t live, trig, choke;
    uint16_t hpos, hsum, hseed;                          /* (0.7.9) CLAP's HANDS: half-rate samples since the hit, the
                                                          * hands come in so far (Q12, over the hit's own), this hit's dice */
} dx_voice_t;

/* the oscillator's modulator ratios (Q12), by wave */
static const uint16_t DX_RATIO[4] = {4096, 4096, 6021, 11305};

/* 2^(x / 4096), 0 <= x < 16 * 4096, Q16 (a cubic for the fraction: within 0.01 %) */
static uint32_t dv_exp2(uint32_t x)
{
    uint32_t f = x & 4095u, m;
    m = 65536u + ((f * (45594u + ((f * (14851u + ((f * 5092u) >> 12))) >> 12))) >> 12);
    return m << (x >> 12);
}
/* tau (us) -> per-block decay, Q16: e^(-CTL / (tau fs)), to the fourth order */
static uint32_t dv_kb(uint32_t us)
{
    uint32_t x = 47554467u / (us | 1u), x2, x3, x4, k;
    if (x > 46000u)
        x = 46000u;
    x2 = (x * x) >> 16;
    x3 = (x2 * x) >> 16;
    x4 = (x3 * x) >> 16;
    k = 65536u - x + (x2 >> 1) - x3 / 6u + x4 / 24u;
    return k > 65535u ? 65535u : k;
}

static void dx_trigger(dx_voice_t *v) { v->trig = 1; v->choke = 0; }
static void dx_choke(dx_voice_t *v) { if (v->live) v->choke = 1; }

/* a decay value (0..127) -> its tau in us: 3 ms x 2^(9 d / 127) */
static uint32_t dx_tau(uint32_t d) { return ((dv_exp2(d * 9u * 4096u / 127u) >> 8) * 3000u) >> 8; }

/* (0.6.49) LAYER's oscillator: a triangle (no table, a few operations; its odd partials add to the clang) */
static inline int32_t dx_tri(uint32_t ph)
{
    int32_t s = (int32_t)(ph >> 15);                     /* 0 .. 131071 */
    return s < 65536 ? s - 32768 : 98303 - s;
}

/* (0.6.49) the oscillator's loop with LAYER (dx_run's FM ENV / FEEDBK loop and a triangle at sqrt 2 of it, frequency
 * modulated by it, its index up as LAYER's square; up to ~70 % of the mix): a function of its own (dx_run's loops as
 * they were) */
static __attribute__((noinline)) void dx_layer(dx_voice_t *v, int32_t *y, uint32_t n, uint32_t *php, uint32_t *ph2p,
                                               int32_t *op, int32_t inc, int32_t dinc, int32_t ga, int32_t dga, int32_t ix,
                                               int32_t dix, uint32_t ratio, int32_t fbk, int32_t lay)
{
    uint32_t i, ph = *php, ph2 = *ph2p, ph4 = v->ph4;
    int32_t o = *op, lx = lay * lay * 600, lm = lay * 3;
    if (ix || dix)
        for (i = 0; i < n; i++, inc += dinc, ga += dga, ix += dix) {
            int32_t o2;
            o = sine_i(ph + (uint32_t)(sine_i(ph2) * ix) * 512u + (uint32_t)(o * fbk));
            o2 = dx_tri(ph4 + (uint32_t)(o * lx));
            y[i] = mulq15(o + (((o2 - o) * lm) >> 6), ga >> 8);
            ph += (uint32_t)inc << 4;
            ph2 += ((uint32_t)inc >> 8) * ratio;
            ph4 += ((uint32_t)inc >> 6) * 1448u;         /* (x 22.6: x 16 the step, sqrt 2) */
        }
    else                                                 /* (no FM on it: the modulator not run) */
        for (i = 0; i < n; i++, inc += dinc, ga += dga) {
            int32_t o2;
            o = sine_i(ph + (uint32_t)(o * fbk));
            o2 = dx_tri(ph4 + (uint32_t)(o * lx));
            y[i] = mulq15(o + (((o2 - o) * lm) >> 6), ga >> 8);
            ph += (uint32_t)inc << 4;
            ph4 += ((uint32_t)inc >> 6) * 1448u;
        }
    *php = ph;
    *ph2p = ph2;
    *op = o;
    v->ph4 = ph4;
}

/* one block of lane L's hit v into y (n <= CTL): Q15, peaks near full scale. morph 0..127; tune16 1/16 semitones;
 * dofs / cofs / nofs move DECAY / COLOR / NOISE (-64..63). warp (DRUM's FOLD since JIANT 0.5, was WARP, 0..127): the
 * oscillator through a wavefolder after its envelope, x1 .. x9 into three folds at +-T: the hit's loud start folds
 * into bright partials, its tail unfolds back to the plain wave (a West Coast drum); 0: the patch as it is.
 * fm (DRUM's FM ENV, JIANT 0.6.36; was FM, 0..127): how much FM the hit strikes with, its index following the pitch
 * envelope (1..40 ms) down to the lane's own: an attack's beater / click / metal edge, the tail as the kit has it
 * (the old FM, a fixed harmonic FM over the whole hit, muddied every sound). The oscillator and the noise each run their own loop (the wave and the
 * filter picked once a block), skipped when the mix leaves them out; gains and the pitch step per sample */
/* (JIANT 0.6.36) EDIT > TONE, the kit's (project.c keeps it in the kit's reserved byte 7: 0 in older projects, off):
 * low nibble BP, a band-pass on the metal sounds (the hats, the rim, the cowbell), 1..15 its centre ~1.5 .. 9 kHz;
 * high nibble FEEDBK, every sound's oscillator fed back into its own phase (1..15: warm, growl, grit, noise) */
static uint8_t dx_tone;
/* (JIANT 0.7.9) KIT 3 > HANDS, the kit's (project.c keeps it in the high nibble of the kit's reserved byte 0, the
 * mute groups' low nibble: 0 in older projects, off): 1..15 more hands on the CLAP, each the hit's noise struck again
 * at a moment of its own (~3 .. 45 ms after it, the dice thrown again each hit: no tempo in it) and at a level of its
 * own, then dying as the hit does: a few people clapping, then a crowd. 0: the clap as it was */
static uint8_t dx_hands;
static dx_lane_t dx_kit[8];                              /* (defined below with the factory kit: the BP knows its lanes) */
/* (JIANT 0.6.49) EDIT > LAYER, each sound's (the kit's: project.c keeps it, FUNC's 'D' 'L' block; 0 before it): low
 * nibble LAYER, a second oscillator (a triangle) at sqrt 2 of the pitch (the most out of tune with it there is) frequency-modulated
 * by the first, more as it goes up (1..15: a metal edge .. a clang with no note: the sound melts into the rhythm and
 * stays out of the harmony); high nibble FEEDBK, the sound's own oscillator fed back (on top of TONE's, the kit's) */
#define DX_LAY_INIT {0, 6, 0, 9, 9, 0, 0, 11}            /* (the factory kit's: DX_LAY_DEF) */
static uint8_t dx_lay[8] = DX_LAY_INIT;
static uint32_t dx_ln_cur;                               /* (ESPER) the lane of a lane not in dx_kit (eng_drumx.c) */
/* ESPER: DRIVE as an amount, a lane's (eng_drumx.c dk_drv): 0 with DX_DRIVE set is 1, JIANT's x3; 2..7 harder, up to
 * x40 into the soft clip (a square with a ragged edge) */
static uint8_t dx_drv[8];
/* ESPER: the side being run plays a SAW (a ramp, COLOR its tone: a one-pole low-pass ~300 Hz .. open) instead of its
 * WAVE, when no FM ENV, FEEDBK or LAYER loop runs (with one, its WAVE as before) */
static uint8_t dx_saw_cur;
static const uint8_t DX_DRV_G[8] = {3, 3, 5, 8, 12, 18, 27, 40};
#define DX_LAY_L(x) ((uint32_t)(x) & 15u)
#define DX_LAY_FB(x) ((uint32_t)(x) >> 4)
#define DX_TONE_BP(t) ((uint32_t)(t) & 15u)
#define DX_TONE_FB(t) ((uint32_t)(t) >> 4)
/* (0.7.9) CLAP's HANDS, once a half-rate block (~0.7 ms: each hand's onset on its block, its rise the block's ramp):
 * the noise's gain at the block's start and end, gn and *g1 (Q23), times 1 + the hands in. Hand k strikes at its own
 * moment (this hit's dice, v->hseed, 3 .. 45 ms), at its own level, then decays as the hit: in the sum it is the hit's
 * envelope times its level over where that envelope was when it struck, so one sum carries them all (v->hsum, Q12) */
static __attribute__((noinline)) int32_t dx_hands_step(dx_voice_t *v, uint32_t n, int32_t gn, int32_t *g1, int32_t en1)
{
    uint32_t k, nh = 1u + (uint32_t)dx_hands * 5u / 15u, span = 60u + (uint32_t)dx_hands * 60u, p0 = v->hpos;
    int32_t s0 = v->hsum, s = s0, w = 8 + dx_hands;      /* (the hands louder as there are more of them) */
    for (k = 0; k < nh && p0 < 1200u; k++) {             /* (all in by ~54 ms: then the sum alone) */
        uint32_t h = ((uint32_t)v->hseed + k * 0x9E37u) * 2654435761u, on = 66u + (h >> 8) % span;
        if (on >= p0 && on < p0 + n) {
            int32_t f = (int32_t)((1u << 30) / (uint32_t)((en1 >> 12) | 1));   /* 1 / the envelope there, Q12 */
            if (f > 16 << 12) f = 16 << 12;
            s += (((int32_t)(1200u + ((h >> 20) & 2047u)) * w / 23) * f) >> 12;   /* its level, ~0.3 .. 0.8 */
        }
    }
    s = clamp(s, 0, 12 << 12);
    v->hsum = (uint16_t)(s > 65535 ? 65535 : s);
    v->hpos = (uint16_t)(p0 + n < 65535u ? p0 + n : 65535u);
    *g1 = (int32_t)(((int64_t)*g1 * (4096 + s)) >> 12);
    return (int32_t)(((int64_t)gn * (4096 + s0)) >> 12);
}
static __attribute__((noinline)) void dx_run(const dx_lane_t *L, dx_voice_t *v, int32_t morph, int32_t tune16,
                                             int32_t dofs, int32_t cofs, int32_t nofs, int32_t warp, int32_t fm, int32_t *y,
                                             uint32_t n)
{
    int32_t q[DXP_N], p16, depth, ea1, en1, ep1, og, ng, ga, dga, gn, dgn, kd, inc, dinc;
    uint32_t i, k, wave = L->mode & 3u, flt = (L->mode >> 2) & 3u, ta, tn, tp, kb, inc1;
    tsvf_t c;
    uint32_t nf = n, ln = L >= dx_kit && L < dx_kit + 8 ? (uint32_t)(L - dx_kit) : dx_ln_cur & 7u;   /* (ESPER: a
                                                          * factory kit's lane, eng_drumx.c, names its lane) */
    int32_t lay = (int32_t)DX_LAY_L(dx_lay[ln]), lfb = (int32_t)DX_TONE_FB(dx_tone) + (int32_t)DX_LAY_FB(dx_lay[ln]);
    if (!v->live && !v->trig) {
        for (i = 0; i < n; i++)
            y[i] = 0;
        return;
    }
    n >>= 1;                                             /* (0.6.17) at half rate (22 kHz): the hit is low-passed
                                                          * at ~8 kHz below anyway; the block back to full rate at
                                                          * the end, linearly (half the work of the heaviest lanes) */
    morph = clamp(morph, 0, 127);                        /* (ESPER: STACK runs a lane at 0, A, and at 127, B) */
    for (k = 0; k < DXP_N; k++)
        q[k] = L->a[k] + ((L->b[k] - L->a[k]) * morph) / 127;
    q[DXP_DECAY] = clamp(q[DXP_DECAY] + dofs, 0, 127);
    q[DXP_COLOR] = clamp(q[DXP_COLOR] + cofs, 0, 127);
    q[DXP_NOISE] = clamp(q[DXP_NOISE] + nofs, 0, 127);
    ta = dx_tau((uint32_t)q[DXP_DECAY]);
    tn = (L->mode >> 4) & 1u ? ta >> 2 : ta;
    tp = ((L->mode >> 5) & 3u) == DXM_LONG ? (uint32_t)clamp((int32_t)(ta / 2u), 4000, 250000)
                                           : (uint32_t)clamp((int32_t)(ta / 6u), 1000, 40000);
    p16 = 384 + q[DXP_PITCH] * 12 + tune16;
    depth = q[DXP_PMOD] * 6;
    if (v->trig) {                                       /* the hit: from the top */
        v->trig = 0;
        v->live = 1;
        v->ea = v->en = 1 << 30;
        v->ep = 32767;
        v->ph = v->ph2 = v->ph4 = 0;
        v->ic1 = v->ic2 = 0;
        v->b1 = v->b2 = 0;
        v->mo = 0;
        if (!v->rng)
            v->rng = 0x2545F491;
        v->hpos = v->hsum = 0;
        v->hseed = (uint16_t)(((uint32_t)v->rng * 2654435761u) >> 16);   /* (not drawn from the noise: OFF as it was) */
        v->inc = pitch_inc((uint32_t)clamp(p16 + depth, 0, 2047));
    }
    kb = v->choke ? dv_kb(1500u) : dv_kb(ta);            /* (a choked hit: gone in ~5 ms) */
    ea1 = mulq16(v->ea, kb);
    en1 = mulq16(v->en, v->choke ? kb : dv_kb(tn));
    ep1 = (int32_t)(((uint32_t)v->ep * dv_kb(tp)) >> 16);
    {
        uint32_t pm = (L->mode >> 5) & 3u;
        int32_t off = (depth * ep1) >> 15;              /* DECAY, LONG: the envelope */
        if (pm == DXM_NOISE) {                          /* (JIANT 0.4) a random pitch each block, the envelope's depth */
            int32_t r = v->rng ? v->rng : 0x2545F491;
            off = (off * ((int32_t)noise32(&r) >> 17)) >> 14;
            v->rng = r;
        } else if (pm == DXM_SINE) {                    /* .. a sine at 1/8 of the pitch */
            v->ph3 += v->inc << 2;
            off = (off * sine_i(v->ph3)) >> 15;
        }
        inc1 = pitch_inc((uint32_t)clamp(p16 + off, 0, 2047));
    }
    ng = q[DXP_NOISE] * 258;
    og = ((32767 - ng) * 11) >> 4;                       /* (x 11 / 16: about the DRUM kits' level) */
    ng = (ng * 11) >> 4;
    ga = mulq15(og, v->ea >> 15) << 8;                   /* the oscillator's gain, Q23, stepped */
    dga = ((mulq15(og, ea1 >> 15) << 8) - ga) / (int32_t)n;
    gn = mulq15(ng, v->en >> 15) << 8;                   /* the noise's */
    {
        int32_t g1 = mulq15(ng, en1 >> 15) << 8;
        if (ln == DV_CLAP && dx_hands && (v->hpos < 1200u || v->hsum))   /* (0.7.9) HANDS: more hands in the noise */
            gn = dx_hands_step(v, n, gn, &g1, en1);
        dgn = (g1 - gn) / (int32_t)n;
    }
    inc = (int32_t)(v->inc >> 4) * 2;                    /* (>> 4: the step fits; x 2: half rate) */
    dinc = ((int32_t)(inc1 >> 4) * 2 - inc) / (int32_t)n;
    if (og) {                                            /* the oscillator */
        uint32_t ph = v->ph;
        int32_t fold = clamp(warp, 0, DX_FOLD_MAX);
        fm = clamp(fm, 0, DX_FM_MAX);
        if (fm > 127)                                    /* ESPER: past 100 %, the strike's index 4x as steep */
            fm = 127 + (fm - 127) * 4;
        warp = fm || lfb || lay ? 0x100 : 0;            /* (FM ENV, FEEDBK, LAYER: the loop below; the flag stripped there) */
        if (dx_saw_cur && !warp) {                      /* ESPER: SAW, through COLOR's low-pass (mo: its state) */
            int32_t k = 1400 + q[DXP_COLOR] * 247, o = v->mo;
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                o += mulq15(((int32_t)(ph >> 16) - 32768) - o, k);
                y[i] = mulq15(o, ga >> 8);
                ph += (uint32_t)inc << 4;
            }
            v->mo = o;
        } else if (wave == DXW_SINE && q[DXP_COLOR] && !warp) {   /* drive x1 .. x2.5 into the soft clip */
            int32_t g = 4096 + q[DXP_COLOR] * 48;
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(softclip((sine_i(ph) * g) >> 12), ga >> 8);
                ph += (uint32_t)inc << 4;
            }
        } else if (wave == DXW_SINE && !warp) {
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(sine_i(ph), ga >> 8);
                ph += (uint32_t)inc << 4;
            }
        } else if (!warp) {                              /* FM: up to ~1.5 cycles of phase */
            uint32_t ph2 = v->ph2, ratio = DX_RATIO[wave];
            int32_t idx = q[DXP_COLOR] * 3;
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(sine_i(ph + (uint32_t)(sine_i(ph2) * idx) * 512u), ga >> 8);
                ph += (uint32_t)inc << 4;
                ph2 += ((uint32_t)inc >> 8) * ratio;
            }
            v->ph2 = ph2;
        } else {                                         /* (0.6.36) FM ENV: the FM struck with the hit and gone with
                                                          * the pitch envelope (1..40 ms): a beater, a click, a metal
                                                          * edge on the attack, the tail clean; a SINE gets its octave
                                                          * as the modulator, the other waves their own ratio and
                                                          * COLOR's index under it */
            uint32_t ph2 = v->ph2, ratio = wave == DXW_SINE ? 8192u : DX_RATIO[wave];
            int32_t base = wave == DXW_SINE ? 0 : q[DXP_COLOR] * 3;
            int32_t ix = base + ((fm * 3 * v->ep) >> 15), dix = ((base + ((fm * 3 * ep1) >> 15)) - ix) / (int32_t)n;
            int32_t o = v->mo, fbk = (lfb > 15 ? 15 : lfb) * 4096;   /* (FEEDBK: up to half a turn) */
            if (lay) {                                   /* (0.6.49) LAYER: a second one at sqrt 2, FM'd by the first */
                dx_layer(v, y, n, &ph, &ph2, &o, inc, dinc, ga, dga, ix, dix, ratio, fbk, lay);
            } else
                for (i = 0; i < n; i++, inc += dinc, ga += dga, ix += dix) {
                    o = sine_i(ph + (uint32_t)(sine_i(ph2) * ix) * 512u + (uint32_t)(o * fbk));
                    y[i] = mulq15(o, ga >> 8);
                    ph += (uint32_t)inc << 4;
                    ph2 += ((uint32_t)inc >> 8) * ratio;
                }
            v->ph2 = ph2;
            v->mo = o;
        }
        v->ph = ph;
        if (L->mode & DX_DRIVE) {                       /* (JIANT 0.4) DRIVE: x3 into the soft clip, the level near */
            int32_t dg = DX_DRV_G[dx_drv[ln] & 7u];      /* (ESPER: x3 .. x40) */
            for (i = 0; i < n; i++)
                y[i] = (softclip(y[i] * dg) * 22000) >> 15;
        }
        if (fold > 127) {                                /* ESPER: FOLD past 100 %: x5.9 .. x24 into as many folds as */
            int32_t g = 95 + ((fold - 127) * 37 >> 3);   /* it takes (a triangle of period 4 x 16384; up to 127 the */
            for (i = 0; i < n; i++) {                    /* same as the three folds below). It aliases: that's the point */
                int32_t v = (int32_t)(((uint32_t)((y[i] * g) >> 4) + 16384u) & 65535u);
                v = v < 32768 ? v - 16384 : 49152 - v;
                y[i] = (v * 3) >> 1;
            }
        } else if (fold) {                               /* (JIANT 0.5) FOLD: after the envelope, so it follows it */
            int32_t g = 16 + (fold * 5 >> 3);            /* (JIANT 0.5: x1 .. x5.9, Q4; was x16.9: aliased hiss) */
            for (i = 0; i < n; i++) {
                int32_t v = clamp((y[i] * g) >> 4, -5 * 16384, 5 * 16384), a;
                for (a = 0; a < 3; a++)
                    v = v > 16384 ? 32768 - v : v < -16384 ? -32768 - v : v;
                y[i] = (v * 3) >> 1;
            }
        }
    } else {
        for (i = 0; i < n; i++)
            y[i] = 0;
    }
    if (ng) {                                            /* the noise through its filter */
        int32_t ic1 = v->ic1, ic2 = v->ic2, rng = v->rng;
        kd = flt == DXF_BP ? 2400 : 6000;                /* (BP a little resonant) */
        tsvf_coef_k(&c, (q[DXP_COLOR] + 14) << 8, kd);   /* (+ an octave of the table: the same Hz at half rate) */
/* (one loop per filter: the choice is not made per sample) */
#define DX_NOISE(OUT)                                                                                              \
        for (i = 0; i < n; i++, gn += dgn) {                                                                       \
            int32_t r = (((int32_t)noise32(&rng) >> 17) * 23170) >> 15, v3 = r - ic2, v1, v2;   /* +-11585: 1/sqrt2,  \
                                                          * half rate (the same power in half the band: +3 dB) */      \
            v1 = (c.a1 * ic1 + c.a2 * v3) >> 13;                                                                   \
            v2 = ic2 + ((c.a2 * ic1 + c.a3 * v3) >> 13);                                                           \
            ic1 = clamp(2 * v1 - ic1, -150000, 150000);                                                            \
            ic2 = clamp(2 * v2 - ic2, -150000, 150000);                                                            \
            y[i] += mulq15(clamp((OUT) << 1, -32767, 32767), gn >> 8);                                            \
        }

        if (flt == DXF_LP)
            DX_NOISE(v2)
        else if (flt == DXF_BP)
            DX_NOISE(v1)
        else
            DX_NOISE(r - ((kd * v1) >> 12) - v2)
#undef DX_NOISE
        v->ic1 = ic1;
        v->ic2 = ic2;
        v->rng = rng;
    }
    if (DX_TONE_BP(dx_tone) && (L == &dx_kit[DV_HATC] || L == &dx_kit[DV_HATO] || L == &dx_kit[DV_RIM] ||
                                L == &dx_kit[DV_BELL])) {   /* (0.6.36) TONE's BP on the metal sounds */
        int32_t b1 = v->b1, b2 = v->b2;
        tsvf_t cb;
        tsvf_coef_k(&cb, (int32_t)(92u + DX_TONE_BP(dx_tone) * 2u) << 8, 1800);   /* (half rate: + an octave) */
        for (i = 0; i < n; i++) {
            int32_t v3 = y[i] - b2, v1 = (cb.a1 * b1 + cb.a2 * v3) >> 13, v2 = b2 + ((cb.a2 * b1 + cb.a3 * v3) >> 13);
            b1 = clamp(2 * v1 - b1, -150000, 150000);
            b2 = clamp(2 * v2 - b2, -150000, 150000);
            y[i] = clamp(v1 + (v1 >> 1), -32767, 32767);   /* (its centre a little louder: the band sings) */
        }
        v->b1 = b1;
        v->b2 = b2;
    }
    {                                                    /* (JIANT 0.5) the edge taken off: a one-pole low-pass at
                                                          * ~8 kHz on the sound (FM, FOLD and bright noise at 16 kHz
                                                          * were knife-sharp, the dice's above all) */
        int32_t lp = v->lp;
        for (i = 0; i < n; i++) {
            lp += ((y[i] - lp) * 29400) >> 15;           /* (~8 kHz at 22 kHz; 22300 at 44.1) */
            y[i] = lp;
        }
        v->lp = lp;
    }
    for (i = n; i-- > 0;) {                              /* (0.6.17) back to full rate: each half-rate sample and the
                                                          * mean of it and the one before (the last block's: v->hl) */
        int32_t a = y[i], b = i ? y[i - 1] : v->hl;
        y[2u * i + 1u] = a;
        y[2u * i] = (a + b) >> 1;
    }
    if (nf & 1u)                                         /* (an odd block: its last sample held) */
        y[nf - 1u] = y[nf - 2u];
    v->hl = y[nf - 1u];
    v->ea = ea1;
    v->en = en1;
    v->ep = ep1;
    v->inc = inc1;
    if (v->ea < (1 << 19) && v->en < (1 << 19)) {       /* -66 dB (0.6.14: was -84: a tail computed below hearing) */
        v->live = 0;
        v->hl = 0;
    }
}

/* the factory kit (DRUM's): {mode, A, B}, A and B {PITCH PMOD DECAY NOISE COLOR}. dx_kit is the music's
 * kit: a section's (project.c keeps it in the project, the song stages it with the section), edited on EDIT >
 * SOUND (ui_input.c); DX_KIT_DEF what a project without one gets */
#define DX_KIT_INIT {                                                                                                     \
    {DX_MODE(DXW_SINE, DXF_LP, 1), {9, 70, 72, 4, 20}, {14, 100, 88, 10, 60}},        /* KICK */                    \
    {DX_MODE(DXW_FM, DXF_BP, 0), {40, 30, 52, 80, 90}, {46, 18, 64, 104, 70}},       /* SNARE */                    \
    {DX_MODE(DXW_SINE, DXF_BP, 0), {60, 0, 46, 127, 84}, {54, 0, 58, 127, 76}},      /* CLAP */                     \
    {DX_MODE(DXW_METAL, DXF_HP, 0), {100, 0, 22, 96, 116}, {108, 0, 14, 112, 122}},  /* HAT CL */                   \
    {DX_MODE(DXW_METAL, DXF_HP, 0), {100, 0, 62, 96, 112}, {108, 0, 74, 112, 118}},  /* HAT OP */                   \
    {DX_MODE(DXW_SINE, DXF_LP, 1), {30, 40, 66, 10, 30}, {36, 60, 76, 20, 50}},      /* TOM */                      \
    {DX_MODE(DXW_BELL, DXF_HP, 1), {63, 10, 14, 16, 46}, {70, 24, 20, 30, 60}},     /* RIM */                       \
    {DX_MODE(DXW_METAL, DXF_BP, 1), {64, 0, 44, 34, 50}, {68, 0, 54, 46, 62}},       /* BELL (0.6.49: shorter, noisier) */\
}
static const dx_lane_t DX_KIT_DEF[8] = DX_KIT_INIT;
/* (0.6.49) the factory kit's LAYERs (FEEDBK 0): the snare, the hats and the bell (no note to them); the rest clean (CPU) */
static const uint8_t DX_LAY_DEF[8] = DX_LAY_INIT;
static dx_lane_t dx_kit[8] = DX_KIT_INIT;
/* ESPER (2026-11-21): the factory kits, written anew for the drum as ESPER plays it, after the volca drum: every hit
 * strikes a part's two layers together (eng_drumx.c STACK), so each drum here is an A that is its body and a B that
 * is its character (a noise click, a metal edge, a saw, a laser), each with its own source (B: modeb, SAW), balanced
 * part by part (bal: 0 A .. 64 both .. 127 B; the pads' bottom row leans further to B, so B is the drum's other
 * hit), and the part's own DRIVE (0 off, 1 x3 .. 7 x40), BIT (0 off, 1..7), LAYER | FEEDBK << 4, PAN (-16..15) and
 * REVERB and DELAY sends (0..63). dx_lane_t's mode is A's sources (and the part's SNAP; DRIVE follows drv).
 * Loaded whole by KIT (eng_drumx.c dk_take); a project keeps its own copy (dk_pack), so these are where it starts */
typedef struct {
    dx_lane_t lane[8];
    uint8_t modeb[8], saw[8], bal[8], drv[8], bit[8], lay[8];
    int8_t pan[8];
    uint8_t rev[8], dly[8];
} dx_kit_t;
#define KM(w, f, s, pm) ((uint8_t)(DX_MODE(w, f, s) | (pm) << 5))   /* A's sources, SNAP */
#define KB(w, f, pm) ((uint8_t)((w) | (f) << 2 | (pm) << 5))         /* B's sources */
enum { KX_S = DXW_SINE, KX_F = DXW_FM, KX_M = DXW_METAL, KX_B = DXW_BELL };
enum { KX_LP = DXF_LP, KX_BP = DXF_BP, KX_HP = DXF_HP };
enum { KX_DE = DXM_DECAY, KX_LO = DXM_LONG, KX_NZ = DXM_NOISE, KX_SN = DXM_SINE };
/* A {PITCH PMOD DECAY NOISE COLOR}, B the same. PITCH: MIDI 24 + 3/4 a step (9 ~47 Hz, 30 ~117 Hz, 60 440 Hz, 80
 * ~1 kHz); PMOD up to +4 octaves; DECAY's tau 3 ms x 2^(9 d / 127) (40 ~21 ms, 70 ~90 ms, 100 ~410 ms); NOISE 0 the
 * oscillator .. 127 the noise; COLOR the FM index / the sine's drive and the noise filter (64 ~0.7 kHz, 110 ~7 kHz) */
static const dx_kit_t DX_KITS[] = {
    {   /* CRYPT: the first, a dark all-rounder: sine bodies, bright noise and metal on top */
        {
            {KM(KX_S, KX_HP, 1, KX_DE), {9, 72, 78, 0, 24}, {44, 100, 26, 110, 96}},     /* KICK: a sine falling, a click */
            {KM(KX_S, KX_HP, 0, KX_DE), {44, 30, 52, 8, 30}, {50, 0, 62, 122, 100}},     /* SNARE: a body, the wires */
            {KM(KX_S, KX_BP, 0, KX_DE), {60, 0, 48, 127, 80}, {60, 0, 64, 127, 98}},     /* CLAP: two bands of hands */
            {KM(KX_M, KX_HP, 0, KX_DE), {100, 0, 18, 92, 116}, {108, 0, 12, 118, 124}},  /* HAT CL */
            {KM(KX_M, KX_HP, 0, KX_DE), {100, 0, 64, 92, 112}, {108, 0, 76, 118, 120}},  /* HAT OP */
            {KM(KX_S, KX_LP, 1, KX_DE), {30, 44, 70, 6, 26}, {36, 60, 40, 30, 50}},      /* TOM: a sine, an FM stick */
            {KM(KX_B, KX_HP, 1, KX_DE), {66, 12, 14, 16, 46}, {80, 20, 8, 0, 90}},       /* RIM: a bell's knock, a saw's tick */
            {KM(KX_M, KX_BP, 1, KX_DE), {64, 0, 52, 20, 50}, {72, 0, 70, 8, 40}},        /* BELL: metal, a bell under it */
        },
        {KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_F, KX_LP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_B, KX_BP, KX_DE)},
        {0, 0, 0, 0, 0, 0, 2, 0},            /* saw (bit 0 A, 1 B) */
        {44, 72, 56, 44, 44, 40, 56, 64},    /* bal */
        {1, 0, 0, 0, 0, 0, 0, 0},            /* drv */
        {0, 0, 0, 0, 0, 0, 0, 0},            /* bit */
        {0, 0, 0, 9, 9, 0, 0, 11},           /* lay */
        {0, -2, 3, 5, 5, -6, -4, 6},         /* pan */
        {3, 14, 22, 2, 10, 16, 18, 26},      /* rev */
        {0, 0, 0, 0, 6, 0, 0, 12},           /* dly */
    },
    {   /* FURNACE: industrial, every part driven, noise in the pitch */
        {
            {KM(KX_F, KX_LP, 1, KX_DE), {7, 100, 80, 10, 64}, {20, 127, 40, 60, 110}},
            {KM(KX_M, KX_HP, 0, KX_DE), {42, 54, 60, 96, 120}, {30, 80, 50, 40, 90}},
            {KM(KX_S, KX_BP, 0, KX_DE), {58, 0, 56, 127, 104}, {40, 0, 40, 110, 70}},
            {KM(KX_M, KX_HP, 0, KX_DE), {100, 0, 30, 104, 127}, {116, 0, 20, 80, 127}},
            {KM(KX_M, KX_HP, 0, KX_DE), {100, 0, 74, 104, 127}, {116, 0, 86, 80, 127}},
            {KM(KX_S, KX_LP, 1, KX_DE), {28, 64, 76, 20, 64}, {34, 84, 60, 40, 90}},
            {KM(KX_B, KX_HP, 1, KX_NZ), {62, 22, 20, 28, 70}, {88, 40, 12, 10, 100}},
            {KM(KX_M, KX_BP, 1, KX_NZ), {60, 10, 54, 46, 74}, {48, 30, 80, 20, 60}},
        },
        {KB(KX_S, KX_LP, KX_NZ), KB(KX_F, KX_BP, KX_NZ), KB(KX_M, KX_LP, KX_DE), KB(KX_F, KX_HP, KX_NZ), KB(KX_F, KX_HP, KX_NZ), KB(KX_F, KX_LP, KX_DE), KB(KX_M, KX_HP, KX_NZ), KB(KX_B, KX_LP, KX_SN)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {50, 64, 54, 40, 40, 46, 60, 60},
        {4, 3, 2, 2, 2, 5, 3, 2},
        {0, 0, 0, 0, 0, 0, 3, 0},
        {0, 0x20, 0, 12, 12, 0x10, 0, 13},
        {0, -3, 2, 6, 6, -6, -5, 7},
        {6, 20, 28, 4, 14, 18, 22, 30},
        {0, 4, 0, 0, 8, 0, 10, 14},
    },
    {   /* SEANCE: sparse and ritual: soft hits, long tails, a singing tom, tuned bells */
        {
            {KM(KX_S, KX_LP, 1, KX_LO), {4, 50, 96, 0, 6}, {16, 30, 50, 40, 30}},
            {KM(KX_S, KX_BP, 0, KX_DE), {40, 20, 60, 40, 20}, {48, 0, 80, 120, 70}},
            {KM(KX_S, KX_BP, 0, KX_DE), {56, 0, 58, 127, 64}, {56, 0, 76, 127, 50}},
            {KM(KX_M, KX_BP, 0, KX_DE), {96, 0, 16, 80, 96}, {104, 0, 10, 110, 100}},
            {KM(KX_M, KX_BP, 0, KX_DE), {96, 0, 70, 80, 92}, {104, 0, 90, 110, 96}},
            {KM(KX_S, KX_LP, 1, KX_LO), {34, 20, 84, 4, 10}, {46, 10, 90, 0, 30}},
            {KM(KX_B, KX_HP, 0, KX_DE), {72, 0, 40, 0, 30}, {79, 0, 60, 0, 24}},
            {KM(KX_B, KX_LP, 0, KX_SN), {68, 8, 96, 0, 34}, {75, 6, 104, 0, 20}},
        },
        {KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_BP, KX_DE), KB(KX_S, KX_LP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_B, KX_LP, KX_DE), KB(KX_B, KX_LP, KX_DE), KB(KX_B, KX_LP, KX_SN)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {40, 64, 64, 40, 44, 50, 64, 64},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 6, 6, 0, 0, 0},
        {0, -3, 4, 6, 6, -6, -8, 8},
        {12, 34, 40, 10, 24, 30, 36, 44},
        {0, 8, 10, 0, 10, 6, 16, 20},
    },
    {   /* BONEYARD: dry and skeletal: clicks, rattles, wood, a few bits gone */
        {
            {KM(KX_S, KX_HP, 1, KX_DE), {14, 80, 50, 0, 40}, {60, 100, 10, 80, 110}},
            {KM(KX_F, KX_HP, 1, KX_DE), {52, 40, 34, 60, 90}, {70, 30, 20, 110, 120}},
            {KM(KX_S, KX_BP, 1, KX_DE), {62, 0, 30, 127, 90}, {62, 0, 24, 127, 110}},
            {KM(KX_M, KX_HP, 1, KX_DE), {110, 0, 8, 60, 120}, {118, 0, 6, 100, 127}},
            {KM(KX_M, KX_HP, 1, KX_DE), {110, 0, 40, 60, 116}, {118, 0, 48, 100, 124}},
            {KM(KX_B, KX_LP, 1, KX_DE), {40, 30, 36, 10, 20}, {52, 20, 24, 0, 40}},
            {KM(KX_B, KX_HP, 1, KX_DE), {74, 10, 10, 0, 60}, {88, 0, 6, 0, 80}},
            {KM(KX_M, KX_BP, 1, KX_NZ), {70, 20, 30, 30, 70}, {84, 30, 20, 50, 90}},
        },
        {KB(KX_S, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_S, KX_LP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_NZ)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {50, 64, 64, 40, 40, 56, 64, 64},
        {1, 0, 0, 0, 0, 0, 0, 0},
        {2, 3, 2, 4, 4, 0, 1, 3},
        {0, 0, 0, 10, 10, 0, 0, 8},
        {0, -2, 3, 7, 7, -6, -7, 6},
        {2, 6, 8, 0, 4, 4, 6, 8},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    {   /* RESONANT: short strikes and bursts made to excite the waveguides (REVERB TUBE / STRING), sent deep */
        {
            {KM(KX_S, KX_LP, 1, KX_DE), {10, 60, 60, 0, 14}, {30, 0, 8, 127, 40}},
            {KM(KX_S, KX_HP, 1, KX_DE), {46, 20, 20, 30, 40}, {50, 0, 14, 127, 90}},
            {KM(KX_S, KX_BP, 0, KX_DE), {60, 0, 22, 127, 70}, {60, 0, 16, 127, 100}},
            {KM(KX_M, KX_HP, 1, KX_DE), {104, 0, 6, 100, 120}, {112, 0, 4, 127, 127}},
            {KM(KX_M, KX_HP, 1, KX_DE), {104, 0, 30, 100, 116}, {112, 0, 36, 127, 124}},
            {KM(KX_S, KX_LP, 1, KX_DE), {38, 40, 30, 20, 20}, {38, 0, 10, 127, 50}},
            {KM(KX_S, KX_HP, 1, KX_DE), {70, 40, 6, 0, 30}, {90, 0, 4, 127, 100}},
            {KM(KX_B, KX_BP, 1, KX_DE), {64, 0, 10, 40, 60}, {76, 0, 8, 127, 80}},
        },
        {KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_BP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_M, KX_BP, KX_DE)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {50, 64, 64, 50, 50, 56, 64, 64},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, -3, 3, 6, 6, -6, -8, 8},
        {24, 44, 50, 30, 40, 54, 60, 63},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    {   /* BOOM ROOM: the 808 way: long subby kicks and toms, soft tops, the cowbell */
        {
            {KM(KX_S, KX_LP, 1, KX_LO), {3, 44, 104, 0, 8}, {6, 70, 112, 4, 60}},
            {KM(KX_S, KX_BP, 0, KX_DE), {36, 18, 48, 80, 60}, {44, 8, 60, 114, 50}},
            {KM(KX_S, KX_BP, 0, KX_DE), {56, 0, 52, 127, 70}, {50, 0, 64, 127, 60}},
            {KM(KX_M, KX_HP, 0, KX_DE), {92, 0, 14, 96, 92}, {100, 0, 8, 112, 100}},
            {KM(KX_M, KX_HP, 0, KX_DE), {92, 0, 62, 96, 88}, {100, 0, 74, 112, 96}},
            {KM(KX_S, KX_LP, 1, KX_LO), {22, 30, 86, 4, 14}, {30, 46, 94, 10, 40}},
            {KM(KX_B, KX_HP, 1, KX_DE), {65, 10, 14, 16, 38}, {72, 24, 20, 30, 52}},
            {KM(KX_M, KX_BP, 1, KX_DE), {62, 0, 58, 34, 44}, {58, 0, 66, 10, 36}},
        },
        {KB(KX_S, KX_LP, KX_LO), KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_BP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_S, KX_LP, KX_LO), KB(KX_B, KX_HP, KX_DE), KB(KX_F, KX_BP, KX_DE)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {40, 64, 64, 44, 44, 48, 64, 64},
        {1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 6, 6, 0, 0, 8},
        {0, -2, 3, 5, 5, -6, -4, 7},
        {2, 14, 22, 2, 8, 12, 14, 18},
        {0, 0, 6, 0, 0, 0, 0, 10},
    },
    {   /* GLITCH: broken machines: random pitch, saws, bits, echoes */
        {
            {KM(KX_S, KX_LP, 1, KX_NZ), {10, 60, 60, 0, 30}, {24, 90, 30, 20, 70}},
            {KM(KX_F, KX_HP, 0, KX_NZ), {48, 60, 40, 80, 100}, {60, 40, 30, 0, 100}},
            {KM(KX_S, KX_BP, 0, KX_DE), {60, 0, 40, 127, 90}, {70, 80, 30, 60, 110}},
            {KM(KX_M, KX_HP, 0, KX_NZ), {104, 30, 10, 80, 124}, {100, 0, 8, 0, 110}},
            {KM(KX_M, KX_HP, 0, KX_NZ), {104, 30, 50, 80, 120}, {100, 40, 60, 0, 100}},
            {KM(KX_S, KX_LP, 1, KX_SN), {34, 70, 56, 0, 40}, {40, 100, 40, 0, 90}},
            {KM(KX_F, KX_HP, 1, KX_NZ), {80, 50, 8, 20, 100}, {96, 80, 6, 0, 90}},
            {KM(KX_B, KX_BP, 1, KX_NZ), {66, 40, 40, 10, 60}, {72, 60, 30, 0, 70}},
        },
        {KB(KX_F, KX_LP, KX_NZ), KB(KX_S, KX_HP, KX_SN), KB(KX_F, KX_HP, KX_NZ), KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_SN), KB(KX_F, KX_LP, KX_SN), KB(KX_S, KX_HP, KX_NZ), KB(KX_B, KX_BP, KX_SN)},
        {0, 2, 0, 2, 2, 0, 2, 2},
        {50, 64, 60, 50, 50, 56, 60, 64},
        {2, 0, 0, 0, 0, 2, 0, 0},
        {2, 4, 3, 5, 5, 2, 6, 4},
        {0, 0, 0, 12, 12, 0, 0, 10},
        {0, -4, 4, 8, 8, -7, -8, 8},
        {4, 10, 12, 2, 6, 8, 4, 14},
        {0, 16, 12, 0, 14, 20, 10, 22},
    },
    {   /* MARCH: martial: a felt bass drum, tight snare wires, a floor tom, rimshots, a crash */
        {
            {KM(KX_S, KX_LP, 1, KX_DE), {8, 60, 82, 10, 10}, {10, 40, 96, 60, 30}},
            {KM(KX_F, KX_HP, 1, KX_DE), {46, 24, 44, 70, 80}, {48, 10, 58, 124, 112}},
            {KM(KX_S, KX_BP, 0, KX_DE), {58, 0, 40, 127, 96}, {58, 0, 30, 127, 110}},
            {KM(KX_M, KX_HP, 0, KX_DE), {98, 0, 20, 96, 110}, {106, 0, 14, 112, 118}},
            {KM(KX_M, KX_HP, 0, KX_DE), {96, 0, 96, 110, 104}, {104, 0, 104, 120, 112}},
            {KM(KX_S, KX_LP, 1, KX_DE), {20, 30, 88, 10, 20}, {26, 20, 96, 50, 40}},
            {KM(KX_B, KX_HP, 1, KX_DE), {64, 20, 10, 30, 70}, {70, 30, 6, 60, 90}},
            {KM(KX_M, KX_BP, 0, KX_DE), {70, 0, 84, 40, 60}, {60, 0, 92, 20, 40}},
        },
        {KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_M, KX_HP, KX_DE), KB(KX_F, KX_LP, KX_DE), KB(KX_S, KX_HP, KX_DE), KB(KX_B, KX_BP, KX_DE)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {46, 72, 64, 44, 44, 48, 60, 64},
        {0, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 9, 11, 0, 0, 11},
        {0, -2, 2, 5, 6, -6, -4, 7},
        {14, 18, 20, 4, 20, 22, 14, 26},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    {   /* LOCUST: electro insects: chirps, lasers, buzzing hats, everything echoing */
        {
            {KM(KX_F, KX_LP, 1, KX_DE), {12, 100, 56, 0, 50}, {40, 127, 20, 0, 80}},
            {KM(KX_S, KX_HP, 0, KX_SN), {56, 70, 40, 60, 60}, {80, 100, 24, 30, 90}},
            {KM(KX_F, KX_BP, 0, KX_DE), {70, 50, 30, 100, 100}, {86, 90, 20, 60, 110}},
            {KM(KX_M, KX_HP, 0, KX_DE), {110, 0, 10, 60, 124}, {116, 0, 6, 0, 127}},
            {KM(KX_M, KX_HP, 0, KX_SN), {110, 20, 56, 60, 120}, {116, 30, 70, 0, 120}},
            {KM(KX_S, KX_LP, 1, KX_SN), {40, 110, 50, 0, 30}, {56, 127, 36, 0, 60}},
            {KM(KX_F, KX_HP, 1, KX_DE), {90, 90, 8, 0, 100}, {100, 120, 6, 0, 120}},
            {KM(KX_B, KX_BP, 0, KX_SN), {80, 30, 60, 0, 80}, {90, 40, 50, 0, 100}},
        },
        {KB(KX_S, KX_LP, KX_SN), KB(KX_F, KX_HP, KX_SN), KB(KX_M, KX_HP, KX_NZ), KB(KX_S, KX_HP, KX_DE), KB(KX_S, KX_HP, KX_SN), KB(KX_F, KX_LP, KX_SN), KB(KX_M, KX_HP, KX_DE), KB(KX_M, KX_BP, KX_SN)},
        {0, 0, 0, 2, 2, 0, 0, 0},
        {50, 64, 60, 50, 50, 56, 60, 64},
        {2, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 14, 14, 0, 0, 12},
        {0, -4, 5, 9, 9, -8, -9, 9},
        {4, 12, 10, 2, 6, 8, 4, 18},
        {4, 18, 20, 0, 16, 24, 12, 26},
    },
    {   /* DUST: lo-fi: soft, dull, a few bits gone everywhere */
        {
            {KM(KX_S, KX_LP, 1, KX_DE), {11, 70, 60, 10, 0}, {14, 60, 50, 40, 20}},
            {KM(KX_F, KX_BP, 1, KX_DE), {44, 30, 36, 90, 60}, {48, 20, 44, 120, 44}},
            {KM(KX_S, KX_BP, 0, KX_DE), {60, 0, 36, 127, 56}, {56, 0, 46, 127, 48}},
            {KM(KX_M, KX_BP, 0, KX_DE), {100, 0, 12, 96, 84}, {108, 0, 6, 112, 90}},
            {KM(KX_M, KX_BP, 0, KX_DE), {100, 0, 48, 96, 80}, {108, 0, 60, 112, 86}},
            {KM(KX_S, KX_LP, 1, KX_DE), {32, 40, 52, 20, 10}, {38, 30, 60, 40, 20}},
            {KM(KX_B, KX_HP, 1, KX_DE), {69, 10, 8, 16, 30}, {76, 24, 14, 30, 44}},
            {KM(KX_M, KX_BP, 1, KX_DE), {66, 0, 32, 34, 30}, {70, 0, 42, 46, 42}},
        },
        {KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_LP, KX_DE), KB(KX_S, KX_LP, KX_DE), KB(KX_M, KX_BP, KX_DE), KB(KX_M, KX_BP, KX_DE), KB(KX_B, KX_LP, KX_DE), KB(KX_B, KX_HP, KX_DE), KB(KX_M, KX_BP, KX_DE)},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {48, 64, 64, 44, 44, 50, 64, 64},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {2, 3, 3, 4, 4, 2, 4, 3},
        {0, 0, 0, 9, 9, 0, 0, 9},
        {0, -2, 3, 5, 5, -6, -4, 7},
        {6, 14, 18, 4, 10, 12, 10, 16},
        {0, 0, 0, 0, 0, 0, 0, 8},
    },
};
#undef KM
#undef KB
#define DX_NKIT ((uint32_t)(sizeof DX_KITS / sizeof DX_KITS[0]))
/* a stored kit as the voice takes it: values 0..127, the mode's fields in range (wave 0..3, filter 0..2, snap) */
static int dx_kit_ok(const dx_lane_t *k)
{
    uint32_t l, i;
    for (l = 0; l < 8u; l++) {
        if (((k[l].mode >> 2) & 3u) > DXF_HP)          /* (JIANT 0.4: bits 5..7 the pitch modulation, DRIVE) */
            return 0;
        for (i = 0; i < DXP_N; i++)
            if (k[l].a[i] > 127u || k[l].b[i] > 127u)
                return 0;
    }
    return 1;
}
