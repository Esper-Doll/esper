/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * ESPER (SMK-37 Pro, phase 2): DRUM is DRUM-X, the drum engine of JIANT FM by juanjiant-bit
 * (https://github.com/juanjiant-bit/JIANT, GPL-3.0-only: drumx_voice.c as written, its factory kits), wrapped the way
 * Skiff (https://github.com/illuminus5/skiff, GPL-3.0-only, eng_drumx.c) wraps it for a plain Felucca tree. The FM-1
 * build keeps Felucca's DRUM (eng_drum.c, drum_voice.c): engines.c picks this file for BOARD_SMK37 only.
 *
 * DRUM-X (drumx_voice.c, after Sonic Charge's Microtonic): 8 lanes, KICK SNARE CLAP HAT CL HAT OP TOM RIM BELL, each a
 * synthesized sound with two patches A and B and a MORPH between them. A track's KIT (P_E0) picks one of the factory
 * kits (DX_KITS; ESPER, 2026-11-21, written anew after the volca drum, every part an A body and a B character with its
 * own sources, A/B, DRIVE, BIT, PAN and sends: CRYPT, FURNACE, SEANCE, BONEYARD, RESONANT, BOOM ROOM, GLITCH, MARCH,
 * LOCUST, DUST), stored as any parameter: projects and user presets keep it with no new format (a project keeps its
 * own copy of the kit as well: dk_pack).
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
static const uint8_t DK_PLAYS[DX_NKIT] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};   /* (params.c enum_orig: no aliases here) */
/* (ESPER, 2026-11-21: the kits written anew, drumx_voice.c DX_KITS) */
static const char *const N_DRUM_KIT[] = {"CRYPT", "FURNC", "SEANC", "BONES", "RESON", "BOOM", "GLTCH", "MARCH", "LOCST",
                                         "DUST"};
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
static volatile uint8_t esper_lhit[DV_NLANE];            /* (ESPER) each lane's hits, counted (esper_scene.c) */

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
    esper_lhit[lane]++;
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
/* ESPER (kit v2): layer B's own sources (WAVE | FILT << 2 | PM << 5, the mode's bits; A keeps dk_lane's), SAW on a
 * side (bit 0 A, bit 1 B), the lane's A/B balance (STACK: 0 A .. 64 both .. 127 B) and its BIT (0 off, 1..7) */
#define DK_SRC_BITS 0x6Fu                                /* (a mode's WAVE, FILT, PM: not SNAP, not DRIVE) */
static uint8_t dk_modeb[DV_NLANE], dk_saw[DV_NLANE], dk_bal[DV_NLANE], dk_bit[DV_NLANE];
/* ESPER: each lane's PAN (-16..15, x4: -64..60) and its REV and DLY sends (0..63, a feed of the bus of its own, on top
 * of the track's sends: JIANT's SEND, the volca's part send), kept in the drum track's 20 FM4 operator parameters
 * (P_FM1_ATK .. P_FM4_LEVEL: the DIGITAL engine is not built here, FELUCCA_FM4 0, and T4 is DRUM only), 7 bits each, as
 * differences: PAN from the centre, the sends from the kit's own (DX_KITS .snd: bus 3 REVERB, 2 DELAY), XORed with
 * the parameters' defaults, so a track at its defaults (a preset, a new project) is the kit's own image. 17 bits a
 * lane, 136 of 140. dk_mix_sync decodes them when they change (a block's check: the 20 compared) */
#define DK_MIX_P0 P_FM1_ATK
#define DK_MIX_NP 20u
_Static_assert(P_FM4_LEVEL - P_FM1_ATK + 1 == DK_MIX_NP && !FELUCCA_FM4, "the lanes' mix in FM4's parameters");
static int8_t dk_pan[DV_NLANE];
static uint8_t dk_rev[DV_NLANE], dk_dly[DV_NLANE];
static int16_t dk_mix_seen[DK_MIX_NP] = {-1};
#define DK_MIX_DEF(k) ((k) % 5u == 2u || (k) % 5u == 4u ? 127u : 0u)   /* (params.c FMOP: SUS, LVL 127; the bench checks) */
static uint8_t dk_mix_kit = 0xFF;
static uint32_t dk_snd_of(uint32_t kit, uint32_t l, uint32_t bus)   /* the kit's own send to a bus (3 REVERB, 2 DELAY) */
{
    const dx_kit_t *K = &DX_KITS[kit % DX_NKIT];
    return (bus == 3u ? K->rev[l & 7u] : bus == 2u ? K->dly[l & 7u] : 0u) & 63u;
}
static uint32_t dk_pan_of(uint32_t kit, uint32_t l) { return (uint32_t)DX_KITS[kit % DX_NKIT].pan[l & 7u] & 31u; }   /* (5 bits) */
static uint32_t dk_mix_bit(const int16_t *p, uint32_t pos)
{
    uint32_t k = pos / 7u, d = DK_MIX_DEF(k);
    return (((uint32_t)p[DK_MIX_P0 + k] ^ d) >> (pos % 7u)) & 1u;
}
static void dk_mix_sync(const track_t *t, uint32_t kit)
{
    uint32_t l, i, pos = 0, v;
    if (!memcmp(dk_mix_seen, &t->p[DK_MIX_P0], sizeof dk_mix_seen) && dk_mix_kit == kit)
        return;
    memcpy(dk_mix_seen, &t->p[DK_MIX_P0], sizeof dk_mix_seen);
    dk_mix_kit = (uint8_t)kit;
    for (l = 0; l < DV_NLANE; l++) {
        for (i = 0, v = 0; i < 5u; i++)
            v |= dk_mix_bit(t->p, pos++) << i;
        v = (v + dk_pan_of(kit, l)) & 31u;           /* (from the kit's own pan) */
        dk_pan[l] = (int8_t)(v >= 16u ? (int32_t)v - 32 : (int32_t)v);
        for (i = 0, v = 0; i < 6u; i++)
            v |= dk_mix_bit(t->p, pos++) << i;
        dk_rev[l] = (uint8_t)((v + dk_snd_of(kit, l, 3)) & 63u);
        for (i = 0, v = 0; i < 6u; i++)
            v |= dk_mix_bit(t->p, pos++) << i;
        dk_dly[l] = (uint8_t)((v + dk_snd_of(kit, l, 2)) & 63u);
    }
}
static void dk_mix_put(track_t *t, uint32_t kit, uint32_t lane, uint32_t f, int32_t val)   /* f: 0 PAN, 1 REV, 2 DLY */
{
    uint32_t l, i, pos = 0, v, k;
    int16_t q[DK_MIX_NP];
    dk_mix_sync(t, kit);
    if (f == 0u)
        dk_pan[lane & 7u] = (int8_t)clamp(val, -16, 15);
    else if (f == 1u)
        dk_rev[lane & 7u] = (uint8_t)clamp(val, 0, 63);
    else
        dk_dly[lane & 7u] = (uint8_t)clamp(val, 0, 63);
    for (k = 0; k < DK_MIX_NP; k++)
        q[k] = 0;
    for (l = 0; l < DV_NLANE; l++) {
        uint32_t fl[3] = {((uint32_t)dk_pan[l] - dk_pan_of(kit, l)) & 31u, (dk_rev[l] - dk_snd_of(kit, l, 3)) & 63u,
                          (dk_dly[l] - dk_snd_of(kit, l, 2)) & 63u}, nb[3] = {5, 6, 6};
        for (k = 0; k < 3u; k++)
            for (i = 0, v = fl[k]; i < nb[k]; i++, pos++)
                q[pos / 7u] |= (int16_t)(((v >> i) & 1u) << (pos % 7u));
    }
    for (k = 0; k < DK_MIX_NP; k++)
        t->p[DK_MIX_P0 + k] = (int16_t)((uint32_t)q[k] ^ DK_MIX_DEF(k));
}
/* the drum track's block (fx.c mix_part, ESPER): the lanes' sides (each lane's pan as the difference it makes, the mid
 * in the voice's own output) and their feeds of DELAY and REVERB, cleared before it renders; dk_img: any of it this
 * block (else fx.c mixes the part as before) */
static int32_t dk_side[CTL], dk_frev[CTL], dk_fdly[CTL];
static uint8_t dk_img;
static volatile int16_t dk_src = -1;                     /* the factory kit the copy came from; -1: take KIT's again */
static uint8_t dk_sel;
static void dk_reset(void) { dk_src = -1; }
static void dk_take(uint32_t kit)                        /* (audio ISR, or the main loop with it off) */
{
    const dx_kit_t *K;
    uint32_t l;
    kit %= DX_NKIT;
    K = &DX_KITS[kit];
    memcpy(dk_lane, K->lane, sizeof dk_lane);
    memcpy(dk_lay, K->lay, sizeof dk_lay);
    for (l = 0; l < DV_NLANE; l++) {             /* (ESPER: the kit's every part, B's sources to its pan) */
        dk_drv[l] = (uint8_t)(K->drv[l] & 7u);
        dk_lane[l].mode = (uint8_t)((dk_lane[l].mode & 0x7Fu) | (dk_drv[l] ? 0x80u : 0u));
        dk_modeb[l] = (uint8_t)(K->modeb[l] & DK_SRC_BITS);
        dk_saw[l] = (uint8_t)(K->saw[l] & 3u);
        dk_bal[l] = (uint8_t)(K->bal[l] & 127u);
        dk_bit[l] = (uint8_t)(K->bit[l] & 7u);
    }
    dk_src = (int16_t)kit;
}
/* the copy into a project's 128-byte patch slot, every byte 7-bit (project.c checks): "DX", the version, the kit; then
 * (version 2, ESPER) a stream of bits, 7 a byte, low first, per lane: A's mode (WAVE FILT SNAP PM, 7), DRIVE 3, A's
 * five values 7 each, B's five, LAYER 8, B's sources (WAVE FILT PM, 6), SAW 2, A/B 7, BIT 3: 106 bits a lane, 848 in
 * all, 122 bytes after the 4. Version 1 (before: per lane the mode's 7 bits, DRIVE, A's five, B's five as bytes, then
 * each lane's LAYER as two nibbles) still reads, B's sources as A's, A/B 64, no BIT */
#define DK_LANE_BITS 106u
#define DK_PACKED (4u + (DV_NLANE * DK_LANE_BITS + 6u) / 7u)
_Static_assert(DK_PACKED <= 128u, "the kit fits a patch slot");
typedef struct { uint8_t *b; const uint8_t *r; uint32_t pos; } dk_bits_t;
static void dk_put(dk_bits_t *w, uint32_t v, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++, w->pos++)
        w->b[4u + w->pos / 7u] |= (uint8_t)(((v >> i) & 1u) << (w->pos % 7u));
}
static uint32_t dk_get_bits(dk_bits_t *r, uint32_t n)
{
    uint32_t i, v = 0;
    for (i = 0; i < n; i++, r->pos++)
        v |= (uint32_t)((r->r[4u + r->pos / 7u] >> (r->pos % 7u)) & 1u) << i;
    return v;
}
static void dk_pack(uint8_t *b)
{
    uint32_t l, i;
    dk_bits_t w = {b, 0, 0};
    memset(b, 0, 128);
    b[0] = 'D', b[1] = 'X', b[2] = 2, b[3] = (uint8_t)(dk_src < 0 ? 0 : dk_src);
    if (dk_src < 0) {                                    /* (not taken yet: the kit KIT names, as it would play) */
        b[2] = 0;
        return;
    }
    for (l = 0; l < DV_NLANE; l++) {
        dk_put(&w, dk_lane[l].mode & 0x7Fu, 7);
        dk_put(&w, dk_drv[l] & 7u, 3);
        for (i = 0; i < DXP_N; i++)
            dk_put(&w, dk_lane[l].a[i] & 0x7Fu, 7);
        for (i = 0; i < DXP_N; i++)
            dk_put(&w, dk_lane[l].b[i] & 0x7Fu, 7);
        dk_put(&w, dk_lay[l], 8);
        dk_put(&w, (dk_modeb[l] & 0x0Fu) | ((dk_modeb[l] >> 5) & 3u) << 4, 6);
        dk_put(&w, dk_saw[l] & 3u, 2);
        dk_put(&w, dk_bal[l] & 0x7Fu, 7);
        dk_put(&w, dk_bit[l] & 7u, 3);
    }
}
/* a slot that holds a kit (dk_pack's, version 1 or 2) into the copy, kit k its source (the track's KIT, so it is not
 * taken again): 1; anything else (a project from before, a slot never written): 0, the copy left to KIT */
static int dk_unpack(const uint8_t *b, uint32_t k)
{
    uint32_t l, i, o = 4;
    dx_lane_t ln[DV_NLANE];
    uint8_t drv[DV_NLANE], lay[DV_NLANE], mb[DV_NLANE], sw[DV_NLANE], bal[DV_NLANE], bit[DV_NLANE];
    if (b[0] != 'D' || b[1] != 'X' || (b[2] != 1u && b[2] != 2u))
        return 0;
    if (b[2] == 1u) {
        for (l = 0; l < DV_NLANE; l++) {
            drv[l] = (uint8_t)(b[o + 1u] & 7u);
            ln[l].mode = (uint8_t)((b[o] & 0x7Fu) | (drv[l] ? 0x80u : 0u));
            o += 2u;
            for (i = 0; i < DXP_N; i++) ln[l].a[i] = b[o++] & 0x7Fu;
            for (i = 0; i < DXP_N; i++) ln[l].b[i] = b[o++] & 0x7Fu;
        }
        for (l = 0; l < DV_NLANE; l++, o += 2u)
            lay[l] = (uint8_t)((b[o] & 15u) | (b[o + 1u] & 15u) << 4);
        for (l = 0; l < DV_NLANE; l++) {
            mb[l] = (uint8_t)(ln[l].mode & DK_SRC_BITS);
            sw[l] = bit[l] = 0;
            bal[l] = 64;
        }
    } else {
        dk_bits_t r = {0, b, 0};
        for (l = 0; l < DV_NLANE; l++) {
            uint32_t m = dk_get_bits(&r, 7), s6;
            drv[l] = (uint8_t)dk_get_bits(&r, 3);
            ln[l].mode = (uint8_t)(m | (drv[l] ? 0x80u : 0u));
            for (i = 0; i < DXP_N; i++) ln[l].a[i] = (uint8_t)dk_get_bits(&r, 7);
            for (i = 0; i < DXP_N; i++) ln[l].b[i] = (uint8_t)dk_get_bits(&r, 7);
            lay[l] = (uint8_t)dk_get_bits(&r, 8);
            s6 = dk_get_bits(&r, 6);
            mb[l] = (uint8_t)((s6 & 0x0Fu) | ((s6 >> 4) & 3u) << 5);
            sw[l] = (uint8_t)dk_get_bits(&r, 2);
            bal[l] = (uint8_t)dk_get_bits(&r, 7);
            bit[l] = (uint8_t)dk_get_bits(&r, 3);
            if (((mb[l] >> 2) & 3u) > DXF_HP)
                return 0;
        }
    }
    if (!dx_kit_ok(ln))
        return 0;
    memcpy(dk_lane, ln, sizeof dk_lane);
    memcpy(dk_drv, drv, sizeof dk_drv);
    memcpy(dk_lay, lay, sizeof dk_lay);
    memcpy(dk_modeb, mb, sizeof dk_modeb);
    memcpy(dk_saw, sw, sizeof dk_saw);
    memcpy(dk_bal, bal, sizeof dk_bal);
    memcpy(dk_bit, bit, sizeof dk_bit);
    dk_src = (int16_t)(k % DX_NKIT);
    return 1;
}
/* ESPER: the drum editor's fields (ui_drumx.c), 8 a page, of the lane dk_sel (the last pad struck):
 *   DK_LAYER_A / DK_LAYER_B (DRUM LAYER, its side dk_layer: a top pad picks A, a bottom one B there): PITCH PMOD DECAY
 *     NOISE COLOR, WAVE (SINE FM METAL BELL SAW), FILT (the noise's: LP BP HP), PM (DECAY LONG NOISE SINE)
 *   DK_PART (DRUM PART, the lane's): SNAP, DRIVE (OFF 1..7), BIT (OFF 1..7), LAYER (0..15), FDBK (0..15), PAN (-16..15:
 *     -64..60), REV, DLY (0..63, the lane's own feeds: dk_mix_put, in the drum track's parameters)
 *   DK_MIX (DRUM MIX): the 8 lanes' A/B, one a knob (f the lane)
 * dk_range, dk_fget, dk_fset; the kit taken first if it is not yet */
enum { DK_LAYER_A, DK_LAYER_B, DK_PART, DK_MIX };
static uint32_t esper_drum_tr(void)                     /* the drum track: the one DRUM track, T4 (engines.c) */
{
    uint32_t i;
    for (i = 0; i < NTRK && trk[i].eng_req % NENGINES != ENGI_DRUM; i++)
        ;
    return i;
}
enum { DKL_WAVE = DXP_N, DKL_FILT, DKL_PM };
enum { DKP_SNAP, DKP_DRIVE, DKP_BIT, DKP_LAYER, DKP_FDBK, DKP_PAN, DKP_REV, DKP_DLY };
#define DK_WAVES 5u                                      /* SINE FM METAL BELL, SAW (dk_saw) */
static uint8_t dk_layer;                                 /* DRUM LAYER's layer: 0 A, 1 B */
static void dk_range(uint32_t k, uint32_t f, int32_t *mn, int32_t *mx)
{
    *mn = 0;
    if (k <= DK_LAYER_B)
        *mx = f < DXP_N ? 127 : f == DKL_WAVE ? (int32_t)DK_WAVES - 1 : f == DKL_FILT ? 2 : 3;
    else if (k == DK_PART) {
        static const int8_t MX[8] = {1, 7, 7, 15, 15, 15, 63, 63};
        *mx = MX[f & 7u];
        if (f == DKP_PAN)
            *mn = -16;
    } else
        *mx = 127;
}
static void dk_ready(void)
{
    if (dk_src < 0)                                      /* (not taken yet: the kit the selected track's KIT names) */
        dk_take(drum_kit_ix(trk[song.sel % NTRK].p));
}
static int32_t dk_fget(uint32_t k, uint32_t f)
{
    uint32_t l = dk_sel % DV_NLANE, m;
    const dx_lane_t *L = &dk_lane[l];
    dk_ready();
    if (k <= DK_LAYER_B) {
        m = k == DK_LAYER_A ? L->mode : dk_modeb[l];
        if (f < DXP_N)
            return k == DK_LAYER_B ? L->b[f] : L->a[f];
        if (f == DKL_WAVE)
            return (dk_saw[l] >> (k == DK_LAYER_B)) & 1u ? (int32_t)DK_WAVES - 1 : (int32_t)(m & 3u);
        return f == DKL_FILT ? (int32_t)((m >> 2) & 3u) : (int32_t)((m >> 5) & 3u);
    }
    if (k == DK_MIX)
        return dk_bal[f & 7u];
    switch (f) {
    case DKP_SNAP: return (L->mode >> 4) & 1u;
    case DKP_DRIVE: return dk_drv[l];
    case DKP_BIT: return dk_bit[l];
    case DKP_LAYER: return dk_lay[l] & 15u;
    case DKP_FDBK: return dk_lay[l] >> 4;
    default:
        if (esper_drum_tr() < NTRK)
            dk_mix_sync(&trk[esper_drum_tr()], drum_kit_ix(trk[esper_drum_tr()].p));
        return f == DKP_PAN ? dk_pan[l] : f == DKP_REV ? dk_rev[l] : dk_dly[l];
    }
}
static void dk_fset(uint32_t k, uint32_t f, int32_t v)
{
    uint32_t l = dk_sel % DV_NLANE, b = k == DK_LAYER_B;
    dx_lane_t *L = &dk_lane[l];
    int32_t mn, mx;
    dk_ready();
    dk_range(k, f, &mn, &mx);
    v = clamp(v, mn, mx);
    if (k <= DK_LAYER_B) {
        uint8_t *m = b ? &dk_modeb[l] : &L->mode;
        if (f < DXP_N) {
            if (b)
                L->b[f] = (uint8_t)v;
            else
                L->a[f] = (uint8_t)v;
        } else if (f == DKL_WAVE) {
            if (v == (int32_t)DK_WAVES - 1)
                dk_saw[l] |= (uint8_t)(1u << b);
            else {
                dk_saw[l] &= (uint8_t)~(1u << b);
                *m = (uint8_t)((*m & ~3u) | (uint32_t)v);
            }
        } else if (f == DKL_FILT)
            *m = (uint8_t)((*m & ~0x0Cu) | (uint32_t)v << 2);
        else
            *m = (uint8_t)((*m & ~0x60u) | (uint32_t)v << 5);
        return;
    }
    if (k == DK_MIX) {
        dk_bal[f & 7u] = (uint8_t)v;
        return;
    }
    switch (f) {
    case DKP_SNAP: L->mode = (uint8_t)((L->mode & ~0x10u) | (uint32_t)v << 4); break;
    case DKP_DRIVE: dk_drv[l] = (uint8_t)v; L->mode = (uint8_t)((L->mode & 0x7Fu) | (v ? 0x80u : 0u)); break;
    case DKP_BIT: dk_bit[l] = (uint8_t)v; break;
    case DKP_LAYER: dk_lay[l] = (uint8_t)((dk_lay[l] & 0xF0u) | (uint32_t)v); break;
    case DKP_FDBK: dk_lay[l] = (uint8_t)((dk_lay[l] & 0x0Fu) | (uint32_t)v << 4); break;
    default:
        if (esper_drum_tr() < NTRK)
            dk_mix_put(&trk[esper_drum_tr()], drum_kit_ix(trk[esper_drum_tr()].p), l,
                       f == DKP_PAN ? 0u : f == DKP_REV ? 1u : 2u, v);
    }
}

/* the pads' bottom row (a note below 35): how far its hit goes on from the part's A/B toward B (/128), and its
 * stroke's own pitch (semitones) and decay (DECAY's offset); dk_lean_top the top row's toward A (/128).
 * ESPER, 2026-11-21: "alt stroke", chosen by ear over halfway (as before: hardly told apart from the top pad), B
 * alone, and the rows split: 7/8 of the way to B, 3 semitones up, a little tighter: the drum's other stroke */
#define DK_LEAN 112
#define DK_LEAN_TUNE 3
#define DK_LEAN_DECAY (-10)
static uint8_t dk_lean = DK_LEAN, dk_lean_top;
static int8_t dk_lean_tune = DK_LEAN_TUNE, dk_lean_decay = DK_LEAN_DECAY;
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
    mr = clamp(dk_bal[lane] + (p[P_E5] - 64) * 2, 0, 127);   /* (ESPER) the lane's A/B (DRUM MIX), HOME's A/B a tilt
                                                          * over all (64: as mixed); the mod wheel taking it from there
                                                          * to the far end (B from below the middle, A from above),
                                                          * read every block: a ringing hit moves too */
    if (t->mw)
        mr += ((mr < 64 ? 127 - mr : -mr) * (int32_t)t->mw) / 127;
    if (L->lean)                                         /* a B-leaning hit (the pads' bottom row): on toward B */
        mr += (128 - mr) * dk_lean / 128;
    else                                                 /* .. the top row: toward A, as far as dk_lean_top says */
        mr -= mr * dk_lean_top / 128;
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
    {
        int32_t dof = p[P_E3] - 64;
        if (L->lean)                                     /* (the bottom row's stroke: its pitch, its decay) */
            tr += dk_lean_tune * 16, dof += dk_lean_decay;
        dx_saw_cur = (uint8_t)(dk_saw[lane] & 1u);
        if (ga)
            dx_run(&dk_lane[lane], &L->x, 0, tr, dof, p[P_E2] - 64, p[P_E4] - 64, p[P_E6], p[P_E7], y, n);
        else {
            L->x.live = L->x.trig = 0;
            for (i = 0; i < n; i++)
                y[i] = 0;
        }
        if (gb) {                                        /* B with its own sources (kit v2: dk_modeb, SAW) */
            dx_lane_t lb = dk_lane[lane];
            lb.mode = (uint8_t)((lb.mode & ~DK_SRC_BITS) | (dk_modeb[lane] & DK_SRC_BITS));
            dx_saw_cur = (uint8_t)((dk_saw[lane] >> 1) & 1u);
            dx_run(&lb, &L->xb, 127, tr, dof, p[P_E2] - 64, p[P_E4] - 64, p[P_E6], p[P_E7], yb, n);
        } else
            L->xb.live = L->xb.trig = 0;
    }
    for (i = 0; i < n; i++)
        y[i] = ((y[i] >> 2) * ga + (gb ? (yb[i] >> 2) * gb : 0)) >> 10;
    if (dk_bit[lane]) {                                  /* (ESPER) BIT: the lane's bits, 12 .. 4 kept (towards 0) */
        static const uint8_t SH[8] = {0, 4, 6, 8, 9, 10, 11, 12};
        uint32_t sh = SH[dk_bit[lane] & 7u];
        for (i = 0; i < n; i++)
            y[i] = y[i] < 0 ? -((-y[i]) >> sh << sh) : y[i] >> sh << sh;
    }
    if ((drum_mute[(uint32_t)(t - trk) % NPART] >> lane) & 1u)
        return;                                          /* (a muted lane rings on unheard) */
    tr = DX_TRIM[kit][lane] >> 1;                        /* (ESPER) the lane evened out with the others, Q11 */
    dk_mix_sync(t, kit);
    {
        int32_t pn = dk_pan[lane] * 4, rv = dk_rev[lane] * 520, dl = dk_dly[lane] * 520;
        int32_t gl = 4096 - (pn > 0 ? pn * 64 : 0), gr = 4096 + (pn < 0 ? pn * 64 : 0);
        int32_t gm = (gl + gr) >> 1, gs = (gl - gr) >> 1;     /* (mid, side: L = mid + side, R = mid - side) */
        if (pn || rv || dl)
            dk_img = 1;
        for (i = 0; i < n; i++) {                        /* x1.25 and the knee below, in 32 bits (as DRUM's) */
            int32_t s = (y[i] * tr) >> 11, o;
            o = voice_amp(soft_knee(s + (s >> 2), 24000), m, i) << 1;
            out[i] += gm == 4096 ? o : (o * gm) >> 12;
            if (gs)
                dk_side[i] += (o * gs) >> 12;
            if (rv)
                dk_frev[i] += mulq15(o, rv);
            if (dl)
                dk_fdly[i] += mulq15(o, dl);
        }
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
/* ESPER (2026-11-21): a preset a kit, the kit as written (HOME's knobs at the middle: each part's own A/B, the kit's
 * own sends; the track's REV a touch, the parts send their own), then a few with HOME's knobs set: FOLD, FM, the
 * tilt. The first is what INIT and a new project take (its E values: core.h DRUM_KIT_E's KIT 0) */
static const preset_t DRUM_PRESETS[] = {
    {"CRYPT KIT", {0, 64, 70, 64, 64, 64, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 10), PAT(12)},   /* (A/B 64:
                                                          * each part as mixed; DRUM_KIT_E's 100 was ACC's) */
    DXP("FURNACE", 1, 10), DXP("SEANCE", 2, 10), DXP("BONEYARD", 3, 0), DXP("RESONANT", 4, 20),
    DXP("BOOM ROOM", 5, 10), DXP("GLITCH", 6, 10), DXP("MARCH", 7, 10), DXP("LOCUST", 8, 10), DXP("DUST", 9, 10),
    /* the kits pushed: HOME's TONE DECY NOIS A/B FOLD FM */
    {"MOLTEN", {1, 60, 84, 70, 70, 96, 70, 40}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 20), PAT(12)},   /* FURNACE folded */
    {"WAKE", {2, 56, 54, 90, 56, 40, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 30), PAT(12)},     /* SEANCE, longer, A */
    {"OSSUARY", {3, 70, 80, 50, 72, 110, 30, 60}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},  /* BONEYARD, B, struck */
    {"SWARM", {8, 64, 76, 64, 70, 100, 50, 90}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 10), PAT(12)},   /* LOCUST, folded, FM */
};

static const engine_t ENG_DRUM = {
    .name = "DRUM",
    .knobs = (const uint8_t[8]){0, 1, 3, 5, 2, 4, 6, 7},   /* (ESPER: K1..K8's order, core.h) */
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
