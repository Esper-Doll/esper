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
 *             LEAD (2026-11-23: a mid hump into the drive, the lows thinned, even diodes then the tube: a lead's sing)
 *   STRUM   : (2026-11-23, SPARK's place) the time from string to string, 0 .. 80 ms; keys pressed together are one
 *             chord, strummed guitar after guitar low to high (an up strum high to low), chord after chord down and
 *             up; past 80 ms a rhythm strum (R 1/4 .. R 1/16): down, up at the tempo while held, the ups softer, the
 *             hand muting some (a dead "chk")
 *   sparks  : hot drops of static, now on their own: bursts of crackling pops while a hot amp is driven, more with
 *             GAIN past 40 % and a held note's bloom, and on a hard strike; bright, most of it past the cab
 *   the hand: PICK's low end a thumb (a rounder push, no click), past 40 % the pick scrapes the winding first; MONO
 *             legato with no GLIDE hammers on going up, pulls off coming down (a soft tap, no pick)
 *   CAB     : always on: the speaker's low resonance, its box (small: boxy), the steep fall above ~5 kHz
 * Glide (P_GLIDE) slides a mono line; legato slurs it (no new pluck); vibrato is the LFO's / the wheel's. */

#define BL_POLY 4
#define BL_NS 3                                  /* strings a voice (POWER's) */
#define BL_LEN 540                               /* a string's line: 44100 / 540 = 81.7 Hz, the low E */
enum { BLA_TUBE, BLA_FUZZ, BLA_RECT, BLA_LEAD, BLA_N_ };
enum { BLS_SINGLE, BLS_POWER, BLS_UNISON, BLS_N_ };
enum { BLK_PICK, BLK_HAMMER, BLK_PULL };          /* how a string is set going: picked, hammered on, pulled off */
static const char *const N_BLAMP[] = {"TUBE", "FUZZ", "RECTFY", "LEAD"};
static const char *const N_BLSTR[] = {"SINGLE", "POWER", "UNISON"};
/* STRUM: the time from one string to the next (and, in a chord, one key's guitar to the next); past them, a rhythm
 * strum: down, up, down, up at the tempo while held, a fast hand */
#define BL_NSTRUM 16
#define BL_STRUM_N (BL_NSTRUM + 4)
static const uint8_t BL_STRUM_MS[BL_NSTRUM] = {0, 2, 4, 6, 8, 10, 12, 15, 18, 22, 26, 30, 40, 50, 65, 80};
static const char *const N_BLSTRUM[BL_STRUM_N] = {"0ms", "2ms", "4ms", "6ms", "8ms", "10ms", "12ms", "15ms", "18ms",
    "22ms", "26ms", "30ms", "40ms", "50ms", "65ms", "80ms", "R 1/4", "R 1/8", "R 1/8T", "R 1/16"};
#define BL_CHORD_WIN 1323                        /* keys within 30 ms of the first: one chord, one strum */
#define BL_RSTRUM_MS 8                           /* a rhythm strum's hand: 8 ms a string */
#ifndef BL_FBMAX
#define BL_FBMAX 19661                           /* BLOOM: its feedback at the most (Q15) */
#endif
#define BL_SCR 220                               /* the pick's scrape across the winding: 5 ms */
#define BL_ROOM 48                               /* the floor's reflection into the mic: 1.1 ms */

typedef struct {
    int16_t buf[BL_LEN];                         /* Q13 */
    uint16_t w, exi, exn;                        /* the write point; the pluck: how far in, how long */
    int32_t delay;                               /* samples until it is plucked (a strum) */
    int32_t lp, ap, exlp, last;                  /* Q15 */
    int32_t twang;                               /* Q16: how sharp it is (the attack) */
    int32_t fb, fbt;                             /* BLOOM: the feedback now (Q15); held (Q15 seconds) */
    int32_t r1, r2;                              /* BLOOM's resonator */
    int16_t semi, det;                           /* its interval (semitones); unison's detune (Q16 of the pitch) */
    int16_t exv;                                 /* the pluck's strength (Q15) */
    uint16_t gh;                                 /* a ghost strum: samples left of the hand muting it (<= 44096) */
    uint8_t on, damp, kind;                      /* kind: BLK_* (the pluck's) */
} bl_str_t;
typedef struct {
    bl_str_t s[BL_NS];
    int32_t scr;                                 /* the pick's scrape: samples left (the last BL_SCR of them sound) */
    int32_t scrl;                                /* .. its noise's low */
    uint32_t rng, age, rt;                       /* samples since the key; since the last rhythm strum */
    int32_t vel, mute;                           /* Q15 */
    uint8_t n, gated, note, gid, rank, gsz, rdir;   /* note: the one it sounds (a legato's tap); its chord, its place
                                                     * in it (low to high), the chord's size; the rhythm's stroke */
    uint8_t handed;                              /* its strings handed to a hammered note: let go without a chuck */
} bl_voice_t;
typedef struct {                                 /* the amp and the cab: one for the part, as one guitar's strings
                                                  * all go into one amp (a chord's notes grind on each other in it) */
    int32_t sv[9][2];                            /* its state-variable filters (low, band) */
    int16_t room[BL_ROOM];                       /* the mic's floor: the cab heard again 1.1 ms later */
    int32_t hp, dc, dcx, env, sag, rdc, rlp, chuck;
    int32_t spk, sph;                            /* SPARKS: the pop now, its noise's low (for a high-pass) */
    int16_t bn, bgap;                            /* .. pops left in the burst, samples to the next */
    uint32_t rng, quiet;                         /* samples of silence in (past a while: it rests) */
    uint8_t ri;                                  /* (room's write point) */
} bl_amp_t;
typedef struct {
    bl_voice_t v[BL_POLY];
    bl_amp_t A;
    int32_t vis;                                 /* (the scene) the bloom, Q15 */
    uint32_t sparks;                             /* (the scene) static drops spat, counted */
    uint8_t dir, gid;                            /* strums: down, up in turn; the chord now */
} bl_t;
static uint32_t beat_samples(void);              /* fx.c: a quarter note */
ENG_MEM_FITS("BLADE", sizeof(bl_t));

static bl_t *bl_of(const track_t *t) { return (bl_t *)ENG_MEM(t - trk); }
static int32_t bl_rnd(uint32_t *r) { *r ^= *r << 13, *r ^= *r >> 17, *r ^= *r << 5; return (int32_t)(*r >> 16) - 32768; }
#define bl_rand(V) bl_rnd(&(V)->rng)              /* (a voice's or the amp's) */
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

/* STRUM: its setting; samples a string (UNISON's two strings half that: they lie together) */
static uint32_t bl_strum(const track_t *t) { return (uint32_t)clamp(t->p[P_E6], 0, BL_STRUM_N - 1); }
static int32_t bl_sms(const track_t *t, const bl_voice_t *V)
{
    uint32_t s = bl_strum(t), ms = s < BL_NSTRUM ? BL_STRUM_MS[s] : BL_RSTRUM_MS;
    return (int32_t)(ms * 441u / 10u) / (V->n == 2u ? 2 : 1);
}
/* SPARKS: how ready the amp is to spit them, Q15: GAIN past 40 %, and a held note's bloom */
static int32_t bl_spark_level(const track_t *t, int32_t bloom)
{
    int32_t gain = t->p[P_E2] * 258, sg = gain > 13107 ? (gain - 13107) * 5 / 3 : 0;
    return clamp(bl_m(sg, sg) + bloom / 2, 0, 32767);
}
/* a burst of static: 3 .. 8 pops, the first after `after` samples */
static void bl_burst(bl_amp_t *A, int32_t after)
{
    A->bn = (int16_t)(3 + (bl_rand(A) + 32768) % 6);
    A->bgap = (int16_t)clamp(after, 1, 32767);
}

/* pick the voice's strings: `base` samples from now, a string every `sms`, down (low to high) or up; `amp` the hand's
 * strength (Q15); a ghost strum is muted by the other hand as it strikes: a dead "chk" */
static void bl_pluck(const track_t *t, bl_t *B, bl_voice_t *V, int32_t base, int32_t sms, int down, int32_t amp, int ghost)
{
    uint32_t j, n = V->n;
    for (j = 0; j < n; j++) {
        bl_str_t *S = &V->s[j];
        S->kind = BLK_PICK;
        S->exi = 0, S->exn = 0;                  /* (its length set at its first sample, from the pitch) */
        S->damp = 0;
        S->exv = (int16_t)amp;
        S->delay = base + (int32_t)(down ? j : n - 1u - j) * sms;
        S->gh = (uint16_t)(ghost ? S->delay + 1760 : 0);     /* (40 ms of the hand on it) */
        S->twang = 786 * (16384 + amp / 2) / 16384;   /* ~1-2 % sharp at the attack */
        S->fbt = ghost ? 0 : S->fbt / 2;         /* BLOOM: struck again it starts over (half way; muted, from none) */
    }
    V->scr = base + BL_SCR;                      /* the pick's scrape, as the first string is struck */
    if (ghost)
        B->A.chuck = B->A.chuck > 3277 ? B->A.chuck : 3277;
    if (!B->A.bn && (bl_rand(V) + 32768) < bl_spark_level(t, 0) / 2)   /* a hard strike on a hot amp: it spits */
        bl_burst(&B->A, base + 40 + (bl_rand(V) + 32768) % 400);
}

/* a chord: the keys pressed together (within BL_CHORD_WIN of the first) are one strum, their guitars one after
 * another, low to high (an up strum: high to low); a voice already sounding keeps its time */
static void bl_chord(const track_t *t, bl_t *B, int down, int32_t amp_of_new, bl_voice_t *Vn)
{
    bl_voice_t *m[BL_POLY];
    uint32_t c = 0, i, j, elapsed = 0;
    for (i = 0; i < BL_POLY; i++) {
        bl_voice_t *W = &B->v[i];
        if (W->n && W->gated && W->gid == B->gid && (W == Vn || W->age < BL_CHORD_WIN)) {
            m[c++] = W;
            elapsed = W->age > elapsed ? W->age : elapsed;
        }
    }
    for (i = 1; i < c; i++)                      /* low to high */
        for (j = i; j > 0 && m[j]->note < m[j - 1]->note; j--) {
            bl_voice_t *x = m[j];
            m[j] = m[j - 1], m[j - 1] = x;
        }
    for (i = 0; i < c; i++) {
        bl_voice_t *W = m[i];
        uint32_t k, started = 0, r = down ? i : c - 1u - i;
        int32_t sms = bl_sms(t, W), base;
        W->rank = (uint8_t)i, W->gsz = (uint8_t)c;
        for (k = 0; k < W->n; k++)
            started |= W->s[k].exi != 0u || (W->s[k].delay == 0 && W->age > 0u);
        if (started && W != Vn)
            continue;
        base = (int32_t)r * (int32_t)W->n * sms - (int32_t)elapsed;
        bl_pluck(t, B, W, base > 0 ? base : 0, sms, down, W == Vn ? amp_of_new : W->vel, 0);
    }
}

static void bl_note_on(track_t *t, voice_t *v)
{
    static const int8_t POW[BL_NS] = {0, 7, 12};
    bl_t *B = bl_of(t);
    uint32_t vi = (uint32_t)(v - t->v), mode = (uint32_t)t->p[P_E5] % BLS_N_, k, n, rhythm = bl_strum(t) >= BL_NSTRUM;
    bl_voice_t *V;
    int32_t vel = v->vel * 258;
    int fresh = 1;
    if (vi >= BL_POLY)
        return;
    V = &B->v[vi];
    for (k = 0; k < BL_POLY; k++)                /* a chord being struck: this key joins it */
        if (&B->v[k] != V && B->v[k].n && B->v[k].gated && B->v[k].gid == B->gid && B->v[k].age < BL_CHORD_WIN)
            fresh = 0;
    if (t->slide_glide && seq_strike) {          /* the sequencer slides a tone or less (POLY: a new voice): hammered
                                                  * on / pulled off the note sounding, its string's vibration carried on */
        for (k = 0; k < BL_POLY; k++) {
            bl_voice_t *W = &B->v[k];
            int32_t d = (int32_t)v->note - (int32_t)W->note;
            if (W != V && W->n && W->gated && d && d >= -2 && d <= 2) {
                uint32_t j;
                *V = *W;                         /* (its strings, as they are now) */
                V->note = v->note, V->handed = 0;
                for (j = 0; j < V->n; j++) {
                    bl_str_t *S = &V->s[j];
                    S->kind = d > 0 ? BLK_HAMMER : BLK_PULL;
                    S->exi = 0, S->exn = 0, S->delay = 0, S->gh = 0, S->damp = 0;
                    S->exv = (int16_t)bl_m(vel, d > 0 ? 13107 : 18022);
                    S->twang = 262;
                    W->s[j].on = 0;              /* (the old voice: its strings now this one's) */
                }
                W->handed = 1;
                return;
            }
        }
    }
    if (fresh) {
        B->gid++;
        B->dir = seq_strike ? ((seq_strike - 1u) & 1u) == 0u   /* the sequencer: the hand's way at that step */
               : rhythm ? 1u : B->dir ^ 1u;      /* chord after chord: down, up (a rhythm starts down) */
    }
    if (seq_strike && !B->dir)                   /* (an up stroke: lighter) */
        vel = bl_m(vel, 24576);
    if (v->env || v->env_out) {                  /* a retrigger of a sounding voice: pluck its strings again */
        for (k = 0; k < V->n; k++)
            V->s[k].fbt = 0;
    } else {
        memset(V, 0, sizeof *V);
        V->rng = rng() | 1u;
        n = mode == BLS_POWER ? 3u : mode == BLS_UNISON ? 2u : 1u;
        V->n = (uint8_t)n;
        for (k = 0; k < n; k++) {
            bl_str_t *S = &V->s[k];
            S->on = 1;
            S->semi = mode == BLS_POWER ? POW[k] : 0;
            S->det = mode == BLS_UNISON ? (k ? 229 : -98) : 0;   /* +6, -2.6 cents */
        }
    }
    V->vel = vel;
    V->handed = 0;
    V->mute = clamp(39321 - vel * 7 / 5, 0, 32767) * 7 / 10;   /* soft notes palm-muted */
    V->gated = 1;
    V->note = v->note;
    V->age = 0, V->rt = 0, V->rdir = 0;
    V->gid = B->gid;
    bl_chord(t, B, B->dir, vel, V);
}

/* one string, n samples, into y (Q15) */
static void bl_string(bl_str_t *S, bl_voice_t *V, const track_t *t, uint32_t inc, int32_t *y, uint32_t n, int rect)
{
    int32_t pick = t->p[P_E0] * 258, bloom = t->p[P_E3] * 258;
    uint32_t q, r, L16, i, dpk, dpu, fin;
    int32_t loss, cut, bright, lim, fres_a, fres_b, fres_c, th, imp, mut;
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
    /* the low end of PICK: a thumb, no pick: a longer, rounder push and no click (th, Q15) */
    th = pick < 9830 ? (9830 - pick) * 10 / 3 : 0;
    if (!S->exn) {
        int32_t per = (int32_t)(L16 >> 16) + 1;
        per = S->kind == BLK_HAMMER ? per / 3 : S->kind == BLK_PULL ? per / 2 : per + bl_m(per, th) / 2;
        S->exn = (uint16_t)clamp(per, 8, BL_LEN);
    }
    S->twang = (int32_t)(((int64_t)S->twang * 64702) >> 16);   /* settles in ~50 ms */
    if (S->gh)                                   /* a ghost strum: the hand on the strings */
        S->gh = S->gh > n ? (uint16_t)(S->gh - n) : 0u;
    mut = S->damp || S->gh > 0;
    loss = mut ? 29491 : 32748 - (V->mute * 197 >> 15);        /* 0.9 / 0.9994 (palm mute: more) */
    cut = mut ? 4915 : 23593 + (pick * 8519 >> 15);            /* 0.15 / 0.72 + 0.26 PICK */
    cut = cut - (int32_t)((int64_t)cut * V->mute * 19661 >> 30);
    bright = 8192 + (int32_t)((int64_t)pick * (19661 + (S->exv * 13107 >> 15)) >> 15) * 3 / 4;
    bright -= bl_m(bright, th) / 2;
    imp = 65536 - th * 2;                        /* the pick's click */
    if (S->kind == BLK_HAMMER)                   /* a finger hammered on: a dull thud, no click */
        bright = 2600, imp = 0;
    else if (S->kind == BLK_PULL)                /* pulled off: the finger snaps the string a little */
        bright = 7000, imp = 40000;
    lim = rect;
    dpk = (L16 >> 16) * (uint32_t)(5243 + ((32767 - pick) * 7209 >> 15)) >> 15;   /* the pick's place: 0.16 .. 0.38 */
    dpu = (L16 >> 16) * (uint32_t)(8192 - (t->p[P_E1] * 5570 >> 7)) >> 15;          /* the pickup: 0.25 .. 0.08 */
    /* BLOOM: grows while held (RECTIFY's softer), its resonator at the octave */
    if (bloom && V->gated && !S->damp && !S->delay && !S->gh) {   /* (only once struck: a slow strum's last string
                                                   * waits, and must not arrive howling; a hand on it stops it) */
        int32_t b2 = bl_m(bloom, bloom), rate = 3277 + b2 * 3 / 2, fv, to;   /* (2026-11-23: tamer: slower, lower) */
        S->fbt += 24 * (int32_t)n / 32;
        fv = (int32_t)(((int64_t)S->fbt * rate) >> 15) - 8192;
        to = bl_m(clamp(fv, 0, rect ? BL_FBMAX * 2 / 3 : BL_FBMAX), bloom);
        S->fb = to >= S->fb ? to : S->fb * 31 / 32;  /* (it grows as it did; struck again, it eases off, no cut) */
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
        if (S->delay > 0)                         /* (not struck yet: what it rang with rings on) */
            S->delay--;
        rp =(int32_t)(S->w << 16) - (int32_t)L16;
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
        if (!S->delay && S->exi < S->exn) {       /* the pick: a noisy burst a period long, its brightness */
            int32_t nz = bl_rand(V) * (S->exi < S->exn / 3u ? 2 : 1) / 2 + (S->exi == 0 ? imp : 0);
            S->exlp += bl_m(bright, nz - S->exlp);
            x += bl_m(S->exlp, S->exv);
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
    int32_t pick = p[P_E0] * 258, scra, bloomvis = 0;
    uint32_t strum = bl_strum(t);
    if (vi >= BL_POLY)
        return;
    V = &B->v[vi];
    if (n > CTL)
        n = CTL;
    V->age = V->age < 0x7FFFFFFFu - n ? V->age + n : V->age;
    if (V->gated && !v->gate) {                   /* released: fingers on the strings, a soft chuck */
        V->gated = 0;
        for (k = 0; k < V->n; k++)
            V->s[k].damp = 1;
        if (!V->handed)
            B->A.chuck = B->A.chuck > 4915 ? B->A.chuck : 4915;
    } else if (!V->gated && v->gate) {            /* gated again with no note_on (MONO: a key on its releasing
                                                   * voice): plucked again, BLOOM from the start */
        V->gated = 1;
        V->note = v->note, V->rt = 0, V->rdir = 0;
        for (k = 0; k < V->n; k++)
            V->s[k].fbt = 0;
        B->dir ^= 1u;
        bl_pluck(t, B, V, 0, bl_sms(t, V), strum >= BL_NSTRUM || B->dir, V->vel, 0);
    } else if (V->gated && v->note != V->note) {  /* legato (MONO): the next note fretted with no pick: */
        int up = v->note > V->note, d = up ? v->note - V->note : V->note - v->note;   /* hammered on going up, pulled
                                                                                    * off coming down */
        int tap = t->slide_glide ? d <= 2 : !p[P_GLIDE];   /* (with GLIDE it slides; the sequencer's slide of a tone
                                                         * or less is a hammer: the pitch there at once) */
        V->note = v->note;
        if (tap && t->slide_glide)
            v->pitch_cur = v->pitch16, v->gstep = 0;
        if (tap)
            for (k = 0; k < V->n; k++) {
                bl_str_t *S = &V->s[k];
                S->kind = up ? BLK_HAMMER : BLK_PULL;
                S->exi = 0, S->exn = 0, S->delay = 0, S->gh = 0;
                S->exv = (int16_t)bl_m(V->vel, up ? 13107 : 18022);
                S->twang = 262;
            }
    }
    if (strum >= BL_NSTRUM && V->gated) {         /* a rhythm strum: down, up, down, up at the tempo */
        static const uint8_t DIV[4] = {1, 2, 3, 4};   /* 1/4, 1/8, 1/8 triplets, 1/16 */
        uint32_t per = beat_samples() / DIV[strum - BL_NSTRUM];
        per = per < 2000u ? 2000u : per;
        V->rt += n;
        if (V->rt >= per) {
            int down, ghost;
            int32_t sms = bl_sms(t, V), r;
            V->rt = V->rt >= 2u * per ? 0u : V->rt - per;
            V->rdir ^= 1u;
            down = !V->rdir;
            r = bl_rand(V) + 32768;
            ghost = down ? r < 7864 : r < 29491;  /* the hand: 12 % of the downs, 45 % of the ups muted, a "chk" */
            r = down ? V->rank : V->gsz - 1 - V->rank;   /* (the chord's guitars in turn, its way) */
            bl_pluck(t, B, V, r * (int32_t)V->n * sms, sms, down, down ? V->vel : bl_m(V->vel, 19661), ghost);
        }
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
    scra = pick > 13107 ? bl_m((pick - 13107) * 5 / 3, V->vel) / 6 : 0;   /* the scrape: PICK past 40 % */
    for (i = 0; i < n; i++) {
        int32_t x = s[i];
        if (V->scr > 0) {                                        /* the pick scraping the string's winding */
            V->scr--;
            if (scra && V->scr < BL_SCR) {
                int32_t nz = bl_rand(V);
                V->scrl += (nz - V->scrl) >> 2;
                x += bl_m(bl_m(nz - V->scrl, scra), V->scr * 149);   /* (fading: 149 = 32767 / BL_SCR) */
            }
        }
        out[i] += voice_amp(x, m, i);                            /* (into the part: bl_post's amp hears them all) */
    }
}

static int eng_mem_is(const track_t *t, uint32_t e);   /* engines.c */

/* the part's amp and cab, after its voices (voice.c track_render): every string of every key into one amp. `side`:
 * SPREAD's left voices (one amp: one place, they join the rest). Rests once a while has been silent */
static void bl_post(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    const int16_t *p = t->p;
    bl_t *B;
    bl_amp_t *A;
    uint32_t i, amp = (uint32_t)p[P_E4] % BLA_N_, any = 0;
    int32_t gain = p[P_E2] * 258, tone = p[P_E1] * 258, cab = p[P_E7] * 258;
    int32_t g, fpre, fpk, fpres, kpres, fhp, flow, fbox, kbox, flp1, flp2, mk, flead, si, xf;
    int32_t fbite, kbite, qlp1, fnot, kroom;
    if (!eng_mem_is(t, ENGI_DIGITAL))
        return;
    B = bl_of(t), A = &B->A;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++) {
        if (side)
            out[i] += side[i], side[i] = 0;
        any |= (uint32_t)out[i];
    }
    A->quiet = any ? 0u : A->quiet < 0x7FFFFFFFu - n ? A->quiet + n : A->quiet;
    if (A->quiet > 22050u && !A->bn && !A->spk && A->chuck <= 30)
        return;                                                  /* (half a second of nothing: the cab has rung out) */
    g = 1 + (int32_t)((int64_t)60 * bl_m(gain, gain) >> 15);
    fpre = bl_f(120 + (500 * gain >> 15));                       /* (a one-pole high-pass: its coefficient) */
    fpk = bl_f(3000);
    fpres = bl_f(2800), kpres = 8192 + (bl_m(tone, 32767) * 3 / 4);   /* BITE: with TONE */
    fhp = bl_f(70 + (60 * (32767 - cab) >> 15));
    flow = bl_f(90 + (140 * (32767 - cab) >> 15));
    /* CAB, small open-back combo .. closed 4x12: boxy at 900 Hz .. the mud scooped at 380; the cone breaking up (its
     * bite) 1.9 kHz +2 dB .. 2.6 kHz +5 dB; the roll-off from ~4 kHz, its edge resonant on a big cab; a cone's notch
     * 6.2 .. 5.2 kHz (the jagged top that eats the fizz); the floor in the mic, 1.1 ms on, 0.2 .. 0.3 */
    fbox = bl_f(380 + (520 * (32767 - cab) >> 15)), kbox = -10000 + bl_m(32767 - cab, 26000);
    fbite = bl_f(1900 + (700 * cab >> 15)), kbite = 6500 + bl_m(cab, 11850);
    flp1 = bl_f(3900 + (1100 * cab >> 15)), qlp1 = 36409 - bl_m(cab, 14000);
    flp2 = bl_f(4900 + (1100 * cab >> 15));
    fnot = bl_f(6200 - (1000 * cab >> 15));
    kroom = 6554 + bl_m(cab, 3277);
    mk = 32767 + (gain < 16384 ? (16384 - gain) * 9 / 2 : 0);   /* x1 .. x3.25 below half GAIN */
    flead = bl_f(720);
    si = bl_spark_level(t, B->vis);
    xf = t->xf_on && t->xf ? (int32_t)(t->xf - 1u) * 8192 : 32767;   /* (an engine switch's fade: XF_BLOCKS 4) */
    if (!A->rng)
        A->rng = rng() | 1u;
    for (i = 0; i < n; i++) {
        int32_t x = out[i], bp, ax, o, c = 0;
        bl_svf(A->sv[0], x, fpk, 21845, &bp);                    /* the pickup's resonance */
        x += bp * 3 / 5;
        A->hp += bl_m(fpre, x - A->hp);                          /* the pre-emphasis */
        x -= A->hp;
        if (amp == BLA_LEAD) {                                   /* LEAD: a mid hump into the drive, the lows
                                                                  * thinned (a screamer before a tube amp) */
            int32_t mb;
            bl_svf(A->sv[6], x, flead, 39000, &mb);
            x = x / 3 + mb * 2;
        }
        x *= g;
        x = x - (int32_t)((int64_t)x * A->sag * 9830 >> 30);     /* (the power section sags) */
        ax = x < 0 ? -x : x;
        A->env += (ax - A->env) >> 10;
        A->sag += ((clamp(A->env / 5, 0, 32767)) - A->sag) >> 12;
        switch (amp) {
        case BLA_TUBE:                                           /* asymmetric, two soft stages */
            o = bl_tanh(x + 8192) - 8028;
            o = bl_tanh(o * 8 / 5 + 3277) - 3266;
            break;
        case BLA_FUZZ:                                           /* hard, square; it sputters out */
            o = clamp(x * 2, -32767, 32767);
            o = o - bl_m(bl_m(o, o), o) / 5;
            if (A->env < 655)
                o = o * A->env / 655;
            break;
        case BLA_LEAD:                                           /* the screamer's diodes, even; then the tube */
            o = bl_tanh(x * 3 / 2);
            o = bl_tanh(o * 8 / 5 + 3277) - 3266;
            break;
        default: {                                               /* RECTIFY: an octave fuzz */
            int32_t pre = bl_tanh(bl_m(x, 29491)), r = pre < 0 ? -pre : pre;
            A->rdc += (r - A->rdc) >> 11;
            o = bl_m(bl_tanh(bl_m(pre, 39322)), 18022) + bl_m(bl_tanh(bl_m(r - A->rdc, 52429)), 19661);
            A->rlp += bl_m(14746, o - A->rlp);
            o = A->rlp;
            break;
        }
        }
        A->dc += (o - A->dc) >> 9;                               /* (DC out) */
        o -= A->dc;
        /* SPARKS: a hot amp spits bursts of static, more as GAIN and the bloom rise (~20 bursts a second at the
         * most, while it is driven); each a few crackling pops, bright: most of it past the cab */
        if (si && !A->bn && ax > 16384) {
            bl_rand(A);
            if ((A->rng & 0xFFFFFFu) < ((uint32_t)si * 300u >> 10))
                bl_burst(A, 1);
        }
        if (A->bn && --A->bgap <= 0) {                           /* a pop */
            A->spk = 20000 + (bl_rand(A) + 32768) * 12000 / 65536;
            A->bgap = (int16_t)(60 + (bl_rand(A) + 32768) * 540 / 65536);
            A->bn--;
            B->sparks++;
        }
        if (A->spk) {                                            /* .. crackling out in ~1 ms */
            int32_t nz = bl_rand(A);
            A->sph += (nz - A->sph) >> 2;
            c = bl_m(nz - A->sph, A->spk);
            A->spk = A->spk * 31 / 32;
            if (A->spk < 200)
                A->spk = 0;
            o += c * 3 / 10;
        }
        bl_svf(A->sv[1], o, fpres, 36409, &bp);                  /* BITE: presence */
        o += bl_m(bp, kpres);
        A->dcx += bl_m(fhp, o - A->dcx);                         /* the cab: its low cut, */
        o -= A->dcx;
        bl_svf(A->sv[2], o, flow, 27307, &bp);                   /* .. the speaker's low resonance, */
        o += bl_m(bp, 25000);
        bl_svf(A->sv[3], o, fbox, 32767, &bp);                   /* .. its box (or a big one's scoop), */
        o += bl_m(bp, kbox);
        bl_svf(A->sv[7], o, fbite, 23400, &bp);                  /* .. the cone's bite, */
        o += bl_m(bp, kbite);
        o = bl_svf(A->sv[4], o, flp1, qlp1, 0);                  /* .. the cliff from ~4 kHz, */
        o = bl_svf(A->sv[5], o, flp2, 46811, 0);
        bl_svf(A->sv[8], o, fnot, 9830, &bp);                    /* .. a notch in it (-10 dB), */
        o -= bl_m(bp, 6881);
        {                                                        /* .. and the floor, in the mic */
            int32_t r = A->room[A->ri] * 2;
            A->room[A->ri] = (int16_t)clamp(o >> 1, -32767, 32767);
            A->ri = (uint8_t)(A->ri + 1u < BL_ROOM ? A->ri + 1u : 0u);
            o += bl_m(r, kroom);
        }
        o += c * 3;                                              /* (the sparks' bright part, past the cab: over the fizz) */
        if (A->chuck > 30) {                                     /* fingers muting: a soft chuck */
            o += bl_m(bl_rand(A), A->chuck) / 5;
            A->chuck = A->chuck * 250 / 256;
        }
        o = bl_m(o, mk);                                         /* (a clean channel's master: low GAIN made up) */
        o = soft_knee(o, 28000);
        out[i] = xf < 32767 ? bl_m(o, xf) : o;
    }
}

static const preset_t BLADE_PRESETS[] = {
    /* name, {PICK, TONE, GAIN, BLOOM, AMP, STRINGS, STRUM (N_BLSTRUM's), CAB}, {A D S R}, fenv, mono */
    {"CLEAN NECK", {57, 19, 10, 0, BLA_TUBE, BLS_SINGLE, 8, 76}, {0, 100, 127, 40}, 0, 0, FX(0, 20, 15, 50), PAT(3)},
    {"TUBE CHUG", {102, 102, 70, 0, BLA_TUBE, BLS_POWER, 3, 114}, {0, 100, 127, 20}, 0, 0, FX(0, 0, 0, 25), PAT(2)},
    {"FUZZ HOWL", {89, 76, 102, 102, BLA_FUZZ, BLS_SINGLE, 6, 102}, {0, 100, 127, 50}, 0, 1, FX(0, 0, 25, 40), PAT(4), XP(P_GLIDE, 25, P_LRATE, 60, P_LD_PIT, 4, P_LFADE, 80)},
    {"SHRIEK", {108, 108, 89, 108, BLA_RECT, BLS_SINGLE, 6, 102}, {0, 100, 127, 50}, 0, 1, FX(0, 0, 30, 45), PAT(4), XP(P_GLIDE, 40, P_LRATE, 55, P_LD_PIT, 5, P_LFADE, 90)},
    {"THRUM", {76, 51, 44, 25, BLA_TUBE, BLS_UNISON, 17, 102}, {0, 100, 127, 30}, 0, 0, FX(0, 30, 20, 60), PAT(5)},
    {"DEMON BLADE", {108, 108, 108, 89, BLA_TUBE, BLS_POWER, 4, 127}, {0, 100, 127, 40}, 0, 0, FX(0, 0, 10, 40), PAT(2)},
    {"SLAKE", {95, 89, 115, 115, BLA_FUZZ, BLS_POWER, 7, 120}, {0, 100, 127, 60}, 0, 0, FX(10, 0, 20, 55), PAT(8)},
    {"RUST", {89, 120, 51, 0, BLA_TUBE, BLS_SINGLE, 9, 64}, {0, 100, 127, 25}, 0, 0, FX(0, 0, 20, 30), PAT(3)},
    /* the named blades */
    /* Elric's black soul-drinker: FUZZ power chords, a dark neck tone, all the bloom and static it can hold */
    {"STORMBRINGER", {115, 38, 120, 120, BLA_FUZZ, BLS_POWER, 5, 127}, {0, 100, 127, 70}, 0, 0, FX(10, 0, 15, 60), PAT(8), XP(P_GLIDE, 15)},
    /* regal, shining: a bright TUBE crunch, two strings, a little bloom, washed in chorus and the hall */
    {"EXCALIBUR", {83, 95, 38, 45, BLA_TUBE, BLS_UNISON, 11, 110}, {0, 100, 127, 60}, 0, 0, FX(0, 35, 30, 80), PAT(4)},
    /* the sword in the stone, Excalibur's older name: a pure singing line, a gentle bloom, slow vibrato */
    {"CALIBURN", {70, 64, 64, 76, BLA_TUBE, BLS_SINGLE, 6, 102}, {0, 100, 127, 60}, 0, 1, FX(0, 15, 35, 65), PAT(4), XP(P_GLIDE, 20, P_LRATE, 58, P_LD_PIT, 3, P_LFADE, 85)},
    /* Fergus's lightning blade, that sheared the tops off hills: RECTIFY power chords, all the gain, the static */
    {"CALADBOLG", {120, 115, 127, 64, BLA_RECT, BLS_POWER, 2, 120}, {0, 100, 127, 45}, 0, 0, FX(15, 0, 0, 35), PAT(2)},
    /* Roland's, that would not break on the rock at Roncevaux: TUBE power chords that bloom and hold on, a big hall */
    {"DURENDAL", {100, 83, 89, 102, BLA_TUBE, BLS_POWER, 8, 127}, {0, 100, 127, 80}, 0, 0, FX(0, 10, 20, 90), PAT(4)},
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
        {"STRUM", F_ENUM, 0, BL_STRUM_N - 1, 6, N_BLSTRUM, 0},
        {"CAB", F_PCT, 0, 127, 100, 0, 0},
    },
    .presets = BLADE_PRESETS,
    .npresets = NELEM(BLADE_PRESETS),
    .note_on = bl_note_on,
    .render = bl_render,
    .post = bl_post,
    .knob = {P_E2, P_E3, P_E1, P_E6},
    .poly = BL_POLY,
    .mem = sizeof(bl_t),
};
