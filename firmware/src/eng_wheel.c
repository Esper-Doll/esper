/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* WHEEL: a tonewheel-style additive organ. Felucca's own design.
 *
 * Partials: nine sines per voice at the classic drawbar footages, 16' 5 1/3' 8' 4' 2 2/3' 2'
 * 1 3/5' 1 1/3' 1' (0.5, 1.5, 1, 2, 3, 4, 5, 6, 8 times the note), each with a level 0..8
 * (about 3 dB a step). One shared sine table (plain lookup), one free-running integer phase
 * per partial: a note starts wherever its wheels are, as on the real generators. A partial
 * above ~6 kHz folds back an octave (as the top of a tonewheel set does), so nothing aliases.
 * Partials at level 0 are skipped (their phase still runs).
 *
 * Registration: 8 knobs cannot hold 9 drawbars, so REG picks one of 16 drawbar settings
 * (DRW_REG: our list of common registrations) and SUB / BODY / TOP add -8..+8 to its sub
 * bars (16', 5 1/3'), its body (8', 4') and its upper bars (2 2/3' .. 1'). The louder the
 * registration, the less each bar gets (a soft normalisation: full bars are louder than one
 * bar, but they do not stack up to clipping).
 *
 * PERC: a decaying partial on the 2nd (4') or 3rd (2 2/3') harmonic, normal or soft, fast
 * or slow. Single trigger: it only strikes on a note that starts while no other key of the
 * part is held (legato playing gets none). With PERC on the 1' bar is silent and, at normal
 * level, the bars drop by ~3 dB, as on the real circuit.
 * CLICK: a short burst of high-passed noise at the key contact (half as loud at the release).
 * DRIVE: a per-voice soft overdrive (tanh); for chord growl add the track's DIST.
 * ROTR: a cheap rotary speaker effect: two rotors (a low one and a high one, split by partial
 * frequency at ~800 Hz) that spin SLOW or FAST and ramp between the speeds (the high rotor in
 * ~1 s, the low one in ~4 s); each gives its partials an amplitude and a pitch (Doppler)
 * modulation whose depth follows its speed. All of it is folded into the per-block partial
 * gains and increments: no delay line, no per-sample cost. OFF fades it out and stops them.
 *
 * Envelope: an organ gate (the presets set A 0, S 127, a short R); the track ADSR still applies.
 * Cost: per sample and partial one table lookup and a multiply-add (a gain ramp only for the
 * partials whose gain moved: percussion, rotary, knobs); the bar levels, the rotor and the
 * percussion run once per block. State: the per-track rotor and bar gains (drw_trk) live here, the per-voice
 * phases / gains (drw_vc) in the part's engine memory (engines.c eng_mem); voice_t is unused. */
/* PIPE (ESPER, 2026-12-01): REG past the sixteen drawbar settings picks a pipe registration, and the organ is a pipe
 * organ: the ranks tuned apart a little (the beating of real pipes), each rank speaking in its own time (the low pipes
 * slower), CHIFF (CLICK's knob: a breath of band-passed noise at the octave as a flue pipe speaks), WIND (PERC's: the
 * wind sags as more pipes draw on it, the pitch with it, and wavers a little) and TREM (ROTR's: a tremulant, the
 * wind's pulse, no rotors). The drawbar settings play as ever. */
#ifndef DRW_PIPE
#define DRW_PIPE BOARD_SMK37
#endif
#define DRW_NWHL 16u             /* the drawbar settings; then the pipe registrations */
#define DRW_NREG (DRW_PIPE ? 24u : 16u)
#define DRW_NP 9                 /* partials */
#define DRW_FOLD 584366000u      /* ~6 kHz as a phase increment: partials above fold down an octave */
#define DRW_XOVER 77915000u      /* ~800 Hz: below the low rotor, above the high rotor */

/* drawbar level 0..8 -> Q15, 3 dB a step */
static const uint16_t DRW_LV[9] = {0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767};

/* the 16 registrations, one digit per bar: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char *const N_DRW_REG[] = {"FLUTE", "MELLO", "HOLLW", "SMOOT", "3BAR", "BLUES", "GOSPL", "ROCK",
                                        "TOPS", "CLARI", "REED", "STRNG", "CHAPL", "BRITE", "BASS", "FULL",
                                        "HYMN", "GREAT", "WOODS", "REEDS", "HUMAN", "DEEP", "BLAZE", "TUTTI"};
static const char DRW_REG[24][DRW_NP + 1] = {
    "008000000", /* FLUTE  one soft flute */
    "008400000", /* MELLO  flute and octave */
    "800800000", /* HOLLW  sub and octave, hollow */
    "838000000", /* SMOOT  smooth comping */
    "888000000", /* 3BAR   the first three bars out */
    "888800000", /* BLUES  three bars and the octave */
    "888600006", /* GOSPL  body with a little shimmer */
    "888000888", /* ROCK   body and the top three */
    "800000888", /* TOPS   sub and the top only */
    "008080800", /* CLARI  odd harmonics, reedy-hollow */
    "008765432", /* REED   a falling slope, brassy */
    "006876540", /* STRNG  bright and thin */
    "004432000", /* CHAPL  soft, churchy */
    "008888000", /* BRITE  even bars, bright */
    "858000000", /* BASS   for the left hand */
    "888888888", /* FULL   everything */
    /* PIPE (DRW_PIPE): the same footages as ranks of pipes */
    "006500000", /* HYMN   soft principals 8' 4' */
    "008605000", /* GREAT  the principal chorus 8' 4' 2' */
    "008040200", /* WOODS  a stopped flute: the odd partials */
    "008776543", /* REEDS  a trumpet's falling slope */
    "005060403", /* HUMAN  vox humana, nasal and odd */
    "806500000", /* DEEP   the pedal's 16' bourdon */
    "668767565", /* BLAZE  the plenum, mixture drawn */
    "888888888", /* TUTTI  every stop */
};
static int drw_pipe(const int16_t *p) { return DRW_PIPE && (uint32_t)p[P_E0] >= DRW_NWHL; }
/* PIPE: each rank's tuning, Q16 of the increment (about -1.3 .. +1.2 cents), and how soon it speaks (a shift: the
 * attack's tau in blocks of CTL, 2^n: 16' ~47 ms .. 1' ~6 ms) */
static const int8_t DRW_DT[DRW_NP] = {31, -18, 0, 22, -27, 14, -35, 26, -12};
static const uint8_t DRW_SPK[DRW_NP] = {6, 6, 5, 5, 4, 4, 4, 3, 3};
static const param_desc_t DRW_D_WIND = {"WIND", F_INT, 0, 6, 0, 0, 0};
static const param_desc_t DRW_D_CHIFF = {"CHIFF", F_PCT, 0, 127, 40, 0, 0};
static const char *const N_DRW_PERC[] = {"OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"};
static const char *const N_DRW_ROTR[] = {"OFF", "SLOW", "FAST"};
static const param_desc_t DRW_D_TREM = {"TREM", F_ENUM, 0, 2, 0, N_DRW_ROTR, 0};

/* partial frequency / note frequency, as a shift-and-add of the note's increment; FOLD_LIM:
 * the note increment above which the partial would pass DRW_FOLD */
static const uint32_t DRW_FOLD_LIM[DRW_NP] = {
    DRW_FOLD * 2u, DRW_FOLD / 3u * 2u, DRW_FOLD, DRW_FOLD / 2u, DRW_FOLD / 3u, DRW_FOLD / 4u, DRW_FOLD / 5u,
    DRW_FOLD / 6u, DRW_FOLD / 8u,
};
static inline uint32_t drw_ratio(uint32_t k, uint32_t x)
{
    switch (k) {
    case 0: return x >> 1;
    case 1: return x + (x >> 1);
    case 2: return x;
    case 3: return x << 1;
    case 4: return x * 3u;
    case 5: return x << 2;
    case 6: return x * 5u;
    case 7: return x * 6u;
    default: return x << 3;
    }
}

/* rotor speeds as phase increments per block (CTL samples): Hz * CTL / FS * 2^32 */
#define DRW_HZ(h) ((int32_t)((h) * 3116457.0))
static const int32_t DRW_ROT_SPD[2][3] = {
    {0, DRW_HZ(0.8), DRW_HZ(6.7)},   /* high rotor: OFF (stops), SLOW, FAST */
    {0, DRW_HZ(0.7), DRW_HZ(5.8)},   /* low rotor */
};

typedef struct {                 /* per part, once per block (wheel_block) */
    int32_t g[DRW_NP];           /* bar gains, Q15, normalised */
    int32_t pk, plev;            /* percussion: partial (DRW_NP = off), level Q15 */
    uint32_t pdec;               /* its decay per block, Q16 */
    int32_t clk;                 /* click level Q15 */
    int32_t dg, dcomp;           /* drive gain, Q8; output compensation, Q8 (0 = no drive) */
    uint32_t rph[2];             /* rotor phases (0 high, 1 low) */
    int32_t rsp[2];              /* rotor speeds (phase increment per block) */
    int32_t rwet;                /* rotary amount, Q15 (ramps on / off) */
    int32_t am[2];               /* this block's amplitude, Q15, per rotor */
    int32_t fm[2];               /* this block's pitch offset, Q16 of the increment, per rotor */
    int32_t wsag, wfm;           /* PIPE: the wind's sag, its pitch (Q16 of the increment, both) */
    uint32_t wph;                /* .. its waver's phase */
    uint8_t pipe;                /* PIPE registration */
} drw_trk_t;

typedef struct {                 /* per voice */
    uint32_t ph[DRW_NP];
    int32_t gp[DRW_NP];          /* each partial's gain at the end of the last block (the ramp start) */
    int32_t perc;                /* percussion envelope, Q15 */
    int32_t clk;                 /* click envelope, Q15 */
    int32_t nz, hp;              /* click noise state, its high-pass state */
    uint8_t gate, init;
    uint16_t sp[DRW_NP];         /* PIPE: each rank speaking, Q15 */
    int32_t clp, cbp;            /* PIPE: the chiff's filter (low, band) */
} drw_vc_t;

static drw_trk_t drw_t[NPART];
/* the voices' state: the part's engine memory (engines.c eng_mem; 2026-12-01, ~5.5 KB of RAM back): zeroed when the
 * part turns to WHEEL, and a voice found at zero starts its wheels anew (init) */
typedef drw_vc_t drw_part_v[NVOICE];
ENG_MEM_FITS("WHEEL", sizeof(drw_part_v));
static drw_vc_t *drw_vc(const track_t *t, uint32_t vi) { return &(*(drw_part_v *)ENG_MEM((uint32_t)(t - trk) % NPART))[vi % NVOICE]; }

static uint32_t drw_part(const track_t *t) { return (uint32_t)(t - trk) % NPART; }

/* the bar level 0..8 of partial k: the registration plus SUB / BODY / TOP */
static int32_t drw_level(const int16_t *p, uint32_t k)
{
    int32_t d = DRW_REG[(uint32_t)p[P_E0] % DRW_NREG][k] - '0';
    d += k < 2u ? p[P_E1] : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}

/* once per block, before the voices: bar gains, percussion, click, drive, the rotors */
static void wheel_block(track_t *t)
{
    drw_trk_t *T = &drw_t[drw_part(t)];
    const int16_t *p = t->p;
    uint32_t k, pipe = (uint32_t)drw_pipe(p), perc = pipe ? 0u : (uint32_t)p[P_E4] % 7u, rot = (uint32_t)p[P_E7] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = perc && k == DRW_NP - 1u ? 0 : DRW_LV[drw_level(p, k)];   /* PERC on: the 1' bar is off */
        s += lv[k];
    }
    /* sum of the gains = 2.4 s / (s + 1.5) (s in units of a full bar): one bar 0.96, three 1.6,
     * all nine 2.06 */
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;                   /* normal percussion: the bars -3 dB */
    for (k = 0; k < DRW_NP; k++)
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;   /* 2ND: 4', 3RD: 2 2/3' */
    T->plev = perc == 3u || perc == 4u ? 12000 : 24000;
    T->pdec = perc >= 5u ? 65457u : 65219u;             /* tau 0.6 s / 0.15 s */
    T->clk = p[P_E5] * 180;
    if (p[P_E6]) {                                      /* y = 6 / (2 + g) tanh(g x / 2) */
        T->dg = 256 + p[P_E6] * 6;                      /* 1 .. 4 */
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    } else {
        T->dg = 0;
    }
    T->pipe = (uint8_t)pipe;
    if (pipe) {                                         /* PIPE: the wind and the tremulant, no rotors */
        static const int32_t TREM[3] = {0, DRW_HZ(4.6), DRW_HZ(6.8)};
        uint32_t held = 0, w = (uint32_t)clamp(p[P_E4], 0, 6);
        int32_t c, tgt;
        for (k = 0; k < NVOICE; k++)
            held += t->v[k].active && t->v[k].gate && t->v[k].stage != 4u;
        tgt = -(int32_t)(held > 1u ? held - 1u : 0u) * (int32_t)w * 20;   /* ~0.5 cent a pipe more, a step of WIND */
        if (tgt < -(int32_t)w * 100)
            tgt = -(int32_t)w * 100;      /* (at most ~2.6 cents a step: WIND 6 ~16) */
        T->wsag += (tgt - T->wsag) >> 6;                /* (~50 ms) */
        T->wph += (uint32_t)DRW_HZ(0.37);
        T->wfm = T->wsag + ((sine_i(T->wph) + (sine_i(T->wph * 3u) >> 1)) * (int32_t)w * 9 >> 15);
        T->rsp[0] += (TREM[rot] - T->rsp[0]) >> 6;
        T->rph[0] += (uint32_t)T->rsp[0];
        c = sine_i(T->rph[0] + 0x40000000u);
        T->rwet += ((rot ? 32767 : 0) - T->rwet) >> 5;
        T->am[0] = T->am[1] = 32767 - mulq15(T->rwet, mulq15(6500, (32767 - c) >> 1));   /* the pulse: ~-3.5 dB */
        T->fm[0] = T->fm[1] = mulq15(T->rwet, (sine_i(T->rph[0]) * 14) >> 15);        /* .. and ~0.4 cent */
        return;
    }
    T->wfm = 0;
    /* rotors: each speed eases to its target (high rotor tau ~0.37 s, low ~1.5 s) */
    for (k = 0; k < 2u; k++) {
        int32_t sp, c, sn, dep;
        T->rsp[k] += (DRW_ROT_SPD[k][rot] - T->rsp[k]) >> (k ? 11 : 9);
        sp = T->rsp[k];
        T->rph[k] += (uint32_t)sp;
        sn = sine_i(T->rph[k]);
        c = sine_i(T->rph[k] + 0x40000000u);
        dep = k ? 7000 : 13000;                         /* AM depth: low rotor 21 %, high 40 % */
        T->am[k] = 32767 - mulq15(dep, (32767 - c) >> 1);
        T->fm[k] = (sn * (sp >> (k ? 17 : 16))) >> 15;  /* Doppler: +-0.5 % fast (high), +-0.2 % (low) */
    }
    T->rwet += ((rot ? 32767 : 0) - T->rwet) >> 5;      /* ~25 ms in or out */
    for (k = 0; k < 2u; k++) {
        T->am[k] = 32767 - mulq15(T->rwet, 32767 - T->am[k]);
        T->fm[k] = mulq15(T->fm[k], T->rwet);
    }
}

static void wheel_note_on(track_t *t, voice_t *v)
{
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0;
    drw_vc_t *V = drw_vc(t, vi);
    for (k = 0; k < NVOICE; k++)                        /* single trigger: another key of the part held? */
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1;
    if (!V->init) {                                     /* the wheels: spread start phases, then free running */
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    V->perc = held ? 0 : 32767;
    V->clk = 32767;
    V->hp = 0;
    V->gate = 1;
    if (drw_pipe(t->p))                                 /* PIPE: the ranks speak from silence; the chiff anew */
        for (k = 0, V->clp = V->cbp = 0; k < DRW_NP; k++)
            V->sp[k] = 0;
}

static void wheel_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const drw_trk_t *T = &drw_t[drw_part(t)];
    drw_vc_t *V = drw_vc(t, (uint32_t)(v - t->v));
    int32_t acc[CTL], perc1, clk0, clk1;
    uint32_t i, k;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->g[k], g0 = V->gp[k], r;
        if ((int32_t)k == T->pk)
            g1 += mulq15(T->plev, perc1);
        while (x > DRW_FOLD_LIM[k])                     /* fold back above ~6 kHz */
            x >>= 1;
        inc = drw_ratio(k, x);
        r = inc < DRW_XOVER;                            /* 1: the low rotor */
        g1 = mulq15(g1, T->am[r]);
        if (T->pipe) {                                  /* PIPE: the rank's own tuning, the wind; it speaks */
            V->sp[k] = (uint16_t)(V->sp[k] + ((32767 - V->sp[k]) >> DRW_SPK[k]));
            g1 = mulq15(g1, V->sp[k]);
            inc += (uint32_t)((int32_t)(inc >> 16) * (T->fm[r] + T->wfm + DRW_DT[k]));
        } else
            inc += (uint32_t)((int32_t)(inc >> 16) * T->fm[r]);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (SINE[ph >> 22] * g1) >> 15;
            }
        } else {                                        /* gain ramp over the block (CTL = 32) */
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (SINE[ph >> 22] * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    V->perc = perc1;
    if (T->pipe) {                                      /* PIPE: the chiff, noise through a band-pass at the octave */
        int32_t c0 = mulq15(V->clk, T->clk);
        if (!v->gate)
            V->gate = 0;
        if (c0 > 16) {
            int32_t nst = V->nz, lp = V->clp, bp = V->cbp, c1, dc;
            int32_t f = (int32_t)(m->inc / 10430u);     /* 2 pi (2 f0) / FS, Q15 */
            if (f > 24000)
                f = 24000;
            V->clk = (V->clk * 31) >> 5;                /* tau ~25 ms */
            c1 = mulq15(V->clk, T->clk);
            dc = c1 - c0;
            c0 <<= 5;
            for (i = 0; i < n; i++) {
                int32_t z = (int32_t)(noise32(&nst) >> 17) - 16384, hi;
                lp += (f * bp) >> 15;
                hi = z - lp - ((12000 * bp) >> 15);  /* (Q ~2.7: a breath, not a whistle) */
                bp += (f * hi) >> 15;
                c0 += dc;
                acc[i] += (bp * (c0 >> 5)) >> 12;
            }
            V->nz = nst, V->clp = lp, V->cbp = bp;
        }
    } else {
    /* key click: high-passed noise, at the key contact and (half) at the release */
    if (V->gate && !v->gate) {
        V->gate = 0;
        V->clk = 16384;
    }
    clk0 = mulq15(V->clk, T->clk);
    if (clk0 > 16) {
        int32_t nst = V->nz, hp = V->hp, dc;
        V->clk = (V->clk * 3) >> 2;                     /* tau ~2.5 ms */
        clk1 = mulq15(V->clk, T->clk);
        dc = clk1 - clk0;
        clk0 <<= 5;
        for (i = 0; i < n; i++) {
            int32_t z = (int32_t)(noise32(&nst) >> 17) - 16384, y = z - hp;
            hp += y >> 3;
            clk0 += dc;
            acc[i] += (y * (clk0 >> 5)) >> 15;
        }
        V->nz = nst;
        V->hp = hp;
    }
    }
    if (T->dg) {                                        /* overdrive */
        int32_t dg = T->dg, dcomp = T->dcomp;
        for (i = 0; i < n; i++)
            acc[i] = (softclip((acc[i] * dg) >> 9) * dcomp) >> 8;
    }
    for (i = 0; i < n; i++)                             /* acc: Q15 with headroom to 4.0 */
        out[i] += voice_amp(acc[i] >> 1, m, i) << 1;
}

static const preset_t WHEEL_PRESETS[] = {
    /* name, {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono */
    {"FULL ORGAN", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"JAZZ PERC", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"GOSPEL", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"SOFT FLUTE", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"ROCK DRIVE", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
    /* GHOULBOX presets (tools/ghoulbox_presets.py) */
    {"CRYPT ORGAN", {12, 2, 0, -3, 0, 5, 15, 1}, {20, 64, 127, 70}, 0, 0, FX(0, 10, 0, 100), PAT(5)},
    {"CATHEDRAL", {15, 3, 0, -2, 0, 0, 10, 0}, {30, 64, 127, 90}, 0, 0, FX(0, 0, 0, 115), PAT(5)},
    {"HARMONIUM", {10, 0, 1, -4, 0, 10, 25, 1}, {15, 64, 127, 50}, 0, 0, FX(5, 20, 0, 85), PAT(6)},
    {"TOWER FLUTE", {0, 0, -3, -6, 0, 0, 30, 1}, {25, 64, 127, 60}, 0, 1, FX(0, 30, 20, 95), PAT(4)},
    /* GHOULBOX end */
#if BOARD_SMK37
    /* ESPER (2026-11-21): the groovebox's own, after the goth / industrial / ritual of the rest: darkwave basses and
     * leads, pads that move, bones and bells, the fold (P_ITYPE ..) and the LFO in them (XP) */
    {"VESPERS", {12, 2, 0, -3, 0, 5, 15, 1}, {40, 64, 127, 90}, 0, 0, FX(0, 40, 10, 110)},
    {"MALEFIC", {7, 0, 0, 0, 0, 70, 110, 2}, {0, 64, 127, 40}, 0, 0, FX(60, 0, 10, 40), XP(P_ITYPE, 40)},
    /* ESPER (2026-12-01): PIPE (REG 16..: DRW_PIPE), {REG, SUB, BODY, TOP, WIND, CHIFF, DRIVE, TREM} */
    {"BASILICA", {17, 0, 0, 0, 2, 50, 0, 0}, {10, 64, 127, 70}, 0, 0, FX(0, 0, 0, 120), PAT(5)},
    {"REQUIEM", {16, 2, 0, -2, 3, 30, 0, 1}, {40, 64, 127, 90}, 0, 0, FX(0, 0, 10, 115), PAT(5)},
    {"VOX HUMANA", {20, 0, 0, 0, 2, 20, 0, 1}, {20, 64, 127, 60}, 0, 0, FX(0, 0, 0, 100), PAT(6)},
    {"TOCCATA", {22, 0, 0, 0, 4, 70, 0, 0}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 15, 110), PAT(4)},
    {"WOOD FLUTE", {18, 0, 0, 0, 1, 90, 0, 0}, {0, 64, 127, 40}, 0, 1, FX(0, 10, 20, 90), PAT(4)},
    {"BOMBARDE", {19, 3, 0, 0, 5, 40, 40, 0}, {0, 64, 127, 50}, 0, 0, FX(25, 0, 0, 100), PAT(5)},
#endif
};

static const param_desc_t *wheel_desc(const track_t *t, uint32_t k)   /* PIPE: PERC CLICK ROTR are WIND CHIFF TREM */
{
    if (!drw_pipe(t->p))
        return 0;
    return k == 4u ? &DRW_D_WIND : k == 5u ? &DRW_D_CHIFF : k == 7u ? &DRW_D_TREM : 0;
}

static const engine_t ENG_WHEEL = {
    .name = "WHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, DRW_NREG - 1u, 4, N_DRW_REG, 0},
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = WHEEL_PRESETS,
    .npresets = NELEM(WHEEL_PRESETS),
    .note_on = wheel_note_on,
    .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_block,
    .desc = wheel_desc,
    .mem = sizeof(drw_part_v),
};
