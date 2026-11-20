/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * ESPER (SMK-37 Pro, phase 2): DRUM is DRUM-X, the drum engine of JIANT FM by juanjiant-bit
 * (https://github.com/juanjiant-bit/JIANT, GPL-3.0-only: drumx_voice.c as written, its factory kits), wrapped the way
 * Skiff (https://github.com/illuminus5/skiff, GPL-3.0-only, eng_drumx.c) wraps it for a plain Felucca tree. The FM-1
 * build keeps Felucca's DRUM (eng_drum.c, drum_voice.c): engines.c picks this file for BOARD_SMK37 only.
 *
 * DRUM-X (drumx_voice.c, after Sonic Charge's Microtonic): 8 lanes, KICK SNARE CLAP HAT CL HAT OP TOM RIM BELL, each a
 * synthesized sound with two patches A and B and a MORPH between them. A track's KIT (P_E0) picks one of JIANT's
 * factory kits (DX_KITS: DRUM-X, 909 CLUB, 808 BOOM, LOFI DUST, INDUSTRIAL, ACOUSTIC, DUB ROOTS, TECHNO RAW, BREAKS),
 * stored as any parameter: projects and user presets keep it with no new format. Felucca's KIT values 0..9 land on
 * these kits (an older drum sound plays DRUM-X: close, not the same sound).
 *
 * Parameters (P_E0..P_E7), in the order that lets an older DRUM sound's knobs land where they meant the same:
 *   KIT   the factory kit                         (was KIT)
 *   TUNE  every lane +-12 semitones               (was TUNE, 64: as the kit has it)
 *   TONE  every lane's COLOR (filter, FM, drive)  (was TONE)
 *   DECY  every lane's DECAY                      (was DECY)
 *   NOIS  every lane's noise / oscillator mix     (was SNAP: 64 neutral)
 *   A/B   ESPER, STACK (was MRPH, A .. B; was ACC): every hit strikes both of a lane's patches, A and B, as two
 *         voices summed (the volca drum's two layers); A/B is their balance: 0 A alone, 64 both at full, 127 B
 *         alone. The mod wheel sweeps it from the knob's value to the far end
 *   FOLD  every oscillator through a wavefolder after its envelope (was KICK: 0)
 *   FM    the FM struck with each hit, gone with its pitch envelope: a beater, a click, a metal edge (was DRV: 0)
 *
 * Keys and notes: the General MIDI drum map with the kick on the first C, as DRUM's. ESPER: a note below 35 plays the
 * lane its octave of 36..47 plays, at its pitch, with B leaning in: its A/B pushed halfway on toward B (STACK). The
 * pads' bottom row (seq.c esper_pads_block) is each drum B-leaning, and a sequence records it as that note.
 *
 * Levels (ESPER): JIANT's raw lanes spread over ~25 dB (the kicks and toms on top, the closed hats ~20 dB under):
 * each lane of each kit is trimmed (eng_drumx_trim.h, measured K-weighted by tests/drumx_loud.c) so a kit plays
 * evened out, the kick and the snare up front, the hats a little back.
 *
 * Polyphony, lanes, mutes, the grid and the lane LEVELs (P_LN0..P_LN7): as DRUM's (eng_drum.c), a lane per drum, mono,
 * the 8 lanes ringing together, a closed hat choking the open one, a released key not ending a hit. */
#include "drumx_voice.c"
#include "eng_drumx_trim.h"
_Static_assert(sizeof DX_TRIM / sizeof DX_TRIM[0] == DX_NKIT, "a trim row per kit");

/* the kits a track's KIT plays (P_E0): JIANT's factory kits, in DX_KITS's order */
#define DK_COUNT ((int32_t)DX_NKIT)
static const uint8_t DK_PLAYS[DX_NKIT] = {0, 1, 2, 3, 4, 5, 6, 7, 8};   /* (params.c enum_orig: no aliases here) */
static const char *const N_DRUM_KIT[] = {"DRUMX", "909", "808", "LOFI", "INDUS", "ACOUS", "DUB", "TECHN", "BREAK"};
_Static_assert(sizeof N_DRUM_KIT / sizeof N_DRUM_KIT[0] == DX_NKIT && sizeof DK_PLAYS == DX_NKIT, "a name per kit");
static uint32_t drum_kit_ix(const int16_t *p) { return (uint32_t)clamp(p[P_E0], 0, DK_COUNT - 1); }

/* General MIDI notes 35..81 -> the lane and semitones from its pitch: congas on TOM, claves on RIM, cymbals on BELL,
 * each at its pitch from the lane's (JIANT's map, via Skiff) */
static const int8_t DRUM_GM[47][2] = {
    {DV_KICK, -2}, {DV_KICK, 0}, {DV_RIM, 0}, {DV_SNARE, 0}, {DV_CLAP, 0}, {DV_SNARE, 2},             /* 35 */
    {DV_TOM, -7}, {DV_HATC, 0}, {DV_TOM, -4}, {DV_HATC, -2}, {DV_TOM, 0}, {DV_HATO, 0},               /* 41 */
    {DV_TOM, 3}, {DV_TOM, 5}, {DV_BELL, 0}, {DV_TOM, 8}, {DV_BELL, -3}, {DV_BELL, 2},                 /* 47 */
    {DV_BELL, 5}, {DV_HATC, 5}, {DV_BELL, 4}, {DV_BELL, 0}, {DV_BELL, 1}, {DV_RIM, -12},              /* 53 */
    {DV_BELL, -2}, {DV_TOM, 10}, {DV_TOM, 7}, {DV_TOM, 5}, {DV_TOM, 5}, {DV_TOM, 0},                  /* 59 */
    {DV_TOM, 10}, {DV_TOM, 7}, {DV_BELL, 7}, {DV_BELL, 3}, {DV_HATC, 3}, {DV_HATC, 7},                /* 65 */
    {DV_RIM, 7}, {DV_RIM, 5}, {DV_HATC, -4}, {DV_HATC, -6}, {DV_RIM, 0}, {DV_RIM, -4},                /* 71 */
    {DV_RIM, -7}, {DV_TOM, 12}, {DV_TOM, 8}, {DV_BELL, 12}, {DV_BELL, 12},                            /* 77 */
};
/* a note's row of the map and its extra semitones: 35..81 as they are; outside, its octave of 36..47 as it is (ESPER:
 * below 35 at its pitch, the hit leaning to B: drum_note_on) */
static uint32_t drum_gm_ix(uint32_t note, int32_t *down)
{
    *down = 0;
    if (note >= 35u && note <= 81u)
        return note - 35u;
    return 36u + (note + 120u - 36u) % 12u - 35u;
}

/* the grid's lanes: the GM note of each lane at its own pitch (as DRUM's) */
static const uint8_t DRUM_LANE_NOTE[NLANE] = {36, 38, 39, 42, 46, 45, 37, 56};
static uint32_t drum_lane(uint32_t note)
{
    int32_t d;
    return (uint32_t)DRUM_GM[drum_gm_ix(note, &d)][0];
}

/* lane mutes (the EDIT layer's black keys), as DRUM's: performance state, not saved */
static uint8_t drum_mute[NPART];

static const char *drum_lane_name(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
    (void)t;
    return N[l & (NLANE - 1u)];
}
static const char *drum_lane_abbr(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
    (void)t;
    return N[l & (NLANE - 1u)];
}

/* the lanes step s strikes, its accents, a step's lane notes into hits: as DRUM's (eng_drum.c) */
static uint32_t step_lanes(const step_t *s)
{
    uint32_t m = 0, i;
    if (s->time != ST_NOTE)
        return 0;
    for (i = 0; i < s->n && i < 4u; i++)
        m |= 1u << drum_lane(s->note[i]);
    return m | s->hit;
}
static uint32_t step_accents(const step_t *s) { return s->flags & SF_ACCENT ? step_lanes(s) : s->acc & step_lanes(s); }
static void step_to_grid(step_t *s)
{
    uint32_t i, k = 0;
    if (s->time != ST_NOTE)
        return;
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t l = drum_lane(s->note[i]);
        if (s->note[i] == DRUM_LANE_NOTE[l])
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[k++] = s->note[i];
    }
    for (i = k; i < 4u; i++)
        s->note[i] = 0;
    s->n = (uint8_t)k;
    if (!k && (s->flags & SF_ACCENT)) {
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
}

typedef struct {
    dx_voice_t x;                /* the hit: patch A's voice */
    dx_voice_t xb;               /* (ESPER, STACK) patch B's voice, struck with it */
    uint8_t owner;               /* the voice playing the lane: index + 1, 0 = none */
    int8_t st;                   /* its semitones from the lane's pitch (the GM map) */
    uint8_t lean;                /* (ESPER) 1: the hit leans to B (a note below 35, the pads' bottom row) */
} drum_lane_t;
ENG_MEM_FITS("DRUM-X", sizeof(drum_lane_t) * DV_NLANE);

static drum_lane_t *drum_kit_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (drum_lane_t *)ENG_MEM(t - trk) : 0;
}
static drum_lane_t *drum_lane_of(track_t *t, const voice_t *v)
{
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v);
    if (!K || i >= NVOICE)
        return 0;
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    return L->owner == i + 1u ? L : 0;
}
/* different pitches on a lane share its one sounding voice (voice.c) */
static voice_t *drum_reuse(track_t *t, uint32_t note)
{
    drum_lane_t *K = drum_kit_of(t);
    uint32_t lane = drum_lane(note), owner = K ? K[lane].owner : 0;
    voice_t *v;
    if (!owner || owner > NVOICE)
        return 0;
    v = &t->v[owner - 1u];
    return v->active && (uint32_t)v->s[0] == lane ? v : 0;
}

static void drum_note_on(track_t *t, voice_t *v)
{
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v), lane, ix;
    int32_t down;
    if (!K || i >= NVOICE)
        return;
    ix = drum_gm_ix(v->note, &down);
    lane = (uint32_t)DRUM_GM[ix][0];
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    if (L->owner == i + 1u)                              /* this voice played another lane: it stops there */
        L->owner = 0;
    L = &K[lane];
    L->st = (int8_t)clamp(DRUM_GM[ix][1] + down, -48, 24);
    L->lean = (uint8_t)(v->note < 35u);                  /* (ESPER) below 35: B leaning in */
    L->owner = (uint8_t)(i + 1u);                        /* (its last voice, if another, ends: drum_amp) */
    v->s[0] = (int32_t)lane;
    v->env_out = v->vel * 258;                           /* the hit starts at its level (no ramp from 0) */
    v->env = 1 << 24;                                    /* the ADSR held at full from here (a key-off before the
                                                          * first block must not end a fresh voice) */
    dx_trigger(&L->x);
    dx_trigger(&L->xb);                                  /* (ESPER, STACK: B with it) */
    if (lane == DV_HATC) {                               /* a closed hat chokes the open one */
        dx_choke(&K[DV_HATO].x);
        dx_choke(&K[DV_HATO].xb);
    }
}

static int32_t drum_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const drum_lane_t *L = drum_lane_of(t, v);
    (void)adsr;
    if (!v->active)
        return 0;
    if (!L || (!L->x.live && !L->x.trig && !L->xb.live && !L->xb.trig)) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

/* ESPER: the drum track's own kit (T4, the only DRUM track: engines.c esper_eng_allowed), each lane editable on DRUM A /
 * DRUM B (ui_drumx.c): a copy of the factory kit KIT names, taken again when KIT turns or a preset loads (dk_reset);
 * a project keeps it in the drum track's FM6 patch slot (unused there: dk_pack, dk_unpack). dk_sel: the lane the pages
 * edit, the last pad struck (seq.c esper_pads_block) */
static dx_lane_t dk_lane[DV_NLANE];
static uint8_t dk_lay[DV_NLANE];
static uint8_t dk_drv[DV_NLANE];                         /* DRIVE 0..7 (0 off; 1 JIANT's x3), the mode's DX_DRIVE with it */
static volatile int16_t dk_src = -1;                     /* the factory kit the copy came from; -1: take KIT's again */
static uint8_t dk_sel;
static void dk_reset(void) { dk_src = -1; }
static void dk_take(uint32_t kit)                        /* (audio ISR, or the main loop with it off) */
{
    kit %= DX_NKIT;
    memcpy(dk_lane, DX_KITS[kit].lane, sizeof dk_lane);
    memcpy(dk_lay, DX_KITS[kit].lay, sizeof dk_lay);
    {
        uint32_t l;
        for (l = 0; l < DV_NLANE; l++)
            dk_drv[l] = (uint8_t)(dk_lane[l].mode >> 7);
    }
    dk_src = (int16_t)kit;
}
/* the copy into a project's 128-byte patch slot, every byte 7-bit (project.c checks): "DX", version 1, the kit; then per
 * lane its mode's low 7 bits, its DRIVE bit, A's five values, B's five; then each lane's LAYER byte as two nibbles */
#define DK_PACKED (4u + DV_NLANE * 12u + DV_NLANE * 2u)
_Static_assert(DK_PACKED <= 128u, "the kit fits a patch slot");
static void dk_pack(uint8_t *b)
{
    uint32_t l, i, o = 4;
    memset(b, 0, 128);
    b[0] = 'D', b[1] = 'X', b[2] = 1, b[3] = (uint8_t)(dk_src < 0 ? 0 : dk_src);
    if (dk_src < 0) {                                    /* (not taken yet: the kit KIT names, as it would play) */
        b[2] = 0;
        return;
    }
    for (l = 0; l < DV_NLANE; l++) {
        b[o++] = dk_lane[l].mode & 0x7Fu;
        b[o++] = dk_drv[l] & 7u;                         /* (DRIVE 0..7; a kit from before: 0 / 1) */
        for (i = 0; i < DXP_N; i++) b[o++] = dk_lane[l].a[i] & 0x7Fu;
        for (i = 0; i < DXP_N; i++) b[o++] = dk_lane[l].b[i] & 0x7Fu;
    }
    for (l = 0; l < DV_NLANE; l++) {
        b[o++] = dk_lay[l] & 15u;
        b[o++] = dk_lay[l] >> 4;
    }
}
/* a slot that holds a kit (dk_pack's, version 1) into the copy, kit k its source (the track's KIT, so it is not taken
 * again): 1; anything else (a project from before, a slot never written): 0, the copy left to KIT */
static int dk_unpack(const uint8_t *b, uint32_t k)
{
    uint32_t l, i, o = 4;
    dx_lane_t ln[DV_NLANE];
    uint8_t drv[DV_NLANE];
    if (b[0] != 'D' || b[1] != 'X' || b[2] != 1u)
        return 0;
    for (l = 0; l < DV_NLANE; l++) {
        drv[l] = (uint8_t)(b[o + 1u] & 7u);
        ln[l].mode = (uint8_t)((b[o] & 0x7Fu) | (drv[l] ? 0x80u : 0u));
        o += 2u;
        for (i = 0; i < DXP_N; i++) ln[l].a[i] = b[o++] & 0x7Fu;
        for (i = 0; i < DXP_N; i++) ln[l].b[i] = b[o++] & 0x7Fu;
    }
    if (!dx_kit_ok(ln))
        return 0;
    memcpy(dk_lane, ln, sizeof dk_lane);
    memcpy(dk_drv, drv, sizeof dk_drv);
    for (l = 0; l < DV_NLANE; l++, o += 2u)
        dk_lay[l] = (uint8_t)((b[o] & 15u) | (b[o + 1u] & 15u) << 4);
    dk_src = (int16_t)(k % DX_NKIT);
    return 1;
}
/* the fields of DRUM A (side 0) and DRUM B (side 1), 8 each: the side's PITCH PMOD DECAY NOISE COLOR, then A: WAVE
 * FILT PM (the pitch modulation), B: SNAP DRIVE LAYER (the mode and the LAYER are the lane's, both sides') */
enum { DKF_WAVE = DXP_N, DKF_FILT, DKF_PM };
enum { DKF_SNAP = DXP_N, DKF_DRIVE, DKF_LAYER };
static uint32_t dk_max(uint32_t side, uint32_t f)
{
    if (f < DXP_N)
        return 127u;
    if (!side)
        return f == DKF_WAVE ? 3u : f == DKF_FILT ? 2u : 3u;
    return f == DKF_LAYER ? 15u : f == DKF_DRIVE ? 7u : 1u;
}
static uint32_t dk_get(uint32_t side, uint32_t f)
{
    const dx_lane_t *L;
    uint32_t m;
    if (dk_src < 0)                                      /* (not taken yet: the kit the selected track's KIT names) */
        dk_take(drum_kit_ix(trk[song.sel % NTRK].p));
    L = &dk_lane[dk_sel % DV_NLANE];
    m = L->mode;
    if (f < DXP_N)
        return side ? L->b[f] : L->a[f];
    if (!side)
        return f == DKF_WAVE ? m & 3u : f == DKF_FILT ? (m >> 2) & 3u : (m >> 5) & 3u;
    return f == DKF_SNAP ? (m >> 4) & 1u : f == DKF_DRIVE ? dk_drv[dk_sel % DV_NLANE] : dk_lay[dk_sel % DV_NLANE] & 15u;
}
static void dk_set(uint32_t side, uint32_t f, uint32_t v)
{
    dx_lane_t *L;
    uint32_t m;
    if (dk_src < 0)
        dk_take(drum_kit_ix(trk[song.sel % NTRK].p));
    L = &dk_lane[dk_sel % DV_NLANE];
    m = L->mode;
    v = v > dk_max(side, f) ? dk_max(side, f) : v;
    if (f < DXP_N) {
        if (side)
            L->b[f] = (uint8_t)v;
        else
            L->a[f] = (uint8_t)v;
        return;
    }
    if (!side)
        m = f == DKF_WAVE ? (m & ~3u) | v : f == DKF_FILT ? (m & ~0x0Cu) | v << 2 : (m & ~0x60u) | v << 5;
    else if (f == DKF_SNAP)
        m = (m & ~0x10u) | v << 4;
    else if (f == DKF_DRIVE) {
        dk_drv[dk_sel % DV_NLANE] = (uint8_t)v;
        m = (m & 0x7Fu) | (v ? 0x80u : 0u);
    }
    else
        dk_lay[dk_sel % DV_NLANE] = (uint8_t)((dk_lay[dk_sel % DV_NLANE] & 0xF0u) | v);
    L->mode = (uint8_t)m;
}

static void drum_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    drum_lane_t *L = drum_lane_of(t, v);
    uint32_t lane = (uint32_t)v->s[0] & (DV_NLANE - 1u), kit = drum_kit_ix(p), i;
    int32_t y[CTL], yb[CTL], lv = clamp(p[P_LN0 + lane], 0, 127), tr, mr, ga, gb, nm;
    vmod_t ml;
    if (!L)
        return;
    if (lv < 127) {                                      /* the lane's LEVEL (square law) on the amplitude ramp */
        int32_t gl = lv * lv * 2 + (lv * lv >> 6);
        ml.amp0 = (m->amp0 >> 4) * gl >> 11;
        ml.amp1 = (m->amp1 >> 4) * gl >> 11;
        m = &ml;
    }
    if (n > CTL)
        n = CTL;
    if (dk_src != (int16_t)kit)                          /* (ESPER) KIT turned, a preset loaded: the kit taken again */
        dk_take(kit);
    dx_ln_cur = lane;                                    /* (the lane's LAYER, the kit's: drumx_voice.c dx_run) */
    dx_lay[lane] = dk_lay[lane];
    dx_drv[lane] = dk_drv[lane];
    mr = clamp(p[P_E5], 0, 127);                         /* (ESPER) A/B, the mod wheel taking it from the knob's value
                                                          * to the far end (B from below the middle, A from above),
                                                          * read every block: a ringing hit moves too */
    if (t->mw)
        mr += ((mr < 64 ? 127 - mr : -mr) * (int32_t)t->mw) / 127;
    if (L->lean)                                         /* a B-leaning hit (the pads' bottom row): halfway on to B */
        mr += (128 - mr) / 2;
    /* STACK: A and B, each a voice of its own (A at morph 0, B at 127), summed. Their gains (Q12): both full from the
     * middle out to the far side's quarter, then the far one down to 0 at its end; the sum x1 at either end, x2/3 with
     * both full (two layers of one drum add up close to in phase). A side at 0 is not run, and its hit ends there (a
     * wheel bringing it back later brings it with the next hit, not a stale one) */
    ga = mr <= 64 ? 4096 : (127 - mr) * 4096 / 63;
    gb = mr >= 64 ? 4096 : mr * 4096 / 64;
    nm = (4096 << 12) / (4096 + (ga < gb ? ga : gb) / 2);
    ga = (ga * nm) >> 12;
    gb = (gb * nm) >> 12;
    tr = L->st * 16 + (p[P_E1] - 64) * 3;
    if (ga)
        dx_run(&dk_lane[lane], &L->x, 0, tr, p[P_E3] - 64, p[P_E2] - 64, p[P_E4] - 64, p[P_E6], p[P_E7], y, n);
    else {
        L->x.live = L->x.trig = 0;
        for (i = 0; i < n; i++)
            y[i] = 0;
    }
    if (gb)
        dx_run(&dk_lane[lane], &L->xb, 127, tr, p[P_E3] - 64, p[P_E2] - 64, p[P_E4] - 64, p[P_E6], p[P_E7], yb, n);
    else
        L->xb.live = L->xb.trig = 0;
    for (i = 0; i < n; i++)
        y[i] = ((y[i] >> 2) * ga + (gb ? (yb[i] >> 2) * gb : 0)) >> 10;
    if ((drum_mute[(uint32_t)(t - trk) % NPART] >> lane) & 1u)
        return;                                          /* (a muted lane rings on unheard) */
    tr = DX_TRIM[kit][lane] >> 1;                        /* (ESPER) the lane evened out with the others, Q11 */
    for (i = 0; i < n; i++) {                            /* x1.25 and the knee below, in 32 bits (as DRUM's) */
        int32_t s = (y[i] * tr) >> 11;
        out[i] += voice_amp(soft_knee(s + (s >> 2), 24000), m, i) << 1;
    }
}

/* the GM drum map, the first C (key 7) is the kick (C2, 36) */
static int32_t drum_keys(const track_t *t, uint32_t k)
{
    (void)t;
    return clamp(29 + 12 * song.octave + (int32_t)k, 0, 127);
}

/* {KIT, TUNE, TONE, DECY, NOIS, MRPH, FOLD, FM}: a preset a kit (the first: core.h DRUM_KIT_E) */
#define DXP(name, k, rev) {name, {k, 64, 64, 64, 64, 64, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, rev), PAT(12)}
static const preset_t DRUM_PRESETS[] = {
    {"DRUMX", DRUM_KIT_E, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 20), PAT(12)},   /* (ESPER: was DRUM KIT, hidden) */
    DXP("909 CLUB", 1, 20), DXP("808 BOOM", 2, 20), DXP("LOFI DUST", 3, 30), DXP("INDUSTRIAL", 4, 40),
    DXP("ACOUSTIC", 5, 30), DXP("DUB ROOTS", 6, 50), DXP("TECHNO RAW", 7, 20), DXP("BREAKS", 8, 20),
    /* ESPER: the industrial set, for the waveguides (REVERB TYPE TUBE / STRING) */
    {"FOUNDRY", {4, 58, 80, 70, 72, 100, 40, 50}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 60), PAT(12)},
    {"RUST BELT", {7, 52, 90, 60, 80, 80, 70, 30}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 50), PAT(12)},
    {"PISTON", {2, 60, 70, 56, 50, 30, 20, 90}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 40), PAT(12)},
};

static const engine_t ENG_DRUM = {
    .name = "DRUM",
    .page_title = {"KIT", "HIT"},
    .edit = {
        {"KIT", F_ENUM, 0, DX_NKIT - 1, 0, N_DRUM_KIT, 0},
        {"TUNE", F_PCT, 0, 127, 64, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"DECY", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 64, 0, 0},
        {"A/B", F_PCT, 0, 127, 64, 0, 0},               /* (ESPER: STACK's balance, drum_render) */
        {"FOLD", F_PCT, 0, DX_FOLD_MAX, 0, 0, 0},       /* (ESPER: past 100 %, drumx_voice.c dx_run) */
        {"FM", F_PCT, 0, DX_FM_MAX, 0, 0, 0},           /* (ESPER: past 100 %, drumx_voice.c dx_run) */
    },
    .presets = DRUM_PRESETS,
    .npresets = NELEM(DRUM_PRESETS),
    .note_on = drum_note_on,
    .render = drum_render,
    .amp = drum_amp,
    .knob = {P_E5, P_E1, P_E2, P_E3},
    .poly = DV_NLANE,
    .oneshot = 1,
    .keys = drum_keys,
    .mem = sizeof(drum_lane_t) * DV_NLANE,
};
