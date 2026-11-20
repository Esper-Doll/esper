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
 *   MRPH  A .. B of every lane                    (was ACC: 100 by default, toward B)
 *   FOLD  every oscillator through a wavefolder after its envelope (was KICK: 0)
 *   FM    the FM struck with each hit, gone with its pitch envelope: a beater, a click, a metal edge (was DRV: 0)
 *
 * Keys and notes: the General MIDI drum map with the kick on the first C, as DRUM's. ESPER: a note below 35 plays the
 * lane its octave of 36..47 plays, pitched down 12 semitones for each octave below: the pads' bottom row
 * (seq.c esper_pads_block) is each drum an octave down, and a sequence records it as that note.
 *
 * Polyphony, lanes, mutes, the grid and the lane LEVELs (P_LN0..P_LN7): as DRUM's (eng_drum.c), a lane per drum, mono,
 * the 8 lanes ringing together, a closed hat choking the open one, a released key not ending a hit. */
#include "drumx_voice.c"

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
/* a note's row of the map and its extra semitones: 35..81 as they are; below 35 its octave of 36..47, 12 down for
 * each octave below (ESPER: the pitched-down pads); above 81 its octave of 36..47 as it is */
static uint32_t drum_gm_ix(uint32_t note, int32_t *down)
{
    uint32_t b;
    *down = 0;
    if (note >= 35u && note <= 81u)
        return note - 35u;
    b = 36u + (note + 120u - 36u) % 12u;
    if (note < 35u)
        *down = -12 * (int32_t)((b - note) / 12u);
    return b - 35u;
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
    dx_voice_t x;                /* the hit */
    uint8_t owner;               /* the voice playing the lane: index + 1, 0 = none */
    int8_t st;                   /* its semitones from the lane's pitch (the GM map, the pads' octave down) */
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
    L->owner = (uint8_t)(i + 1u);                        /* (its last voice, if another, ends: drum_amp) */
    v->s[0] = (int32_t)lane;
    v->env_out = v->vel * 258;                           /* the hit starts at its level (no ramp from 0) */
    v->env = 1 << 24;                                    /* the ADSR held at full from here (a key-off before the
                                                          * first block must not end a fresh voice) */
    dx_trigger(&L->x);
    if (lane == DV_HATC)                                 /* a closed hat chokes the open one */
        dx_choke(&K[DV_HATO].x);
}

static int32_t drum_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const drum_lane_t *L = drum_lane_of(t, v);
    (void)adsr;
    if (!v->active)
        return 0;
    if (!L || (!L->x.live && !L->x.trig)) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

static void drum_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    drum_lane_t *L = drum_lane_of(t, v);
    uint32_t lane = (uint32_t)v->s[0] & (DV_NLANE - 1u), kit = drum_kit_ix(p), i;
    int32_t y[CTL], lv = clamp(p[P_LN0 + lane], 0, 127);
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
    dx_ln_cur = lane;                                    /* (the lane's LAYER, the kit's: drumx_voice.c dx_run) */
    dx_lay[lane] = DX_KITS[kit].lay[lane];
    dx_run(&DX_KITS[kit].lane[lane], &L->x, p[P_E5], L->st * 16 + (p[P_E1] - 64) * 3, p[P_E3] - 64, p[P_E2] - 64,
           p[P_E4] - 64, p[P_E6], p[P_E7], y, n);
    if ((drum_mute[(uint32_t)(t - trk) % NPART] >> lane) & 1u)
        return;                                          /* (a muted lane rings on unheard) */
    for (i = 0; i < n; i++) {                            /* x1.25 and the knee below, in 32 bits (as DRUM's) */
        int32_t s = y[i];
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
    {"DRUM KIT", DRUM_KIT_E, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 20), PAT(12)},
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
        {"MRPH", F_PCT, 0, 127, 64, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
        {"FM", F_PCT, 0, 127, 0, 0, 0},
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
