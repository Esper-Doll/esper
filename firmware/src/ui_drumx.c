/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): EDIT > DRUM A and DRUM B, the drum track's struck lane edited (eng_drumx.c dk_*): the lane is the
 * last pad struck (seq.c esper_pads_block), its name in the ring's centre (esper_ring.c). Each is a page and its
 * partner, 8 knobs on the ring:
 *   DRUM A: A's PITCH PMOD DECAY NOISE COLOR, WAVE (SINE FM METAL BELL), FILT (the noise's: LP BP HP), PM (the pitch
 *           modulation: DECAY LONG NOISE SINE)
 *   DRUM B: B's PITCH PMOD DECAY NOISE COLOR, SNAP (the noise's short envelope), DRIVE (OFF, 1..7), LAYER (0..15)
 * MRPH (EDIT 2, the mod wheel) goes between A and B; WAVE .. LAYER are the lane's, both sides'. Included by ui_graph.c */

static int dxp_page(uint32_t g) { return g >= GR_DXA && g <= GR_DXB2; }
static int dxp_ok(void) { return TSEL->eng_req % NENGINES == ENGI_DRUM; }
static uint32_t dxp_side(uint32_t g) { return g >= GR_DXB; }
static uint32_t dxp_field(uint32_t g, uint32_t slot) { return (slot & 3u) + (g == GR_DXA2 || g == GR_DXB2 ? 4u : 0u); }

static const char *const DXP_LABEL[2][8] = {
    {"PITCH", "PMOD", "DECAY", "NOISE", "COLOR", "WAVE", "FILT", "PM"},
    {"PITCH", "PMOD", "DECAY", "NOISE", "COLOR", "SNAP", "DRIVE", "LAYER"},
};
static const char *const DXP_WAVE[4] = {"SINE", "FM", "METAL", "BELL"};
static const char *const DXP_FILT[3] = {"LP", "BP", "HP"};
static const char *const DXP_PM[4] = {"DECAY", "LONG", "NOISE", "SINE"};
static const char *const DXP_LANE[DV_NLANE] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};

/* the ring's centre title on these pages: the lane and the side, "SNARE A" */
static void dxp_title(char *b, uint32_t g)
{
    str_cpy(b, DXP_LANE[dk_sel % DV_NLANE], 8);
    str_cpy(b + str_len(b), dxp_side(g) ? " B" : " A", 3);
}

/* column c of the page: its label, value text (s holds 12), the arc's ratio (0..1000) */
static void dxp_card(uint32_t c, const char **lb, char *s, int32_t *ratio)
{
    uint32_t g = cur_page()->graph, side = dxp_side(g), f = dxp_field(g, c), v = dk_get(side, f), mx = dk_max(side, f);
    *lb = DXP_LABEL[side][f];
    *ratio = (int32_t)(v * 1000u / (mx ? mx : 1u));
    if (side && f == DKF_DRIVE && v)
        fmt_int(s, (int32_t)v);
    else if (f < DXP_N || (side && f == DKF_LAYER))
        fmt_int(s, (int32_t)v);
    else if (!side)
        str_cpy(s, f == DKF_WAVE ? DXP_WAVE[v & 3u] : f == DKF_FILT ? DXP_FILT[v % 3u] : DXP_PM[v & 3u], 12);
    else
        str_cpy(s, v ? "ON" : "OFF", 12);
}

/* KNOB slot turned by steps on DRUM A / DRUM B page g (the ring's K5..K8: the partner's) */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static void dxp_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    uint32_t side = dxp_side(g), f = dxp_field(g, slot), mx = dk_max(side, f);
    if (!dxp_ok() || !steps)
        return;
    dk_set(side, f, (uint32_t)clamp((int32_t)dk_get(side, f) + (mx > 3u ? accel(EN_K1 + slot, steps, (int32_t)mx) : steps),
                                    0, (int32_t)mx));
    ui.force = 1;
}
