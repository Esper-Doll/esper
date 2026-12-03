/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER CARNYX (2026-12-01): a lip-reed horn (GRAIN's place, engine 8: GRAIN plays no samples here; a GRAIN sound
 * a project or a user preset holds blows the horn). From the float prototype (ESPER session\blade-demo\carnyx\
 * carnyx.c), in fixed point.
 *
 * The classic lip-reed loop (as in Cook's STK Brass): the lips are a two-pole resonator near the note, driven by the
 * pressure across them; their opening (its output squared, saturated) lets the mouth's pressure into the bore; the
 * bore is a delay line twice the note's period whose return the bell low-passes and reflects (0.97). The resonator's
 * bandwidth is a fixed share of its pitch (Q 25) and its peak gain the same at every pitch (20), so it speaks alike
 * from the bass to the top; the loop then plays ~4.7 % sharp, so the lips and a keyed bore are tuned down by 0.955
 * (measured: in tune within ~15 cents, E1 .. D5).
 *   TUBE  KEYS: the bore follows the keys; a note: a fixed tube, the keys pick its natural harmonics (an alphorn)
 *   LIPS  the lips' tension off the note, in semitones   BLOW the breath   MOUTH a vowel over the horn (didgeridoo)
 *   BELL  the bell's brightness   AIR breath noise   GROWL the lips fluttering   RASP the carnyx's tongue rattling
 * A wind controller (a Casio DH-100, an EWI): a note begun within 3 s of a breath on its channel (channel or poly
 * aftertouch, CC2: mod.c t->at, t->br_ms) blows with it, live (BLOW its sensitivity), not with its velocity; the
 * keys alone, as ever.
 * Fixed point: signals Q15, the lips' state Q24; the lip resonator's coefficients Q28 with 64-bit products (its poles sit within 1e-4 of
 * the unit circle low down), their cosine / sine from series (the sine table's Q15 is too coarse there), once a block.
 * State: CX_POLY voices a part, each a bore of CX_DMAX int16 samples, in the part's engine memory (engines.c). */
#define CX_POLY 2u
#define CX_DMAX 3072                                     /* the bore: down to ~29 Hz (an octave up below) */
#define CX_TUNE 62587u                                   /* 0.955, Q16 */
#define CX_REFL 31785                                    /* 0.97, Q15 */
#ifndef CX_LIPQ
#define CX_LIPQ 25
#endif
#ifndef CX_LIPP
#define CX_LIPP 20
#endif
#ifndef CX_TONGUE
#define CX_TONGUE (8 << 20)                              /* the lips' start, Q24 (0.5) */
#endif
#ifndef CX_BWMIN
#define CX_BWMIN 8                                       /* the lips' least bandwidth, Hz (below ~E2 they speak) */
#endif
#define CX_GAIN 4

typedef struct {
    int16_t d[CX_DMAX];                                  /* the bore */
    uint16_t w;
    uint8_t init, br;                                    /* (br: this note blows with the breath controller) */
    uint32_t len;                                        /* its delay, Q16 samples */
    int32_t y1, y2;                                      /* the lips (Q24: low down a sample's input is ~1e-4) */
    int32_t bell, dcx, dcy;
    int32_t env;                                         /* the breath, Q15 */
    int32_t amp;                                         /* a breath controller's loudness, Q15 (keys: 1) */
    uint32_t vph, gph, rph;                              /* vibrato, growl, rasp phases */
    int32_t nz;                                          /* noise state */
    int32_t f1l, f1b, f2l, f2b;                          /* MOUTH's two formants (SVF: low, band) */
} cx_slot_t;
ENG_MEM_FITS("CARNYX", sizeof(cx_slot_t) * CX_POLY);

/* the CALL wheel (esper_gen.c eu_call) phrasing a part's breath: a LONG note swelled (0.7 -> 1 of the breath over
 * cx_swn samples), a RIP's accent (+0.3, gone in ~80 ms). Set at each step (esper_gen.c gd_step) */
static volatile uint8_t cx_wheel[NTRK];
static volatile int32_t cx_sw[NTRK], cx_swn[NTRK], cx_acc[NTRK];
static const char *const N_CX_TUBE[] = {
    "KEYS", "C1", "C#1", "D1", "D#1", "E1", "F1", "F#1", "G1", "G#1", "A1", "A#1", "B1",
    "C2", "C#2", "D2", "D#2", "E2", "F2", "F#2", "G2", "G#2", "A2", "A#2", "B2",
    "C3", "C#3", "D3", "D#3", "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3"};
#define CX_NTUBE 37u                                     /* KEYS, then MIDI 24 .. 59 */
/* 2^(k/12), Q16, k = -24 .. 24 (LIPS) */
static const uint32_t CX_SEMI[49] = {
    16384, 17358, 18390, 19484, 20643, 21870, 23170, 24548, 26008, 27554, 29193, 30929,
    32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858,
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715,
    131072, 138866, 147123, 155872, 165140, 174960, 185364, 196386, 208064, 220436, 233544, 247431,
    262144};

/* the loop's intonation (measured 2026-12-01, keys, BWMIN 8): it plays flat as the notes rise; cents up, at MIDI
 * 24 36 48 60 72 84 96, interpolated */
static const int8_t CX_CORR[7] = {0, 10, 15, 35, 58, 70, 70};
static uint32_t cx_tune(int32_t p16, int32_t growl)     /* 0.955 and the correction, Q16 (GROWL drags it flat, as its */
{                                                        /* square: ~5 cents at 25, ~70 at 90, measured) */
    int32_t x = clamp(p16 - 24 * 16, 0, 6 * 192 - 1), o = x / 192, c;
    c = CX_CORR[o] * 192 + (CX_CORR[o + 1] - CX_CORR[o]) * (x % 192) + growl * growl * 5 / 3;   /* cents x 192 */
    return (uint32_t)(((uint64_t)CX_TUNE * (uint32_t)(65536 + c * 38 / 192)) >> 16);   /* (1 + c 0.000578) */
}

static cx_slot_t *cx_slot_of(track_t *t, voice_t *v)
{
    uint32_t i;
    if (t < &trk[0] || t >= &trk[NPART])
        return 0;
    i = (uint32_t)(v - t->v);
    return i < CX_POLY ? (cx_slot_t *)ENG_MEM(t - trk) + i : 0;
}

static void cx_note_on(track_t *t, voice_t *v)
{
    cx_slot_t *S = cx_slot_of(t, v);
    uint32_t i;
    if (!S)
        return;
    if ((!v->env && !v->env_out) || !S->init) {          /* a fresh voice (not a slur): the bore at rest */
        for (i = 0; i < CX_DMAX; i++)
            S->d[i] = 0;
        S->w = 0, S->len = 0, S->bell = S->dcx = S->dcy = 0, S->env = 0;
        S->y1 = CX_TONGUE, S->y2 = 0;                    /* the tongue: the lips set going, the note speaks at once */
        S->f1l = S->f1b = S->f2l = S->f2b = 0, S->amp = 0;
        S->nz = (int32_t)(rng() | 1u);
        S->init = 1;
    }
    S->br = (uint8_t)(t->br_ms && (int32_t)(fm1_ms - t->br_ms) < 3000);   /* (signed: br_ms is fm1_ms | 1) */
}

/* cos / sin of w (radians, Q28; w < ~0.9), Q28: their series */
static int32_t cx_q28(int64_t a, int64_t b) { return (int32_t)((a * b) >> 28); }
static void cx_cossin(int32_t w, int32_t *c, int32_t *s)
{
    int32_t w2 = cx_q28(w, w), t;
    t = (1 << 28) - w2 / 2;                              /* 1 - w^2/2 + w^4/24 - w^6/720 + w^8/40320 */
    t += cx_q28(cx_q28(w2, w2), (1 << 28) / 24);
    t -= cx_q28(cx_q28(cx_q28(w2, w2), w2), (1 << 28) / 720);
    t += cx_q28(cx_q28(cx_q28(w2, w2), cx_q28(w2, w2)), (1 << 28) / 40320);
    *c = t;
    t = (1 << 28) - w2 / 6;                              /* w (1 - w^2/6 + w^4/120 - w^6/5040) */
    t += cx_q28(cx_q28(w2, w2), (1 << 28) / 120);
    t -= cx_q28(cx_q28(cx_q28(w2, w2), w2), (1 << 28) / 5040);
    *s = cx_q28(w, t);
}

static void cx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    cx_slot_t *S = cx_slot_of(t, v);
    uint32_t i, tube = (uint32_t)clamp(p[P_E0], 0, (int32_t)CX_NTUBE - 1), inc = m->inc, linc, tlen, rinc, tq;
    int32_t blow = p[P_E2], mouth = p[P_E3], bellk, air = p[P_E5], growl = p[P_E6], rasp = p[P_E7];
    int32_t tgt, e0, de, G, A1, A2, w, c, s, r, flap, f1, f2, x, a0, da;
    if (!S)
        return;
    if (n > CTL)
        n = CTL;
    if (!S->init)
        cx_note_on(t, v);
    /* the breath: ~15 ms in, ~60 ms out (once a block, a ramp over it) */
    /* the breath: the horn speaks only above a pressure, so a soft breath (or velocity) blows at least 0.45 of BLOW
     * (0.35 .. 1) and a breath controller's loudness is its own (amp); harder is brighter as well as louder */
    x = (S->br ? t->at : v->vel) * 258;                  /* 0 .. 1, Q15 */
    {   /* the CALL wheel's phrasing: a swell, an accent (the part's, once a block) */
        uint32_t pi = (uint32_t)(t - trk) % NTRK;
        if (cx_wheel[pi] && !S->br) {
            int32_t mul = 32767;
            if (cx_sw[pi] > 0 && cx_swn[pi] > 0) {
                mul = 22937 + (int32_t)(((int64_t)9830 * (cx_swn[pi] - cx_sw[pi])) / cx_swn[pi]);   /* 0.7 .. 1 */
                cx_sw[pi] -= (int32_t)n;
            }
            mul += cx_acc[pi];
            cx_acc[pi] = (cx_acc[pi] * 29) >> 5;          /* (~80 ms) */
            x = (int32_t)(((int64_t)x * mul) >> 15);
            if (x > 40000)
                x = 40000;
        }
    }
    tgt = v->gate && x ? (int32_t)(((int64_t)(14746 + ((x * 18022) >> 15)) * (11469 + blow * 167)) >> 15) : 0;
    a0 = S->amp;
    if (v->gate)
        S->amp += (int32_t)(((int64_t)((S->br ? x : 32767) - S->amp) * 2600) >> 15);   /* (~10 ms) */
    da = S->amp - a0;
    e0 = S->env;
    S->env += (int32_t)(((int64_t)(tgt - S->env) * (S->br ? 2600 : tgt > S->env ? 1536 : 393)) >> 15);   /* (~10 ms) */
    de = S->env - e0;
    S->vph += 16206000u;                                 /* 5.2 Hz (a block of 32: Hz x 3116529) */
    e0 += (int32_t)(((int64_t)e0 * sine_i(S->vph)) >> 20);   /* (vibrato: 3 %) */
    /* the bore: twice the period (keys: tuned down 0.955; a fixed tube: its own note, its modes in tune) */
    tq = cx_tune(m->pitch16, growl);
    rinc = tube ? pitch_inc((int32_t)(23u + tube) * 16) : (uint32_t)(((uint64_t)inc * tq) >> 16);
    if (rinc < 1000u)
        rinc = 1000u;
    tlen = (uint32_t)(((uint64_t)1 << 49) / rinc) + (3u << 16);
    while (tlen > ((uint32_t)(CX_DMAX - 4) << 16))
        tlen = (tlen - (3u << 16)) / 2u + (3u << 16);    /* (below ~29 Hz: an octave up) */
    S->len = S->len ? S->len + (uint32_t)(((int32_t)(tlen - S->len)) >> 3) : tlen;   /* (a slide, ~6 ms) */
    /* the lips: at the note x 0.955 x 2^(LIPS/12), shaken by GROWL at ~34 Hz */
    linc = (uint32_t)(((uint64_t)inc * tq) >> 16);
    linc = (uint32_t)(((uint64_t)linc * CX_SEMI[clamp(p[P_E1], -24, 24) + 24]) >> 16);
    S->gph += 89200000u + (noise32(&S->nz) >> 7);      /* (~34 Hz, +-5 jittered) */
    linc = (uint32_t)((int64_t)linc + (((int64_t)linc * growl * sine_i(S->gph)) >> 26));   /* +-6 % at full */
    if (linc > 560000000u)
        linc = 560000000u;                               /* (~5.7 kHz) */
    w = (int32_t)(((uint64_t)linc * 26353589u) >> 26);  /* 2 pi f / FS, Q28 */
    cx_cossin(w, &c, &s);
    r = (int32_t)(((int64_t)w * 1) / (2 * CX_LIPQ));     /* 1 - r = pi f / (Q FS) = w / 2Q */
    if (r < CX_BWMIN * 19123)                            /* (pi / FS a Hz, Q28) */
        r = CX_BWMIN * 19123;
    r = (1 << 28) - r;
    A1 = cx_q28(2 * (int64_t)r, c), A2 = cx_q28(r, r);
    G = (int32_t)((((int64_t)CX_LIPP * ((1 << 28) - r)) * 2 * (int64_t)s) >> 28);
    bellk = 4915 + p[P_E4] * 206;                        /* 0.15 .. 0.95, Q15 */
    /* RASP: the tongue flapping at ~22 Hz, once a block */
    S->rph += 51800000u + (noise32(&S->nz) >> 7);       /* (~22 Hz, +-5 jittered) */
    flap = (sine_i(S->rph) + 32768) >> 1;               /* 0 .. 1 */
    flap = (int32_t)(((int64_t)flap * flap >> 15) * flap >> 15);
    /* MOUTH: two formants, oo -> aa -> ee (SVF coefficients: 2 pi f / FS, Q15) */
    f1 = 300 + ((500 * (mouth < 64 ? mouth * 2 : 254 - mouth * 2)) >> 7), f2 = 800 + ((1600 * mouth) >> 7);
    f1 = f1 * 149 / 32, f2 = f2 * 149 / 32;              /* (x 2 pi 32768 / 44100) */
    for (i = 0; i < n; i++) {
        int32_t br = e0 + (int32_t)(((int64_t)de * (int32_t)i) >> CTL_LOG2), nz, mouthp, rd, i0, fr, x, borep, dp, y, sq, o;
        uint32_t pos;
        nz = (int32_t)(noise32(&S->nz) >> 17) - 16384;   /* +-0.5 */
        br += (int32_t)(((int64_t)air * br * nz) >> 24); /* AIR: +-0.25 of the breath at full */
        mouthp = (br * 9830) >> 15;                      /* 0.3 */
        pos = ((uint32_t)S->w << 16) + ((uint32_t)CX_DMAX << 16) - S->len;   /* the return, len behind */
        i0 = (int32_t)(pos >> 16), fr = (int32_t)(pos & 65535u) >> 2;
        while (i0 >= CX_DMAX)
            i0 -= CX_DMAX;
        rd = i0 + 1 < CX_DMAX ? i0 + 1 : 0;
        x = S->d[i0] + (((S->d[rd] - S->d[i0]) * fr) >> 14);
        S->bell += (int32_t)(((int64_t)(x - S->bell) * bellk) >> 15);
        borep = (S->bell * CX_REFL) >> 15;
        dp = mouthp - borep;
        y = (int32_t)(((int64_t)G * ((int64_t)dp << 9) + (int64_t)A1 * S->y1 - (int64_t)A2 * S->y2) >> 28);
        y = clamp(y, -(1 << 30), 1 << 30);               /* (+-64: the opening saturates long before) */
        S->y2 = S->y1, S->y1 = y;
        y >>= 9;                                         /* (Q15) */
        if (y > 32767 || y < -32767)
            sq = 32768;
        else if ((sq = (y * y) >> 15) > 32768)
            sq = 32768;
        x = (sq * mouthp + (32768 - sq) * borep) >> 15;
        y = x - S->dcx + ((S->dcy * 32604) >> 15);       /* dc block, 0.995 */
        S->dcx = x, S->dcy = y;
        S->d[S->w] = (int16_t)clamp(y, -32767, 32767);
        if (++S->w >= CX_DMAX)
            S->w = 0;
        o = S->bell;
        if (rasp) {
            o -= (int32_t)(((int64_t)o * ((rasp * flap * 3) >> 9)) >> 15);           /* 0.75 at full */
            o += (int32_t)(((int64_t)rasp * flap * nz * (br >> 5)) >> 34);           /* (and a buzz, ~0.25) */
        }
        if (mouth) {
            int32_t h1, h2, yv;
            h1 = o - S->f1l - (int32_t)(((int64_t)S->f1b * 5461) >> 15);   /* q 1/6 */
            S->f1b += (int32_t)(((int64_t)f1 * h1) >> 15), S->f1l += (int32_t)(((int64_t)f1 * S->f1b) >> 15);
            h2 = o - S->f2l - (int32_t)(((int64_t)S->f2b * 4096) >> 15);   /* q 1/8 */
            S->f2b += (int32_t)(((int64_t)f2 * h2) >> 15), S->f2l += (int32_t)(((int64_t)f2 * S->f2b) >> 15);
            yv = (int32_t)((((int64_t)S->f1b * 5461) >> 15) * 3 + (((int64_t)S->f2b * 4096) >> 15) * 2);
            o = o - (int32_t)(((int64_t)o * mouth * 45) >> 13) + (int32_t)(((int64_t)yv * mouth * 58) >> 13);
        }
        o += (int32_t)(((int64_t)air * br * nz) >> 27); /* (the breath heard: ~0.03 at full) */
        o = (int32_t)(((int64_t)o * (a0 + ((da * (int32_t)i) >> CTL_LOG2))) >> 15) * CX_GAIN;
        if (o > 24000 || o < -24000) {                   /* soft knee: only peaks saturate */
            int32_t a = o < 0 ? -o : o;
            a = 24000 + (softclip(clamp(a - 24000, 0, 1 << 20) * 2) >> 1);
            o = o < 0 ? -a : a;
        }
        out[i] += voice_amp(o, m, i) << 1;
    }
}

static const preset_t CX_PRESETS[] = {
    /* name, {TUBE, LIPS, BLOW, MOUTH, BELL, AIR, GROWL, RASP}, {A D S R}, fenv, mono */
    {"CARNYX", {0, 0, 100, 0, 64, 20, 25, 75}, {0, 64, 127, 60}, 0, 1, FX(15, 0, 10, 90), PAT(4)},
    {"SHOFAR", {0, 0, 115, 0, 95, 30, 6, 0}, {0, 64, 127, 50}, 0, 1, FX(0, 0, 20, 100), PAT(5)},
    {"ALPHORN", {18, 0, 75, 0, 45, 6, 0, 0}, {0, 64, 127, 70}, 0, 1, FX(0, 0, 15, 110), PAT(5)},
    {"DIDGERIDOO", {0, 0, 90, 40, 38, 25, 40, 0}, {0, 64, 127, 50}, 0, 1, FX(0, 0, 0, 70), PAT(4)},
    {"GROWL BASS", {0, 0, 110, 0, 75, 12, 90, 30}, {0, 64, 127, 30}, 0, 1, FX(30, 0, 0, 30), PAT(3)},
    {"LUR", {13, 0, 85, 0, 55, 10, 0, 0}, {0, 64, 127, 70}, 0, 1, FX(0, 0, 20, 115), PAT(5)},
    {"TWIN HORNS", {0, 0, 85, 0, 60, 15, 10, 20}, {10, 64, 127, 80}, 0, 0, FX(0, 20, 10, 100), PAT(5)},
    {"GJALLARHORN", {0, -1, 120, 0, 80, 25, 45, 50}, {0, 64, 127, 90}, 0, 1, FX(20, 0, 25, 120), PAT(4)},
};

static const engine_t ENG_CARNYX = {
    .name = "CARNYX",
    .page_title = {"HORN", "BLAST"},
    .edit = {
        {"TUBE", F_ENUM, 0, CX_NTUBE - 1u, 0, N_CX_TUBE, 0},
        {"LIPS", F_INT, -24, 24, 0, 0, "st"},
        {"BLOW", F_PCT, 0, 127, 90, 0, 0},
        {"MOUTH", F_PCT, 0, 127, 0, 0, 0},
        {"BELL", F_PCT, 0, 127, 64, 0, 0},
        {"AIR", F_PCT, 0, 127, 15, 0, 0},
        {"GROWL", F_PCT, 0, 127, 0, 0, 0},
        {"RASP", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = CX_PRESETS,
    .npresets = NELEM(CX_PRESETS),
    .note_on = cx_note_on,
    .render = cx_render,
    .knob = {P_E1, P_E2, P_E4, P_E6},
    .poly = CX_POLY,
    .mem = sizeof(cx_slot_t) * CX_POLY,
};
