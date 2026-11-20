/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): the drum editor, EDIT > DRUM LAYER, DRUM PART and DRUM MIX (eng_drumx.c dk_fget, dk_fset), each a
 * page and its partner, 8 knobs on the ring, of the drum track's lane dk_sel (the last pad struck: seq.c
 * esper_pads_block), its name in the ring's centre (esper_ring.c):
 *   DRUM LAYER: one of the lane's two layers (STACK: both sound), PITCH PMOD DECAY NOISE / COLOR WAVE FILT PM. The pads
 *               pick it here: a top pad that drum's A, a bottom one its B (dk_layer); they play as anywhere ("Snare B")
 *   DRUM PART:  the lane's, both layers': SNAP DRIVE BIT LAYER / FDBK PAN REV DLY
 *   DRUM MIX:   the 8 lanes' A/B (0 A, 64 both, 127 B), a knob each, KICK .. BELL
 * Included by ui_graph.c */

static int dxp_page(uint32_t g) { return g >= GR_DXA && g <= GR_DXM2; }
static int dxp_ok(void) { return TSEL->eng_req % NENGINES == ENGI_DRUM; }
static uint32_t dxp_kind(uint32_t g)                     /* the page's fields: a layer (dk_layer's), the part, the mix */
{
    return g <= GR_DXA2 ? (dk_layer ? DK_LAYER_B : DK_LAYER_A) : g <= GR_DXB2 ? DK_PART : DK_MIX;
}
static uint32_t dxp_field(uint32_t g, uint32_t slot) { return (slot & 3u) + (g == GR_DXA2 || g == GR_DXB2 || g == GR_DXM2 ? 4u : 0u); }

static const char *const DXP_LABEL[3][8] = {
    {"PITCH", "PMOD", "DECAY", "NOISE", "COLOR", "WAVE", "FILT", "PM"},
    {"SNAP", "DRIVE", "BIT", "LAYER", "FDBK", "PAN", "REV", "DLY"},
    {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"},
};
static const char *const DXP_WAVE[DK_WAVES] = {"SINE", "FM", "METAL", "BELL", "SAW"};
static const char *const DXP_FILT[3] = {"LP", "BP", "HP"};
static const char *const DXP_PM[4] = {"DECAY", "LONG", "NOISE", "SINE"};
static const char *const DXP_LANE[DV_NLANE] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};

/* the ring's centre title: DRUM LAYER the lane and the side ("SNARE B"), DRUM PART the lane, DRUM MIX "DRUM MIX" */
static void dxp_title(char *b, uint32_t g)
{
    if (g >= GR_DXM) {
        str_cpy(b, "DRUM MIX", 10);
        return;
    }
    str_cpy(b, DXP_LANE[dk_sel % DV_NLANE], 8);
    if (g <= GR_DXA2)
        str_cpy(b + str_len(b), dk_layer ? " B" : " A", 3);
}

/* column c of the page: its label, value text (s holds 12), the arc's ratio (0..1000) */
static void dxp_card(uint32_t c, const char **lb, char *s, int32_t *ratio)
{
    uint32_t g = cur_page()->graph, k = dxp_kind(g), f = dxp_field(g, c);
    int32_t v = dk_fget(k, f), mn, mx;
    dk_range(k, f, &mn, &mx);
    *lb = DXP_LABEL[k <= DK_LAYER_B ? 0 : k == DK_PART ? 1 : 2][f];
    *ratio = (v - mn) * 1000 / (mx > mn ? mx - mn : 1);
    if (k <= DK_LAYER_B) {
        if (f < DXP_N)
            fmt_int(s, v);
        else
            str_cpy(s, f == DKL_WAVE ? DXP_WAVE[v % DK_WAVES] : f == DKL_FILT ? DXP_FILT[v % 3] : DXP_PM[v & 3], 12);
    } else if (k == DK_MIX) {                            /* A/B: "A", "B", or B's share */
        if (v == 0)
            str_cpy(s, "A", 12);
        else if (v == 127)
            str_cpy(s, "B", 12);
        else
            fmt_int(s, (v * 100 + 63) / 127), str_cpy(s + str_len(s), "%", 2);
    } else if (f == DKP_SNAP)
        str_cpy(s, v ? "ON" : "OFF", 12);
    else if ((f == DKP_DRIVE || f == DKP_BIT) && !v)
        str_cpy(s, "OFF", 12);
    else if (f == DKP_PAN) {
        if (!v)
            str_cpy(s, "C", 12);
        else {
            s[0] = v < 0 ? 'L' : 'R';
            fmt_int(s + 1, (v < 0 ? -v : v) * 4);
        }
    } else
        fmt_int(s, v);
}

/* KNOB slot turned by steps on drum editor page g (the ring's K5..K8: the partner's) */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static void dxp_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    uint32_t k = dxp_kind(g), f = dxp_field(g, slot);
    int32_t mn, mx;
    if (!dxp_ok() || !steps)
        return;
    dk_range(k, f, &mn, &mx);
    dk_fset(k, f, dk_fget(k, f) + (mx - mn > 3 ? accel(EN_K1 + slot, steps, mx - mn) : steps));
    ui.force = 1;
}
