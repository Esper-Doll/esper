/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro, 2026-11-22): BLADE, an electric guitar that wants to scream (engine 1: DIGITAL's place, which
 * ESPER never offered; its sounds are BLADE's here, nothing converts them to FM6). From the float prototype
 * (ESPER session\blade-demo\blade.c), in fixed point. Each voice is a guitar of its own:
 *
 *   strings : SINGLE one, POWER three (root, fifth, octave: strummed, down and up in turn), UNISON two a few cents
 *             apart. A string is a Karplus-Strong loop (BL_LEN samples, 16-bit Q13: its lowest note a guitar's low
 *             E): a one-pole loss, a stiffness all-pass (stretched partials), the pluck's twang (1-2 % sharp at the
 *             attack, settling), a noise burst a period long as the pick (PICK: its brightness). Released, fingers
 *             mute it (a fast damp) and the amp hears a soft chuck. Soft notes are palm-muted
 *   combs   : read off the string's own line: where the pick strikes (PICK: near the bridge as it sharpens) and
 *             where the pickup sits (TONE: neck .. bridge) take their harmonics away
 *   BLOOM   : a held note feeds back: its own saturated sound, through a resonator at its octave, back into the
 *             string, growing the longer it is held: it sustains, then howls up into the harmonic
 *   amp     : the pickup's resonance, the pre-emphasis (tighter lows as it is driven), the shaper: TUBE
 *             (asymmetric, two soft stages), FUZZ (hard, square, it sputters out), RECTIFY (an octave fuzz: full-wave
 *             after a soft preamp, the note kept under it; its bloom rounds off softer), the power section's sag,
 *             BITE (presence: with TONE)
 *   SPARK   : hot drops of static spat when the amp is driven hard
 *   CAB     : always on: the speaker's low resonance, its box (small: boxy), the steep fall above ~5 kHz
 * Glide (P_GLIDE) slides a mono line; legato slurs it (no new pluck); vibrato is the LFO's / the wheel's. */

#define BL_POLY 4
#define BL_NS 3                                  /* strings a voice (POWER's) */
#define BL_LEN 540                               /* a string's line: 44100 / 540 = 81.7 Hz, the low E */
enum { BLA_TUBE, BLA_FUZZ, BLA_RECT, BLA_N_ };
enum { BLS_SINGLE, BLS_POWER, BLS_UNISON, BLS_N_ };
static const char *const N_BLAMP[] = {"TUBE", "FUZZ", "RECTFY"};
static const char *const N_BLSTR[] = {"SINGLE", "POWER", "UNISON"};

typedef struct {
    int16_t buf[BL_LEN];                         /* Q13 */
    uint16_t w, exi, exn;                        /* the write point; the pluck: how far in, how long */
    int16_t delay;                               /* samples until it is plucked (a strum) */
    int32_t lp, ap, exlp, last;                  /* Q15 */
    int32_t twang;                               /* Q16: how sharp it is (the attack) */
    int32_t fb, fbt;                             /* BLOOM: the feedback now (Q15); held (Q15 seconds) */
    int32_t r1, r2;                              /* BLOOM's resonator */
    int16_t semi, det;                           /* its interval (semitones); unison's detune (Q16 of the pitch) */
    uint8_t on, damp;
} bl_str_t;
typedef struct {
    bl_str_t s[BL_NS];
    int32_t sv[6][2];                            /* the amp's and the cab's state-variable filters (low, band) */
    int32_t hp, hpx, dc, dcx, env, sag, spk, spkf, rdc, rlp, chuck;
    uint32_t rng;
    int32_t vel, mute;                           /* Q15 */
    uint8_t n, gated;
} bl_voice_t;
typedef struct {
    bl_voice_t v[BL_POLY];
    int32_t vis;                                 /* (the scene) the bloom, Q15 */
    uint32_t sparks;                             /* (the scene) static drops spat, counted */
    uint8_t dir;                                 /* strums: down, up in turn */
} bl_t;
ENG_MEM_FITS("BLADE", sizeof(bl_t));

static bl_t *bl_of(const track_t *t) { return (bl_t *)ENG_MEM(t - trk); }
static int32_t bl_rand(bl_voice_t *V) { V->rng ^= V->rng << 13, V->rng ^= V->rng >> 17, V->rng ^= V->rng << 5; return (int32_t)(V->rng >> 16) - 32768; }
static int32_t bl_tanh(int32_t x) { return softclip(clamp(x, -(1 << 20), 1 << 20)); }   /* Q15 -> Q15 */
static int32_t bl_m(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }   /* Q15 x, 64-bit */

/* a Chamberlin state-variable filter: f = 2 pi fc / FS (Q15), q = 1 / Q (Q15); returns the low; band in *bp */
static int32_t bl_svf(int32_t *s, int32_t x, int32_t f, int32_t q, int32_t *bp)
{
    int32_t hi;
    s[0] += bl_m(f, s[1]);
    hi = x - s[0] - bl_m(q, s[1]);
    s[1] += bl_m(f, hi);
    s[1] = clamp(s[1], -3000000, 3000000);       /* (not -(1 << 22) or so: -4.19 M .. -3.15 M read as the chip ROM's
                                                  * addresses, 0xFFC00000 .., to the build's checks) */
    s[0] = clamp(s[0], -3000000, 3000000);
    if (bp)
        *bp = s[1];
    return s[0];
}
static int32_t bl_f(int32_t hz) { return hz * 4669 / 1000; }   /* 2 pi hz / 44100, Q15 */

static void bl_note_on(track_t *t, voice_t *v)
{
    static const int8_t POW[BL_NS] = {0, 7, 12};
    bl_t *B = bl_of(t);
    uint32_t vi = (uint32_t)(v - t->v), mode = (uint32_t)t->p[P_E5] % BLS_N_, k, n;
    bl_voice_t *V;
    int32_t vel = v->vel * 258, pick = t->p[P_E0] * 258;
    if (vi >= BL_POLY)
        return;
    V = &B->v[vi];
    if (v->env || v->env_out) {                  /* a retrigger of a sounding voice: pluck its strings again */
        for (k = 0; k < V->n; k++)
            V->s[k].exi = 0, V->s[k].damp = 0, V->s[k].fbt = 0;
        V->gated = 1;
        return;
    }
    memset(V, 0, sizeof *V);
    V->rng = rng() | 1u;
    V->vel = vel;
    V->mute = clamp(39321 - vel * 7 / 5, 0, 32767) * 7 / 10;   /* soft notes palm-muted */
    n = mode == BLS_POWER ? 3u : mode == BLS_UNISON ? 2u : 1u;
    V->n = (uint8_t)n;
    V->gated = 1;
    B->dir ^= 1u;
    for (k = 0; k < n; k++) {
        bl_str_t *S = &V->s[k];
        uint32_t j = B->dir ? k : n - 1u - k;    /* (a strum: down, then up) */
        S->on = 1;
        S->semi = mode == BLS_POWER ? POW[j] : 0;
        S->det = mode == BLS_UNISON ? (j ? 229 : -98) : 0;   /* +6, -2.6 cents */
        S->delay = (int16_t)(k * (mode == BLS_POWER ? 529u : 265u));   /* 12 ms (unison 6) a string */
        S->twang = 786 * (16384 + vel / 2) / 16384;           /* ~1-2 % sharp at the attack */
        S->exn = 0;                              /* (set at its first block, from the pitch) */
        (void)pick;
    }
}

/* one string, n samples, into y (Q15) */
static void bl_string(bl_str_t *S, bl_voice_t *V, const track_t *t, uint32_t inc, int32_t *y, uint32_t n, int rect)
{
    int32_t pick = t->p[P_E0] * 258, bloom = t->p[P_E3] * 258;
    uint32_t q, r, L16, i, dpk, dpu, fin;
    int32_t loss, cut, bright, lim, fres_a, fres_b, fres_c;
    fres_t R;
    if (!S->on) {
        for (i = 0; i < n; i++)
            y[i] = 0;
        return;
    }
    /* its period (Q16), the twang taking it sharp; the unison's detune */
    fin = (uint32_t)(((uint64_t)inc * (uint32_t)(65536 + S->det)) >> 16);
    if (S->semi)
        fin = (uint32_t)(((uint64_t)fin * fmt_ratio(S->semi * 16)) >> 16);
    fin = (uint32_t)(((uint64_t)fin * (uint32_t)(65536 + S->twang)) >> 16);
    fin = fin < 8000000u ? 8000000u : fin;       /* (82 Hz: the line's floor) */
    q = 0xFFFFFFFFu / fin, r = 0xFFFFFFFFu - q * fin;
    L16 = (q << 16) + clamp((int32_t)(r / ((fin >> 16) + 1u)), 0, 65535) - 98304;   /* (less the loop's own 1.5) */
    if (L16 > (uint32_t)(BL_LEN - 2) << 16)
        L16 = (uint32_t)(BL_LEN - 2) << 16;
    if (!S->exn)
        S->exn = (uint16_t)clamp((int32_t)(L16 >> 16) + 1, 8, BL_LEN);
    S->twang = (int32_t)(((int64_t)S->twang * 64702) >> 16);   /* settles in ~50 ms */
    loss = S->damp ? 29491 : 32748 - (V->mute * 197 >> 15);    /* 0.9 / 0.9994 (palm mute: more) */
    cut = S->damp ? 4915 : 23593 + (pick * 8519 >> 15);        /* 0.15 / 0.72 + 0.26 PICK */
    cut = cut - (int32_t)((int64_t)cut * V->mute * 19661 >> 30);
    bright = 8192 + (int32_t)((int64_t)pick * (19661 + (V->vel * 13107 >> 15)) >> 15) * 3 / 4;
    lim = rect;
    dpk = (L16 >> 16) * (uint32_t)(5243 + ((32767 - pick) * 7209 >> 15)) >> 15;   /* the pick's place: 0.16 .. 0.38 */
    dpu = (L16 >> 16) * (uint32_t)(8192 - (t->p[P_E1] * 5570 >> 7)) >> 15;          /* the pickup: 0.25 .. 0.08 */
    /* BLOOM: grows while held (RECTIFY's softer), its resonator at the octave */
    if (bloom && V->gated && !S->damp) {
        int32_t b2 = bl_m(bloom, bloom), rate = 4915 + b2 * 5 / 2, fv;
        S->fbt += 24 * (int32_t)n / 32;
        fv = (int32_t)(((int64_t)S->fbt * rate) >> 15) - 8192;
        S->fb = bl_m(clamp(fv, 0, rect ? 19661 : 29491), bloom);
    } else {
        S->fb = S->fb * 31 / 32;
    }
    {
        uint32_t f16 = (uint32_t)(((uint64_t)fin * 1411200u) >> 32);   /* its octave, Hz * 16 */
        f16 = f16 > 8000u * 16u ? 8000u * 16u : f16;
        fres_coef(&R, f16, f16 / 8u);
        fres_a = R.a, fres_b = R.b, fres_c = R.c;
    }
    for (i = 0; i < n; i++) {
        int32_t rp, i0, fr, a, b, x, o;
        if (S->delay > 0) {
            S->delay--;
            y[i] = 0;
            continue;
        }
        rp = (int32_t)(S->w << 16) - (int32_t)L16;
        while (rp < 0)
            rp += BL_LEN << 16;
        i0 = rp >> 16, fr = (rp & 0xFFFF) >> 4;
        a = S->buf[i0] << 2, b = S->buf[i0 + 1 < BL_LEN ? i0 + 1 : 0] << 2;
        x = a + (((b - a) * fr) >> 12);
        S->lp += bl_m(cut, x - S->lp);
        x = bl_m(S->lp, loss);
        o = (-x >> 2) + S->ap;                    /* stiffness: an all-pass, g -0.25 */
        S->ap = x + (o >> 2);
        x = o;
        if (S->exi < S->exn) {                    /* the pick: a noisy burst a period long, its brightness */
            int32_t nz = bl_rand(V) * (S->exi < S->exn / 3u ? 2 : 1) / 2 + (S->exi == 0 ? 65536 : 0);
            S->exlp += bl_m(bright, nz - S->exlp);
            x += bl_m(S->exlp, V->vel);
            S->exi++;
        }
        if (S->fb) {                              /* BLOOM: its own howl, at the octave, fed back */
            int32_t h = bl_m(bl_tanh(S->last * 3), S->fb) << 10, ry;   /* (the resonator at 2^10 finer: its input
                                                          * is under one LSB a sample, the rounding ate the howl) */
            ry = (int32_t)(((int64_t)fres_a * h + (int64_t)fres_b * S->r1 + (int64_t)fres_c * S->r2) >> 30);
            ry = clamp(ry, -(1 << 28), 1 << 28);
            S->r2 = S->r1, S->r1 = ry;
            x += ry >> 11;
        }
        if (lim)                                  /* the string can only swing so far */
            x = x - (int32_t)((int64_t)x * (x < 0 ? -x : x) >> 17) / 2;   /* (RECTIFY: softer) */
        else
            x = bl_tanh(bl_m(x, 19661)) * 5 / 3;
        x = clamp(x, -131000, 131000);
        S->buf[S->w] = (int16_t)(x >> 2);
        S->last = x;
        {                                         /* the combs: the pick's place and the pickup's, off the line */
            int32_t w0 = (int32_t)S->w;
            int32_t ik = w0 - (int32_t)dpk, iu = w0 - (int32_t)dpu, iku = w0 - (int32_t)(dpk + dpu);
            ik += ik < 0 ? BL_LEN : 0, iu += iu < 0 ? BL_LEN : 0, iku += iku < 0 ? BL_LEN : 0;
            o = x - ((S->buf[ik] << 2) * 27 >> 5) - ((S->buf[iu] << 2) * 22 >> 5) + ((S->buf[iku] << 2) * 19 >> 5);
        }
        S->w = (uint16_t)(S->w + 1u < BL_LEN ? S->w + 1u : 0u);
        y[i] = o;
    }
}

static void bl_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    bl_t *B = bl_of(t);
    uint32_t vi = (uint32_t)(v - t->v), k, i, amp = (uint32_t)p[P_E4] % BLA_N_;
    bl_voice_t *V;
    int32_t y[CTL], s[CTL];
    int32_t gain = p[P_E2] * 258, tone = p[P_E1] * 258, spark = p[P_E6] * 258, cab = p[P_E7] * 258;
    int32_t g, fpre, fpk, fpres, kpres, fhp, flow, fbox, kbox, flp1, flp2, mk, bloomvis = 0;
    if (vi >= BL_POLY)
        return;
    V = &B->v[vi];
    if (n > CTL)
        n = CTL;
    if (V->gated && !v->gate) {                   /* released: fingers on the strings, a soft chuck */
        V->gated = 0;
        for (k = 0; k < V->n; k++)
            V->s[k].damp = 1;
        V->chuck = 4915;
    } else if (!V->gated && v->gate) {            /* gated again with no note_on (MONO: a key on its releasing
                                                   * voice): plucked again, BLOOM from the start */
        V->gated = 1;
        for (k = 0; k < V->n; k++)
            V->s[k].damp = 0, V->s[k].exi = 0, V->s[k].fbt = 0, V->s[k].twang = 786 * (16384 + V->vel / 2) / 16384;
    }
    for (i = 0; i < n; i++)
        s[i] = 0;
    for (k = 0; k < V->n; k++) {
        bl_string(&V->s[k], V, t, m->inc, y, n, amp == BLA_RECT);
        for (i = 0; i < n; i++)
            s[i] += y[i] >> 1;
        bloomvis = V->s[k].fb > bloomvis ? V->s[k].fb : bloomvis;
    }
    B->vis = bloomvis > B->vis ? bloomvis : B->vis - (B->vis >> 8);   /* (the scene's: the loudest bloom, easing off) */
    /* the amp, the cab: their coefficients */
    g = 1 + (int32_t)((int64_t)60 * bl_m(gain, gain) >> 15);
    fpre = bl_f(120 + (500 * gain >> 15));                       /* (a one-pole high-pass: its coefficient) */
    fpk = bl_f(3000);
    fpres = bl_f(2800), kpres = 8192 + (bl_m(tone, 32767) * 3 / 4);   /* BITE: with TONE */
    fhp = bl_f(70 + (60 * (32767 - cab) >> 15));
    flow = bl_f(90 + (140 * (32767 - cab) >> 15));
    fbox = bl_f(500 + (400 * (32767 - cab) >> 15)), kbox = -10000 + bl_m(32767 - cab, 26000);
    flp1 = bl_f(4200 + (1200 * cab >> 15)), flp2 = bl_f(5500 + (1500 * cab >> 15));
    mk = 32767 + (gain < 16384 ? (16384 - gain) * 9 / 2 : 0);   /* x1 .. x3.25 below half GAIN */
    for (i = 0; i < n; i++) {
        int32_t x = s[i], bp, ax, o;
        bl_svf(V->sv[0], x, fpk, 21845, &bp);                    /* the pickup's resonance */
        x += bp * 3 / 5;
        V->hp += bl_m(fpre, x - V->hp);                          /* the pre-emphasis */
        x = (x - V->hp) * g;
        x = x - (int32_t)((int64_t)x * V->sag * 9830 >> 30);     /* (the power section sags) */
        ax = x < 0 ? -x : x;
        V->env += (ax - V->env) >> 10;
        V->sag += ((clamp(V->env / 5, 0, 32767)) - V->sag) >> 12;
        switch (amp) {
        case BLA_TUBE:                                           /* asymmetric, two soft stages */
            o = bl_tanh(x + 8192) - 8028;
            o = bl_tanh(o * 8 / 5 + 3277) - 3266;
            break;
        case BLA_FUZZ:                                           /* hard, square; it sputters out */
            o = clamp(x * 2, -32767, 32767);
            o = o - bl_m(bl_m(o, o), o) / 5;
            if (V->env < 655)
                o = o * V->env / 655;
            break;
        default: {                                               /* RECTIFY: an octave fuzz */
            int32_t pre = bl_tanh(bl_m(x, 29491)), r = pre < 0 ? -pre : pre;
            V->rdc += (r - V->rdc) >> 11;
            o = bl_m(bl_tanh(bl_m(pre, 39322)), 18022) + bl_m(bl_tanh(bl_m(r - V->rdc, 52429)), 19661);
            V->rlp += bl_m(14746, o - V->rlp);
            o = V->rlp;
            break;
        }
        }
        V->dc += (o - V->dc) >> 9;                               /* (DC out) */
        o -= V->dc;
        if (spark && ax > 26214 && (bl_rand(V) + 32768) < bl_m(spark, (ax - 26214) / 834)) {   /* (the prototype's
                                                                  * 0.0006 a sample per unit over 0.8) */
            V->spk = (bl_rand(V) > 0 ? 1 : -1) * (19661 + (bl_rand(V) + 32768) / 5);   /* a hot drop of static */
            B->sparks++;
        }
        if (V->spk) {
            V->spkf += bl_m(22938, bl_m(bl_rand(V), V->spk) - V->spkf);
            o += V->spkf;
            V->spk = V->spk * 254 / 256;
            if (V->spk < 300 && V->spk > -300)
                V->spk = 0;
        }
        bl_svf(V->sv[1], o, fpres, 36409, &bp);                  /* BITE: presence */
        o += bl_m(bp, kpres);
        V->dcx += bl_m(fhp, o - V->dcx);                         /* the cab: its low cut, */
        o -= V->dcx;
        bl_svf(V->sv[2], o, flow, 27307, &bp);                   /* .. the speaker's low resonance, */
        o += bl_m(bp, 25000);
        bl_svf(V->sv[3], o, fbox, 32767, &bp);                   /* .. its box, */
        o += bl_m(bp, kbox);
        o = bl_svf(V->sv[4], o, flp1, 36409, 0);                 /* .. the cliff above 5 kHz */
        o = bl_svf(V->sv[5], o, flp2, 46811, 0);
        if (V->chuck > 30) {                                     /* fingers muting: a soft chuck */
            o += bl_m(bl_rand(V), V->chuck) / 5;
            V->chuck = V->chuck * 250 / 256;
        }
        o = bl_m(o, mk);                                         /* (a clean channel's master: low GAIN made up) */
        o = soft_knee(o, 28000);
        out[i] += voice_amp(o, m, i);
    }
}

static const preset_t BLADE_PRESETS[] = {
    /* name, {PICK, TONE, GAIN, BLOOM, AMP, STRINGS, SPARK, CAB}, {A D S R}, fenv, mono */
    {"CLEAN NECK", {57, 19, 10, 0, BLA_TUBE, BLS_SINGLE, 0, 76}, {0, 100, 127, 40}, 0, 0, FX(0, 20, 15, 50), PAT(3)},
    {"TUBE CHUG", {102, 102, 70, 0, BLA_TUBE, BLS_POWER, 13, 114}, {0, 100, 127, 20}, 0, 0, FX(0, 0, 0, 25), PAT(2)},
    {"FUZZ HOWL", {89, 76, 102, 102, BLA_FUZZ, BLS_SINGLE, 25, 102}, {0, 100, 127, 50}, 0, 1, FX(0, 0, 25, 40), PAT(4), XP(P_GLIDE, 25, P_LRATE, 60, P_LD_PIT, 4, P_LFADE, 80)},
    {"SHRIEK", {108, 108, 89, 108, BLA_RECT, BLS_SINGLE, 64, 102}, {0, 100, 127, 50}, 0, 1, FX(0, 0, 30, 45), PAT(4), XP(P_GLIDE, 40, P_LRATE, 55, P_LD_PIT, 5, P_LFADE, 90)},
    {"THRUM", {76, 51, 44, 25, BLA_TUBE, BLS_UNISON, 0, 102}, {0, 100, 127, 30}, 0, 0, FX(0, 30, 20, 60), PAT(5)},
    {"DEMON BLADE", {108, 108, 108, 89, BLA_TUBE, BLS_POWER, 89, 127}, {0, 100, 127, 40}, 0, 0, FX(0, 0, 10, 40), PAT(2)},
    {"SLAKE", {95, 89, 115, 115, BLA_FUZZ, BLS_POWER, 51, 120}, {0, 100, 127, 60}, 0, 0, FX(10, 0, 20, 55), PAT(8)},
    {"RUST", {89, 120, 51, 0, BLA_TUBE, BLS_SINGLE, 13, 64}, {0, 100, 127, 25}, 0, 0, FX(0, 0, 20, 30), PAT(3)},
    /* the named blades */
    /* Elric's black soul-drinker: FUZZ power chords, a dark neck tone, all the bloom and static it can hold */
    {"STORMBRINGER", {115, 38, 120, 120, BLA_FUZZ, BLS_POWER, 115, 127}, {0, 100, 127, 70}, 0, 0, FX(10, 0, 15, 60), PAT(8), XP(P_GLIDE, 15)},
    /* regal, shining: a bright TUBE crunch, two strings, a little bloom, washed in chorus and the hall */
    {"EXCALIBUR", {83, 95, 38, 45, BLA_TUBE, BLS_UNISON, 0, 110}, {0, 100, 127, 60}, 0, 0, FX(0, 35, 30, 80), PAT(4)},
    /* the sword in the stone, Excalibur's older name: a pure singing line, a gentle bloom, slow vibrato */
    {"CALIBURN", {70, 64, 64, 76, BLA_TUBE, BLS_SINGLE, 0, 102}, {0, 100, 127, 60}, 0, 1, FX(0, 15, 35, 65), PAT(4), XP(P_GLIDE, 20, P_LRATE, 58, P_LD_PIT, 3, P_LFADE, 85)},
    /* Fergus's lightning blade, that sheared the tops off hills: RECTIFY power chords, all the gain, the static */
    {"CALADBOLG", {120, 115, 127, 64, BLA_RECT, BLS_POWER, 127, 120}, {0, 100, 127, 45}, 0, 0, FX(15, 0, 0, 35), PAT(2)},
    /* Roland's, that would not break on the rock at Roncevaux: TUBE power chords that bloom and hold on, a big hall */
    {"DURENDAL", {100, 83, 89, 102, BLA_TUBE, BLS_POWER, 25, 127}, {0, 100, 127, 80}, 0, 0, FX(0, 10, 20, 90), PAT(4)},
};

static const engine_t ENG_BLADE = {
    .name = "BLADE",
    .page_title = {"BLADE", "AMP"},
    .edit = {
        {"PICK", F_PCT, 0, 127, 80, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"GAIN", F_PCT, 0, 127, 50, 0, 0},
        {"BLOOM", F_PCT, 0, 127, 0, 0, 0},
        {"AMP", F_ENUM, 0, BLA_N_ - 1, 0, N_BLAMP, 0},
        {"STRNGS", F_ENUM, 0, BLS_N_ - 1, 0, N_BLSTR, 0},
        {"SPARK", F_PCT, 0, 127, 0, 0, 0},
        {"CAB", F_PCT, 0, 127, 100, 0, 0},
    },
    .presets = BLADE_PRESETS,
    .npresets = NELEM(BLADE_PRESETS),
    .note_on = bl_note_on,
    .render = bl_render,
    .knob = {P_E2, P_E3, P_E1, P_E6},
    .poly = BL_POLY,
    .mem = sizeof(bl_t),
};
