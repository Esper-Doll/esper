/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER SOLMIZED (2026-11-21): a choir that sings the notes' names. Each key sings its scale degree's syllable in one
 * of the historical solmizations (SYSTEM):
 *   FASOLA  the English four-shape (fa sol la fa sol la mi: the Sacred Harp's)
 *   AIKIN   the seven shapes (do re mi fa sol la ti)
 *   CURWEN  the tonic sol-fa (doh ray me fah soh lah te; its chromatic de ma fe se ta)
 *   GUIDO   the hexachord (ut re mi fa sol la), MUTATING as the medieval singer did: the track keeps the hexachord it
 *           is in (natural on C, hard on G, soft on F: B natural is the hard one's mi, B flat the soft one's fa); a
 *           note outside it moves to one that holds it, by a note both hold (the pivot) when it can; one note above
 *           la is sung fa ("una nota super la"); the other sharps mi, the flats fa (musica ficta)
 *   GRAUN   the damenization (da me ni po tu la be)
 *   BYZANT  the Byzantine chant's (ni pa vou ga di ke zo)
 * A note between a system's degrees takes the one below's name, unless the system names it.
 *
 * DO: MOVE (do on the track's ROOT; a minor scale's ROOT is la, do a third above it), MV DO (do on ROOT in minor too),
 * FIXED (do on C). TUNE: each note where the tradition sang it, against do: EQUAL, JUST (5-limit: Helmholtz heard
 * the tonic sol-fa choirs sing it), PYTHAG (pure fifths: the medieval gamut), KIRNB (Kirnberger III, a well
 * temperament on C, Graun's Berlin), MORIA (the Byzantine diatonic, 72 moria the octave: 12 10 8 12 12 10 8). The
 * track's ROOT stays where it is (the other tracks' pitch); the rest move around it. A TUNE other than EQUAL stands
 * in for the track's TEMP (dsp.c temper: undone); EQUAL leaves TEMP as it is.
 * ISON: a drone held under every note, as the Byzantine isokrates hold the base note (after GURDY's bourdon and
 * mouche): ISON (do's .. the ROOT, an octave under middle C's), FIFTH (and the fifth over it), DEEP (and the octave
 * under), FULL (all three). Each drone sings its own note's syllable, as the voices do (FASOLA: the root fa, the
 * fifth sol), its consonant at the first key after a silence, its coda after the last; wandering a little (GURDY's
 * WOBL). It sounds while the
 * voices do (their envelope, the loudest).
 *
 * Each voice its own syllable (a chord: every part its own name, as shape-note singing is): its consonants (VOICE's,
 * eng_speak.c SPH: a closure, a burst, aspiration), then its vowel, a pure one (sung), held while the key is; at the
 * key's release the syllable's coda (sol's l, ut's t). The voice: VOICE's cascade formant synthesizer, one each.
 * VOICES: SHIFT the tract's size (a doll's .. a beast's), BRIGHT the glottis pressed (Sacred Harp's open, loud tone;
 * the consonants crisper), VIB the vibrato (it comes in after a quarter second, as a singer's), BRTH the breath.
 * State: the part's engine memory (sm_t): a synthesizer and a syllable per voice, the hexachord, the ison */

enum { SM_FASOLA, SM_AIKIN, SM_CURWEN, SM_GUIDO, SM_GRAUN, SM_BYZ, SM_N_ };
static const char *const N_SMSYS[SM_N_] = {"HARP", "AIKIN", "HANDS", "GUIDO", "GRAUN", "GREEK"};   /* (2026-11-25, five letters: FASOLA the Sacred
                                                  * Harp's, CURWEN the hand signs, BYZANTine the Greek chant) */
enum { SMD_MOVE, SMD_MVDO, SMD_FIXED, SMD_N_ };
static const char *const N_SMDO[SMD_N_] = {"MOVE", "MV DO", "FIXED"};
enum { SMT_EQUAL, SMT_JUST, SMT_PYTH, SMT_KIRN, SMT_MORIA, SMT_N_ };
static const char *const N_SMTUNE[SMT_N_] = {"EQUAL", "JUST", "FIFTH", "KIRNB", "MORIA"};   /* (PYTHAGorean: pure fifths) */
enum { SMI_OFF, SMI_ISON, SMI_FIFTH, SMI_DEEP, SMI_FULL, SMI_N_ };
static const char *const N_SMISON[SMI_N_] = {"OFF", "ISON", "FIFTH", "DEEP", "FULL"};

/* the tunings: cents x 10 from ET, the semitones over do (KIRNB: over C) */
static const int16_t SMTUNE[SMT_N_][12] = {
    {0},
    {0, 117, 39, 156, -137, -20, -98, 20, 137, -156, -39, -117},   /* 1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 16/9 15/8
                                                                    * (as TEMP's: the minor seventh 16:9, no wolf) */
    {0, -98, 39, -59, 78, -20, 117, 20, -78, 59, -39, 98},         /* the fifths' chain, Db .. F# */
    {0, -98, -68, -59, -137, -20, -98, -34, -78, -103, -39, -117},
    {0, 0, 0, 0, -333, 0, 0, 0, 0, 0, 0, -333},                    /* vou, zo a third tone low */
};

enum { SV_A, SV_E, SV_I, SV_O, SV_U, SV_N_ };    /* the sung vowels, pure (adult male, Hz); esper_scene.c's mouths */
static const uint16_t SMV[SV_N_][3] = {{730, 1100, 2450}, {430, 1950, 2600}, {290, 2250, 2950}, {460, 800, 2550},
                                       {320, 820, 2300}};
typedef struct { uint8_t c1, v, coda; char name[4]; } smsyl_t;   /* XP_SIL: none */
#define SY(a, v, c, n) {XP_##a, SV_##v, XP_##c, n}
/* each system's syllable on the twelve semitones above do */
static const smsyl_t SMSYL[SM_N_][12] = {
    {SY(F, A, SIL, "FA"), SY(F, A, SIL, "FA"), SY(S, O, L, "SOL"), SY(S, O, L, "SOL"), SY(L, A, SIL, "LA"),
     SY(F, A, SIL, "FA"), SY(F, A, SIL, "FA"), SY(S, O, L, "SOL"), SY(S, O, L, "SOL"), SY(L, A, SIL, "LA"),
     SY(L, A, SIL, "LA"), SY(M, I, SIL, "MI")},
    {SY(D, O, SIL, "DO"), SY(D, O, SIL, "DO"), SY(R, E, SIL, "RE"), SY(R, E, SIL, "RE"), SY(M, I, SIL, "MI"),
     SY(F, A, SIL, "FA"), SY(F, A, SIL, "FA"), SY(S, O, L, "SOL"), SY(S, O, L, "SOL"), SY(L, A, SIL, "LA"),
     SY(L, A, SIL, "LA"), SY(T, I, SIL, "TI")},
    {SY(D, O, SIL, "DOH"), SY(D, I, SIL, "DE"), SY(R, E, SIL, "RAY"), SY(M, A, SIL, "MA"), SY(M, I, SIL, "ME"),
     SY(F, A, SIL, "FAH"), SY(F, I, SIL, "FE"), SY(S, O, SIL, "SOH"), SY(S, I, SIL, "SE"), SY(L, A, SIL, "LAH"),
     SY(T, A, SIL, "TA"), SY(T, I, SIL, "TE")},
    {SY(SIL, U, T, "UT"), SY(M, I, SIL, "MI"), SY(R, E, SIL, "RE"), SY(F, A, SIL, "FA"), SY(M, I, SIL, "MI"),
     SY(F, A, SIL, "FA"), SY(M, I, SIL, "MI"), SY(S, O, L, "SOL"), SY(M, I, SIL, "MI"), SY(L, A, SIL, "LA"),
     SY(F, A, SIL, "FA"), SY(M, I, SIL, "MI")},  /* (GUIDO: only the ison's vowel and a test read this row) */
    {SY(D, A, SIL, "DA"), SY(D, A, SIL, "DA"), SY(M, E, SIL, "ME"), SY(M, E, SIL, "ME"), SY(N, I, SIL, "NI"),
     SY(P, O, SIL, "PO"), SY(P, O, SIL, "PO"), SY(T, U, SIL, "TU"), SY(T, U, SIL, "TU"), SY(L, A, SIL, "LA"),
     SY(L, A, SIL, "LA"), SY(B, E, SIL, "BE")},
    {SY(N, I, SIL, "NI"), SY(N, I, SIL, "NI"), SY(P, A, SIL, "PA"), SY(P, A, SIL, "PA"), SY(V, U, SIL, "VOU"),
     SY(G, A, SIL, "GA"), SY(G, A, SIL, "GA"), SY(D, I, SIL, "DI"), SY(D, I, SIL, "DI"), SY(K, E, SIL, "KE"),
     SY(K, E, SIL, "KE"), SY(Z, O, SIL, "ZO")},
};
/* GUIDO's hexachord: ut re mi fa sol la on the degrees 0 2 4 5 7 9 over its base */
static const smsyl_t SMHEX[6] = {SY(SIL, U, T, "UT"), SY(R, E, SIL, "RE"), SY(M, I, SIL, "MI"), SY(F, A, SIL, "FA"),
                                 SY(S, O, L, "SOL"), SY(L, A, SIL, "LA")};
#undef SY
enum { HX_NAT, HX_HARD, HX_SOFT };
static const uint8_t HX_BASE[3] = {0, 7, 5};    /* C, G, F */

#define SMQ 5u
typedef struct {
    uint8_t ph[SMQ], sub[SMQ], ms[SMQ];          /* the syllable's elements; the last (the vowel) held */
    uint8_t n, i, vow, coda, gate, rel;
    int32_t left, tot;
    int32_t cf[3], tf[3];
    int32_t cav, caf, cah, cff, cfb, tav, taf, tah, tff, tfb, frate;
    int32_t scoop;                               /* the onset's pitch, 1/16 st x 256, rising to the note */
    uint32_t age;                                /* samples since the note (the vibrato comes in) */
    uint32_t tune;                               /* TUNE: the note's pitch, Q16 */
    spv_t syn;
} smv_t;
typedef struct {
    smv_t v[NVOICE];
    uint32_t vph;
    uint8_t hex, prev, iv, gated;                /* GUIDO: the hexachord, the last note (over do); the ison's voice */
    uint32_t quiet;                              /* samples since a key was held (GUIDO starts again: natural) */
    const char *name;                            /* the syllable last sung (the screen) */
    uint8_t vow;                                 /* .. its vowel */
    uint8_t nsung, shp[8];                       /* the syllables sung so far (wraps), the last ones' shapes (the screen:
                                                  * esper_scene.c, each a shape note from her lips) */
    /* the ison: its two singers (the root's, the fifth's), its pulses' phases, its level, the wheel's wander */
    smv_t is[2];
    uint8_t igate;
    uint32_t iph[3], inz;
    int32_t iamp, iwand, iwv;
} sm_t;
ENG_MEM_FITS("SOLMIZED", sizeof(sm_t));
static sm_t *sm_of(const track_t *t) { return (sm_t *)ENG_MEM(t - trk); }

/* do's pitch class (0..11, C 0) for the track's ROOT, SCALE and DO */
static uint32_t sm_doh(const track_t *t)
{
    const int16_t *p = t->p;
    uint32_t sc = (uint32_t)p[P_SCALE], d = (uint32_t)clamp(p[P_E5], 0, SMD_N_ - 1);
    if (d == SMD_FIXED)
        return 0u;
    return (uint32_t)(p[P_ROOT] + (d == SMD_MOVE && (sc == 2u || sc == 6u || sc == 7u) ? 3 : 0) + 12) % 12u;
}
/* the note's pitch under TUNE, Q16 (1.0 = equal temperament); ROOT in tune */
static uint32_t sm_tune(const track_t *t, uint32_t note)
{
    uint32_t tu = (uint32_t)clamp(t->p[P_E6], 0, SMT_N_ - 1), o = tu == SMT_KIRN ? 0u : sm_doh(t);
    int32_t c = SMTUNE[tu][(note + 120u - o) % 12u] - SMTUNE[tu][((uint32_t)t->p[P_ROOT] + 120u - o) % 12u];
    if (tu != SMT_EQUAL)                         /* (in TEMP's place: its offset undone) */
        c -= TEMPER[(uint32_t)t->p[P_TEMP] & 3u][(note + 120u - (uint32_t)t->p[P_ROOT] % 12u) % 12u];
    return (uint32_t)(65536 + c * 3785 / 1000);  /* (2^(c / 12000): its first-order term, ~0.3 cent off at 33 cents) */
}
static int sm_hexdeg(uint32_t h, uint32_t r)    /* r's degree in hexachord h (0 ut .. 5 la), -1: not in it */
{
    static const int8_t D[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, -1};
    return D[(r + 12u - HX_BASE[h]) % 12u];
}
static const smsyl_t *sm_guido(sm_t *s, uint32_t r)
{
    uint32_t h, best = 3u;
    int d = sm_hexdeg(s->hex, r);
    if (d < 0 && (r + 12u - HX_BASE[s->hex]) % 12u == 10u) {
        s->prev = (uint8_t)r;                    /* one above la: fa */
        return &SMHEX[3];
    }
    if (d < 0) {                                 /* a mutation: the hexachord that holds it (and the last note) */
        for (h = 0; h < 3u; h++)
            if (sm_hexdeg(h, r) >= 0 && (best == 3u || (sm_hexdeg(h, s->prev) >= 0 && sm_hexdeg(best, s->prev) < 0)))
                best = h;
        s->prev = (uint8_t)r;
        if (best == 3u)                          /* in none: musica ficta, a sharp mi, a flat fa */
            return &SMHEX[r == 3u || r == 10u ? 3 : 2];
        s->hex = (uint8_t)best;
        d = sm_hexdeg(best, r);
    }
    s->prev = (uint8_t)r;
    return &SMHEX[d];
}
static const smsyl_t *sm_syl(track_t *t, uint32_t note)
{
    sm_t *s = sm_of(t);
    uint32_t sys = (uint32_t)clamp(t->p[P_E4], 0, SM_N_ - 1), r = (note + 120u - sm_doh(t)) % 12u;
    return sys == SM_GUIDO ? sm_guido(s, r) : &SMSYL[sys][r];
}

static void sm_add(smv_t *w, uint32_t ph, uint32_t sub, uint32_t ms)
{
    if (w->n < SMQ)
        w->ph[w->n] = (uint8_t)ph, w->sub[w->n] = (uint8_t)sub, w->ms[w->n] = (uint8_t)(ms > 255u ? 255u : ms), w->n++;
}
static void sm_cons(smv_t *w, uint32_t ph, int before_vowel)   /* a consonant's elements (sung: shorter than spoken) */
{
    const sph_t *P = &SPH[ph];
    uint32_t ms = P->dur * 88u / 100u;
    if (ph == XP_SIL)
        return;
    if (P->cls == SP_PLO || P->cls == SP_AFF) {
        sm_add(w, ph, XS_CLOS, ms * 2u / 3u);
        sm_add(w, ph, XS_BURST, P->cls == SP_AFF ? P->loc : 9u);
        if (P->asp && before_vowel && P->cls == SP_PLO)
            sm_add(w, ph, XS_ASP, P->asp * 2u / 3u);
    } else
        sm_add(w, ph, XS_MAIN, ms);
}
#define SM_VOWEL 0xFFu                           /* (sub: the vowel, held) */
#define SM_DONE 0xFEu                            /* (sub: after the coda, silent) */

/* a syllable begins: its consonant, then its vowel held (fresh: from silence, the tract at the vowel already) */
static void sm_begin(smv_t *w, const smsyl_t *y, int fresh, uint32_t seed)
{
    uint32_t k;
    if (fresh) {
        memset(w, 0, sizeof *w);
        w->syn.nz = 0x2545F491u ^ seed * 7919u;
        for (k = 0; k < 3u; k++)
            w->cf[k] = SMV[y->v][k] << 4;
    }
    w->n = w->i = 0, w->rel = 0, w->gate = 1, w->age = 0;
    sm_cons(w, y->c1, 1);
    sm_add(w, XP_SIL, SM_VOWEL, 255);
    w->vow = y->v, w->coda = y->coda;
    w->tot = w->left = (int32_t)(w->ms[0] * 441u / 10u);
    w->scoop = -(6 << 8);                        /* (from a little under the note) */
}
/* the shape note of a syllable (the screen): FASOLA's four (fa a right triangle, sol round, la square, mi a diamond) and
 * GUIDO's by their names; the others by the degree, Aikin's seven (do a triangle up, re a bowl, ti a cone) */
enum { SH_DO, SH_RE, SH_MI, SH_FA, SH_SOL, SH_LA, SH_TI };
static uint32_t sm_shape(const track_t *t, const smsyl_t *y, uint32_t note)
{
    static const uint8_t D7[12] = {SH_DO, SH_DO, SH_RE, SH_RE, SH_MI, SH_FA, SH_FA, SH_SOL, SH_SOL, SH_LA, SH_LA, SH_TI};
    uint32_t sys = (uint32_t)clamp(t->p[P_E4], 0, SM_N_ - 1);
    if (sys == SM_FASOLA || sys == SM_GUIDO)
        switch (y->name[0]) {
        case 'F': return SH_FA;
        case 'S': return SH_SOL;
        case 'L': return SH_LA;
        case 'M': return SH_MI;
        case 'R': return SH_RE;
        default: return SH_DO;
        }
    return D7[(note + 120u - sm_doh(t)) % 12u];
}
static void sm_note_on(track_t *t, voice_t *v)
{
    sm_t *s = sm_of(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    smv_t *w = &s->v[vi];
    const smsyl_t *y = sm_syl(t, v->note);
    sm_begin(w, y, !v->env && !v->env_out, vi);
    w->tune = sm_tune(t, v->note);
    s->name = y->name, s->vow = y->v;
    s->shp[s->nsung & 7u] = (uint8_t)sm_shape(t, y, v->note), s->nsung++;
}

/* the element's targets; the syllable's vowel is the one coming */
static void sm_targets(smv_t *w)
{
    uint32_t ph = w->ph[w->i], sub = w->sub[w->i];
    const uint16_t *N = SMV[w->vow];
    const sph_t *P = &SPH[ph];
    int32_t f1 = P->f1, f2 = P->f2, f3 = P->f3;
    w->tav = w->taf = w->tah = 0;
    w->frate = 5500;
    if (sub == SM_VOWEL) {
        f1 = N[0], f2 = N[1], f3 = N[2];
        w->tav = 255 * 128, w->frate = 2600;
    } else if (sub == SM_DONE) {
        w->frate = 1200;
        return;
    } else
        switch (P->cls) {
        case SP_GLI: case SP_LIQ:
            w->tav = P->av * 128, w->frate = 3800;
            break;
        case SP_NAS:
            w->tav = P->av * 128, w->frate = 6000;
            break;
        case SP_FRI:
            w->tav = P->av * 100, w->taf = P->af * 128, w->tff = P->ff * 1600, w->tfb = P->fbw * 1600;
            break;
        case SP_PLO: case SP_AFF:
            if (sub == XS_CLOS) {
                w->tav = P->av * 96, f1 = 200, f2 = P->cls == SP_PLO ? P->loc * 20 : f2;
                if (ph == XP_K || ph == XP_G)
                    f2 = N[1] > 1500 ? 2200 : 1300;
            } else if (sub == XS_BURST) {
                w->taf = P->af * 128, w->tff = P->ff * 1600, w->tfb = P->fbw * 1600, w->frate = 2000;
                w->tav = P->av * 64;
                f1 = 300, f2 = (f2 + N[1]) / 2, f3 = N[2];
            } else {
                f1 = N[0], f2 = N[1], f3 = N[2];
                w->tah = 175 * 128, w->frate = 7000;
            }
            break;
        default:
            w->frate = 1200;
            return;
        }
    w->tf[0] = f1 << 4, w->tf[1] = f2 << 4, w->tf[2] = f3 << 4;
}

/* a block of a syllable: let go, its coda; the next element when one is done; the tract and the gains glide */
static void sm_step(smv_t *w, uint32_t gate)
{
    int32_t blk = CTL;
    uint32_t k;
    if (w->gate && !gate && !w->rel) {
        w->rel = 1;
        if (w->coda != XP_SIL) {
            w->n = w->i = 0;
            sm_cons(w, w->coda, 0);
            sm_add(w, XP_SIL, SM_DONE, 255);
            w->tot = w->left = (int32_t)(w->ms[0] * 441u / 10u);
        }
    }
    w->gate = (uint8_t)gate;
    while (w->left <= 0 && w->i + 1u < w->n) {
        w->i++;
        w->tot = w->left = w->sub[w->i] >= SM_DONE ? 1 << 30 : (int32_t)(w->ms[w->i] * 441u / 10u);
        if (w->tot < blk)
            w->tot = w->left = blk;
    }
    sm_targets(w);
    w->left -= blk;
    for (k = 0; k < 3u; k++)
        w->cf[k] += (int32_t)(((int64_t)(w->tf[k] - w->cf[k]) * w->frate) >> 15);
    w->cav += ((w->tav - w->cav) * 9) >> 5;
    w->caf += ((w->taf - w->caf) * 12) >> 5;
    w->cah += ((w->tah - w->cah) * 9) >> 5;
    if (w->taf)
        w->cff = w->tff, w->cfb = w->tfb;
    w->scoop -= w->scoop / 10;
    if (w->age < 1u << 30)
        w->age += CTL;
}

static void sm_block(track_t *t)
{
    sm_t *s = sm_of(t);
    uint32_t i, gated = 0, mode = (uint32_t)clamp(t->p[P_E7], 0, SMI_N_ - 1);
    int32_t top = 0;
    s->vph += LFO_INC[clamp(52 + t->p[P_E2] / 8, 0, 127)] * (CTL / 4u);
    s->iv = NVOICE;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        if (!v->active)
            continue;
        if (s->iv == NVOICE)
            s->iv = (uint8_t)i;                  /* (the ison sounds in the first voice's render) */
        if (v->env_out > top)
            top = v->env_out;
        gated |= v->gate;
        sm_step(&s->v[i], v->gate);
    }
    s->gated = (uint8_t)gated;
    if (gated)
        s->quiet = 0;
    else if (s->quiet < 1u << 30 && (s->quiet += CTL) > 88200u)
        s->hex = HX_NAT;                         /* (two seconds of silence: GUIDO from the natural hexachord) */
    /* the ison's two singers, the root's (and the octave under it) and the fifth's: each sings its note's syllable,
     * from the first key after a silence (a phrase: its consonant again), held while keys are, its coda after */
    if (gated && !s->igate && mode) {
        uint32_t sys = (uint32_t)clamp(t->p[P_E4], 0, SM_N_ - 1), d = sm_doh(t), r = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
        for (i = 0; i < 2u; i++)
            sm_begin(&s->is[i], &SMSYL[sys][(r + 7u * i + 12u - d) % 12u], s->iamp < 64, 40u + i);
    }
    s->igate = (uint8_t)(gated && mode);
    for (i = 0; i < 2u; i++)
        sm_step(&s->is[i], s->igate);
    /* its level: the loudest voice's (it comes and goes with them); the wheel's wander */
    s->iamp += (top - s->iamp) >> 2;
    s->inz ^= s->inz << 13, s->inz ^= s->inz >> 17, s->inz ^= s->inz << 5;
    if (!s->inz)
        s->inz = 0x9E3779B9u;
    s->iwv += (((int32_t)(s->inz >> 24) - 128) - (s->iwand >> 4)) >> 3;
    s->iwand += s->iwv;
    s->iwand = clamp(s->iwand, -6000, 6000);
}

static const uint8_t SM_ISO_M[SMI_N_] = {0, 1, 3, 5, 7};   /* each ISON's pitches: 1 the root, 2 the fifth, 4 the octave
                                                           * under (the screen too) */
/* the ison, into the first voice's out (its level: the voices' loudest): the root's singer its root (and the octave
 * under: DEEP FULL), the fifth's its fifth (FIFTH FULL), each through its own tract (its syllable) */
static void sm_ison(track_t *t, sm_t *s, int32_t *out, uint32_t n, int32_t ratio)
{
    static const int8_t ISO_OFS[3] = {0, 7, -12};                     /* the pitches: root, fifth, the octave under */
    static const uint8_t ISO_SING[3] = {0, 1, 0};                     /* .. their singer */
    static const int32_t ISO_G[SMI_N_] = {0, 64000, 34000, 54000, 51000};   /* (Q15: the drone a little under a voice) */
    uint32_t mode = (uint32_t)clamp(t->p[P_E7], 0, SMI_N_ - 1), msk = SM_ISO_M[mode];
    uint32_t i, k, j, g, inc[3], te, tp, rp, rn, root = 48u + (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    int32_t a0 = s->iamp, gain, tilt = 6000 + t->p[P_E1] * 70, frc0 = 40 + t->p[P_E1] / 2;
    if (!mode || a0 < 8)
        return;
    for (j = 0; j < 3u; j++)
        if ((msk >> j) & 1u) {
            uint32_t nt = (uint32_t)((int32_t)root + ISO_OFS[j]);
            /* (each its tuning, the wheel's wander: a few cents, the fifth against the root a little) */
            inc[j] = (uint32_t)(((uint64_t)pitch_inc((int32_t)nt * 16) * sm_tune(t, nt)) >> 16) +
                     (uint32_t)(((int64_t)pitch_inc((int32_t)nt * 16) * (s->iwand * (int32_t)(j + 1u))) >> 26);
        }
    gain = (int32_t)(((int64_t)ISO_G[mode] * (32768 + (s->iwand >> 2))) >> 15);   /* (and its loudness) */
    te = (uint32_t)(60000 - t->p[P_E1] * 160) << 16, tp = (te >> 8) * 166u;   /* (the voices' glottal pulse and BRIGHT:
                                                     * the same singers, a little more open) */
    rp = (1u << 30) / ((tp >> 16) | 1u), rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    for (g = 0; g < 2u; g++) {
        smv_t *W = &s->is[g];
        spv_t *w = &W->syn;
        fres_t r[3], rf;
        int32_t lp = w->lp, av = W->cav, ah = W->cah, frc = (W->caf * frc0) >> 6;
        uint32_t nz = w->nz;
        if (!(msk & (g ? 2u : 5u)) || (av < 64 && ah < 64 && W->caf < 64))
            continue;
        for (k = 0; k < 3u; k++)                 /* (wide: as loud on any note) */
            fres_coef(&r[k], (uint32_t)clamp((int32_t)(((int64_t)W->cf[k] * ratio) >> 16), 120 * 16, 7400 * 16),
                      (uint32_t)((k ? 200 : 150) << 4));
        fres_coef(&rf, (uint32_t)clamp((int32_t)(((int64_t)W->cff * (ratio + 65536) / 2) >> 16), 800 * 16, 7600 * 16),
                  (uint32_t)clamp(W->cfb, 300 * 16, 5000 * 16));
        for (i = 0; i < n; i++) {
            int32_t e = 0, a, nzs, fr, y;
            for (j = 0; j < 3u; j++)             /* its pulses */
                if (((msk >> j) & 1u) && ISO_SING[j] == g) {
                    uint32_t p = s->iph[j];
                    if (p < tp)
                        e += (sine_i(((p >> 16) * rp) << 1) * 17644) >> 15;
                    else if (p < te)
                        e -= sine_i(((p - tp) >> 16) * rn);
                    e += blep(p - te, inc[j]) >> 1;
                    s->iph[j] = p + inc[j];
                }
            lp += ((e - lp) * tilt) >> 14;
            nz ^= nz << 13, nz ^= nz >> 17, nz ^= nz << 5;
            nzs = (int32_t)(nz >> 16) - 32768;
            a = (int32_t)(((int64_t)lp * av) >> 15) + (int32_t)(((int64_t)nzs * ah) >> 16);
            a = (int32_t)(((int64_t)a * gain) >> 15) << 6;
            for (k = 0; k < 3u; k++) {
                a = (int32_t)(((int64_t)r[k].a * a + (int64_t)r[k].b * w->y[k][0] + (int64_t)r[k].c * w->y[k][1] + (1 << 29)) >> 30);
                w->y[k][1] = w->y[k][0];
                w->y[k][0] = a = clamp(a, -(1 << 28), 1 << 28);
            }
            fr = nzs - w->nprev;                 /* its consonants' noise (fa, sol, zo ..) */
            w->nprev = nzs;
            fr = (int32_t)(((int64_t)fr * frc) >> 15);
            fr = (int32_t)(((int64_t)rf.a * fr + (int64_t)rf.b * w->fy[0] + (int64_t)rf.c * w->fy[1] + (1 << 29)) >> 30);
            w->fy[1] = w->fy[0];
            w->fy[0] = fr = clamp(fr, -(1 << 26), 1 << 26);
            /* (the lips: a first difference, as the voices') */
            y = (int32_t)(((int64_t)a * 15000 + (int64_t)(a - w->ya) * 15000 * 9) >> 21) +
                (int32_t)(((int64_t)(fr >> 3) * gain) >> 15);
            w->ya = a;
            y = soft_knee(clamp(y, -200000, 200000), 24000);
            out[i] += mulq15(mulq15(y, a0), VOICE_FS) >> 1;
        }
        w->lp = lp, w->nz = nz;
    }
}

static void sm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    sm_t *s = sm_of(t);
    smv_t *W = &s->v[(uint32_t)(v - t->v) % NVOICE];
    spv_t *w = &W->syn;
    const int16_t *p = t->p;
    uint32_t i, k, te, tp, rp, rn, inc, ph = w->ph, nz = w->nz;
    int32_t bright = p[P_E1], brth = p[P_E3], vibd, ratio, f[5], b[5], oq, tilt, lp = w->lp, gv, gn, og, frc;
    int32_t av = W->cav, ah = W->cah, af = W->caf, st16;
    fres_t r[5], rf;
    /* the pitch: the note, its tuning, the scoop, the vibrato (it comes in after a quarter second), the jitter */
    vibd = p[P_E2] * 3 / 8;                      /* (1/16 st: 127 ~ 3 semitones wide) */
    if (W->age < 26460u)                         /* (none for 0.25 s, then in over 0.35 s) */
        vibd = vibd * (int32_t)(W->age > 11025u ? (W->age - 11025u) >> 6 : 0u) / 241;
    st16 = (W->scoop >> 8) + ((osc_sine(s->vph + (uint32_t)(v - t->v) * 0x2F000000u) * vibd) >> 15) + w->jit;
    inc = (uint32_t)(((uint64_t)m->inc * fmt_ratio(st16)) >> 16);
    inc = (uint32_t)(((uint64_t)inc * (W->tune ? W->tune : 65536u)) >> 16);
    ratio = (int32_t)fmt_ratio(p[P_E0] * 16);    /* SHIFT: the tract's size */
    for (k = 0; k < 3u; k++)
        f[k] = (int32_t)(((int64_t)W->cf[k] * ratio) >> 16);
    f[3] = (int32_t)(((int64_t)(3500 << 4) * ratio) >> 16), f[4] = (int32_t)(((int64_t)(4300 << 4) * ratio) >> 16);
    b[0] = 70 << 4, b[1] = 90 << 4, b[2] = 140 << 4, b[3] = 220 << 4, b[4] = 280 << 4;
    if (W->sub[W->i] < SM_DONE && SPH[W->ph[W->i]].cls == SP_NAS)
        b[0] = 140 << 4, b[1] = 200 << 4;
    for (k = 0; k < 5u; k++) {
        f[k] = clamp(f[k], 120 * 16, 7400 * 16);
        fres_coef(&r[k], (uint32_t)f[k], (uint32_t)b[k]);
    }
    fres_coef(&rf, (uint32_t)clamp((int32_t)(((int64_t)W->cff * (ratio + 65536) / 2) >> 16), 800 * 16, 7600 * 16),
              (uint32_t)clamp(W->cfb, 300 * 16, 5000 * 16));
    /* the source: BRIGHT presses the glottis (a shorter open phase, a brighter tilt) */
    oq = 58000 - bright * 160 + (p[P_E0] > 0 ? p[P_E0] * 700 : 0);
    tilt = 6000 + bright * 70;
    te = (uint32_t)oq << 16;
    tp = (te >> 8) * 166u;
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - brth * brth;
    gn = brth * 120 + (ah >> 1);
    og = 15000;
    frc = af * (40 + bright / 2) >> 6;           /* (the consonants: crisper the brighter) */
    for (i = 0; i < n; i++) {
        int32_t e, x, a, y, nzs, fr;
        if (ph < tp)
            e = (sine_i(((ph >> 16) * rp) << 1) * 17644) >> 15;
        else if (ph < te)
            e = -sine_i(((ph - tp) >> 16) * rn);
        else
            e = 0;
        e += blep(ph - te, inc) >> 1;
        lp += ((e - lp) * tilt) >> 14;
        e = (lp * (32768 - w->shim)) >> 15;
        nz ^= nz << 13, nz ^= nz >> 17, nz ^= nz << 5;
        nzs = (int32_t)(nz >> 16) - 32768;
        x = (int32_t)(((int64_t)e * av) >> 15) * gv >> 15;
        x += (int32_t)(((int64_t)nzs * gn) >> 15) * av / 32768;
        x += (int32_t)(((int64_t)nzs * ah) >> 16);
        a = x << 6;
        for (k = 0; k < 5u; k++) {
            a = (int32_t)(((int64_t)r[k].a * a + (int64_t)r[k].b * w->y[k][0] + (int64_t)r[k].c * w->y[k][1] + (1 << 29)) >> 30);
            w->y[k][1] = w->y[k][0];
            w->y[k][0] = a = clamp(a, -(1 << 28), 1 << 28);
        }
        fr = nzs - w->nprev;
        w->nprev = nzs;
        fr = (int32_t)(((int64_t)fr * frc) >> 15);
        fr = (int32_t)(((int64_t)rf.a * fr + (int64_t)rf.b * w->fy[0] + (int64_t)rf.c * w->fy[1] + (1 << 29)) >> 30);
        w->fy[1] = w->fy[0];
        w->fy[0] = fr = clamp(fr, -(1 << 26), 1 << 26);
        y = (int32_t)(((int64_t)a * og + (int64_t)(a - w->ya) * og * 9) >> 21) + (fr >> 3);
        w->ya = a;
        y = soft_knee(clamp(y, -200000, 200000), 24000);
        ph += inc;
        if (ph < inc) {                          /* a new period: a little jitter and shimmer (a live voice) */
            w->jit = (int32_t)((nz >> 20) % 3u) - 1;
            w->shim = (int32_t)((nz >> 8) % 400u);
        }
        out[i] += voice_amp(y, m, i) >> 1;      /* (a sung vowel is loud: -12 dB of VOICE's) */
    }
    w->ph = ph, w->nz = nz, w->lp = lp;
    if ((uint32_t)(v - t->v) == s->iv)
        sm_ison(t, s, out, n, ratio);
}

static const preset_t SOLMI_PRESETS[] = {
    /* SHIFT BRIGHT VIB BRTH | SYSTEM DO TUNE ISON */
    {"SACRED HARP", {0, 110, 6, 6, SM_FASOLA, SMD_MOVE, SMT_EQUAL, SMI_OFF}, {2, 20, 127, 30}, 0, 0, FX(0, 10, 0, 45)},
    {"HARP DRONE", {0, 118, 8, 8, SM_FASOLA, SMD_MOVE, SMT_EQUAL, SMI_FULL}, {2, 20, 127, 40}, 0, 0, FX(0, 10, 0, 55)},
    {"SINGING SCHL", {2, 80, 14, 10, SM_AIKIN, SMD_MOVE, SMT_EQUAL, SMI_OFF}, {3, 20, 127, 35}, 0, 0, FX(0, 15, 0, 55)},
    {"TONIC SOL-FA", {4, 60, 22, 14, SM_CURWEN, SMD_MOVE, SMT_JUST, SMI_OFF}, {4, 20, 127, 40}, 0, 0, FX(0, 20, 0, 60)},
    {"CONVENT", {7, 70, 18, 20, SM_CURWEN, SMD_MOVE, SMT_JUST, SMI_OFF}, {5, 20, 127, 45}, 0, 0, FX(0, 25, 10, 75)},
    {"ABBEY", {-3, 40, 4, 14, SM_GUIDO, SMD_FIXED, SMT_PYTH, SMI_OFF}, {8, 20, 127, 60}, 0, 0, FX(0, 10, 0, 115)},
    {"ORGANUM", {-4, 50, 3, 12, SM_GUIDO, SMD_FIXED, SMT_PYTH, SMI_FIFTH}, {8, 20, 127, 60}, 0, 0, FX(0, 10, 0, 110)},
    {"GRAUN", {3, 70, 40, 8, SM_GRAUN, SMD_MOVE, SMT_KIRN, SMI_OFF}, {3, 20, 127, 40}, 0, 0, FX(0, 20, 10, 70)},
    {"BYZANTINE", {-4, 55, 10, 12, SM_BYZ, SMD_MOVE, SMT_MORIA, SMI_ISON}, {10, 20, 127, 70}, 0, 0, FX(0, 10, 0, 110)},
    {"DEEP ISON", {-6, 50, 6, 18, SM_BYZ, SMD_MOVE, SMT_MORIA, SMI_DEEP}, {12, 20, 127, 80}, 0, 0, FX(0, 10, 0, 118)},
};
static const engine_t ENG_SOLMI = {
    .name = "SOLMIZED",
    .knobs = (const uint8_t[8]){4, 5, 6, 7, 0, 1, 3, 2},   /* (ESPER: K1..K8's order, core.h) */
    .page_title = {"VOICES", "SYSTEM"},
    .edit = {
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"PRESS", F_PCT, 0, 127, 80, 0, 0},     /* (BRIGHT: the glottis pressed) */
        {"VIB", F_PCT, 0, 127, 12, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"SOLFA", F_ENUM, 0, SM_N_ - 1, 0, N_SMSYS, 0},   /* (the SYSTEM) */
        {"DO", F_ENUM, 0, SMD_N_ - 1, 0, N_SMDO, 0},
        {"TUNE", F_ENUM, 0, SMT_N_ - 1, 0, N_SMTUNE, 0},
        {"ISON", F_ENUM, 0, SMI_N_ - 1, 0, N_SMISON, 0},
    },
    .presets = SOLMI_PRESETS,
    .npresets = NELEM(SOLMI_PRESETS),
    .note_on = sm_note_on,
    .render = sm_render,
    .block = sm_block,
    .knob = {P_E4, P_E0, P_E1, P_E7},
    .poly = 4,                                   /* (four parts, as shape-note singing is; VOICE's and CHOIR's cost) */
    .mem = sizeof(sm_t),
};
