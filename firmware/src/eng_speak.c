/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER VOICE (2026-11-21): it talks. A speaking engine for the SMK-37: it tells stories, prays, invokes the dark
 * mothers, begs, chants litanies and cries out, in English, on the notes the keys hold.
 *
 * WORDS (esper_lex.h, tools/gen_speak.py): a lexicon of ~430 words, each with its ARPAbet pronunciation and stress,
 * their kinds (things, the body, places, deeds past and bare, commands, the spirits and their ranks, the dark mothers)
 * and a grammar of sentence templates for each TEXT. A sentence is made when the last one is said: a template, its
 * slots filled at random; a STORY keeps its character, its place, its goddess and its spirit for a few sentences (so it
 * holds together as a story), then begins another ("once, in the ..."). Every SEED a different telling.
 *
 * SPEECH: each word's phonemes, the plosives as a closure, a burst and (p t k) aspiration; durations after Klatt's
 * rules, simplified (each phoneme's own, a stressed vowel longer, a function word shorter, the last syllable before a
 * pause longer), the pauses at , . ! ...; and its melody: a declination over the sentence, an accent on each content
 * word's stressed syllable, a fall at a full stop, a rise at a comma. The track speaks while a key is held and stops
 * at the end of the word when it is let go; the next key goes on from there. RATE 0: one word a note (sequenced).
 *
 * SOUND: a cascade formant synthesizer after Klatt (1980), as VOICE's vowels (eng_formant.c: the glottal pulse, the
 * resonators): F1..F3 move between the phonemes' targets (one-pole glides, fast for consonants, slower for vowels; the
 * diphthongs glide through their two targets), F4 F5 fixed; aspiration noise into the cascade (h, after p t k);
 * frication (s sh f th, the bursts) first-difference noise through its own resonator, in parallel. STYLE sets the
 * speaker: SPEAK, CHANT (a reciting tone, the vowels long), PLEAD (high, trembling), SCREAM (an octave up, the mouth
 * spread, torn), GROWL (an octave and more down, the tract longer, the pulse doubled: subharmonics), MOAN (slow, glides,
 * breath), WHISPER (no voice: the breath through the tract). RASP the roughness (jitter, shimmer, the doubled pulse),
 * BRTH the breath, SHIFT the tract's size (a doll's .. a beast's), MELOD how far the melody moves.
 * State: the track's (spk_t, in the part's engine memory), the voices of a track say the same words (a choir) */
#include "esper_lex.h"

enum { SP_VOW, SP_DIP, SP_GLI, SP_LIQ, SP_NAS, SP_FRI, SP_PLO, SP_AFF, SP_ASP, SP_SIL };
typedef struct {
    uint16_t f1, f2, f3;         /* targets, Hz (adult male); a diphthong's first */
    uint16_t e1, e2, e3;         /* a diphthong's second (0: none) */
    uint8_t cls;
    uint8_t av, af;              /* voicing (a plosive: its voice bar), frication (a plosive: its burst), /255 */
    uint8_t ff, fbw;             /* the frication's centre and bandwidth, /100 Hz */
    uint8_t dur;                 /* ms (a plosive: its closure) */
    uint8_t loc;                 /* a plosive: F2's locus, /20 Hz; an aspiration's length (p t k), ms in asp */
    uint8_t asp;
} sph_t;
/* after Klatt (1980) and Peterson & Barney (1952) (adult male): the vowels' formants, the consonants' loci and spectra */
static const sph_t SPH[LX_NPH] = {
    [XP_SIL] = {0, 0, 0, 0, 0, 0, SP_SIL, 0, 0, 0, 0, 60, 0, 0},
    [XP_AA] = {700, 1220, 2600, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 130, 0, 0},
    [XP_AE] = {640, 1660, 2430, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 130, 0, 0},
    [XP_AH] = {620, 1220, 2550, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 90, 0, 0},
    [XP_AO] = {600, 990, 2570, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 130, 0, 0},
    [XP_AW] = {660, 1230, 2550, 430, 940, 2350, SP_DIP, 255, 0, 0, 0, 165, 0, 0},
    [XP_AX] = {500, 1400, 2400, 0, 0, 0, SP_VOW, 230, 0, 0, 0, 55, 0, 0},
    [XP_AY] = {680, 1200, 2550, 400, 1900, 2550, SP_DIP, 255, 0, 0, 0, 170, 0, 0},
    [XP_EH] = {530, 1690, 2500, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 100, 0, 0},
    [XP_ER] = {470, 1270, 1560, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 120, 0, 0},
    [XP_EY] = {480, 1750, 2520, 330, 2200, 2650, SP_DIP, 255, 0, 0, 0, 140, 0, 0},
    [XP_IH] = {400, 1800, 2570, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 85, 0, 0},
    [XP_IY] = {300, 2250, 2980, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 115, 0, 0},
    [XP_OW] = {550, 1100, 2300, 440, 880, 2300, SP_DIP, 255, 0, 0, 0, 145, 0, 0},
    [XP_OY] = {550, 960, 2400, 360, 1850, 2450, SP_DIP, 255, 0, 0, 0, 180, 0, 0},
    [XP_UH] = {450, 1100, 2350, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 85, 0, 0},
    [XP_UW] = {330, 1150, 2250, 0, 0, 0, SP_VOW, 255, 0, 0, 0, 115, 0, 0},
    [XP_B] = {200, 800, 2200, 0, 0, 0, SP_PLO, 60, 70, 15, 25, 55, 40, 0},
    [XP_CH] = {300, 1840, 2750, 0, 0, 0, SP_AFF, 0, 230, 28, 12, 50, 90, 70},
    [XP_D] = {200, 1700, 2600, 0, 0, 0, SP_PLO, 60, 110, 40, 25, 45, 85, 0},
    [XP_DH] = {400, 1600, 2600, 0, 0, 0, SP_FRI, 170, 45, 45, 35, 45, 0, 0},
    [XP_F] = {340, 1100, 2080, 0, 0, 0, SP_FRI, 0, 110, 70, 50, 100, 0, 0},
    [XP_G] = {200, 2000, 2500, 0, 0, 0, SP_PLO, 60, 130, 22, 12, 55, 100, 0},
    [XP_HH] = {0, 0, 0, 0, 0, 0, SP_ASP, 0, 0, 0, 0, 60, 0, 0},
    [XP_JH] = {260, 1840, 2750, 0, 0, 0, SP_AFF, 110, 170, 27, 12, 45, 90, 55},
    [XP_K] = {300, 2000, 2500, 0, 0, 0, SP_PLO, 0, 210, 22, 12, 65, 100, 55},
    [XP_L] = {320, 1050, 2880, 0, 0, 0, SP_LIQ, 215, 0, 0, 0, 65, 0, 0},
    [XP_M] = {270, 1100, 2150, 0, 0, 0, SP_NAS, 175, 0, 0, 0, 70, 0, 0},
    [XP_N] = {270, 1600, 2600, 0, 0, 0, SP_NAS, 175, 0, 0, 0, 60, 0, 0},
    [XP_NG] = {270, 2000, 2500, 0, 0, 0, SP_NAS, 165, 0, 0, 0, 70, 0, 0},
    [XP_P] = {300, 800, 2200, 0, 0, 0, SP_PLO, 0, 100, 12, 30, 65, 40, 45},
    [XP_R] = {330, 1060, 1380, 0, 0, 0, SP_LIQ, 215, 0, 0, 0, 65, 0, 0},
    [XP_S] = {320, 1390, 2530, 0, 0, 0, SP_FRI, 0, 255, 62, 25, 110, 0, 0},
    [XP_SH] = {300, 1840, 2750, 0, 0, 0, SP_FRI, 0, 255, 28, 12, 115, 0, 0},
    [XP_T] = {300, 1800, 2600, 0, 0, 0, SP_PLO, 0, 170, 45, 25, 55, 90, 50},
    [XP_TH] = {320, 1290, 2540, 0, 0, 0, SP_FRI, 0, 70, 60, 50, 90, 0, 0},
    [XP_V] = {220, 1100, 2080, 0, 0, 0, SP_FRI, 165, 60, 70, 45, 60, 0, 0},
    [XP_W] = {290, 610, 2150, 0, 0, 0, SP_GLI, 215, 0, 0, 0, 60, 0, 0},
    [XP_Y] = {260, 2070, 3020, 0, 0, 0, SP_GLI, 215, 0, 0, 0, 55, 0, 0},
    [XP_Z] = {320, 1390, 2530, 0, 0, 0, SP_FRI, 140, 160, 62, 25, 85, 0, 0},
    [XP_ZH] = {300, 1840, 2750, 0, 0, 0, SP_FRI, 140, 170, 28, 12, 80, 0, 0},
};
static int sp_vowel(uint32_t p) { return SPH[p].cls == SP_VOW || SPH[p].cls == SP_DIP; }

/* STYLE: the speaker. pit: semitones from the note; mel: the melody's depth /64; dur: the vowels' length /64, cdur the
 * consonants'; rasp, brth added to the knobs; sh: semitones to the tract; f1: F1 raised (the mouth spread) /64; vib:
 * vibrato depth (1/16 st) and rate (LFO_INC index); glide: the pitch's glide (/16, slower higher); force: the
 * consonants' noise /64; av: the voice /64 (WHISPER: none) */
enum { ST_SPEAK, ST_CHANT, ST_PLEAD, ST_SCREAM, ST_GROWL, ST_MOAN, ST_WHISPER, ST_SING, ST_N_ };
static const char *const N_STYLE[ST_N_] = {"SPEAK", "CHANT", "PLEAD", "HOWL", "GROWL", "MOAN", "WHSPR", "SING"};
static const struct { int8_t pit, sh; uint8_t mel, dur, cdur, rasp, brth, f1, vib, vrate, glide, force, av; } SPSTY[ST_N_] = {
    /* SPEAK   */ {0, 0, 64, 64, 64, 0, 0, 0, 0, 40, 3, 64, 64},
    /* CHANT   */ {0, 0, 10, 110, 60, 0, 6, 0, 3, 45, 2, 56, 64},
    /* PLEAD   */ {3, 1, 100, 80, 64, 12, 30, 2, 7, 92, 4, 60, 64},
    /* SCREAM  */ {12, 2, 52, 150, 70, 80, 40, 22, 12, 78, 3, 80, 64},
    /* GROWL   */ {-15, -4, 30, 90, 70, 120, 35, 0, 2, 30, 3, 72, 64},
    /* MOAN    */ {0, 0, 120, 170, 45, 10, 70, 6, 5, 40, 9, 24, 64},
    /* WHISPER */ {0, 0, 40, 72, 64, 0, 127, 0, 0, 40, 3, 60, 0},
    /* SING    */ {0, 0, 0, 64, 64, 0, 0, 0, 0, 54, 2, 60, 64},   /* (a syllable a note: sp_sing, below) */
};

#define SPK_Q 300u                               /* a sentence's elements, at most */
#define SPK_NW 40u                               /* .. its words */
enum { XS_MAIN, XS_CLOS, XS_BURST, XS_ASP, XS_PAUSE };
#define XF_WORD 1u                               /* a word's first element */
#define XF_END 2u                                /* the sentence's last */
#define XF_HOLD 4u                               /* SING: a syllable's vowel, held while the note is */
typedef struct { uint8_t ph, sub, dur, flg; int16_t pit; uint16_t word; } sq_t;
typedef struct {                                 /* a voice's synthesizer */
    int32_t y[5][2], fy[2], lp, nprev, ya;
    uint32_t ph;
    int32_t jit, shim;
    uint8_t sub;
    uint32_t nz;
} spv_t;
typedef struct {
    sq_t q[SPK_Q];
    uint16_t qn, qi;
    int32_t left, tot;                           /* the element's samples left, its length */
    int32_t cf[3], tf[3];                        /* formants now and their targets, Hz x 16 */
    int32_t cav, caf, cah, cff, cfb;             /* gains Q15; the frication's centre and band, Hz x 16 */
    int32_t tav, taf, tah, tff, tfb;
    int32_t cpit, tpit;                          /* the melody, 1/16 semitone x 256 */
    int32_t frate;                               /* the formants' glide now (Q15 a block) */
    uint32_t rs;                                 /* the generator's randomness */
    uint16_t nsent;                              /* sentences said in the story */
    uint16_t m_char, m_place, m_god, m_dem;      /* the story's own */
    uint8_t run, stop, gate, txt, seed, sty, wordmode, lasttpl;
    uint16_t word;                               /* the word sounding (the screen) */
    uint32_t vph;                                /* the vibrato's phase */
    /* SING (2026-12-03): a syllable a note */
    uint16_t lyi;                                /* the next syllable's start in the lyric */
    uint8_t rel, lastnote, held, ncoda;          /* (released; the note; holding the vowel; the coda's phonemes) */
    uint8_t coda[4];                             /* the sounding syllable's coda (a slur plays it before the next) */
    uint8_t lyb[160];                            /* the TEXT's sentence as syllables (no lyric given) */
    uint8_t ptxt;                                /* the family a line is made from (CUTUP: its source's words) */
    uint8_t lgen;                                /* LYRIC: ly_gen when it last started anew */
    spv_t v[NVOICE];
} spk_t;
/* SING (2026-12-03; the user chose "ahead" by ear over "as spoken", "tight" and "a singer's"): a syllable a note:
 * its onset squeezed into SP_ONSET ms, its vowel held as long as the note, let go: the vowel's end, its coda. The
 * sequencer plays a SING track's notes early by spk_sing_lead (seq.c), so each vowel lands on its step; the keys
 * play them as pressed (the onset then just after: "tight"). The lyric: spk_lyric when given (phonemes, 0xFE between
 * syllables, 0xFF its end: a test's; the phone's, later), else the TEXT's sentences, made syllables (sp_fill) */
static const uint8_t *spk_lyric;
#define SP_ONSET 45u                             /* ms: an onset at most */
#define SP_CODA 150u                             /* /256: a coda before the next syllable, quick */
ENG_MEM_FITS("VOICE (speech)", sizeof(spk_t));
static spk_t *spk_of(const track_t *t) { return (spk_t *)ENG_MEM(t - trk); }
static uint32_t sp_rnd(spk_t *s) { s->rs ^= s->rs << 13; s->rs ^= s->rs >> 17; s->rs ^= s->rs << 5; return s->rs; }
/* a word for the slot: the SEED's topic's (SEED / 16: GRAVE FLESH RITE CROW DOLL WYRM GLORY; ALL, or a slot the topic
 * has none of: any) */
static uint32_t sp_pick(spk_t *s, uint32_t slot)
{
    uint32_t t = (s->seed & 127u) / 16u, a = LX_CATOFS[slot], b = LX_CATOFS[slot + 1u], x = s->ptxt % LX_NTXT;
    uint32_t xa = LX_XCATOFS[x][slot], xb = LX_XCATOFS[x][slot + 1u];
    if (!(LX_TFLAG[x] & 16u) && xb > xa)             /* (2026-12-04: a new family's own words: WIZARD's wizards ..) */
        return LX_XCAT[xa + sp_rnd(s) % (xb - xa)];
    if (t && t < LX_NTOP && LX_TCATOFS[t][slot + 1u] > LX_TCATOFS[t][slot]) {
        a = LX_TCATOFS[t][slot], b = LX_TCATOFS[t][slot + 1u];
        return LX_TCAT[a + sp_rnd(s) % (b - a)];
    }
    if (xb > xa)                                     /* (the goddess texts, TALE: every word but the families' own) */
        return LX_XCAT[xa + sp_rnd(s) % (xb - xa)];
    return LX_CAT[a + sp_rnd(s) % (b - a)];
}

/* ---- a sentence: words, then its elements with their lengths and melody */
/* ---- LYRIC (2026-12-04): the lines written on the LYRIC page (esper_lyric.c), the project's (project.c): LY_NL lines
 * of LY_NW words, each 1 + the word | its END << 12 (1 , 2 . 3 !), 0 a gap. TEXT LYRIC says them in turn (a sentence a
 * line, a line's end its full stop), the empty lines passed over. ly_gen: bumped when the lyric changes or a word is
 * previewed (ly_prev, the page's PICK: said once, SPEAK for SING), and every VOICE track starts anew. ly_last: the last
 * sentence an ad-lib TEXT made (GRAB takes it into the lyric) */
#define LY_NL 8u
#define LY_NW 12u
static uint16_t ly_w[LY_NL][LY_NW];
static volatile uint8_t ly_gen;
static volatile uint16_t ly_prev = 0xFFFFu;
static uint16_t ly_last[SPK_NW];
static uint8_t ly_nlast;
static uint32_t ly_line(spk_t *s, uint16_t *w)   /* TEXT LYRIC: the next written line's words; none: a pause */
{
    uint32_t k, l = 0, i, n = 0;
    for (k = 0; k < LY_NL; k++) {
        l = (s->nsent + k) % LY_NL;
        for (i = 0; i < LY_NW && !ly_w[l][i]; i++)
            ;
        if (i < LY_NW)
            break;
    }
    if (k == LY_NL) {
        w[0] = 0xF002u;
        return 1;
    }
    s->nsent = (uint16_t)(l + 1u);
    for (i = 0; i < LY_NW && n + 2u < SPK_NW; i++) {
        uint32_t tk = ly_w[l][i], wd = (tk & 0xFFFu) - 1u;
        if (!tk || wd >= LX_NW)
            continue;
        w[n++] = (uint16_t)wd;
        if (tk >> 12)
            w[n++] = (uint16_t)(0xF000u + (tk >> 12));
    }
    if (!n || w[n - 1u] < 0xF000u)
        w[n++] = 0xF002u;
    return n;
}
static uint32_t sp_tpl(spk_t *s, uint16_t *w, uint32_t tp);
static uint32_t sp_cutup(spk_t *s, uint16_t *w);
static uint32_t sp_made(spk_t *s, uint16_t *w);
static uint32_t sp_words(spk_t *s, uint16_t *w)  /* the next sentence's words (0xF00x the pauses); their count */
{
    uint32_t n, i;
    if (ly_prev < LX_NW) {                           /* (the LYRIC page's PICK: the word, once) */
        w[0] = ly_prev, w[1] = 0xF002u;
        return 2;
    }
    if (LX_TFLAG[s->txt] & 32u)
        return ly_line(s, w);
    n = sp_made(s, w);
    for (i = 0; i < n; i++)                          /* (GRAB's: the line just made) */
        ly_last[i] = w[i];
    ly_nlast = (uint8_t)n;
    return n;
}
static uint32_t sp_made(spk_t *s, uint16_t *w)   /* an ad-lib TEXT's next sentence */
{
    uint32_t f = LX_TFIRST[s->txt], nt = LX_TFIRST[s->txt + 1u] - f, k, fl = LX_TFLAG[s->txt];
    s->ptxt = s->txt;
    if ((fl & 1u) && s->nsent >= 6u + s->rs % 3u)
        s->nsent = 0;                                /* (a story told: another) */
    if (s->nsent == 0u) {                            /* a story's (a prayer's ..) own: its character, its place .. */
        s->m_char = (uint16_t)sp_pick(s, LS_C), s->m_place = (uint16_t)sp_pick(s, LS_P);
        s->m_god = LX_SGOD[s->seed & 127u], s->m_dem = 0;   /* (one goddess a SEED: every {GOD} of the telling) */
    }
    if ((fl & 8u) && s->nsent) {                     /* CUTUP: its own line first, then the others' cut up */
        s->nsent++;
        return sp_cutup(s, w);
    }
    if (s->nsent == 0u && (fl & 2u))
        k = 0;                                       /* (it begins as such things begin) */
    else if (nt < 2u)
        k = 0;
    else {
        k = 1u + sp_rnd(s) % (nt - 1u);
        if (k == s->lasttpl && nt > 2u)
            k = 1u + (k % (nt - 1u));
        if (fl & 4u)                                 /* (LITANY, CRY, MANTRA, FILTH: any) */
            k = sp_rnd(s) % nt;
    }
    s->lasttpl = (uint8_t)k;
    s->nsent++;
    return sp_tpl(s, w, f + k);
}
/* CUTUP (2026-11-27, the shelved rework's): two lines of other families, sliced and folded together, Burroughs's way */
static uint32_t sp_cutup(spk_t *s, uint16_t *w)
{
    static const uint8_t SRC[4] = {TX_TALE, TX_WIZARD, TX_WIRES, TX_CUTUP};
    static uint16_t a[SPK_NW], b[SPK_NW];
    uint32_t sa = SRC[sp_rnd(s) % 3u], sb = SRC[sp_rnd(s) % 4u], na, nb, i = 0, j = 0, n = 0, c;
    s->ptxt = (uint8_t)sa;
    na = sp_tpl(s, a, LX_TFIRST[sa] + sp_rnd(s) % (uint32_t)(LX_TFIRST[sa + 1u] - LX_TFIRST[sa]));
    s->ptxt = (uint8_t)sb;
    nb = sp_tpl(s, b, LX_TFIRST[sb] + sp_rnd(s) % (uint32_t)(LX_TFIRST[sb + 1u] - LX_TFIRST[sb]));
    while ((i < na || j < nb) && n + 6u < SPK_NW) {
        for (c = 2u + sp_rnd(s) % 2u; c && i < na; i++)   /* (two or three of the one's words, then the other's) */
            if (a[i] < 0xF000u && (!n || w[n - 1u] != a[i]))   /* (never a word twice running) */
                w[n++] = a[i], c--;
        for (c = 2u + sp_rnd(s) % 2u; c && j < nb; j++)
            if (b[j] < 0xF000u && (!n || w[n - 1u] != b[j]))   /* (never a word twice running) */
                w[n++] = b[j], c--;
        if (sp_rnd(s) % 3u == 0u && n && w[n - 1u] < 0xF000u)
            w[n++] = 0xF001u;                        /* (a break, here and there) */
    }
    if (n && w[n - 1u] >= 0xF000u)
        n--;
    w[n++] = 0xF002u;
    s->ptxt = TX_CUTUP;
    return n;
}
static uint32_t sp_tpl(spk_t *s, uint16_t *w, uint32_t tp)   /* template tp's words, its slots filled */
{
    uint32_t i, n = 0, nf = 0;
    uint16_t fill[8];                                /* (the slots' words in order: MANTRA's call-backs) */
    for (i = LX_TOFS[tp]; LX_TOK[i] != 0xFFFFu && n < SPK_NW; i++) {   /* (0xFFFF ends a template) */
        uint32_t tk = LX_TOK[i];
        if (tk >= 0xF000u)                           /* a pause */
            w[n++] = (uint16_t)tk;
        else if (tk & 0x8000u) {
            uint32_t sl = tk & 0xFFu;
            if (sl >= LS_R1) {                       /* a call-back: the sentence's 1st .. 3rd slot word again */
                w[n++] = (uint16_t)(sl - LS_R1 < nf ? fill[sl - LS_R1] : sp_pick(s, LS_N));
                continue;
            }
            if (sl == LS_C || sl == LS_P || sl == LS_GOD)
                w[n] = (uint16_t)(sl == LS_C ? s->m_char : sl == LS_P ? s->m_place : s->m_god);
            else {                                   /* (not a word the sentence has had: "golden and golden") */
                uint32_t x = 0, tries = 4, j;
                do {
                    x = sp_pick(s, sl);
                    for (j = 0; j < nf && fill[j] != x; j++)
                        ;
                } while (j < nf && --tries);
                w[n] = (uint16_t)x;
            }
            if (nf < 8u)
                fill[nf++] = w[n];
            n++;
        } else
            w[n++] = (uint16_t)tk;
    }
    return n;
}
static void sp_add(spk_t *s, uint32_t ph, uint32_t sub, uint32_t ms, uint32_t flg, int32_t pit, uint32_t word)
{
    sq_t *e;
    if (s->qn >= SPK_Q)
        return;
    e = &s->q[s->qn++];
    e->ph = (uint8_t)ph, e->sub = (uint8_t)sub, e->dur = (uint8_t)(ms > 255u ? 255u : ms < 4u ? 4u : ms);
    e->flg = (uint8_t)flg, e->pit = (int16_t)pit, e->word = (uint16_t)word;
}
static void sp_sentence(spk_t *s, const int16_t *p)
{
    static uint16_t w[SPK_NW];
    uint32_t n = sp_words(s, w), i, j, nsyl = 0, syl = 0, sty = s->sty;
    int32_t mel = (int32_t)SPSTY[sty].mel * (p[P_E6] + 1) / 65, acc = 40 + (int32_t)(sp_rnd(s) % 24u);
    s->qn = s->qi = 0;
    for (i = 0; i < n; i++)                          /* (the syllables: the declination's length) */
        if (w[i] < 0xF000u)
            for (j = LX_OFS[w[i]]; j < LX_OFS[w[i] + 1u]; j++)
                nsyl += (LX_PH[j] >> 6) != 0u;
    for (i = 0; i < n; i++) {
        uint32_t wd = w[i], a, b, fn, first = 1;
        uint32_t nextp = i + 1u < n && w[i + 1u] >= 0xF000u ? w[i + 1u] : 0u;   /* a pause after this word */
        if (wd >= 0xF000u) {                         /* the pauses */
            static const uint16_t PMS[5] = {0, 170, 430, 380, 650};
            sp_add(s, XP_SIL, XS_PAUSE, PMS[wd & 7u] * 64u / 64u > 255u ? 255u : PMS[wd & 7u], XF_WORD, 0, 0xFFFFu);
            if (PMS[wd & 7u] > 255u)
                sp_add(s, XP_SIL, XS_PAUSE, PMS[wd & 7u] - 255u, 0, 0, 0xFFFFu);
            continue;
        }
        if (wd == LW_A && i + 1u < n && w[i + 1u] < 0xF000u && sp_vowel(LX_PH[LX_OFS[w[i + 1u]]] & 63u))
            wd = LW_AN;                              /* "an" before a vowel */
        a = LX_OFS[wd], b = LX_OFS[wd + 1u], fn = LX_FN[wd];
        for (j = a; j < b; j++) {
            uint32_t ph = LX_PH[j] & 63u, st = LX_PH[j] >> 6, flg = first ? XF_WORD : 0u, ms, lastsyl = 0, k;
            const sph_t *P = &SPH[ph];
            int32_t pit;
            for (k = j + 1u; k < b && !(LX_PH[k] >> 6); k++)
                ;
            lastsyl = st && k >= b;                  /* the word's last vowel */
            /* the melody at this syllable: the declination, an accent on a content word's stress, the cadence */
            pit = 24 - (int32_t)(syl * 48u / (nsyl ? nsyl : 1u));
            if (st == 3u && !fn)
                pit += acc;
            else if (st == 2u && !fn)
                pit += acc / 3;
            else if (st == 1u)
                pit -= 6;
            if (lastsyl && nextp) {
                uint32_t pk = nextp & 7u;
                pit += pk == 2u ? -60 : pk == 3u ? 40 : pk == 4u ? -40 : 18;
            }
            if (sty == ST_CHANT && st)               /* a reciting tone: the cadence a step down at the end */
                pit = lastsyl && nextp && (nextp & 7u) != 1u ? -32 : 0;
            pit = pit * mel / 64;
            if (sty == ST_MOAN && st)                /* (MOAN: wandering) */
                pit += (int32_t)(sp_rnd(s) % 96u) - 40;
            /* its length */
            if (st) {
                ms = P->dur * (st == 3u ? 118u : st == 2u ? 100u : ph == XP_AX ? 70u : 82u) / 100u;
                if (fn)
                    ms = ms * 78u / 100u;
                if (lastsyl && nextp)
                    ms = ms * 160u / 100u;
                ms = ms * SPSTY[sty].dur / 64u;
                syl++;
            } else {
                ms = P->dur * (fn ? 85u : 100u) / 100u * SPSTY[sty].cdur / 64u;
                pit = (24 - (int32_t)(syl * 48u / (nsyl ? nsyl : 1u))) * mel / 64;
            }
            if (P->cls == SP_PLO || P->cls == SP_AFF) {   /* a closure, a burst, (p t k) aspiration */
                sp_add(s, ph, XS_CLOS, ms, flg, pit, wd);
                sp_add(s, ph, XS_BURST, P->cls == SP_AFF ? P->loc : 9u, 0, pit, wd);
                if (P->asp && (j + 1u < b ? sp_vowel(LX_PH[j + 1u] & 63u) : 0) && P->cls == SP_PLO)
                    sp_add(s, ph, XS_ASP, P->asp, 0, pit, wd);
            } else
                sp_add(s, ph, XS_MAIN, ms, flg, pit, wd);
            first = 0;
        }
    }
    if (s->qn)
        s->q[s->qn - 1u].flg |= XF_END;
}

/* ---- the targets of the element sounding, at prog (0..256 through it) */
static void sp_targets(spk_t *s, const sq_t *e, int32_t prog)
{
    const sph_t *P = &SPH[e->ph];
    const sph_t *N = 0;
    uint32_t k;
    int32_t f1 = P->f1, f2 = P->f2, f3 = P->f3;
    for (k = (uint32_t)(e - s->q) + 1u; k < s->qn && k < (uint32_t)(e - s->q) + 4u; k++)   /* the vowel coming */
        if (sp_vowel(s->q[k].ph)) {
            N = &SPH[s->q[k].ph];
            break;
        }
    s->tav = s->taf = s->tah = 0;
    s->frate = 5500;                                 /* (~5 ms) */
    switch (e->sub == XS_PAUSE ? SP_SIL : P->cls) {
    case SP_DIP:
        f1 += ((P->e1 - f1) * prog) >> 8, f2 += ((P->e2 - f2) * prog) >> 8, f3 += ((P->e3 - f3) * prog) >> 8;
        /* fall through */
    case SP_VOW:
        s->tav = P->av * 128, s->frate = P->cls == SP_DIP ? 5000 : 2600;
        break;
    case SP_GLI: case SP_LIQ:
        s->tav = P->av * 128, s->frate = 3800;
        break;
    case SP_NAS:
        s->tav = P->av * 128, s->frate = 6000;
        break;
    case SP_FRI:
        s->tav = P->av * 100, s->taf = P->af * 128, s->tff = P->ff * 1600, s->tfb = P->fbw * 1600;
        break;
    case SP_ASP:                                     /* h: the vowel coming, breathed */
        if (N)
            f1 = N->f1, f2 = N->f2, f3 = N->f3;
        s->tah = 150 * 128, s->frate = 9000;
        break;
    case SP_PLO: case SP_AFF:
        if (e->sub == XS_CLOS) {                     /* closed: the voice bar; the formants at the place */
            s->tav = P->av * 96, f1 = 200, f2 = P->cls == SP_PLO ? P->loc * 20 : f2;
            if (e->ph == XP_K || e->ph == XP_G)      /* (the velars' locus follows the vowel: front, back) */
                f2 = N && N->f2 > 1500 ? 2200 : 1300;
        } else if (e->sub == XS_BURST) {
            s->taf = P->af * 128, s->tff = P->ff * 1600, s->tfb = P->fbw * 1600, s->frate = 2000;
            s->tav = P->av * 64;
            if (P->cls == SP_AFF) {                  /* an affricate's frication: as long as its own */
                s->taf = P->af * 120;
            }
            if (N)
                f1 = 300, f2 = (f2 + N->f2) / 2, f3 = N->f3;
        } else {                                     /* aspiration: the vowel coming, breathed */
            if (N)
                f1 = N->f1, f2 = N->f2, f3 = N->f3;
            s->tah = 175 * 128, s->frate = 7000;
        }
        break;
    default:
        s->frate = 1200;
        return;
    }
    s->tf[0] = f1 << 4, s->tf[1] = f2 << 4, s->tf[2] = f3 << 4;
}

/* SING: the lyric sung (a given one, or the sentence's syllables) */
static const uint8_t *sp_lyr(const spk_t *s) { return spk_lyric ? spk_lyric : s->lyb; }
/* the next sentence of the TEXT as syllables: each word's vowels their nuclei, one consonant between two vowels the
 * next one's onset, the rest the coda before (a word's first consonants its first onset, its last its last coda) */
static uint32_t sp_words(spk_t *s, uint16_t *w);
static void sp_fill(spk_t *s)
{
    static uint16_t w[SPK_NW];
    uint32_t n = sp_words(s, w), i, j, k, o = 0;
    for (i = 0; i < n && o + 16u < sizeof s->lyb; i++) {
        uint32_t wd = w[i], a, b, v[8], nv = 0;
        if (wd >= 0xF000u)
            continue;                                /* (the pauses: the music's) */
        a = LX_OFS[wd], b = LX_OFS[wd + 1u];
        for (j = a; j < b && nv < 8u; j++)
            if (sp_vowel(LX_PH[j] & 63u))
                v[nv++] = j;
        for (k = 0; k < nv; k++) {
            uint32_t from = k ? (v[k] - 1u > v[k - 1u] ? v[k] - 1u : v[k]) : a;
            uint32_t to = k + 1u < nv ? (v[k + 1u] - 1u > v[k] ? v[k + 1u] - 1u : v[k + 1u]) : b;
            for (j = from; j < to && o + 2u < sizeof s->lyb; j++)
                s->lyb[o++] = (uint8_t)(LX_PH[j] & 63u);
            s->lyb[o++] = 0xFEu;
        }
    }
    if (!o)
        s->lyb[o++] = XP_AH, s->lyb[o++] = 0xFEu;    /* (never none) */
    s->lyb[o - 1u] = 0xFFu;
}
static void sp_next(spk_t *s)                        /* the next syllable there: past the lyric's end, its start again
                                                      * (a given lyric) or the next sentence's */
{
    if (sp_lyr(s)[s->lyi] != 0xFFu)
        return;
    if (!spk_lyric)
        sp_fill(s);
    s->lyi = 0;
}
/* syllable at lyric index i: [a, nuc) its onset, nuc its vowel, (nuc, b) its coda; the next syllable's start */
static uint32_t sp_syl(const uint8_t *ly, uint32_t i, uint32_t *a, uint32_t *nuc, uint32_t *b)
{
    uint32_t j;
    *a = i, *nuc = 0xFFFFu;
    for (j = i; ly[j] != 0xFEu && ly[j] != 0xFFu; j++)
        if (*nuc == 0xFFFFu && sp_vowel(ly[j]))
            *nuc = j;
    *b = j;
    if (*nuc == 0xFFFFu)
        *nuc = *a;
    return ly[j] == 0xFEu ? j + 1u : j;
}
static uint32_t sp_cms(uint32_t ph)                  /* a consonant's spoken length, ms (a plosive: all its parts) */
{
    const sph_t *P = &SPH[ph];
    return P->dur + (P->cls == SP_PLO || P->cls == SP_AFF ? (P->cls == SP_AFF ? P->loc : 9u) + P->asp : 0u);
}
static void sp_cons(spk_t *s, uint32_t ph, uint32_t sc, uint32_t vnext)   /* a consonant at sc/256 of its length */
{
    const sph_t *P = &SPH[ph];
    uint32_t ms = P->dur * sc >> 8;
    if (P->cls == SP_PLO || P->cls == SP_AFF) {
        sp_add(s, ph, XS_CLOS, ms, 0, 0, 0);
        sp_add(s, ph, XS_BURST, (P->cls == SP_AFF ? P->loc : 9u) * (sc > 256u ? 256u : sc < 160u ? 160u : sc) >> 8, 0, 0, 0);
        if (P->asp && vnext && P->cls == SP_PLO)
            sp_add(s, ph, XS_ASP, P->asp * sc >> 8, 0, 0, 0);
    } else
        sp_add(s, ph, XS_MAIN, ms, 0, 0, 0);
}
/* the queue for the next syllable: the sounding one's coda (when its vowel still sounds: a slur), the next one's
 * onset (squeezed into SP_ONSET ms), its vowel held, its coda, a breath of silence */
static void sp_sing(spk_t *s, int coda)
{
    uint32_t a, nuc, b, i, tot = 0, sc = 256, nx;
    const uint8_t *ly;
    s->qn = s->qi = 0;
    for (i = 0; coda && i < s->ncoda; i++)
        sp_cons(s, s->coda[i], SP_CODA, 0);
    sp_next(s);
    ly = sp_lyr(s);
    nx = sp_syl(ly, s->lyi, &a, &nuc, &b);
    for (i = a; i < nuc; i++)
        tot += sp_cms(ly[i]);
    if (tot > SP_ONSET)
        sc = SP_ONSET * 256u / tot;
    for (i = a; i < nuc; i++)
        sp_cons(s, ly[i], sc, sp_vowel(ly[i + 1u]));
    sp_add(s, ly[nuc], XS_MAIN, SPH[ly[nuc]].dur, XF_HOLD, 0, 0);
    for (i = nuc + 1u, s->ncoda = 0; i < b; i++) {
        sp_cons(s, ly[i], 200u, 0);
        if (s->ncoda < sizeof s->coda)
            s->coda[s->ncoda++] = ly[i];
    }
    sp_add(s, XP_SIL, XS_PAUSE, 30, XF_END, 0, 0);
    s->q[0].flg |= XF_WORD;
    s->lyi = (uint16_t)nx;
}
/* SING (seq.c): how early, in samples, the track's next note must play so that its vowel lands on its step: the
 * sounding syllable's coda (when it will still sound) and the next one's onset; 0: not a singing track */
static int eng_mem_is(const track_t *t, uint32_t e);
static uint32_t spk_sing_lead(const track_t *t)
{
    spk_t *s;
    const uint8_t *ly;
    uint32_t a, nuc, b, i, ms = 0, on = 0;
    if (t->eng_req % NENGINES != 13u || t->p[P_E1] != ST_SING || !eng_mem_is(t, 13u))
        return 0;
    s = spk_of((track_t *)t);
    if (s->run && !s->rel)
        for (i = 0; i < s->ncoda; i++)
            ms += sp_cms(s->coda[i]) * SP_CODA >> 8;
    sp_next(s);
    ly = sp_lyr(s);
    sp_syl(ly, s->lyi, &a, &nuc, &b);
    for (i = a; i < nuc; i++)
        on += sp_cms(ly[i]);
    ms += on > SP_ONSET ? SP_ONSET : on;
    return ms * 441u / 10u;
}

static void spk_reset(spk_t *s, const int16_t *p)
{
    s->qn = s->qi = 0, s->left = 0, s->nsent = 0;
    s->txt = (uint8_t)clamp(p[P_E0], 0, LX_NTXT - 1);
    s->seed = (uint8_t)p[P_E7];
    s->rs = 0x9E3779B9u ^ ((uint32_t)(p[P_E7] + 1) * 2654435761u) ^ s->txt * 40503u;
    sp_rnd(s);
    s->run = 0, s->stop = 0;
    s->lyi = 0, s->rel = s->held = 0, s->ncoda = 0, s->lyb[0] = 0xFFu;   /* (SING: the TEXT's first sentence anew) */
    if (!s->cf[0])
        s->cf[0] = 500 << 4, s->cf[1] = 1500 << 4, s->cf[2] = 2500 << 4;
}

/* once a block, before the voices: the words go on while a key is held */
static void spk_block(track_t *t)
{
    spk_t *s = spk_of(t);
    const int16_t *p = t->p;
    uint32_t i, gate = 0, rise;
    int32_t blk = CTL, rate;
    if (p[P_E0] != s->txt || p[P_E7] != s->seed || !s->rs)
        spk_reset(s, p);                             /* another text, another telling: from its beginning */
    if (s->lgen != ly_gen) {                         /* LYRIC: written or previewed: from the first line, at once */
        s->lgen = ly_gen;
        s->qn = s->qi = 0, s->nsent = 0, s->left = 0, s->tot = 0;
        s->lyi = 0, s->lyb[0] = 0xFFu, s->ncoda = 0;
    }
    s->sty = (uint8_t)clamp(p[P_E1], 0, ST_N_ - 1);
    if (ly_prev < LX_NW && s->sty == ST_SING)
        s->sty = ST_SPEAK;                           /* (a word previewed: said whole) */
    s->wordmode = p[P_E2] == 0;
    for (i = 0; i < NVOICE; i++)
        gate |= t->v[i].active && t->v[i].gate;
    rise = gate && !s->gate;
    s->gate = (uint8_t)gate;
    if (rise)
        s->run = 1, s->stop = (uint8_t)s->wordmode;  /* (RATE 0: one word a note) */
    else if (!gate)
        s->stop = 1;                                 /* let go: to the end of the word */
    rate = s->wordmode ? 256 : 128 + p[P_E2] * 2;    /* (64: as spoken; 127 twice as fast, 1 half) */
    if (s->sty == ST_SING) {                         /* SING: a syllable a note */
        uint32_t note = 0;
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && t->v[i].gate)
                note = t->v[i].note;
        if (gate && (rise || note != s->lastnote)) { /* a note: its syllable */
            sp_sing(s, s->held);
            s->left = 0, s->tot = 0, s->run = 1, s->rel = 0;
        }
        s->lastnote = (uint8_t)note;
        if (!gate && !s->rel && s->run)
            s->rel = 1;                              /* let go: the vowel ends, the coda */
        rate = 256;
        while (s->run && s->left <= 0) {
            if (s->tot)
                s->qi++;
            s->tot = 1;
            if (s->qi >= s->qn) {
                s->run = 0, s->tot = 0, s->qi = s->qn ? s->qn - 1u : 0u;
                break;
            }
            s->tot = s->left = (int32_t)((uint32_t)s->q[s->qi].dur * 441u / 10u);
            if (s->tot < blk)
                s->tot = s->left = blk;
        }
        s->held = (uint8_t)(s->run && (s->q[s->qi].flg & XF_HOLD));
        s->tpit = 0;
        if (s->run && s->qn) {
            int32_t pg = (int32_t)(((s->tot - s->left) << 8) / (s->tot ? s->tot : 1));
            if (s->held && !s->rel)
                pg = 0;                              /* (held: the vowel's own, a diphthong at its first) */
            sp_targets(s, &s->q[s->qi], pg);
            if (!(s->held && !s->rel))
                s->left -= blk;
            else if (s->rel && s->left > 3528)
                s->left = 3528;                      /* (let go: the vowel's end, ~80 ms) */
        } else {
            s->tav = s->taf = s->tah = 0;
            s->frate = 1500;
        }
        goto glide;
    }
    while (s->run && s->left <= 0) {                 /* the next element */
        if (s->qi + 1u >= s->qn || !s->qn) {
            sp_sentence(s, p);
            if (!s->qn)
                break;
        } else
            s->qi++;
        if ((s->q[s->qi].flg & XF_WORD) && s->stop && s->tot) {
            s->run = 0;                              /* (at a word's start: it waits there) */
            s->tot = 0;
            break;
        }
        s->tot = s->left = (int32_t)((uint32_t)s->q[s->qi].dur * 441u * 256u / 10u / (uint32_t)rate);
        if (s->tot < blk)
            s->tot = s->left = blk;
        s->tpit = s->q[s->qi].pit << 8;
        s->word = s->q[s->qi].word;
    }
    if (s->run && s->qn) {
        sp_targets(s, &s->q[s->qi], (int32_t)(((s->tot - s->left) << 8) / (s->tot ? s->tot : 1)));
        s->left -= blk;
    } else {
        s->tav = s->taf = s->tah = 0;
        s->frate = 1500;
    }
glide:
    for (i = 0; i < 3u; i++)
        s->cf[i] += (int32_t)(((int64_t)(s->tf[i] - s->cf[i]) * s->frate) >> 15);
    s->cav += ((s->tav - s->cav) * 9) >> 5;         /* (the gains: ~2.5 ms) */
    s->caf += ((s->taf - s->caf) * 12) >> 5;
    s->cah += ((s->tah - s->cah) * 9) >> 5;
    if (s->taf)
        s->cff = s->tff, s->cfb = s->tfb;
    s->cpit += (s->tpit - s->cpit) / (int32_t)(SPSTY[s->sty].glide * 6u);
    s->vph += LFO_INC[SPSTY[s->sty].vrate] * (CTL / 4u);
}

static void spk_note_on(track_t *t, voice_t *v)
{
    spk_t *s = spk_of(t);
    spv_t *w = &s->v[(uint32_t)(v - t->v) % NVOICE];
    if (!v->env && !v->env_out) {
        memset(w, 0, sizeof *w);
        w->nz = 0x2545F491u ^ (uint32_t)(v - t->v) * 7919u;
    }
}

static void spk_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    spk_t *s = spk_of(t);
    spv_t *w = &s->v[(uint32_t)(v - t->v) % NVOICE];
    const int16_t *p = t->p;
    uint32_t sty = s->sty, i, k, te, tp, rp, rn, inc, ph = w->ph, nz = w->nz;
    int32_t rasp = clamp(p[P_E4] + SPSTY[sty].rasp, 0, 160), brth = clamp(p[P_E5] + SPSTY[sty].brth, 0, 127);
    int32_t av = (int32_t)(((int64_t)s->cav * SPSTY[sty].av) >> 6), ah = s->cah, af = s->caf;
    int32_t st16, ratio, f[5], b[5], oq, tilt, lp = w->lp, gv, gn, og, frc;
    fres_t r[5], rf;
    if (!s->run && !s->cav && !s->cah && !s->caf && av < 64 && ah < 64 && af < 64) {
        (void)out;
    }
    /* the pitch: the note, the style, the melody, the vibrato, the jitter (per period, below) */
    st16 = SPSTY[sty].pit * 16 + (s->cpit >> 8) + ((osc_sine(s->vph) * SPSTY[sty].vib) >> 15) + w->jit;
    inc = (uint32_t)(((uint64_t)m->inc * fmt_ratio(st16)) >> 16);
    /* the tract: SHIFT and the style's, F1 spread for SCREAM */
    ratio = (int32_t)fmt_ratio((p[P_E3] + SPSTY[sty].sh) * 16);
    for (k = 0; k < 3u; k++)
        f[k] = (int32_t)(((int64_t)s->cf[k] * ratio) >> 16);
    f[0] += (f[0] * SPSTY[sty].f1) >> 6;
    f[3] = (int32_t)(((int64_t)(3500 << 4) * ratio) >> 16), f[4] = (int32_t)(((int64_t)(4500 << 4) * ratio) >> 16);
    b[0] = 70 << 4, b[1] = 90 << 4, b[2] = 150 << 4, b[3] = 250 << 4, b[4] = 300 << 4;
    if (s->q[s->qi % SPK_Q].ph < LX_NPH && SPH[s->q[s->qi % SPK_Q].ph].cls == SP_NAS)
        b[0] = 140 << 4, b[1] = 200 << 4;           /* (a nasal: wide, damped) */
    if (sty == ST_SCREAM || sty == ST_GROWL)
        b[0] += 60 << 4, b[1] += 60 << 4;            /* (strained) */
    for (k = 0; k < 5u; k++) {
        f[k] = clamp(f[k], 120 * 16, 7400 * 16);
        fres_coef(&r[k], (uint32_t)f[k], (uint32_t)b[k]);
    }
    fres_coef(&rf, (uint32_t)clamp((int32_t)(((int64_t)s->cff * (ratio + 65536) / 2) >> 16), 800 * 16, 7600 * 16),
              (uint32_t)clamp(s->cfb, 300 * 16, 5000 * 16));
    /* the source: open quotient and tilt from RASP (a pressed, rough voice), the breath */
    oq = 52000 - rasp * 110 + (p[P_E3] > 0 ? p[P_E3] * 700 : 0);   /* (a higher tract, a breathier glottis: hers) */
    tilt = 9500 + rasp * 30;                         /* (bright enough for F2 F3: the words in them) */
    te = (uint32_t)oq << 16;
    tp = (te >> 8) * 166u;
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - brth * brth * 1;                    /* (the breath takes some of the voice) */
    gn = brth * 120 + (ah >> 1);
    og = 15000;
    frc = (af * SPSTY[sty].force) >> 6;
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
        e = (lp * (32768 - w->shim)) >> 15;          /* (shimmer; the doubled pulse) */
        if (w->sub)
            e = (e * (32768 - rasp * 150)) >> 15;
        nz ^= nz << 13, nz ^= nz >> 17, nz ^= nz << 5;
        nzs = (int32_t)(nz >> 16) - 32768;
        x = (int32_t)(((int64_t)e * av) >> 15) * gv >> 15;
        x += (int32_t)(((int64_t)nzs * gn) >> 15) * (ph < te ? 1 : 1) * av / 32768;   /* breath with the voice */
        x += (int32_t)(((int64_t)nzs * ah) >> 16);  /* aspiration */
        if (sty == ST_WHISPER)                       /* (the voice's place breathed: every vowel a whisper) */
            x = (int32_t)(((int64_t)nzs * (s->cav + ah)) >> 15);
        a = x << 6;                                  /* F1 .. F5 in cascade */
        for (k = 0; k < 5u; k++) {
            a = (int32_t)(((int64_t)r[k].a * a + (int64_t)r[k].b * w->y[k][0] + (int64_t)r[k].c * w->y[k][1] + (1 << 29)) >> 30);
            w->y[k][1] = w->y[k][0];
            w->y[k][0] = a = clamp(a, -(1 << 28), 1 << 28);
        }
        fr = nzs - w->nprev;                         /* frication: first-difference noise, its resonator */
        w->nprev = nzs;
        fr = (int32_t)(((int64_t)fr * frc) >> 15);
        fr = (int32_t)(((int64_t)rf.a * fr + (int64_t)rf.b * w->fy[0] + (int64_t)rf.c * w->fy[1] + (1 << 29)) >> 30);
        w->fy[1] = w->fy[0];
        w->fy[0] = fr = clamp(fr, -(1 << 26), 1 << 26);
        /* the lips' radiation: + 6 dB an octave (a first difference over the cascade's output), F2 F3 heard */
        y = (int32_t)(((int64_t)a * og + (int64_t)(a - w->ya) * og * 9) >> 21) + (fr >> 3);   /* (frication ~10 dB
                                                     * under a vowel) */
        w->ya = a;
        y = soft_knee(clamp(y, -200000, 200000), 24000);
        if (rasp > 60 && sty != ST_WHISPER)          /* (torn: the voice clipped harder) */
            y = soft_knee(y * (64 + rasp) / 64, 16000 + 40 * (160 - rasp) * 8);
        ph += inc;
        if (ph < inc) {                              /* a new period: the jitter, the shimmer, the doubling */
            w->jit = rasp ? (int32_t)((nz >> 20) % (uint32_t)(rasp / 6 + 1)) - rasp / 12 : 0;
            w->shim = rasp ? (int32_t)((nz >> 8) % (uint32_t)(rasp * 60 + 1)) : 0;
            w->sub = (uint8_t)(rasp > 40 && !w->sub);
        }
        out[i] += voice_amp(y, m, i) << 1;
    }
    w->ph = ph, w->nz = nz, w->lp = lp;
}

static const char *const N_TEXT6[LX_NTXT] = {"LYRIC", "TALE", "WIZARD", "LUST", "FILTH", "WIRES", "CUTUP",
                                              "STORY", "PRAYR", "INVOK", "BEG", "LITNY", "CRY", "INITIA", "TRANCE",
                                              "MANTRA", "PRAISE", "SYCOPH"};   /* (six letters: left to overhang; a
                                              * second circle for them on the VOICE page, later) */
/* SEED: its knob named by its topic, its value the telling (2026-11-25: "WYRM 3" was cut to five letters) */
static const char *const N_SEEDNO[128] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static const param_desc_t SPK_SEEDD[8] = {
    {"ALL", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"GRAVE", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"FLESH", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"RITE", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"CROW", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"DOLL", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"WYRM", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
    {"GLORY", F_ENUM, 0, 127, 0, N_SEEDNO, 0},
};
static const param_desc_t *spk_desc(const track_t *t, uint32_t k)
{
    return k == 7u ? &SPK_SEEDD[(uint32_t)clamp(t->p[P_E7], 0, 127) / 16u] : 0;
}
static const preset_t SPEAK_PRESETS[] = {
    /* TEXT STYLE RATE SHIFT | RASP BRTH MELOD SEED */
    {"HEX STORY", {TX_STORY, 0, 64, 4, 0, 16, 64, 0}, {0, 20, 127, 40}, 0, 1, FX(0, 0, 15, 40)},
    {"VESPERS", {TX_PRAYER, 1, 52, 4, 0, 14, 64, 3}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 10, 105)},
    {"SUMMONING", {TX_INVOKE, 4, 60, -2, 40, 10, 64, 7}, {0, 30, 127, 50}, 0, 1, FX(25, 0, 10, 80)},
    {"SUPPLICANT", {TX_BEG, 2, 58, 5, 6, 26, 64, 11}, {0, 30, 127, 60}, 0, 1, FX(0, 20, 30, 70)},
    {"BANSHEE CRY", {TX_CRY, 3, 60, 5, 30, 30, 64, 2}, {0, 30, 127, 60}, 0, 1, FX(10, 0, 40, 90)},
    {"LITANY", {TX_LITANY, 1, 48, 3, 0, 12, 64, 5}, {12, 40, 127, 100}, 0, 0, FX(0, 50, 5, 110)},
    {"LAMENT", {TX_PRAYER, 5, 50, 4, 0, 34, 70, 9}, {20, 40, 127, 90}, 0, 1, FX(0, 30, 35, 100)},
    {"CONFESSION", {TX_STORY, 6, 66, 4, 0, 0, 64, 13}, {0, 20, 127, 50}, 0, 1, FX(0, 0, 20, 60)},
    {"BLACK MASS", {TX_INVOKE, 1, 46, -5, 30, 10, 64, 49}, {15, 40, 127, 100}, 0, 0, FX(15, 40, 0, 110)},
    {"LITTLE DOLL", {TX_STORY, 0, 70, 7, 0, 12, 80, 85}, {0, 20, 127, 40}, 0, 1, FX(0, 20, 20, 50)},
    {"THE RITE", {TX_INITIATION, 1, 50, 4, 0, 16, 64, 4}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 15, 100)},   /* (mystical initiation) */
    {"TRANCE", {TX_TRANCE, 0, 38, 4, 0, 38, 22, 6}, {20, 40, 127, 90}, 0, 1, FX(0, 30, 30, 80)},     /* (a trance: deeper, deeper) */
    {"MANTRA", {TX_MANTRA, 1, 46, 4, 0, 24, 30, 9}, {15, 40, 127, 90}, 0, 0, FX(0, 40, 20, 100)},   /* (i am .. i am ..) */
    {"PRAISE SONG", {TX_PRAISE, 1, 50, 3, 0, 14, 60, 112}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 10, 105)},   /* (glory be: GLORY 1, Inanna) */
    {"SYCOPHANT", {TX_SYCOPHANCY, 2, 60, 6, 4, 22, 70, 80}, {0, 30, 127, 60}, 0, 1, FX(0, 20, 25, 70)},   /* (you are great: DOLL 1, Aphrodite) */
};
static const engine_t ENG_SPEAK = {
    .name = "VOICE",
    .knobs = (const uint8_t[8]){0, 7, 1, 2, 3, 6, 4, 5},   /* (ESPER: K1..K8's order, core.h) */
    .page_title = {"WORDS", "THROAT"},
    .edit = {
        {"TEXT", F_ENUM, 0, LX_NTXT - 1, 0, N_TEXT6, 0},
        {"STYLE", F_ENUM, 0, ST_N_ - 1, 0, N_STYLE, 0},
        {"RATE", F_PCT, 0, 127, 64, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"RASP", F_PCT, 0, 127, 0, 0, 0},
        {"BRTH", F_PCT, 0, 127, 8, 0, 0},
        {"MELOD", F_PCT, 0, 127, 64, 0, 0},
        {"SEED", F_ENUM, 0, 127, 0, LX_SEEDN, 0},   /* (its topic, its telling: "WYRM 3") */
    },
    .presets = SPEAK_PRESETS,
    .npresets = NELEM(SPEAK_PRESETS),
    .note_on = spk_note_on,
    .render = spk_render,
    .block = spk_block,
    .knob = {P_E0, P_E1, P_E2, P_E7},
    .desc = spk_desc,
    .poly = 4,
    .mem = sizeof(spk_t),
};
