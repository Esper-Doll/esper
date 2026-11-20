/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro)
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): the page as a ring of 8 knobs, red and black, pixel art. Included by ui_draw.c (BOARD_SMK37).
 *
 *   - the knobs: K1..K8 clockwise round a clock face, K1 at 1 o'clock, K8 at 11 (ESPER_POS); each a
 *     disc with its label and value (VT323, crisp), its value arc around it in the selected track's colour; the knob
 *     just turned filled with that colour; a knob with nothing here a dashed circle. The texts are draw_columns' own
 *     (draw_column's capture: esper_k), for the page and for its partner (ui_input.c esper_pair), HOME's partner the
 *     MIXER (and the crank on K8 with a cranked GURDY);
 *   - joined by an eight-pointed star ({8/3}) that pulses, over slowly widening rings;
 *   - behind them every track's own scope (fx.c esper_scope) in its colour, dim, the selected track's brighter and on
 *     top; the selected track's envelope (ATK DEC SUS REL);
 *   - the centre: the knob just turned (label, value large, unit), else the page's title and PAGE n/m;
 *   - the header: the track and its sound in its colour (a message instead while there is one), the tempo; the
 *     footer: the four tracks as dots (large the selected, lit playing), PAGE n/m.
 * Track colours: a DRUM track the frame colour, the others the theme's three in track order (ESPER: magenta, cyan, army
 * green). The frame (rings, star, labels) the theme's frame colour (MENU > COLOR: gfx.c ESPER_THEMES). Drawn whole in two 240 x 120 strips (no framebuffer), about 12 times a second and at once
 * when the page changes. */

/* the theme's colours (MENU > COLOR: gfx.c ESPER_THEMES, esper_palette); "red" the frame colour, "black" the background */
#define E_BLACK (ec.black)
#define E_RED (ec.red)
#define E_DARK (ec.dark)
#define E_MID (ec.mid)
#define E_WHITE (ec.white)
#define E_RIP1 (ec.rip1)
#define E_RIP2 (ec.rip2)
#define E_STAR1 (ec.star1)
#define E_STAR2 (ec.star2)
#define ESPER_TC (ec.tc)

#define E_CX 120
#define E_CY 124
#define E_R 86                     /* the ring the knobs sit on */
#define E_KR 19                    /* a knob's disc */
#define E_AR 22                    /* its value arc */
#define E_FPS_MS 80u               /* the animation: a frame each 80 ms */
/* K1..K8 clockwise round the clock face, K1 at 1 o'clock: 22.5 + 45 k degrees from 12, round E_CX, E_CY at 84 px (a
 * little inside E_R: the bottom pair clears the footer) */
static const int16_t ESPER_POS[8][2] = {{152, 46}, {198, 92}, {198, 156}, {152, 202},
                                        {88, 202}, {42, 156}, {42, 92}, {88, 46}};
static const uint8_t ESPER_RING[8] = {0, 1, 2, 3, 4, 5, 6, 7};   /* the knobs round the circle, for the star */

#ifndef ESPER_NONE
#define ESPER_NONE 0xFFu
#define ESPER_SECOND 0x80u
#endif
static uint32_t esper_pair(uint32_t page);       /* (ui_input.c) */
static int esper_crank_live(void);
static uint8_t esper_was_ring;

/* --------------------------------------------------------------- colours --- */
static uint16_t esper_dim(uint16_t c, uint32_t k)          /* c at k / 256 */
{
    uint32_t r = (c >> 11) * k >> 8, g = ((c >> 5) & 63u) * k >> 8, b = (c & 31u) * k >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static int esper_is_drum(uint32_t i) { return trk[i % NTRK].eng_req % NENGINES == ENGI_DRUM; }
static uint16_t esper_tcol(uint32_t i)                      /* track i's colour */
{
    uint32_t k, n = 0;
    if (esper_is_drum(i))
        return E_RED;
    for (k = 0; k < i; k++)
        n += !esper_is_drum(k);
    return ESPER_TC[n % 3u];
}

/* ------------------------------------------------------------ pixel art --- */
static void esper_circ(int32_t cx, int32_t cy, int32_t r, uint16_t c, int dash)   /* midpoint; dash: every other */
{
    int32_t x = r, y = 0, e = 1 - r;
    uint32_t i = 0;
    while (x >= y) {
        if (!dash || !(i++ & 1u)) {
            cv_pset(cx + x, cy + y, c); cv_pset(cx + y, cy + x, c); cv_pset(cx - y, cy + x, c); cv_pset(cx - x, cy + y, c);
            cv_pset(cx - x, cy - y, c); cv_pset(cx - y, cy - x, c); cv_pset(cx + y, cy - x, c); cv_pset(cx + x, cy - y, c);
        }
        y++;
        if (e < 0) {
            e += 2 * y + 1;
        } else {
            x--;
            e += 2 * (y - x) + 1;
        }
    }
}
static void esper_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy, w;
    for (dy = -r; dy <= r; dy++) {
        for (w = r; w > 0 && w * w + dy * dy > r * r; w--)
            ;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}
/* sin / cos of a, in degrees, Q8 (a table of 0..90 by 6 degrees, linear between) */
static int32_t esper_sin(int32_t a)
{
    static const uint16_t S[16] = {0, 27, 53, 79, 104, 128, 150, 171, 190, 207, 222, 234, 243, 250, 255, 256};
    int32_t s = 1, i, f;
    a %= 360;
    if (a < 0)
        a += 360;
    if (a >= 180) {
        a -= 180;
        s = -1;
    }
    if (a > 90)
        a = 180 - a;
    i = a / 6;
    f = a % 6;
    return s * (S[i] + (i < 15 ? ((int32_t)S[i + 1] - S[i]) * f / 6 : 0));
}
static int32_t esper_cos(int32_t a) { return esper_sin(a + 90); }

/* text of at most n characters, centred on cx, its line from y (VT323: crisp, so it lands on any colour) */
static void esper_text_c(int32_t cx, int32_t y, const aafont_t *f, const char *s, uint32_t n, uint16_t c)
{
    char b[16];
    int32_t w;
    str_cpy(b, s, n + 1u < sizeof b ? n + 1u : sizeof b);
    w = text_w(f, b);
    cv_text(cx - w / 2, y, f, b, c);
}

/* ------------------------------------------------------- the presets' pop-up --- */
/* HOME's < / > (ui_input.c esper_preset_step): for ~1.8 s after a step, the list in the ring's centre, between the
 * knobs: the current sound's engine on top, the two sounds before it, it (a bar in the track's colour), the two after;
 * another engine's dimmer. The PRESETS list as it is browsed (ALL wraps, FAV and a category stop at their ends); the
 * drum track: DRUM's kits, every one, wrapping */
static uint32_t esper_list_until;                /* fm1_ms it goes */
#define ESPER_LIST_MS 1800u
static int esper_list_on(void) { return esper_list_until && (int32_t)(esper_list_until - fm1_ms) > 0; }
static void esper_list_show(void) { esper_list_until = fm1_ms + ESPER_LIST_MS; ui.hot_t = 0; ui.force = 1; }
static const char *esper_list_name(uint32_t n, uint32_t *eng, char *ub)   /* list entry n: its name, *eng its engine */
{
    uint32_t k, e;
    if (TSEL->eng_req % NENGINES == ENGI_DRUM) {
        *eng = ENGI_DRUM;
        return ENGINES[ENGI_DRUM]->presets[n % ENGINES[ENGI_DRUM]->npresets].name;
    }
    e = preset_at(n, &k);
    *eng = e;
    if (e == NENGINES) {
        up_name(k, ub);
        return ub;
    }
    return ENGINES[e]->presets[k].name;
}
static void esper_list(uint16_t tc)
{
    uint32_t total, cur, ce, e, r, n;
    int wrap, drum = TSEL->eng_req % NENGINES == ENGI_DRUM;
    char ub[16];
    const char *nm;
    if (drum) {
        total = ENGINES[ENGI_DRUM]->npresets;
        cur = user_of(TSEL) < UP_SLOTS ? 0u : TSEL->preset % (total ? total : 1u);
        wrap = 1;
    } else {
        cur = preset_pos(&total);
        wrap = !list_mode();
    }
    if (!total)
        return;
    if (cur >= total)
        cur = 0;
    esper_list_name(cur, &ce, ub);
    cv_rect(62, 70, 116, 94, E_BLACK);
    cv_rect(62, 70, 116, 1, E_MID);
    cv_rect(62, 163, 116, 1, E_MID);
    esper_text_c(E_CX, 72, &AF_S, ce == NENGINES ? "USER" : ENGINES[ce]->name, 10, E_MID);
    for (r = 0; r < 5u; r++) {
        int32_t off = (int32_t)r - 2, y = 88 + (int32_t)r * 15;
        if (wrap)
            n = (uint32_t)(((int32_t)cur + off + 4 * (int32_t)total) % (int32_t)total);
        else if ((int32_t)cur + off < 0 || (int32_t)cur + off >= (int32_t)total)
            continue;
        else
            n = (uint32_t)((int32_t)cur + off);
        if (wrap && total < 5u && off && n == cur)
            continue;                                /* (a short list: no sound twice) */
        nm = esper_list_name(n, &e, ub);
        if (!off) {
            cv_rect(64, y - 1, 112, 15, tc);
            esper_text_c(E_CX, y, &AF_S, nm, 12, E_BLACK);
        } else {
            esper_text_c(E_CX, y, &AF_S, nm, 12, e == ce ? E_WHITE : E_MID);
        }
    }
}

/* ---------------------------------------------------------- the knobs' texts --- */
static uint32_t esper_mixer(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].scope != SC_TRK; i++)
        ;
    return i;
}
static void esper_collect(void)                 /* esper_k[0..7] from draw_columns, the page's and its partner's */
{
    uint32_t i, p, page = ui.page, home = ui.home;
    for (i = 0; i < 8u; i++)
        esper_k[i].used = 0;
    esper_cap = 1;
    esper_base = 0;
    draw_columns();
    esper_base = 4;
    if (home) {
        if ((p = esper_mixer()) < NPAGES) {
            ui.home = 0;
            ui.page = (uint8_t)p;
            draw_columns();
        }
        if (esper_crank_live()) {               /* K8: the crank */
            char v[8];
            fmt_int(v, (int32_t)(crank.speed / 16u));
            esper_store(3, "CRANK", v, "/S", E_RED, (int32_t)(crank.speed > 960u ? 1000u : crank.speed * 1000u / 960u));
        }
    } else if ((p = esper_pair(page)) != ESPER_NONE && !(p & ESPER_SECOND) && page_visible(p)) {
        ui.page = (uint8_t)p;
        draw_columns();
    }
    ui.page = (uint8_t)page;
    ui.home = (uint8_t)home;
    esper_cap = 0;
    esper_base = 0;
}

static void esper_page_of(uint32_t *n, uint32_t *m)   /* PAGE n/m within the family (partners not counted) */
{
    uint32_t i, fam = esper_fam(ui.page);
    *n = *m = 0;
    for (i = 0; i < NPAGES; i++)
        if (esper_fam(i) == fam && page_visible(i) && !esper_skip_page(i)) {
            (*m)++;
            if (i == ui.page)
                *n = *m;
        }
}

static int esper_ring_page(void)                 /* the pages the ring draws (the lists and grids keep GHOULBOX's) */
{
    const page_t *pg;
    if (ui.home)
        return 1;
    if (page_over)
        return 0;
    pg = cur_page();
    if (pg->scope == SC_STEP)
        return 0;
    switch (pg->graph) {
    case GR_NONE: case GR_ADSR: case GR_LFO: case GR_FX: case GR_SCALE: case GR_CHORD: case GR_ARP: case GR_SLCR:
    case GR_TRK:
    case GR_DXA: case GR_DXA2: case GR_DXB: case GR_DXB2:   /* (DRUM A / B: 8 knobs each) */
    case GR_MUT: case GR_EUC: case GR_EUC2:                 /* (MUTATE, EUCLID) */
        return 1;
    default:
        return 0;
    }
}

/* ------------------------------------------------------------- the drawing --- */
static int32_t esper_peak(uint32_t t)            /* a track's scope: its peak now (0: silent) */
{
    uint32_t i;
    int32_t pk = 0, v;
    for (i = 0; i < ESPER_SCN; i++) {
        v = esper_scope[t][i];
        if (v < 0)
            v = -v;
        if (v > pk)
            pk = v;
    }
    return pk;
}
/* the frame's waves, taken once before its two strips (esper_snap): drawn from the live buffer, the bottom strip
 * read it a few ms after the top one, the audio writing on meanwhile (and each strip its own peak): the wave broke at
 * the seam, y 120 */
#define ESPER_WN 120u                                /* a point every 2 px */
static uint8_t esper_wy[NTRK][ESPER_WN];         /* each point's y */
static int32_t esper_pk[NTRK];                   /* each track's peak, that frame */
static void esper_snap(void)
{
    uint32_t t, x, w0 = esper_sw;
    for (t = 0; t < NTRK; t++) {
        int32_t pk = esper_pk[t] = esper_peak(t), sc = pk > 4000 ? pk : 4000;   /* (quiet tracks drawn quiet) */
        for (x = 0; x < ESPER_WN; x++) {
            int32_t v = esper_scope[t][(w0 + x * 2u * ESPER_SCN / 240u) & (ESPER_SCN - 1u)];
            esper_wy[t][x] = (uint8_t)clamp(E_CY - v * 50 / sc, 0, 239);
        }
    }
}
static void esper_wave(uint32_t t, uint16_t c)
{
    uint32_t x;
    int32_t py = 0, y;
    for (x = 0; x < 240u; x += 2u) {
        y = esper_wy[t][x >> 1];
        if (x)
            cv_line((int32_t)x - 2, py, (int32_t)x, y, c);
        py = y;
    }
}
static void esper_env(uint16_t c)                /* the selected track's envelope */
{
    const track_t *t = TSEL;
    int32_t a = 4 + t->p[P_ATK] * 56 / 127, d = a + t->p[P_DEC] * 56 / 127, sy = 206 - t->p[P_SUS] * 160 / 127;
    int32_t r = 236 - t->p[P_REL] * 56 / 127;
    cv_line(4, 206, a, 46, c);
    cv_line(a, 46, d, sy, c);
    cv_line(d, sy, r, sy, c);
    cv_line(r, sy, 236, 206, c);
}
static void esper_knob(uint32_t i, uint16_t tc, int hot)
{
    const esper_knob_t *k = &esper_k[i];
    int32_t x = ESPER_POS[i][0], y = ESPER_POS[i][1], a;
    int dim = k->vc == T_DIM;
    esper_disc(x, y, E_KR, hot ? tc : E_BLACK);
    if (!k->used) {
        esper_circ(x, y, E_KR, E_MID, 1);
        esper_text_c(x, y - 8, &AF_S, "--", 2, E_MID);
        return;
    }
    esper_circ(x, y, E_KR, hot ? E_WHITE : dim ? E_DARK : E_MID, 0);
    for (a = 0; a <= 24; a++) {                   /* the value arc: 135 .. 405 degrees, 25 dots */
        int32_t th = 135 + a * 270 / 24;
        uint16_t c = k->ratio >= 0 && a * 1000 / 24 <= k->ratio ? (dim ? E_MID : tc) : E_DARK;
        cv_pset(x + esper_cos(th) * E_AR / 256, y + esper_sin(th) * E_AR / 256, c);
    }
    esper_text_c(x, y - 15, &AF_S, k->label, 5, hot ? E_BLACK : dim ? E_MID : E_RED);
    esper_text_c(x, y - 2, &AF_S, k->val, 5, hot ? E_BLACK : dim ? E_MID : E_WHITE);
}

static void esper_strip(int32_t y0, uint32_t hot)
{
    uint32_t i, sel = song.sel % NTRK, n, m;
    uint16_t tc = esper_tcol(sel);
    int32_t pk[NTRK], r;
    char b[24];
    cv_begin(240, 120, E_BLACK);
    cv_oy = -y0;
    for (i = 0; i < 5u; i++) {                   /* the rings, widening */
        r = (int32_t)((fm1_ms * 14u / 1000u + i * 24u) % 120u);
        if (r > 2)
            esper_circ(E_CX, E_CY, r, r < 60 ? E_RIP1 : E_RIP2, 0);
    }
    for (i = 0; i < NTRK; i++)
        pk[i] = esper_pk[i];
    for (i = 0; i < NTRK; i++)                   /* the tracks' waves, the selected one last */
        if (i != sel && pk[i] > 16)
            esper_wave(i, esper_dim(esper_tcol(i), 82u));
    if (pk[sel] > 16)
        esper_wave(sel, esper_dim(tc, 180u));
    if (!esper_is_drum(sel))
        esper_env(esper_dim(tc, 115u));
    for (i = 0; i < 8u; i++) {                   /* the star */
        const int16_t *a = ESPER_POS[ESPER_RING[i]], *b2 = ESPER_POS[ESPER_RING[(i + 3u) % 8u]];
        cv_line(a[0], a[1], b2[0], b2[1], (fm1_ms / 625u) & 1u ? E_STAR1 : E_STAR2);
    }
    esper_circ(E_CX, E_CY, E_R + 22, E_RIP1, 1);
    for (i = 0; i < 8u; i++)
        esper_knob(i, tc, i == hot);
    /* the centre */
    esper_disc(E_CX, E_CY, 27, E_BLACK);
    esper_circ(E_CX, E_CY, 27, E_MID, 1);
    if (ui.home && esper_list_on()) {                /* HOME's < / >: the presets' pop-up */
        esper_list(tc);
    } else if (hot < 8u && esper_k[hot].used) {
        const esper_knob_t *k = &esper_k[hot];
        const aafont_t *f = text_w(&AF_L, k->val) <= 52 ? &AF_L : &AF_M;
        esper_text_c(E_CX, E_CY - 27, &AF_S, k->label, 7, E_MID);
        esper_text_c(E_CX, f == &AF_L ? E_CY - 17 : E_CY - 11, f, k->val, 7, tc);
        esper_text_c(E_CX, E_CY + 10, &AF_S, k->unit, 5, E_RED);
    } else if (ui.home) {
        esper_text_c(E_CX, E_CY - 20, &AF_M, "HOME", 6, E_RED);
        b[0] = 'T', b[1] = (char)('1' + sel), b[2] = 0;
        esper_text_c(E_CX, E_CY + 0, &AF_M, b, 4, tc);
        if ((esper_mod >> sel) & 1u)
            esper_text_c(E_CX, E_CY + 13, &AF_S, "EDITED", 6, E_WHITE);
    } else {
        esper_page_of(&n, &m);
        if (dxp_page(cur_page()->graph)) {               /* DRUM A / B: the struck drum and the side, "SNARE A" */
            dxp_title(b, cur_page()->graph);
            esper_text_c(E_CX, E_CY - 20, &AF_M, b, 7, tc);
        } else if (cur_page()->graph == GR_EUC) {        /* EUCLID: the lane it writes */
            esper_text_c(E_CX, E_CY - 20, &AF_M, DXP_LANE[dk_sel % NLANE], 7, tc);
        } else
            esper_text_c(E_CX, E_CY - 20, &AF_M, cur_page()->title, 7, E_RED);
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)m);
        esper_text_c(E_CX, E_CY + 0, &AF_M, b, 5, E_MID);
    }
    /* the header */
    b[0] = 'T', b[1] = (char)('1' + sel), b[2] = ' ';
    if (ui.msg_t && ui.msg[0]) {
        const char *q = ui.msg;
        for (n = 0; *q && n + 1u < sizeof b; q++)       /* (its [KEY] marks: the key's name plain) */
            if (*q != '[' && *q != ']')
                b[n++] = *q;
        b[n] = 0;
    } else {
        sound_name(TSEL, b + 3);
        if ((esper_mod >> sel) & 1u)                 /* modified since loaded */
            str_cpy(b + str_len(b), "*", 2);
    }
    cv_text(4, 1, &AF_S, b, ui.msg_t && ui.msg[0] ? E_WHITE : tc);
    fmt_int(b, song.g[G_BPM]);
    cv_text_r(236, 1, &AF_S, b, E_RED, E_BLACK);
    /* the footer */
    cv_text(4, 222, &AF_S, "ESPER", E_DARK);    /* (the footer's dots sit left of centre: room for the arrows') */
    for (i = 0; i < NTRK; i++)
        esper_disc(84 + (int32_t)i * 14, 230, i == sel ? 4 : 2, i == sel ? esper_tcol(i) : pk[i] > 16 ? esper_dim(esper_tcol(i), 160u) : E_DARK);
    if (ui.home) {                               /* what < / > do here: the sounds (the kits on DRUM) */
        cv_text_r(236, 222, &AF_S, esper_is_drum(sel) ? "<> KIT" : "<> SOUND", E_MID, E_BLACK);
    } else {                                     /* .. the pages */
        str_cpy(b, "<> ", sizeof b);
        esper_page_of(&n, &m);
        fmt_int(b + 3, (int32_t)n);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)m);
        cv_text_r(236, 222, &AF_S, b, E_MID, E_BLACK);
    }
    cv_oy = 0;
    cv_blit(0, (uint32_t)y0);
}

static void esper_draw(void)
{
    static uint32_t last;
    uint32_t hot = ui.hot_t && ui.hot_col < 8u ? ui.hot_col : 8u;
    if (!ui.force && !ui.hot_t && esper_was_ring && fm1_ms - last < E_FPS_MS)
        return;
    if (!ui.force && esper_was_ring && fm1_ms - last < E_FPS_MS / 2u)
        return;                                  /* (turning: ~25 frames a second, else ~12) */
    last = fm1_ms;
    esper_was_ring = 1;
    esper_snap();                                /* (both strips draw the same waves) */
    esper_collect();
    esper_strip(0, hot);
    esper_strip(120, hot);
}
