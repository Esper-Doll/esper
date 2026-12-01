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
/* after Klatt (1980) and Peterson & Barney (1952) (adult male): the vowels' formants, the consonants' loci and spectra
 * (2026-11-27: her own vowels in SHE; the voiced consonants' voicing lowered, under the vowels: l r w y nasals z v dh
 * had sounded louder than the vowels) */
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
    [XP_DH] = {400, 1600, 2600, 0, 0, 0, SP_FRI, 115, 45, 45, 35, 45, 0, 0},
    [XP_F] = {340, 1100, 2080, 0, 0, 0, SP_FRI, 0, 110, 70, 50, 100, 0, 0},
    [XP_G] = {200, 2000, 2500, 0, 0, 0, SP_PLO, 60, 130, 22, 12, 55, 100, 0},
    [XP_HH] = {0, 0, 0, 0, 0, 0, SP_ASP, 0, 0, 0, 0, 60, 0, 0},
    [XP_JH] = {260, 1840, 2750, 0, 0, 0, SP_AFF, 110, 170, 27, 12, 45, 90, 55},
    [XP_K] = {300, 2000, 2500, 0, 0, 0, SP_PLO, 0, 210, 22, 12, 65, 100, 55},
    [XP_L] = {320, 1050, 2880, 0, 0, 0, SP_LIQ, 165, 0, 0, 0, 65, 0, 0},
    [XP_M] = {270, 1100, 2150, 0, 0, 0, SP_NAS, 125, 0, 0, 0, 70, 0, 0},
    [XP_N] = {270, 1600, 2600, 0, 0, 0, SP_NAS, 125, 0, 0, 0, 60, 0, 0},
    [XP_NG] = {270, 2000, 2500, 0, 0, 0, SP_NAS, 120, 0, 0, 0, 70, 0, 0},
    [XP_P] = {300, 800, 2200, 0, 0, 0, SP_PLO, 0, 100, 12, 30, 65, 40, 45},
    [XP_R] = {330, 1060, 1380, 0, 0, 0, SP_LIQ, 165, 0, 0, 0, 65, 0, 0},
    [XP_S] = {320, 1390, 2530, 0, 0, 0, SP_FRI, 0, 255, 62, 25, 110, 0, 0},
    [XP_SH] = {300, 1840, 2750, 0, 0, 0, SP_FRI, 0, 255, 28, 12, 115, 0, 0},
    [XP_T] = {300, 1800, 2600, 0, 0, 0, SP_PLO, 0, 170, 45, 25, 55, 90, 50},
    [XP_TH] = {320, 1290, 2540, 0, 0, 0, SP_FRI, 0, 70, 60, 50, 90, 0, 0},
    [XP_V] = {220, 1100, 2080, 0, 0, 0, SP_FRI, 115, 60, 70, 45, 60, 0, 0},
    [XP_W] = {290, 610, 2150, 0, 0, 0, SP_GLI, 170, 0, 0, 0, 60, 0, 0},
    [XP_Y] = {260, 2070, 3020, 0, 0, 0, SP_GLI, 170, 0, 0, 0, 55, 0, 0},
    [XP_Z] = {320, 1390, 2530, 0, 0, 0, SP_FRI, 95, 160, 62, 25, 85, 0, 0},
    [XP_ZH] = {300, 1840, 2750, 0, 0, 0, SP_FRI, 95, 170, 28, 12, 80, 0, 0},
};
static int sp_vowel(uint32_t p) { return SPH[p].cls == SP_VOW || SPH[p].cls == SP_DIP; }

/* HER (2026-11-27): the voice is a woman's, only (the user: no men's voices), not a man's scaled. Her vowels' and
 * diphthongs' formants after Peterson & Barney (1952) and Hillenbrand et al. (1995), their women; the other sounds'
 * targets and loci a tract ~15 % shorter, the frication higher (her s, her sh); F4 F5 higher. SHIFT 4 is her own size
 * (the presets' SHIFTs keep their sizes), 5..12 smaller (a girl, a doll), below 4 a lower, darker woman (a contralto at
 * 2 and below: never a man's tract). The source: a longer open phase, a softer tilt, a little breath always, puffed
 * with each pulse (as a breathy voice's is) */
static const uint16_t SHE[LX_NPH][6] = {
    [XP_AA] = {850, 1220, 2810, 0, 0, 0},
    [XP_AE] = {860, 2050, 2850, 0, 0, 0},
    [XP_AH] = {760, 1400, 2780, 0, 0, 0},
    [XP_AO] = {700, 1060, 2800, 0, 0, 0},
    [XP_AW] = {800, 1350, 2800, 470, 1100, 2700},
    [XP_AX] = {560, 1650, 2850, 0, 0, 0},
    [XP_AY] = {820, 1350, 2800, 450, 2400, 3000},
    [XP_EH] = {650, 2100, 2950, 0, 0, 0},
    [XP_ER] = {500, 1640, 1960, 0, 0, 0},
    [XP_EY] = {560, 2200, 2950, 380, 2600, 3100},
    [XP_IH] = {430, 2480, 3070, 0, 0, 0},
    [XP_IY] = {310, 2790, 3310, 0, 0, 0},
    [XP_OW] = {620, 1200, 2700, 480, 1000, 2700},
    [XP_OY] = {620, 1050, 2750, 420, 2300, 2950},
    [XP_UH] = {520, 1250, 2800, 0, 0, 0},
    [XP_UW] = {400, 1100, 2700, 0, 0, 0},
};
/* (2026-11-27) THE CONSONANTS' SHAPES, so "sin" "shin" "fin" "thin" differ (after Klatt's parallel branch, simplified):
 * the frication through its resonance (FRX[0] /64), a flat part beside it (FRX[1] /64: f v th dh are flat and weak,
 * the lips and the teeth shape nothing), a second resonance (FRX[2] /100 Hz: sh's lower, fuller hiss; k g's compact
 * burst). The nasals: the mouth closed behind them, a zero in the spectrum (NASZ, Hz: m low, n higher, ng highest),
 * which is what tells them apart */
static const uint8_t FRX[LX_NPH][3] = {
    [XP_S] = {64, 4, 0}, [XP_Z] = {64, 4, 0},
    [XP_SH] = {64, 0, 42}, [XP_ZH] = {64, 0, 42}, [XP_CH] = {64, 0, 42}, [XP_JH] = {64, 0, 42},
    [XP_F] = {10, 128, 0}, [XP_V] = {10, 128, 0}, [XP_TH] = {14, 80, 0}, [XP_DH] = {14, 80, 0},
    [XP_P] = {24, 36, 0}, [XP_B] = {24, 36, 0}, [XP_T] = {64, 8, 0}, [XP_D] = {64, 8, 0},
    [XP_K] = {48, 8, 30}, [XP_G] = {48, 8, 30},
};
static const uint16_t NASZ[LX_NPH] = {[XP_M] = 1150, [XP_N] = 1850, [XP_NG] = 3200};
static int32_t sp_f(uint32_t ph, uint32_t k, uint32_t her)   /* a sound's target: F1 F2 F3 (k 0..2), a diphthong's
                                                              * second (3..5) */
{
    const sph_t *P = &SPH[ph % LX_NPH];
    int32_t m = k == 0u ? P->f1 : k == 1u ? P->f2 : k == 2u ? P->f3 : k == 3u ? P->e1 : k == 4u ? P->e2 : P->e3;
    if (!her)
        return m;
    if (SHE[ph % LX_NPH][0]) {                       /* (2026-11-27: F1 F2 a tenth further from her vowels' middle,
                                                      * 620 / 1780 Hz: the vowels apart, as clear speech holds them) */
        int32_t v = SHE[ph % LX_NPH][k % 6u], c = k % 3u == 0u ? 620 : 1780;
        return v && k % 3u != 2u ? c + (v - c) * 110 / 100 : v;
    }
    return m * (k % 3u == 0u ? 110 : 115) / 100;
}

/* STYLE: the speaker. pit: semitones from the note; mel: the melody's depth /64; dur: the vowels' length /64, cdur the
 * consonants'; rasp, brth added to the knobs; sh: semitones to the tract; f1: F1 raised (the mouth spread) /64; vib:
 * vibrato depth (1/16 st) and rate (LFO_INC index); glide: the pitch's glide (/16, slower higher); force: the
 * consonants' noise /64; av: the voice /64 (WHISPER: none) */
enum { ST_SPEAK, ST_CHANT, ST_PLEAD, ST_SCREAM, ST_GROWL, ST_MOAN, ST_WHISPER, ST_N_ };
static const char *const N_STYLE[ST_N_] = {"SPEAK", "CHANT", "PLEAD", "HOWL", "GROWL", "MOAN", "WHSPR"};
static const struct { int8_t pit, sh; uint8_t mel, dur, cdur, rasp, brth, f1, vib, vrate, glide, force, av; } SPSTY[ST_N_] = {
    /* SPEAK   */ {0, 0, 64, 64, 64, 0, 0, 0, 0, 40, 3, 64, 64},
    /* CHANT   */ {0, 0, 10, 110, 60, 0, 6, 0, 3, 45, 2, 56, 64},
    /* PLEAD   */ {3, 1, 100, 80, 64, 12, 30, 2, 7, 92, 4, 60, 64},
    /* SCREAM  */ {12, 2, 52, 150, 70, 80, 40, 22, 12, 78, 3, 80, 64},
    /* GROWL   */ {-15, -4, 30, 90, 70, 120, 35, 0, 2, 30, 3, 72, 64},
    /* MOAN    */ {0, 0, 120, 170, 45, 10, 70, 6, 5, 40, 9, 24, 64},
    /* WHISPER */ {0, 0, 40, 72, 64, 0, 127, 0, 0, 40, 3, 60, 0},
};

#define SPK_Q 300u                               /* a sentence's elements, at most */
#define SPK_NW 40u                               /* .. its words */
enum { XS_MAIN, XS_CLOS, XS_BURST, XS_ASP, XS_PAUSE };
#define XF_WORD 1u                               /* a word's first element */
#define XF_END 2u                                /* the sentence's last */
typedef struct { uint8_t ph, sub, dur, flg; int16_t pit; uint16_t word; } sq_t;
typedef struct {                                 /* a voice's synthesizer */
    int32_t y[5][2], fy[2], lp, nprev, ya;
    int32_t gy[2], zx[2], zy[2], nas;            /* the second frication resonance; the nasal zero's; its amount */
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
    uint8_t at;                                  /* waiting at a word, its first sound not said yet (2026-11-27: it was
                                                  * skipped when the next key came: "grave" said "rave") */
    uint8_t her;                                 /* SHIFT up: a woman's tract (sp_targets) */
    uint16_t word;                               /* the word sounding (the screen) */
    uint32_t vph;                                /* the vibrato's phase */
    spv_t v[NVOICE];
} spk_t;
ENG_MEM_FITS("VOICE (speech)", sizeof(spk_t));
static spk_t *spk_of(const track_t *t) { return (spk_t *)ENG_MEM(t - trk); }
static uint32_t sp_rnd(spk_t *s) { s->rs ^= s->rs << 13; s->rs ^= s->rs >> 17; s->rs ^= s->rs << 5; return s->rs; }
/* a word for the slot: the SEED's topic's (SEED / 16: GRAVE FLESH RITE CROW DOLL WYRM GLORY; ALL, or a slot the topic
 * has none of: any) */
static uint32_t sp_pick(spk_t *s, uint32_t slot)
{
    uint32_t t = (s->seed & 127u) / 16u, a = LX_CATOFS[slot], b = LX_CATOFS[slot + 1u];
    if (t && t < LX_NTOP && LX_TCATOFS[t][slot + 1u] > LX_TCATOFS[t][slot]) {
        a = LX_TCATOFS[t][slot], b = LX_TCATOFS[t][slot + 1u];
        return LX_TCAT[a + sp_rnd(s) % (b - a)];
    }
    return LX_CAT[a + sp_rnd(s) % (b - a)];
}

/* ---- a sentence: words, then its elements with their lengths and melody */
static uint32_t sp_words(spk_t *s, uint16_t *w)  /* the next sentence's words (0xF00x the pauses); their count */
{
    uint32_t f = LX_TFIRST[s->txt], nt = LX_TFIRST[s->txt + 1u] - f, k, i, n = 0, nf = 0;
    uint16_t fill[8];                                /* (the slots' words in order: MANTRA's call-backs) */
    if (s->txt == 0u && s->nsent >= 6u + s->rs % 3u)
        s->nsent = 0;                                /* (a story told: another) */
    if (s->nsent == 0u) {                            /* a story's (a prayer's ..) own: its character, its place .. */
        s->m_char = (uint16_t)sp_pick(s, LS_C), s->m_place = (uint16_t)sp_pick(s, LS_P);
        s->m_god = LX_SGOD[s->seed & 127u], s->m_dem = 0;   /* (one goddess a SEED: every {GOD} of the telling) */
    }
    if (s->nsent == 0u && (s->txt <= 2u || s->txt >= 6u))
        k = 0;                                       /* (it begins as such things begin) */
    else {
        k = 1u + sp_rnd(s) % (nt - 1u);
        if (k == s->lasttpl && nt > 2u)
            k = 1u + (k % (nt - 1u));
        if (s->txt == 4u || s->txt == 5u || s->txt == 8u)   /* (LITANY, CRY, MANTRA: any) */
            k = sp_rnd(s) % nt;
    }
    s->lasttpl = (uint8_t)k;
    s->nsent++;
    nf = 0;
    for (i = LX_TOFS[f + k]; LX_TOK[i] != 0xFFFFu && n < SPK_NW; i++) {   /* (0xFFFF ends a template) */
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
static int32_t pit_end(const spk_t *s) { return s->qn ? s->q[s->qn - 1u].pit : 0; }   /* (a gap: the pitch held) */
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
                ms = P->dur * (st == 3u ? 132u : st == 2u ? 104u : ph == XP_AX ? 70u : 82u) / 100u;   /* (2026-11-27:
                                                     * the stressed ones longer, 118 and 100: clear speech's pace) */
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
        if (i + 1u < n && w[i + 1u] < 0xF000u && !(fn && LX_FN[w[i + 1u]]) && !fn)
            sp_add(s, XP_SIL, XS_PAUSE, 26u * 64u / SPSTY[sty].dur > 40u ? 40u : 26u * 64u / SPSTY[sty].dur, 0, pit_end(s), 0xFFFFu);
                                                     /* (2026-11-27: the words apart, a hair: clear speech; none after
                                                      * a function word, it leans on the next) */
    }
    if (s->qn)
        s->q[s->qn - 1u].flg |= XF_END;
}

/* ---- the targets of the element sounding, at prog (0..256 through it) */
static void sp_targets(spk_t *s, const sq_t *e, int32_t prog)
{
    const sph_t *P = &SPH[e->ph];
    const sph_t *N = 0;
    uint32_t k, h = s->her, nph = 0;
    int32_t f1 = sp_f(e->ph, 0, h), f2 = sp_f(e->ph, 1, h), f3 = sp_f(e->ph, 2, h), sc = h ? 115 : 100;
    for (k = (uint32_t)(e - s->q) + 1u; k < s->qn && k < (uint32_t)(e - s->q) + 4u; k++)   /* the vowel coming */
        if (sp_vowel(s->q[k].ph)) {
            N = &SPH[s->q[k].ph], nph = s->q[k].ph;
            break;
        }
    s->tav = s->taf = s->tah = 0;
    s->frate = 5500;                                 /* (~5 ms) */
    switch (e->sub == XS_PAUSE ? SP_SIL : P->cls) {
    case SP_DIP:
        f1 += ((sp_f(e->ph, 3, h) - f1) * prog) >> 8, f2 += ((sp_f(e->ph, 4, h) - f2) * prog) >> 8;
        f3 += ((sp_f(e->ph, 5, h) - f3) * prog) >> 8;
        /* fall through */
    case SP_VOW:
        s->tav = P->av * 128, s->frate = P->cls == SP_DIP ? 5000 : 1900;   /* (2026-11-27: 2600; the consonants'
                                                     * bends into the vowel longer, heard) */
        break;
    case SP_GLI: case SP_LIQ:
        s->tav = P->av * 128, s->frate = 3000;
        break;
    case SP_NAS:
        s->tav = P->av * 128, s->frate = 6000;
        break;
    case SP_FRI:
        s->tav = P->av * 100, s->taf = P->af * 128, s->tff = P->ff * 1600, s->tfb = P->fbw * 1600;
        break;
    case SP_ASP:                                     /* h: the vowel coming, breathed */
        if (N)
            f1 = sp_f(nph, 0, h), f2 = sp_f(nph, 1, h), f3 = sp_f(nph, 2, h);
        s->tah = 60 * 128, s->frate = 9000;          /* (2026-11-27: 150, as loud as a vowel) */
        break;
    case SP_PLO: case SP_AFF:
        if (e->sub == XS_CLOS) {                     /* closed: the voice bar; the formants at the place */
            s->tav = P->av * 96, f1 = 200 * sc / 100, f2 = P->cls == SP_PLO ? P->loc * 20 * sc / 100 : f2;
            if (e->ph == XP_K || e->ph == XP_G)      /* (the velars' locus follows the vowel: front, back) */
                f2 = (N && N->f2 > 1500 ? 2200 : 1300) * sc / 100;
        } else if (e->sub == XS_BURST) {
            s->taf = P->af * 128, s->tff = P->ff * 1600, s->tfb = P->fbw * 1600, s->frate = 2000;
            s->tav = P->av * 64;
            if (P->cls == SP_AFF) {                  /* an affricate's frication: as long as its own */
                s->taf = P->af * 120;
            }
            if (N)
                f1 = 300 * sc / 100, f2 = (f2 + sp_f(nph, 1, h)) / 2, f3 = sp_f(nph, 2, h);
        } else {                                     /* aspiration: the vowel coming, breathed */
            if (N)
                f1 = sp_f(nph, 0, h), f2 = sp_f(nph, 1, h), f3 = sp_f(nph, 2, h);
            s->tah = 70 * 128, s->frate = 7000;      /* (2026-11-27: 175, a vowel's level: the plosives popped) */
        }
        break;
    default:
        s->frate = 1200;
        return;
    }
    s->tf[0] = f1 << 4, s->tf[1] = f2 << 4, s->tf[2] = f3 << 4;
}

static void spk_reset(spk_t *s, const int16_t *p)
{
    s->qn = s->qi = 0, s->left = 0, s->nsent = 0, s->at = 0;
    s->txt = (uint8_t)clamp(p[P_E0], 0, LX_NTXT - 1);
    s->seed = (uint8_t)p[P_E7];
    s->rs = 0x9E3779B9u ^ ((uint32_t)(p[P_E7] + 1) * 2654435761u) ^ s->txt * 40503u;
    sp_rnd(s);
    s->run = 0, s->stop = 0;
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
    s->sty = (uint8_t)clamp(p[P_E1], 0, ST_N_ - 1);
    s->her = 1;                                      /* (hers, always) */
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
    while (s->run && s->left <= 0) {                 /* the next element */
        if (s->at && s->qn)                          /* (the word it waited at: from its first sound) */
            s->at = 0;
        else if (s->qi + 1u >= s->qn || !s->qn) {
            sp_sentence(s, p);
            if (!s->qn)
                break;
        } else
            s->qi++;
        if ((s->q[s->qi].flg & XF_WORD) && s->stop && s->tot) {
            s->run = 0;                              /* (at a word's start: it waits there) */
            s->tot = 0;
            s->at = 1;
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
    int32_t st16, ratio, f[5], b[5], oq, tilt, lp = w->lp, gv, gn, og, frc, fg1, fgb, fg2;
    fres_t r[5], rf, rf2, rz, rp2;
    if (!s->run && !s->cav && !s->cah && !s->caf && av < 64 && ah < 64 && af < 64) {
        (void)out;
    }
    /* the pitch: the note, the style, the melody, the vibrato, the jitter (per period, below) */
    st16 = SPSTY[sty].pit * 16 + (s->cpit >> 8) + ((osc_sine(s->vph) * SPSTY[sty].vib) >> 15) + w->jit;
    inc = (uint32_t)(((uint64_t)m->inc * fmt_ratio(st16)) >> 16);
    /* the tract: SHIFT and the style's, F1 spread for SCREAM */
    ratio = (int32_t)fmt_ratio((clamp(p[P_E3] - 4, -2, 8) + SPSTY[sty].sh) * 16);   /* (SHIFT 4 her own size; a
                                                     * contralto at most below it: never a man's) */
    for (k = 0; k < 3u; k++)
        f[k] = (int32_t)(((int64_t)s->cf[k] * ratio) >> 16);
    f[0] += (f[0] * SPSTY[sty].f1) >> 6;
    f[3] = (int32_t)(((int64_t)((s->her ? 4100 : 3500) << 4) * ratio) >> 16);
    f[4] = (int32_t)(((int64_t)((s->her ? 5000 : 4500) << 4) * ratio) >> 16);
    b[0] = (s->her ? 80 : 70) << 4, b[1] = (s->her ? 100 : 90) << 4, b[2] = (s->her ? 170 : 150) << 4;
    b[3] = 250 << 4, b[4] = 300 << 4;
    if (s->q[s->qi % SPK_Q].ph < LX_NPH && SPH[s->q[s->qi % SPK_Q].ph].cls == SP_NAS)
        b[0] = 140 << 4, b[1] = 200 << 4;           /* (a nasal: wide, damped) */
    if (sty == ST_SCREAM || sty == ST_GROWL)
        b[0] += 60 << 4, b[1] += 60 << 4;            /* (strained) */
    for (k = 0; k < 5u; k++) {
        f[k] = clamp(f[k], 120 * 16, 7400 * 16);
        fres_coef(&r[k], (uint32_t)f[k], (uint32_t)b[k]);
    }
    fres_coef(&rf, (uint32_t)clamp((int32_t)(((int64_t)s->cff * 115 / 100 * (ratio + 65536) / 2) >> 16), 800 * 16,
                                   7600 * 16),   /* (her frication higher: a shorter mouth) */
              (uint32_t)clamp(s->cfb, 300 * 16, 5000 * 16));
    {   /* (the consonant sounding: its frication's shape, a nasal's zero) */
        uint32_t cph = s->q[s->qi % SPK_Q].ph % LX_NPH;
        const uint8_t *fx = FRX[cph];
        int32_t tn = s->run && NASZ[cph] ? 32767 : 0;
        fg1 = fx[0] || fx[1] ? fx[0] : 64, fgb = fx[1], fg2 = fx[2];
        if (fg2)
            fres_coef(&rf2, (uint32_t)clamp((int32_t)(fg2 * 100u * 16u * 115u / 100u), 800 * 16, 7600 * 16), 900u * 16u);
        w->nas += (tn - w->nas) / 3;
        if (w->nas < 300 && !tn)
            w->nas = 0;
        fres_coef(&rz, (uint32_t)((NASZ[cph] ? NASZ[cph] : 1500) * 16u * 110u / 100u), 16u);   /* (r ~1: the zeros) */
        fres_coef(&rp2, (uint32_t)((NASZ[cph] ? NASZ[cph] : 1500) * 16u * 110u / 100u), 220u * 16u);   /* (its poles) */
    }
    /* the source: open quotient and tilt from RASP (a pressed, rough voice), the breath */
    oq = 54800 - rasp * 110 + (p[P_E3] > 4 ? (p[P_E3] - 4) * 700 : 0);   /* (her glottis: open longer; smaller,
                                                     * breathier still) */
    tilt = (s->her ? 8900 : 9500) + rasp * 30;      /* (bright enough for F2 F3: the words in them; hers softer,
                                                     * 8300 before 2026-11-27's clearer) */
    te = (uint32_t)oq << 16;
    tp = (te >> 8) * 166u;
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - brth * brth * 1;                    /* (the breath takes some of the voice) */
    gn = brth * 120 + (ah >> 1) + (s->her ? 700 : 0);   /* (hers: a little breath always) */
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
        x += (int32_t)(((int64_t)nzs * gn) >> 15) * (ph < te ? 4 : 1) / 4 * av / 32768;   /* breath with the voice:
                                                     * puffed while the glottis is open (2026-11-27) */
        x += (int32_t)(((int64_t)nzs * ah) >> 16);  /* aspiration */
        if (sty == ST_WHISPER)                       /* (the voice's place breathed: every vowel a whisper) */
            x = (int32_t)(((int64_t)nzs * (s->cav + ah)) >> 15);
        a = x << 6;                                  /* F1 .. F5 in cascade */
        for (k = 0; k < 5u; k++) {
            a = (int32_t)(((int64_t)r[k].a * a + (int64_t)r[k].b * w->y[k][0] + (int64_t)r[k].c * w->y[k][1] + (1 << 29)) >> 30);
            w->y[k][1] = w->y[k][0];
            w->y[k][0] = a = clamp(a, -(1 << 28), 1 << 28);
        }
        if (w->nas) {                                /* (a nasal: its zero, the mouth closed behind it) */
            int32_t zn = a - (int32_t)(((int64_t)rz.b * w->zx[0]) >> 30) + w->zx[1];   /* (zeros on the circle) */
            zn += (int32_t)(((int64_t)rp2.b * w->zy[0] + (int64_t)rp2.c * w->zy[1]) >> 30);   /* (poles just inside:
                                                     * a notch, its gain ~1 away from it) */
            zn = clamp(zn, -(1 << 28), 1 << 28);
            w->zy[1] = w->zy[0], w->zy[0] = zn;
            w->zx[1] = w->zx[0], w->zx[0] = a;
            a += (int32_t)(((int64_t)(zn - a) * w->nas) >> 15);
        } else
            w->zx[1] = w->zx[0], w->zx[0] = a, w->zy[1] = w->zy[0], w->zy[0] = a;
        fr = nzs - w->nprev;                         /* frication: first-difference noise, its resonator */
        w->nprev = nzs;
        fr = (int32_t)(((int64_t)fr * frc) >> 15);
        {
            int32_t fi = fr, f2r = 0;
            fr = (int32_t)(((int64_t)rf.a * fr + (int64_t)rf.b * w->fy[0] + (int64_t)rf.c * w->fy[1] + (1 << 29)) >> 30);
            w->fy[1] = w->fy[0];
            w->fy[0] = fr = clamp(fr, -(1 << 26), 1 << 26);
            if (fg2) {                               /* (a second resonance) */
                f2r = (int32_t)(((int64_t)rf2.a * fi + (int64_t)rf2.b * w->gy[0] + (int64_t)rf2.c * w->gy[1] + (1 << 29)) >> 30);
                w->gy[1] = w->gy[0];
                w->gy[0] = f2r = clamp(f2r, -(1 << 26), 1 << 26);
            }
            fr = ((fr * fg1) >> 6) + ((fi * fgb) >> 8) + ((f2r * 40) >> 6);   /* (the flat part: raw, ~12 dB under) */
        }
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

static const char *const N_TEXT6[LX_NTXT] = {"STORY", "PRAYR", "INVOK", "BEG", "LITNY", "CRY", "INITIA", "TRANCE",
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
    {"HEX STORY", {0, 0, 64, 4, 0, 16, 64, 0}, {0, 20, 127, 40}, 0, 1, FX(0, 0, 15, 40)},
    {"VESPERS", {1, 1, 52, 4, 0, 14, 64, 3}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 10, 105)},
    {"SUMMONING", {2, 4, 60, -2, 40, 10, 64, 7}, {0, 30, 127, 50}, 0, 1, FX(25, 0, 10, 80)},
    {"SUPPLICANT", {3, 2, 58, 5, 6, 26, 64, 11}, {0, 30, 127, 60}, 0, 1, FX(0, 20, 30, 70)},
    {"BANSHEE CRY", {5, 3, 60, 5, 30, 30, 64, 2}, {0, 30, 127, 60}, 0, 1, FX(10, 0, 40, 90)},
    {"LITANY", {4, 1, 48, 3, 0, 12, 64, 5}, {12, 40, 127, 100}, 0, 0, FX(0, 50, 5, 110)},
    {"LAMENT", {1, 5, 50, 4, 0, 34, 70, 9}, {20, 40, 127, 90}, 0, 1, FX(0, 30, 35, 100)},
    {"CONFESSION", {0, 6, 66, 4, 0, 0, 64, 13}, {0, 20, 127, 50}, 0, 1, FX(0, 0, 20, 60)},
    {"BLACK MASS", {2, 1, 46, -5, 30, 10, 64, 49}, {15, 40, 127, 100}, 0, 0, FX(15, 40, 0, 110)},
    {"LITTLE DOLL", {0, 0, 70, 7, 0, 12, 80, 85}, {0, 20, 127, 40}, 0, 1, FX(0, 20, 20, 50)},
    {"THE RITE", {6, 1, 50, 4, 0, 16, 64, 4}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 15, 100)},   /* (mystical initiation) */
    {"TRANCE", {7, 0, 38, 4, 0, 38, 22, 6}, {20, 40, 127, 90}, 0, 1, FX(0, 30, 30, 80)},     /* (a trance: deeper, deeper) */
    {"MANTRA", {8, 1, 46, 4, 0, 24, 30, 9}, {15, 40, 127, 90}, 0, 0, FX(0, 40, 20, 100)},   /* (i am .. i am ..) */
    {"PRAISE SONG", {9, 1, 50, 3, 0, 14, 60, 112}, {10, 40, 127, 90}, 0, 0, FX(0, 40, 10, 105)},   /* (glory be: GLORY 1, Inanna) */
    {"SYCOPHANT", {10, 2, 60, 6, 4, 22, 70, 80}, {0, 30, 127, 60}, 0, 1, FX(0, 20, 25, 70)},   /* (you are great: DOLL 1, Aphrodite) */
};
static const engine_t ENG_SPEAK = {
    .name = "VOICE",
    .knobs = (const uint8_t[8]){0, 7, 1, 2, 3, 6, 4, 5},   /* (ESPER: K1..K8's order, core.h) */
    .page_title = {"WORDS", "THROAT"},
    .edit = {
        {"TEXT", F_ENUM, 0, LX_NTXT - 1, 0, N_TEXT6, 0},
        {"STYLE", F_ENUM, 0, ST_N_ - 1, 0, N_STYLE, 0},
        {"RATE", F_PCT, 0, 127, 64, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 4, 0, 0},   /* (4: her own size) */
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
