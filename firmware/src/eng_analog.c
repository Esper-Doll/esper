/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ANALOG: two band-limited oscillators (saw / square / tri / sine / PWM),
 * noise, drive and a trapezoidal low-pass.
 * WAVE SYNC and SUB (#104, appended: WAVE 0..4 play as they always did) are two more oscillator pairs (analog_osc_x):
 *   SYNC  OSC 2 a saw hard-synced to OSC 1 (a saw): it restarts with OSC 1's every cycle, band-limited at the restart
 *         (polyBLEP scaled by the step the restart makes). DTN (shown SYNC) sets OSC 2 above OSC 1, 3/16 semitone a
 *         step (127: +23.8 semitones), and the SHP routings sweep it (ENV DEST / LFO DEST SHP, the matrix's SHP: 3/16
 *         semitone a step of shape, as PWM takes them for its width): the sync sweep. MIX between the two as for
 *         every pair (OSC 2 alone at 127)
 *   SUB   OSC 1 a saw, OSC 2 a square an octave below it (detuned by DTN in cents as before): MIX (shown SUB) is the
 *         sub oscillator's level */
static const char *const N_ANALOG_WAVE[] = {"SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB"};
enum { AW_SYNC = 5, AW_SUB = 6 };
static const param_desc_t ANALOG_SYNC = {"SYNC", F_INT, 0, 127, 10, 0, 0};   /* DTN's range and default */
static const param_desc_t ANALOG_SUB = {"SUB", F_PCT, 0, 127, 64, 0, 0};      /* MIX's */

static const param_desc_t *analog_desc(const track_t *t, uint32_t k)
{
    if (k == 1u && t->p[P_E0] == AW_SYNC)
        return &ANALOG_SYNC;
    if (k == 2u && t->p[P_E0] == AW_SUB)
        return &ANALOG_SUB;
    return 0;
}

#if BOARD_SMK37
/* ESPER (2026-11-22): TYPE LADDER (P_FTYPE): a transistor ladder, four one-pole low-passes in a row (24 dB an octave)
 * and the fourth fed back to the first, after Zavalishin's zero-delay feedback (the loop solved each sample: in tune,
 * stable up to self-oscillation, RES 100 % just over k = 4). The input to the ladder saturates (tanh: the transistors'),
 * DRV the harder: the warmth, a growl at high RES rather than a whistle; three quarters of the bass a ladder loses to
 * its resonance given back (in (1 + 3k / 4)), its output 1.5x (as loud as the SVF). Coefficients a block (Q14), the stages in Q12, the states held under the
 * products' range. State: s[0] s[1] s[4] s[5] (the SVF's s[0] s[1]) */
typedef struct { int32_t G, G2, G3, G4, G12, k, inv, comp, dg, dn; } ladder_t;
static void ladder_coef(ladder_t *c, int32_t cut, int32_t reso, int32_t drv)
{
    int32_t i, g;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = SVF_G[i];
    if (i < 127)
        g += ((SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    c->G = (int32_t)(((uint32_t)g << 14) / (uint32_t)(4096 + g));   /* g / (1 + g) */
    c->G2 = (c->G * c->G) >> 14, c->G3 = (c->G2 * c->G) >> 14, c->G4 = (c->G3 * c->G) >> 14;
    c->G12 = c->G >> 2;
    c->k = clamp(reso, 0, 127) * 16800 / 127;           /* (Q12: 0 .. 4.1) */
    c->inv = (int32_t)((1u << 26) / (uint32_t)(4096 + ((c->k * c->G4) >> 14)));   /* 1 / (1 + k G^4), Q14 */
    c->comp = 4096 + c->k * 3 / 4;
    c->dg = 4096 + drv * 96;                            /* DRV: 1 .. 4x into the tanh, the level kept */
    c->dn = (int32_t)((4096u << 12) / (uint32_t)c->dg);
}
static inline int32_t ladder_lp(const ladder_t *c, int32_t in, int32_t *st)
{
    int32_t b = 16384 - c->G, S, y, u, v, k;
    in = (in * c->comp) >> 12;
    S = ((c->G3 * ((b * st[0]) >> 14)) >> 14) + ((c->G2 * ((b * st[1]) >> 14)) >> 14) +
        ((c->G * ((b * st[2]) >> 14)) >> 14) + ((b * st[3]) >> 14);
    y = ((((c->G4 * in) >> 14) + S) >> 2) * c->inv >> 12;   /* the loop's output, solved */
    u = in - ((c->k * clamp(y, -120000, 120000)) >> 12);
    u = clamp(u, -130000, 130000);
    u = (softclip((u * c->dg) >> 12) * c->dn) >> 12;   /* (the input transistors) */
    for (k = 0; k < 4; k++) {
        v = ((u - st[k]) * c->G12) >> 12;
        y = v + st[k];
        st[k] = clamp(y + v, -100000, 100000);
        u = y;
    }
    return clamp(y * 3 / 2, -150000, 150000);   /* (and a little makeup: a ladder is quieter than the SVF) */
}
#endif

static void analog_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->ph[1] = v->ph[0] + 0x40000000u;
    v->s[0] = v->s[1] = 0;                            /* filter */
    v->s[4] = v->s[5] = 0;                            /* (ESPER: the ladder's other two) */
    if (!v->s[2])
        v->s[2] = 0x1234567 + (int32_t)v->age;        /* noise state */
    v->s[3] = 0;                                      /* SYNC: no restart pending */
}

/* WAVE SYNC / SUB: OSC 1 a saw, OSC 2 the synced saw / the sub square; then noise, drive and the filter as
 * analog_render. Its own function: analog_render's loop stays what it was */
static __attribute__((noinline)) void analog_render_x(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                      const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t sub = p[P_E0] == AW_SUB, i;
    int32_t det = p[P_E1], mix = p[P_E2], noise = p[P_E3];
    int32_t cut = (p[P_E4] << 8) + m->cutoff + (p[P_E7] * (v->pitch16 - 60 * 16) >> 4);
    tsvf_t flt;
    int32_t drive = 32768 + p[P_E6] * 512;
    int32_t m2 = mix * 258, m1 = 32767 - m2;
    int32_t nz = noise * 200, drv = p[P_E6];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1 = m->inc, inc2;
    int32_t ic1 = v->s[0], ic2 = v->s[1], nst = v->s[2];
    int32_t jl = v->s[3];                             /* SYNC: 1 + the step of a restart a sample ago (16 bits), 0 none */
#if BOARD_SMK37
    int32_t lad = p[P_FTYPE] == 1, ls[4] = {v->s[0], v->s[1], v->s[4], v->s[5]};
    ladder_t lc;
    if (lad)
        ladder_coef(&lc, cut, p[P_E5], drv);
#endif
    if (sub) {                                        /* an octave below OSC 1, DTN as OSC 2 always had it */
        inc2 = (det ? cents_inc(m->pitch16, det, 0) : inc1) >> 1;
    } else {                                          /* DTN and the shape above OSC 1, 3/16 semitone a step */
        inc2 = pitch_inc(clamp(m->pitch16 + det * 3 + (((m->shape - (64 << 8)) * 3) >> 8), 0, 2047));
        if (m->fine)
            inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
    }
    tsvf_coef(&flt, cut, p[P_E5]);
    for (i = 0; i < n; i++) {
        int32_t a = osc_saw(ph0, inc1), b, s;
        if (sub) {
            b = osc_pulse(ph1, inc2, 0x80000000u);
        } else {
            int32_t bl = blep(ph1, inc2);
            if (jl) {                                 /* just restarted: the step was jl - 1, not a whole cycle */
                bl = (bl * ((jl - 1) >> 1)) >> 15;
                jl = 0;
            }
            b = (int32_t)(ph1 >> 16) - 32768 - bl;
            if (ph0 > 0xFFFFFFFFu - inc1)             /* OSC 1 restarts it before the next sample: round that step */
                b -= (blep(ph0, inc1) * (int32_t)(ph1 >> 17)) >> 15;
        }
        ph0 += inc1;
        ph1 += inc2;
        if (!sub && ph0 < inc1) {                     /* OSC 1 wrapped: OSC 2 restarts at the same point */
            uint32_t f = ph0 / ((inc1 >> 16) | 1u);   /* the part of a sample since, 0..65535 */
            uint32_t at = ph1 - f * (inc2 >> 16);     /* OSC 2 at the wrap */
            jl = (int32_t)(at >> 16) + 1;
            ph1 = f * (inc2 >> 16);
        }
        s = mulq15(a, m1) + mulq15(b, m2);
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
#if BOARD_SMK37
        if (lad) {                                    /* (the LADDER: DRV inside it) */
            s = soft_knee(ladder_lp(&lc, s >> 1, ls), 16000) << 1;
            out[i] += voice_amp(s, m, i) << 1;
            continue;
        }
#endif
        if (drv)
            s = softclip(((s >> 2) * (drive >> 2)) >> 11);
        s = soft_knee(tsvf_lp(&flt, s >> 1, &ic1, &ic2), 16000) << 1;
        out[i] += voice_amp(s, m, i) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = nst;
    v->s[3] = jl;
#if BOARD_SMK37
    if (lad)
        v->s[0] = ls[0], v->s[1] = ls[1], v->s[4] = ls[2], v->s[5] = ls[3];
#endif
}

static void analog_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wave = (uint32_t)p[P_E0], i;
    if (wave >= AW_SYNC) {
        analog_render_x(t, v, out, n, m);
        return;
    }
    int32_t det = p[P_E1], mix = p[P_E2], noise = p[P_E3];
    int32_t cut = (p[P_E4] << 8) + m->cutoff + (p[P_E7] * (v->pitch16 - 60 * 16) >> 4);
    tsvf_t flt;
    int32_t drive = 32768 + p[P_E6] * 512;                       /* 1x .. 3x */
    uint32_t inc1 = m->inc;
    uint32_t inc2 = det ? cents_inc(m->pitch16, det, 0) : inc1;      /* DTN in cents */
    uint32_t pw = 0x80000000u + (uint32_t)((m->shape - (64 << 8)) << 15);
    int32_t m2 = mix * 258, m1 = 32767 - m2;                    /* osc mix Q15 */
    int32_t nz = noise * 200, drv = p[P_E6];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];                  /* state in locals: out[] may alias v->s[] */
    int32_t ic1 = v->s[0], ic2 = v->s[1], nst = v->s[2];
#if BOARD_SMK37
    int32_t lad = p[P_FTYPE] == 1, ls[4] = {v->s[0], v->s[1], v->s[4], v->s[5]};
    ladder_t lc;
    if (lad)
        ladder_coef(&lc, cut, p[P_E5], drv);
#endif
    tsvf_coef(&flt, cut, p[P_E5]);
    for (i = 0; i < n; i++) {
        int32_t a, b, s;
        switch (wave) {
        case 1:
            a = osc_pulse(ph0, inc1, 0x80000000u);
            b = osc_pulse(ph1, inc2, 0x80000000u);
            break;
        case 2:
            a = osc_tri(ph0);
            b = osc_tri(ph1);
            break;
        case 3:
            a = osc_sine(ph0);
            b = osc_sine(ph1);
            break;
        case 4:
            a = osc_pulse(ph0, inc1, pw);
            b = osc_pulse(ph1, inc2, pw);
            break;
        default:
            a = osc_saw(ph0, inc1);
            b = osc_saw(ph1, inc2);
            break;
        }
        ph0 += inc1;
        ph1 += inc2;
        s = mulq15(a, m1) + mulq15(b, m2);
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
#if BOARD_SMK37
        if (lad) {                                    /* (the LADDER: DRV inside it) */
            int32_t y = ladder_lp(&lc, s >> 1, ls), a = y < 0 ? -y : y;
            if (a > 16000)
                a = 16000 + (softclip((a - 16000) * 2) >> 1), y = y < 0 ? -a : a;
            out[i] += voice_amp(y << 1, m, i) << 1;
            continue;
        }
#endif
        if (drv)
            s = softclip(((s >> 2) * (drive >> 2)) >> 11);   /* pre-shifts: drive is up to 3x, no overflow */
        {   /* filter, linear up to half scale, then a soft knee (only resonance peaks saturate); soft_knee()
             * written out: the host compiler makes this loop 1 % slower with the call */
            int32_t y = tsvf_lp(&flt, s >> 1, &ic1, &ic2), a = y < 0 ? -y : y;
            if (a > 16000) {
                a = 16000 + (softclip((a - 16000) * 2) >> 1);
                y = y < 0 ? -a : a;
            }
            s = y << 1;
        }
        out[i] += voice_amp(s, m, i) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = nst;
#if BOARD_SMK37
    if (lad)
        v->s[0] = ls[0], v->s[1] = ls[1], v->s[4] = ls[2], v->s[5] = ls[3];
#endif
}

static const preset_t ANALOG_PRESETS[] = {
    {"SAW LEAD", {0, 12, 64, 0, 90, 30, 10, 64}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
    {"SOFT PAD", {0, 20, 64, 4, 60, 10, 0, 32}, {80, 90, 110, 95}, 10, 0, FX(0, 60, 20, 70), PAT(5)},
    {"SQR BASS", {1, 0, 0, 0, 50, 70, 40, 64}, {0, 60, 40, 30}, 30, 1, FX(5, 0, 10, 10), PAT(2)},
    {"PWM STR", {4, 8, 40, 0, 75, 20, 0, 48}, {60, 80, 110, 85}, 8, 0, FX(0, 50, 20, 60), PAT(5)},
    {"ACID", {0, 0, 0, 0, 50, 100, 25, 64}, {0, 55, 20, 30}, 48, 1, FX(20, 0, 45, 15), PAT(1)},
    {"SINE KEY", {3, 6, 50, 0, 127, 0, 0, 0}, {2, 80, 30, 70}, 0, 0, FX(0, 30, 25, 40), PAT(6)},
    {"RAVE", {4, 30, 64, 0, 85, 20, 30, 64}, {20, 80, 110, 60}, 10, 1, FX(30, 40, 30, 30), PAT(13)},
    {"SUB BASS", {3, 0, 0, 0, 40, 0, 20, 0}, {0, 60, 100, 20}, 0, 1, FX(0, 0, 0, 10), PAT(8)},
    {"PLUCK", {0, 8, 50, 0, 30, 40, 0, 64}, {0, 88, 0, 60}, 55, 0, FX(0, 20, 50, 30), PAT(3)},
    {"BRASS", {0, 10, 64, 0, 45, 20, 10, 64}, {35, 70, 90, 45}, 40, 0, FX(0, 20, 20, 40), PAT(6)},
    {"WIND", {0, 0, 0, 90, 30, 90, 0, 0}, {60, 90, 60, 80}, 50, 0, FX(0, 30, 30, 70), PAT(5)},
    {"STRINGS", {0, 25, 64, 0, 70, 10, 0, 32}, {70, 90, 115, 90}, 5, 0, FX(0, 60, 20, 70), PAT(5)},
    /* GHOULBOX presets (tools/ghoulbox_presets.py) */
    {"CRYPT PAD", {0, 14, 64, 6, 42, 8, 6, 40}, {95, 90, 120, 105}, 6, 0, FX(0, 60, 10, 100), PAT(5)},
    {"FROST STR", {4, 9, 50, 0, 58, 5, 0, 48}, {70, 90, 115, 95}, 4, 0, FX(0, 90, 10, 95), PAT(5)},
    {"WAR HORN", {0, 6, 64, 0, 30, 18, 12, 64}, {45, 80, 105, 70}, 40, 0, FX(5, 20, 15, 85), PAT(4)},
    {"DIRGE BASS", {1, 0, 0, 0, 34, 10, 20, 32}, {10, 80, 110, 60}, 15, 1, FX(10, 0, 0, 40), PAT(8)},
    /* GHOULBOX end */
#if BOARD_SMK37
    /* ESPER (2026-11-21): the groovebox's own, after the goth / industrial / ritual of the rest: darkwave basses and
     * leads, pads that move, bones and bells, the fold (P_ITYPE ..) and the LFO in them (XP) */
    {"COLDWAVE", {1, 0, 0, 0, 40, 60, 50, 64}, {0, 55, 30, 25}, 34, 1, FX(10, 0, 20, 10), PAT(4), XP(P_ITYPE, 55, P_ED_FX, 12, P_IC, 0, P_IMIX, 90)},
    {"NIGHTSHADE", {0, 14, 64, 0, 60, 30, 30, 64}, {10, 80, 100, 60}, 20, 1, FX(20, 20, 45, 50), XP(P_GLIDE, 30, P_LRATE, 70, P_LD_PIT, 3, P_LFADE, 60)},
    {"SIGIL", {4, 20, 64, 4, 50, 20, 10, 40}, {90, 90, 115, 100}, 6, 0, FX(0, 60, 25, 100), XP(P_ITYPE, 70, P_IC, 36, P_FRATE, 20, P_FDEPTH, 70, P_IMIX, 90)},
    {"GRAVE BASS", {3, 0, 0, 0, 30, 10, 60, 0}, {0, 70, 90, 30}, 10, 1, FX(30, 0, 0, 10), XP(P_ITYPE, 45, P_ED_FX, 10, P_IC, 0, P_IA, -18, P_IB, 20)},
    {"SERPENT", {0, 0, 0, 0, 40, 95, 40, 64}, {0, 50, 20, 30}, 50, 1, FX(20, 0, 40, 20), PAT(4), XP(P_ITYPE, 60, P_IC, 0, P_FRATE, 40, P_FDEPTH, 50, P_GLIDE, 20)},
    /* ESPER (2026-11-22): the LADDER's (TYPE: P_FTYPE 1), a ladder's warmth (appended: the numbers before stay) */
    {"VELVET BASS", {0, 8, 64, 0, 36, 45, 55, 40}, {0, 62, 60, 25}, 40, 1, FX(0, 0, 10, 15), PAT(8), XP(P_FTYPE, 1, P_GLIDE, 10)},
    {"AMBER LEAD", {0, 12, 64, 0, 55, 55, 40, 64}, {3, 70, 100, 45}, 25, 1, FX(0, 15, 40, 35), PAT(4), XP(P_FTYPE, 1, P_GLIDE, 25, P_LRATE, 60, P_LD_PIT, 2, P_LFADE, 70)},
    {"BRASS IDOL", {0, 10, 64, 0, 34, 25, 30, 64}, {30, 75, 95, 50}, 45, 0, FX(0, 20, 20, 45), PAT(6), XP(P_FTYPE, 1)},
    {"VESPER PAD", {4, 10, 50, 2, 45, 30, 20, 48}, {85, 90, 115, 100}, 15, 0, FX(0, 55, 15, 90), PAT(5), XP(P_FTYPE, 1, P_LRATE, 30, P_LD_FLT, 20)},
    {"WAX DRONE", {6, 0, 64, 0, 30, 70, 60, 30}, {40, 80, 120, 80}, 10, 1, FX(10, 0, 0, 60), PAT(8), XP(P_FTYPE, 1)},
    {"SQUELCH", {0, 0, 0, 0, 48, 100, 90, 64}, {0, 50, 40, 25}, 50, 1, FX(10, 0, 35, 15), PAT(1), XP(P_FTYPE, 1)},
    /* ESPER (2026-11-22): organs and keys through the LADDER (the organ engine has none), a ladder pluck */
    {"CHAPEL ORGAN", {1, 6, 64, 0, 70, 15, 20, 64}, {2, 60, 127, 30}, 0, 0, FX(0, 40, 0, 70), PAT(6), XP(P_FTYPE, 1, P_LRATE, 90, P_LD_AMP, 6)},
    {"FUNERAL ORGAN", {1, 3, 64, 0, 45, 25, 45, 48}, {50, 80, 120, 70}, 10, 0, FX(10, 30, 0, 100), PAT(5), XP(P_FTYPE, 1)},
    {"WAX PLUCK", {0, 8, 64, 0, 34, 50, 50, 64}, {0, 70, 25, 40}, 50, 0, FX(0, 10, 45, 35), PAT(3), XP(P_FTYPE, 1)},
    {"CANDLE KEYS", {2, 6, 64, 0, 50, 20, 15, 64}, {1, 75, 50, 45}, 25, 0, FX(0, 30, 15, 50), PAT(6), XP(P_FTYPE, 1)},
#endif
};

static const engine_t ENG_ANALOG = {
    .name = "ANALOG",
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 6, 0, N_ANALOG_WAVE, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 90, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"KTR", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = ANALOG_PRESETS,
    .npresets = NELEM(ANALOG_PRESETS),
    .note_on = analog_note_on,
    .render = analog_render,
    .desc = analog_desc,
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .keep = 0x33,                /* the filter (ESPER: the ladder's s[4] s[5] too) */
};
