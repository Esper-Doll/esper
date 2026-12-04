/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro)
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): the page as a ring of 8 knobs, red and black, pixel art. Included by ui_draw.c (ESPER).
 *
 *   - the knobs: K1..K8 clockwise round a clock face, K1 at 12 o'clock, K8 at 10:30 (ESPER_POS); each a quiet circle
 *     (no fill: the star and the rings show through) with its name (Jacquard 12, title case) and value (Pixelify Sans),
 *     its value arc around it in the selected track's colour; the knob just turned filled with that colour; a knob with
 *     nothing here a dashed circle. The texts are draw_columns' own
 *     (draw_column's capture: esper_k), for the page and for its partner (ui_input.c esper_pair), HOME's partner the
 *     MIXER (and the crank on K8 with a cranked GURDY);
 *   - joined by an eight-pointed star ({8/2}: two squares) that flashes with the scene's action, over slowly widening
 *     dotted rings;
 *   - behind them every track's own scope (fx.c esper_scope) in its colour, bright, the selected track's on top; the
 *     envelope (ATK DEC SUS REL) on its own page only;
 *   - in the star's octagon a gothic window (esper_window): in its rose the knob just turned (its name, its value
 *     large, lit in the track's colour), else HOME and the track, or the page's title and PAGE n/m; below its transom
 *     the selected track's engine's scene (esper_scene.c);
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
#define E_CY 118
#define E_RO 100                   /* the dotted ring round them all */
#define E_KR 21                    /* a knob's circle (Jacquard's name at its own 21 px fits) */
#define E_AR 24                    /* its value arc */
#define E_CR 21                    /* the rose's (as a knob) */
#define E_FPS_MS 80u               /* the animation: a frame each 80 ms */
/* K1..K8 clockwise round the clock face, K1 at 12 o'clock: 45 k degrees from 12, round E_CX, E_CY at 75 px (the top
 * one clears the header, the bottom one the footer; the track dots sit left of it) */
static const int16_t ESPER_POS[8][2] = {{120, 43}, {173, 65}, {195, 118}, {173, 171},
                                        {120, 193}, {67, 171}, {45, 118}, {67, 65}};
static const uint8_t ESPER_RING[8] = {0, 1, 2, 3, 4, 5, 6, 7};   /* the knobs round the circle, for the star */

#ifndef ESPER_NONE
#define ESPER_NONE 0xFFu
#define ESPER_SECOND 0x80u
#endif
static uint32_t esper_pair(uint32_t page);       /* (ui_input.c) */
static int esper_crank_live(void);
static uint8_t esper_was_ring;

/* --------------------------------------------------------------- colours --- */
static uint16_t esper_dim(uint16_t c, uint32_t k)          /* c at k / 256 over the theme's background (black: as was) */
{
    uint32_t z = ec.black, zr = z >> 11, zg = (z >> 5) & 63u, zb = z & 31u;
    uint32_t r = (zr * (256u - k) + (c >> 11) * k) >> 8, g = (zg * (256u - k) + ((c >> 5) & 63u) * k) >> 8;
    uint32_t b = (zb * (256u - k) + (c & 31u) * k) >> 8;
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

#include "esper_scene.c"                         /* the engines' scenes in the window (the girl at her labour) */

/* text of at most n characters, centred on cx, its line from y (crisp, so it lands on any colour) */
static void esper_text_c(int32_t cx, int32_t y, const aafont_t *f, const char *s, uint32_t n, uint16_t c)
{
    char b[16];
    int32_t w;
    str_cpy(b, s, n + 1u < sizeof b ? n + 1u : sizeof b);
    w = text_w(f, b);
    cv_text(cx - w / 2, y, f, b, c);
}
/* s in title case into d (n bytes), for Jacquard's names: "CRYPT PAD" "Crypt Pad"; a word with a digit or of one or two
 * letters as it is ("FM6", "808 Boom", "Snare A", "LP") */
static void esper_tcase(char *d, const char *s, uint32_t n)
{
    uint32_t i = 0, j, k;
    while (s[i] && i + 1u < n) {
        int keep = 0;
        for (j = i; s[j] && s[j] != ' '; j++)
            keep |= s[j] >= '0' && s[j] <= '9';
        keep |= j - i <= 2u;
        for (k = i; k < j && k + 1u < n; k++)
            d[k] = (char)(!keep && k > i && s[k] >= 'A' && s[k] <= 'Z' ? s[k] + 32 : s[k]);
        i = k;
        if (s[i] == ' ' && i + 1u < n)
            d[i] = ' ', i++;
    }
    d[i] = 0;
}

/* --------------------------------------------------------- the presets' selector --- */
/* HOME's < / > (ui_input.c esper_preset_step): for ~1.8 s after a step, the whole screen a list of the sounds: the
 * engine's name on top (Jacquard), the sound in the middle on a bar in the track's colour (Jacquard 42 px, black), its
 * neighbours above and below (Jacquard 21 px, rose, dimmer further out), the list sliding to the new one over ~0.2 s
 * (esper_sel_step, a frame each 30 ms while it moves); T1, the place in the list, ALL / FAV / the category, the sound's
 * category in Pixelify. The PRESETS list as it is browsed (ALL wraps, FAV and a category stop at their ends); the drum
 * track: DRUM's kits, every one, wrapping */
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
#define ESPER_ROW 36                             /* the selector's row pitch, px */
#define ESPER_SEL_Y 121                          /* its middle row's centre */
static struct { uint32_t cur, total; int wrap; int32_t pos; } es;   /* the list this frame; pos: where it is drawn, the
                                                          * row in 1/256 (it eases to cur) */
static int esper_sel_moving(void) { return esper_list_on() && es.pos != (int32_t)es.cur * 256; }
static void esper_sel_step(void)                 /* once a frame (esper_draw): the list, and the slide a step on */
{
    int32_t t, d;
    if (TSEL->eng_req % NENGINES == ENGI_DRUM) {
        es.total = ENGINES[ENGI_DRUM]->npresets;
        es.cur = user_of(TSEL) < UP_SLOTS ? 0u : TSEL->preset % (es.total ? es.total : 1u);
        es.wrap = 1;
    } else {
        es.cur = preset_pos(&es.total);
        es.wrap = !list_mode();
    }
    if (es.cur >= es.total)
        es.cur = 0;
    t = (int32_t)es.cur * 256;
    d = t - es.pos;
    if (es.wrap && es.total) {                   /* (round the end: the short way) */
        int32_t span = (int32_t)es.total * 256;
        if (d > span / 2) es.pos += span, d -= span;
        if (d < -span / 2) es.pos -= span, d += span;
    }
    if (d > 4 * 256 || d < -4 * 256)             /* (a far jump, the list opened: from one row off) */
        es.pos = t - (d > 0 ? 256 : -256), d = t - es.pos;
    es.pos += d / 2;                             /* (half the way a frame: ~0.2 s at 30 ms) */
    if (d / 2 == 0 || (d < 0 ? -d : d) < 16)
        es.pos = t;
}
static void esper_selector(uint16_t tc)          /* the whole strip (cv_oy set): the selector instead of the ring */
{
    uint32_t ce, e, k, cat;
    int32_t i, base = es.pos >> 8;
    char ub[16], nm[20];
    const char *s;
    for (i = 0; i < 3; i++)                      /* (the rings behind, still) */
        esper_circ(E_CX, ESPER_SEL_Y, 40 + i * 40, E_RIP2, 0);
    cv_rect(14, ESPER_SEL_Y - 21, 212, 42, tc);  /* the bar */
    if (!es.total)
        return;
    for (i = base - 3; i <= base + 4; i++) {
        int32_t y = ESPER_SEL_Y + ((i * 256 - es.pos) * ESPER_ROW) / 256, off = i * 256 - es.pos;
        uint32_t n, aoff = (uint32_t)(off < 0 ? -off : off);
        if (es.wrap)
            n = (uint32_t)(((i % (int32_t)es.total) + (int32_t)es.total) % (int32_t)es.total);
        else if (i < 0 || i >= (int32_t)es.total)
            continue;
        else
            n = (uint32_t)i;
        if (es.wrap && es.total < 7u && (i < base - 1 || i > base + 2) && n == es.cur)
            continue;                            /* (a short list: no sound twice in sight) */
        if (y < 14 || y > 228)
            continue;
        s = esper_list_name(n, &e, ub);
        esper_tcase(nm, s, sizeof nm);
        if (aoff < 64 && text_w(&AF_L, nm) <= 204)   /* in the bar, settled: large, black */
            cv_text(E_CX - text_w(&AF_L, nm) / 2, y - 23, &AF_L, nm, E_BLACK);
        else
            cv_text(E_CX - text_w(&AF_J, nm) / 2, y - 11, &AF_J, nm,
                    aoff < 128 ? E_BLACK : aoff < 384 ? ec.rose1 : ec.rose2);
    }
    cv_rect(0, 0, 240, 30, E_BLACK);             /* the header and the footer over the rows sliding past */
    cv_rect(0, 211, 240, 29, E_BLACK);
    cv_rect(12, 30, 216, 1, E_RED);
    cv_rect(12, 210, 216, 1, E_RED);
    s = esper_list_name(es.cur, &ce, ub);
    ub[0] = 'T', ub[1] = (char)('1' + song.sel % NTRK), ub[2] = 0;
    cv_text(12, 9, &AF_S, ub, tc);
    esper_tcase(nm, ce == NENGINES ? "USER" : ENGINES[ce]->name, sizeof nm);
    cv_text(E_CX - text_w(&AF_J, nm) / 2, 4, &AF_J, nm, E_RED);
    fmt_int(ub, (int32_t)es.cur + 1);
    str_cpy(ub + str_len(ub), "/", 2);
    fmt_int(ub + str_len(ub), (int32_t)es.total);
    cv_text_r(228, 9, &AF_S, ub, ec.rose1, E_BLACK);
    if (TSEL->eng_req % NENGINES == ENGI_DRUM) {
        cv_text(12, 218, &AF_S, "KITS", ec.rose1);
        cv_text_r(228, 218, &AF_S, BOARD_SMK37 ? "<> KIT" : "PRESETS", ec.rose1, E_BLACK);
        return;
    }
    cv_text(12, 218, &AF_S, list_name(list_mode()), ec.rose1);
    esper_list_name(es.cur, &e, ub);
    (void)preset_at(es.cur, &k);
    cat = sound_cat(e, k);
    if (cat < CAT_N)
        esper_text_c(E_CX, 218, &AF_S, CAT_NAME[cat], 8, tc);
    cv_text_r(228, 218, &AF_S, BOARD_SMK37 ? "<> SOUND" : "PRESETS", ec.rose1, E_BLACK);
}

/* ---------------------------------------------------------- the knobs' texts --- */
static uint32_t esper_mixer(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].scope != SC_TRK; i++)
        ;
    return i;
}
static void esper_step_lo(void);
static void esper_collect(void)                 /* esper_k[0..7] from draw_columns, the page's and its partner's */
{
    uint32_t i, p, page = ui.page, home = ui.home;
    for (i = 0; i < 8u; i++)
        esper_k[i].used = 0;
    esper_cap = 1;
    esper_base = 0;
    draw_columns();
    esper_base = 4;
#if BOARD_SMK37                                 /* (the FM-1: four knobs, the page's own: no partner, no MIXER) */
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
    } else if (!ui.menu && !page_over && cur_page()->scope == SC_STEP && !lock_held())
        esper_step_lo();                         /* (SEQ > STEP: K5..K8 the step's own) */
#endif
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
        return 1;                                /* (SEQ > STEP: QUILL, on the sequencer's screen) */
    switch (pg->graph) {
    case GR_NONE: case GR_ADSR: case GR_LFO: case GR_FX: case GR_SCALE: case GR_CHORD: case GR_ARP: case GR_SLCR:
    case GR_TRK:
    case GR_DXA: case GR_DXA2: case GR_DXB: case GR_DXB2: case GR_DXM: case GR_DXM2:   /* (the drum editor: 8 each) */
    case GR_MUT: case GR_EUC: case GR_EUC2:                 /* (MUTATE, EUCLID) */
    case GR_LYR: case GR_LYR2:                              /* (VOICE's LYRIC) */
    case GR_EFOLD: case GR_EDLY: case GR_EREV: case GR_ECHO:   /* (the effects' rings) */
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
    esper_disc(x, y, E_KR, hot ? tc : E_BLACK);  /* (2026-11-21: opaque: the waves and the star stop at the knob; the knob
                                                  * turned filled with the track's colour) */
    if (!k->used) {
        esper_circ(x, y, E_KR, E_DARK, 1);
        esper_text_c(x, y - 7, &AF_S, "--", 2, E_DARK);
        return;
    }
    esper_circ(x, y, E_KR, hot ? tc : dim ? E_RIP1 : E_DARK, 0);
    for (a = 0; a <= 24; a++) {                   /* the value arc: 135 .. 405 degrees, 25 dots */
        int32_t th = 135 + a * 270 / 24;
        uint16_t c = k->ratio >= 0 && a * 1000 / 24 <= k->ratio ? (dim ? E_MID : tc) : E_RIP1;
        cv_pset(x + esper_cos(th) * E_AR / 256, y + esper_sin(th) * E_AR / 256, c);
    }
    /* (2026-11-21: the name in Pixelify, the value a size up; Jacquard is for the showy things: the sound's name, the
     * rose, the presets' list) */
    esper_text_c(x, y - 15, &AF_S, k->label, 7, hot ? E_BLACK : dim ? E_MID : E_RED);
    esper_text_c(x, y - 4, &AF_M, k->val, 6, hot ? E_BLACK : dim ? E_MID : ec.rose1);
}

/* ------------------------------------------------------- the gothic window --- */
/* In the star's octagon: an equilateral pointed arch 64 px wide (x 88..152), its springline y 121, apex ~y 66, sill
 * y 161; a solid line of the frame colour with a dotted echo 2 px out. The rose in its head: a circle as a knob's
 * (r 21 at 120,92) with 8 studs, the page's name and the track (Jacquard, Pixelify) or, while a knob turns, lit in the
 * track's colour with that knob's name and its value large. The transom at y 114; below it the scene's panel
 * (esper_scene.c, the sprite at 92,114). Studs at the joints, the apex and the transom, flashing with the scene's
 * action (sc_pulse). A solid panel: the waves never cross the scene */
#define W_L 88
#define W_R 152
#define W_SP 121
#define W_SILL 161
#define W_TR 114
#define W_RX 120
#define W_RY 92
static int32_t esper_arch(int32_t y, int32_t e)  /* the window's left edge at y, e px out (999: above it) */
{
    int32_t dy = W_SP - y, r = 64 + e;
    if (dy <= 0)
        return W_L - e;
    if (dy >= r)
        return 999;
    return W_R - (int32_t)sc_isqrt((uint32_t)(r * r - dy * dy));
}
static void esper_name_fit(int32_t cx, int32_t y, const char *s, int32_t w, uint16_t c)   /* Jacquard, or Pixelify S */
{
    char b[20];
    esper_tcase(b, s, sizeof b);
    if (text_w(&AF_J, b) <= w)
        cv_text(cx - text_w(&AF_J, b) / 2, y, &AF_J, b, c);
    else
        esper_text_c(cx, y + 7, &AF_S, s, 10, c);
}
static void esper_window(uint16_t tc, uint32_t hot)
{
    int32_t y, x, a;
    uint16_t st = sc_pulse ? E_WHITE : ec.rose1;
    uint32_t n, m;
    char b[24];
    for (y = 60; y <= W_SILL; y++) {             /* the panel */
        x = esper_arch(y, 0);
        if (x <= W_RX)
            cv_rect(x, y, 240 - 2 * x + 1, 1, E_BLACK);
    }
    for (y = 58; y <= W_SILL + 2; y++) {         /* the echo, dotted, 2 px out */
        x = esper_arch(y, 2);
        if (x <= W_RX && !(y % 3))
            cv_pset(x, y, E_DARK), cv_pset(240 - x, y, E_DARK);
    }
    for (x = W_L - 2; x <= W_R + 2; x += 3)
        cv_pset(x, W_SILL + 2, E_DARK);
    for (y = 60; y < W_SILL; y++) {              /* the line, solid */
        int32_t x0 = esper_arch(y, 0), x1 = esper_arch(y + 1, 0);
        if (x1 > W_RX)
            continue;
        if (x0 > W_RX)
            x0 = W_RX;
        cv_line(x0, y, x1, y + 1, E_RED), cv_line(240 - x0, y, 240 - x1, y + 1, E_RED);
    }
    cv_line(W_L, W_SILL, W_R, W_SILL, E_RED);
    cv_line(W_L, W_TR, W_R, W_TR, E_RED);        /* the transom, its dotted echo above */
    for (x = W_L; x <= W_R; x += 3)
        cv_pset(x, W_TR - 2, E_DARK);
    cv_rect(W_L + 1, W_TR + 1, W_R - W_L - 1, W_SILL - W_TR - 1, sc_pal[SC_BG]);   /* the scene */
    esper_scene_blit(W_TR + 1, W_SILL - 1);
    for (a = 0; a < 6; a++)                      /* the studs */
        cv_pset(a % 3 == 0 ? W_L : a % 3 == 1 ? W_R : W_RX, a < 3 ? W_TR : W_SILL, st);
    cv_pset(W_RX, 62, st), cv_pset(W_RX - 1, 61, st), cv_pset(W_RX + 1, 61, st), cv_pset(W_RX, 60, st);
    /* the rose */
    if (hot < 8u && esper_k[hot].used)
        esper_disc(W_RX, W_RY, E_CR - 1, tc);
    esper_circ(W_RX, W_RY, E_CR, hot < 8u ? tc : E_RED, 1);
    esper_circ(W_RX, W_RY, E_CR - 1, hot < 8u ? E_WHITE : E_DARK, 1);
    for (a = 0; a < 360; a += 45)
        cv_pset(W_RX + esper_cos(a - 90) * (E_CR + 3) / 256, W_RY + esper_sin(a - 90) * (E_CR + 3) / 256, st);
    if (hot < 8u && esper_k[hot].used) {         /* the knob turning: its name, its value large */
        const esper_knob_t *k = &esper_k[hot];
        esper_name_fit(W_RX, W_RY - 21, k->label, 2 * E_CR - 4, E_BLACK);
        esper_text_c(W_RX, W_RY - 1, &AF_M, k->val, 6, E_BLACK);
    } else if (ui.home) {
        esper_name_fit(W_RX, W_RY - 20, "HOME", 2 * E_CR + 6, E_RED);
        b[0] = 'T', b[1] = (char)('1' + song.sel % NTRK), b[2] = 0;
        if (eng_mem_is(TSEL, 13u) && spk_of(TSEL)->run && spk_of(TSEL)->word < LX_NW)
            esper_text_c(W_RX, W_RY + 1, &AF_S, LX_NAME[spk_of(TSEL)->word], 7, tc);   /* (VOICE: the word it says) */
        else if (eng_mem_is(TSEL, 3u) && sm_of(TSEL)->gated && sm_of(TSEL)->name)
            esper_text_c(W_RX, W_RY + 1, &AF_S, sm_of(TSEL)->name, 4, tc);   /* (SOLMIZED: the syllable it sings) */
        else
            esper_text_c(W_RX, W_RY + 1, &AF_S, b, 4, tc);
    } else {
        esper_page_of(&n, &m);
        if (dxp_page(cur_page()->graph)) {           /* the drum editor: the struck drum ("Snare B") */
            dxp_title(b, cur_page()->graph);
            esper_name_fit(W_RX, W_RY - 20, b, 2 * E_CR - 4, tc);
        } else if (eu_page()) {                      /* EUCLID: the lane it writes, or the key; under it where the
                                                      * notes come from (esper_gen.c) */
            eu_title(b);
            esper_name_fit(W_RX, W_RY - 20, b, 2 * E_CR - 4, tc);
            eu_sub(b);
            esper_text_c(W_RX, W_RY + 1, &AF_S, b, 10, E_MID);
            return;
        } else
            esper_name_fit(W_RX, W_RY - 20, cur_page()->title, 2 * E_CR - 4, E_RED);
        if (eng_mem_is(TSEL, 13u) && spk_of(TSEL)->run && spk_of(TSEL)->word < LX_NW) {
            esper_text_c(W_RX, W_RY + 1, &AF_S, LX_NAME[spk_of(TSEL)->word], 7, tc);   /* (VOICE: the word it says) */
            return;
        }
        if (eng_mem_is(TSEL, 3u) && sm_of(TSEL)->gated && sm_of(TSEL)->name) {
            esper_text_c(W_RX, W_RY + 1, &AF_S, sm_of(TSEL)->name, 4, tc);   /* (SOLMIZED: the syllable it sings) */
            return;
        }
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)m);
        esper_text_c(W_RX, W_RY + 1, &AF_S, b, 5, E_MID);
    }
}

/* --------------------------------------------------------- SEQ's screen --- */
/* ESPER (2026-11-25, draft 3; draft 2 2026-11-21 after JIANT's EUCLID screen): the sequencer, one screen for both of a
 * track's: SEQ > STEP (QUILL: its steps, played in from the keys or set by hand, GHOULBOX's sequencer) and SEQ > EUCLID
 * (WHEEL: EUCLID writes them; esper_gen.c). SEQ tapped on it turns the track from one to the other (ui.c esq_wheel).
 *   - the knobs as two rows of four cards at the foot (K1..K4 over K5..K8): the name, the value, a bar of it; the one
 *     turning filled;
 *   - above them, right of centre, the circle in the ring's dress: the rim the frame colour, its echo dotted, a stud on
 *     each eighth, the lanes' circles faint inside, eight sharp points over them (the rim to the rose); a tick each step (a long one each beat), the playhead going round. In it
 *     the lanes, dotted rings (the picked one solid): DRUM-X eight (the kick outside, the bell inside), its hits beads
 *     (the picked lane bright, ALL: all, the rest dim; accents larger, ghosts hollow, ratchets a bead outward);
 *     melodic EUCLID four (the melody outside, its 3rd 5th 7th inward), the picked one's figure drawn; QUILL (and a
 *     melodic EUCLID not on yet) the steps on the outer ring, each note set in by its pitch (higher further out),
 *     joined in order, the held steps trailing along the ring, the step edited ringed (red: recording);
 *   - round the rim the other tracks, an orbit each in its colour: their hits, a dot, bright and larger where one lands
 *     with one of this track's (where their sequences meet); the key top right (T2 T3 T4; muted dark);
 *   - the window's rose in the middle: QUILL or WHEEL and the length (REC: recording), or the knob turning;
 *   - on the left a small gabled window, the track's scene in it (esper_scene.c: the Toiler at her instrument); under it
 *     the lanes as JIANT lists them (HITS / STEPS; QUILL DRUM: each lane's hits), the key and where it came from, or
 *     QUILL's KEYS and STEP; a BLADE track's progression in numerals, the chord playing lit; bottom left the
 *     variation, bottom right VARY's turns (A A' A'' B, the playing one lit) */
#define EU_CX 156                                /* the circle's centre */
#if BOARD_SMK37
#define EU_CY 99
#else
#define EU_CY 105                                /* (the FM-1: one row of cards, lower) */
#endif
#define EU_ECHO 82                               /* the rim's echo, dotted */
#define EU_ORB 70                                /* the other tracks' orbits: 70 74 78 */
#define EU_RIM 66
#define EU_TICK 63
#define EU_RMAX 59                               /* the outermost lane */
#define EU_RSTEP 5                               /* .. DRUM-X's next ones in */
#define EU_MSTEP 11                              /* .. melodic */
#define EU_ROSE 18
#define EU_CARD_Y 186                            /* the cards' first row (two rows of 27 px) */
#define EU_SX 5                                  /* the scene's window: its corner */
#define EU_SY 30
#define EU_LX 73                                 /* the left column's right edge */
static const char *const EU_LANE_AB[NLANE] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
static int32_t eu_lane_r(uint32_t l) { return EU_RMAX - (int32_t)l * EU_RSTEP; }
static int32_t eu_mst = EU_MSTEP;                /* (LINE's five lanes: closer) */
static int32_t eu_mlane_r(uint32_t l) { return EU_RMAX - (int32_t)l * eu_mst; }
static void eu_at_a(int32_t a, int32_t r, int32_t *x, int32_t *y)   /* a degrees from 12 o'clock on a circle of r */
{
    *x = EU_CX + esper_cos(a - 90) * r / 256, *y = EU_CY + esper_sin(a - 90) * r / 256;
}
static void eu_at(uint32_t i, uint32_t len, int32_t r, int32_t *x, int32_t *y)   /* step i of len on a circle of r */
{
    eu_at_a((int32_t)(i * 360u / len), r, x, y);
}
/* (POLYMETER, 2026-11-27) a lane's ring in its own STEPS: its hits where its euclid puts them, the one under its dot
 * white, a tick where it stands now (the lanes drift against the loop, and meet); fig: its figure too */
static void eu_own(const track_t *t, const eu_t *e, uint32_t l, int32_t r, int32_t rad, uint16_t c, uint16_t dimc, int fig,
                   uint32_t ph)
{
    uint32_t n = e->steps[l] ? e->steps[l] : 16u, k = e->hits[l], j, m = 0, pos = eu_lpos(t, l, ph);
    int32_t x, y, x0 = 0, y0 = 0, xf = 0, yf = 0;
    for (j = 0; j < n && fig; j++) {
        if (!eu_pm(j, n, k, e->rot[l]))
            continue;
        eu_at(j, n, r, &x, &y);
        if (m++)
            cv_line(x0, y0, x, y, dimc);
        else
            xf = x, yf = y;
        x0 = x, y0 = y;
    }
    if (m > 2)
        cv_line(x0, y0, xf, yf, dimc);
    if (song.playing) {                          /* (its tick: where it stands) */
        eu_at(pos, n, r - 3, &x0, &y0), eu_at(pos, n, r + 3, &x, &y);
        cv_line(x0, y0, x, y, E_RIP1);
    }
    for (j = 0; j < n; j++)
        if (eu_pm(j, n, k, e->rot[l])) {
            eu_at(j, n, r, &x, &y);
            esper_disc(x, y, rad, song.playing && j == pos ? E_WHITE : c);
        }
}
static uint8_t eu_star = 0;                      /* (the star over the lanes' circles; 0: the circles alone) */
static int esq_on(void)                          /* the sequencer's screen: SEQ > STEP, EUCLID, EUCLID 2 */
{
    return !ui.home && !ui.menu && !page_over && (eu_page() || cur_page()->scope == SC_STEP);
}
#if BOARD_SMK37
#define EU_NCARD 8u                              /* (K1..K4 over K5..K8) */
#define EU_CARD_Y0 EU_CARD_Y
#else
#define EU_NCARD 4u                              /* (the FM-1: the page's four, one row; EUCLID 2 a page of its own) */
#define EU_CARD_Y0 (EU_CARD_Y + 13)
#endif
static void eu_cards(uint16_t tc, uint32_t hot)  /* the knobs: K1..K4 over K5..K8 (the FM-1: K1..K4) */
{
    uint32_t i;
    for (i = 0; i < EU_NCARD; i++) {
        const esper_knob_t *k = &esper_k[i];
        int32_t x = (int32_t)(i % 4u) * 60, y = EU_CARD_Y0 + (int32_t)(i / 4u) * 27, cx = x + 30, w;
        int on = i == hot && k->used;
        if (on)
            cv_rect(x + 1, y, 58, 26, tc);
        else {
            cv_line(x + 1, y, x + 58, y, E_RIP1);
            if (i % 4u)
                cv_line(x, y + 2, x, y + 24, E_RIP1);
        }
        if (!k->used) {
            esper_text_c(cx, y + 1, &AF_S, "--", 2, E_DARK);
            continue;
        }
        esper_text_c(cx, y + 1, &AF_S, k->label, 7, on ? E_BLACK : E_RED);
        esper_text_c(cx, y + 12, &AF_S, k->val, 8, on ? E_BLACK : ec.rose1);
        w = k->ratio > 0 ? k->ratio * 40 / 1000 : 0;     /* (the value's bar) */
        cv_rect(cx - 20, y + 25, 40, 1, on ? esper_dim(E_BLACK, 255u) : E_RIP1);
        if (w)
            cv_rect(cx - 20, y + 25, w, 1, on ? E_BLACK : tc);
    }
}
static void eu_window(void)                      /* the scene's little window, gabled, a small rose in the gable */
{
    int32_t x, y, x0 = EU_SX - 2, x1 = EU_SX + SC_W + 1, y0 = EU_SY - 2, y1 = EU_SY + SC_H + 1, ax = (x0 + x1) / 2,
            ay = y0 - 12;
    uint16_t st = sc_pulse ? E_WHITE : ec.rose1;
    cv_rect(EU_SX, EU_SY, SC_W, SC_H, sc_pal[SC_BG]);
    esper_scene_blit_at(EU_SX, EU_SY);
    cv_line(x0, y0, x0, y1, E_RED), cv_line(x1, y0, x1, y1, E_RED), cv_line(x0, y1, x1, y1, E_RED);
    cv_line(x0, y0, x1, y0, E_RED);                      /* the transom; the gable over it */
    cv_line(x0, y0, x0 + 8, y0 - 6, E_RED), cv_line(x0 + 8, y0 - 6, ax, ay, E_RED);
    cv_line(x1, y0, x1 - 8, y0 - 6, E_RED), cv_line(x1 - 8, y0 - 6, ax, ay, E_RED);
    for (y = y0 + 1; y <= y1 + 2; y += 3)                /* the echo, dotted, 2 px out */
        cv_pset(x0 - 2, y, E_DARK), cv_pset(x1 + 2, y, E_DARK);
    for (x = x0 - 2; x <= x1 + 2; x += 3)
        cv_pset(x, y1 + 2, E_DARK);
    esper_circ(ax, y0 - 5, 4, ec.rose1, 1);
    cv_pset(ax, y0 - 5, st);
    cv_pset(x0, y0, st), cv_pset(x1, y0, st), cv_pset(x0, y1, st), cv_pset(x1, y1, st), cv_pset(ax, ay - 1, st);
}
static void eu_orbits(const track_t *t, uint32_t len)   /* the other tracks round the rim, bright where they meet it */
{
    uint32_t k, o = 0, i, j, sel = song.sel % NTRK;
    int32_t x, y;
    char b[4];
    for (k = 0; k < NTRK; k++) {
        const track_t *u = &trk[k];
        uint32_t ln = (uint32_t)clamp(u->p[P_SLEN], 1, NSTEP), mute = u->p[P_MUTE] != 0;
        uint16_t c = mute ? E_DARK : esper_tcol(k), cd = esper_dim(c, mute ? 200u : 110u);
        int32_t r = EU_ORB + (int32_t)o * 4;
        if (k == sel)
            continue;
        b[0] = 'T', b[1] = (char)('1' + k), b[2] = 0;
        cv_text_r(238, 15 + (int32_t)o * 10, &AF_S, b, c, E_BLACK);
        o++;
        for (i = 0; i < ln; i++) {
            uint32_t a = i * 360u / ln, with = 0;
            if (!step_on(&u->step[i]))
                continue;
            for (j = 0; j < len && !with; j++)
                with = j * 360u / len == a && step_on(&t->step[j]);
            eu_at_a((int32_t)a, r, &x, &y);
            if (with && !mute)
                esper_disc(x, y, 1, c);
            else
                cv_pset(x, y, cd);
        }
    }
}
/* a BLADE progression's chord as a numeral: its root above the tonic, minor and diminished in lower case ("bVII",
 * "vi", "iio", "V7") */
static void eu_numeral(char *b, uint32_t c)
{
    static const char *const R[12] = {"I", "bII", "II", "bIII", "III", "IV", "bV", "V", "bVI", "VI", "bVII", "VII"};
    uint32_t q = c & 7u, n, low = q == BQ_MIN || q == BQ_MIN7 || q == BQ_DIM;
    str_cpy(b, R[(c >> 3) % 12u], 6);
    for (n = 0; b[n] && low; n++)
        if (b[n] == 'I' || b[n] == 'V')
            b[n] = (char)(b[n] + 32);
    str_cpy(b + str_len(b), q == BQ_DIM ? "o" : q == BQ_DOM7 || q == BQ_MIN7 || q == BQ_MAJ7 ? "7" :
                                                q == BQ_SUS4 || q == BQ_SUS2 ? "s" : "", 2);
}
static void eu_prog(const track_t *t, int32_t y, uint16_t tc)   /* a BLADE track's progression, the chord playing lit */
{
    const bl_prog_t *G;
    const bl_t *B;
    uint32_t k, ti = (uint32_t)(t - trk) % NTRK, now;
    int32_t x = 2, pn = eu_pnow(t, t->seq_idx % (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP));
    const uint8_t *gs;
    char b[8];
    if (pn >= 0) {                                       /* (a PLAYER's: the wheel's) */
        G = eu_gprog(t), now = (uint32_t)pn, gs = eu[ti].gsub;
    } else {
        if (t->eng_req % NENGINES != ENGI_DIGITAL || !eng_mem_is(t, ENGI_DIGITAL))
            return;
        B = (const bl_t *)ENG_MEM(t - trk);
        if (!(G = bl_prog(t)))
            return;
        now = B->pidx, gs = bl_wheel[ti] ? bl_gsub[ti] : 0;
    }
    for (k = 0; k < G->n; k++) {
        int32_t w;
        eu_numeral(b, gs && gs[k % 12] ? gs[k % 12] - 1u : G->c[k]);   /* (MUTATE's) */
        w = text_w(&AF_S, b);
        if (x + w > EU_LX)
            break;
        cv_text(x, y, &AF_S, b, k == now ? tc : E_MID);
        x += w + 3;
    }
}
static void esper_seq(uint16_t tc, uint32_t hot)
{
    const track_t *t = TSEL;
    const eu_t *e = &eu[song.sel % NTRK];
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i, l, drum = (uint32_t)drum_track(t), ph = t->seq_idx % len;
    uint32_t quill = cur_page()->scope == SC_STEP, rec = (song.rec >> (song.sel % NTRK)) & 1u, cur = ui.cursor % len;
    int playing = song.playing;
    int32_t x, y, x0 = 0, y0 = 0, xf = 0, yf = 0, lo = 127, hi = 0;
    uint16_t dimc = esper_dim(tc, 70u), midc = esper_dim(tc, 150u), st = sc_pulse ? E_WHITE : ec.rose1;
    char b[20];
    eu_mst = !drum && eu_nl(t) > 4u ? 9 : EU_MSTEP;
    esper_circ(EU_CX, EU_CY, EU_ECHO, E_DARK, 1);        /* the rim's echo */
    eu_orbits(t, len);
    for (l = 0; l < (drum ? (uint32_t)NLANE : eu_nl(t)); l++)   /* the lanes' circles, faint, solid */
        esper_circ(EU_CX, EU_CY, drum ? eu_lane_r(l) : eu_mlane_r(l), esper_dim(E_RED, 46u), 0);
    for (i = 0; i < 8u && eu_star; i++) {                /* the star: eight sharp points, the rim to the rose */
        int32_t xa, ya, xb, yb;
        eu_at_a((int32_t)i * 45, EU_RIM - 1, &x, &y);
        eu_at_a((int32_t)i * 45 - 22, EU_ROSE + 2, &xa, &ya), eu_at_a((int32_t)i * 45 + 22, EU_ROSE + 2, &xb, &yb);
        cv_line(xa, ya, x, y, esper_dim(E_STAR1, 170u)), cv_line(xb, yb, x, y, esper_dim(E_STAR1, 170u));
    }
    for (i = 0; i < len; i++) {                          /* the steps' ticks, a long one each beat */
        eu_at(i, len, EU_TICK, &x, &y);
        cv_pset(x, y, i % 4u ? E_RIP2 : E_MID);
        if (!(i % 4u)) {
            eu_at(i, len, EU_TICK - 1, &x, &y);
            cv_pset(x, y, E_MID);
        }
    }
    if (playing) {                                       /* the playhead */
        eu_at(ph, len, EU_ROSE + 3, &x0, &y0);
        eu_at(ph, len, EU_TICK, &x, &y);
        cv_line(x0, y0, x, y, E_RIP1);
        eu_at(ph, len, EU_ECHO, &x, &y);
        esper_disc(x, y, 1, E_WHITE);
    }
    if (drum) {
        uint32_t pick = quill ? ui.lane % NLANE + 1u : e->lane;   /* (QUILL: STEP's lane) */
        if (pick)                                        /* the picked lane's ring, in the track's colour */
            esper_circ(EU_CX, EU_CY, eu_lane_r(pick - 1u), midc, 0);
        if (pick && !quill && e->on && ((e->drv >> (pick - 1u)) & 1u) && e->steps[pick - 1u] != len)
            ;                                            /* (its own STEPS: drawn with its ring, below) */
        else if (pick && !quill) {                       /* the picked lane's figure (an euclid is a regular one) */
            uint32_t n = 0;
            l = pick - 1u;
            for (i = 0; i < len; i++)
                if (t->step[i].time == ST_NOTE && ((t->step[i].hit >> l) & 1u) && t->step[i].vel >= 64u) {
                    eu_at(i, len, eu_lane_r(l), &x, &y);
                    if (n++)
                        cv_line(x0, y0, x, y, dimc);
                    else
                        xf = x, yf = y;
                    x0 = x, y0 = y;
                }
            if (n > 2)
                cv_line(x0, y0, xf, yf, dimc);
        }
        for (l = 0; l < NLANE; l++) {                    /* the beads */
            uint32_t lit = !pick || quill || pick == l + 1u;
            if (!quill && e->on && ((e->drv >> l) & 1u) && e->steps[l] != len) {   /* (POLYMETER: its own STEPS) */
                eu_own(t, e, l, eu_lane_r(l), 1, lit ? tc : dimc, dimc, pick == l + 1u, ph);
                continue;
            }
            for (i = 0; i < len; i++) {
                const step_t *s = &t->step[i];
                uint32_t acc = (s->acc >> l) & 1u, now = playing && i == ph;
                uint16_t c;
                if (s->time != ST_NOTE || !((s->hit >> l) & 1u))
                    continue;
                eu_at(i, len, eu_lane_r(l), &x, &y);
                c = now ? E_WHITE : !lit ? dimc : acc ? ec.rose1 : tc;
                if (s->vel && s->vel < 64u)              /* a ghost: hollow */
                    esper_circ(x, y, 2, now ? E_WHITE : midc, 0);
                else
                    esper_disc(x, y, !lit ? 1 : acc ? 2 : 1, c);
                if (step_ratchet(s) > 1u && lit) {       /* a ratchet: a bead more, outward */
                    eu_at(i, len, eu_lane_r(l) + 3, &x, &y);
                    cv_pset(x, y, now ? E_WHITE : midc);
                }
            }
        }
        for (l = 0; l < NLANE; l++) {                    /* the lanes: WHEEL HITS / STEPS, QUILL the hits in the lane */
            uint32_t on = pick == l + 1u, drv = (e->drv >> l) & 1u, n = 0;
            int32_t yy = 80 + (int32_t)l * 10;
            if (quill) {
                for (i = 0; i < len; i++)
                    n += t->step[i].time == ST_NOTE && ((t->step[i].hit >> l) & 1u);
                fmt_int(b, (int32_t)n);
            } else {
                fmt_int(b, e->hits[l]);
                str_cpy(b + str_len(b), "/", 2);
                fmt_int(b + str_len(b), e->steps[l]);
            }
            cv_text(2, yy, &AF_S, EU_LANE_AB[l], on ? tc : quill || drv ? E_RED : E_DARK);
            cv_text_r(EU_LX, yy, &AF_S, b, on ? tc : E_MID, E_BLACK);
        }
    } else if (!quill && (e->on || e->lane || e->hits[1] || e->hits[2] || e->hits[3] || e->hits[4])) {
        /* melodic, its lanes (ESPER 2026-11-27, POLYMETER): the first outermost, the rest inward, as DRUM-X's rings. The
         * first ring the steps as written (VARY's moves, the held steps trailing along it); each other ring its own
         * STEPS, its hits where its euclid puts them and a tick where it stands now (LINE's PITCH: by the notes), so
         * they drift against the loop, and meet; the picked lane brighter, its figure drawn */
        const char *const *AB = eu_lane_names(t);
        const uint8_t *lmk = eu_mk[song.sel % NTRK];
        uint32_t nl = eu_nl(t), pl = e->lane % nl, n = 0;
        esper_circ(EU_CX, EU_CY, eu_mlane_r(pl), midc, 0);   /* (the picked lane's ring) */
        for (i = 0; i < len && !pl; i++)                 /* (the first lane's figure) */
            if (lmk[i] & 1u) {
                eu_at(i, len, eu_mlane_r(0), &x, &y);
                if (n++)
                    cv_line(x0, y0, x, y, dimc);
                else
                    xf = x, yf = y;
                x0 = x, y0 = y;
            }
        if (n > 2)
            cv_line(x0, y0, xf, yf, dimc);
        for (i = 0; i < len; i++) {
            uint32_t now = playing && i == ph;
            if (t->step[i].time == ST_TIE) {             /* (held) */
                eu_at(i, len, eu_mlane_r(0), &x, &y);
                cv_pset(x, y, midc);
            }
            if (lmk[i] & 1u) {
                eu_at(i, len, eu_mlane_r(0), &x, &y);
                esper_disc(x, y, pl == 0u ? 3 : 2, now ? E_WHITE : pl == 0u ? tc : midc);
            }
        }
        for (l = 1; l < nl; l++)                         /* (the others, each its own STEPS) */
            if (e->hits[l])
                eu_own(t, e, l, eu_mlane_r(l), pl == l ? 3 : 2, pl == l ? tc : midc, dimc, pl == l, ph);
        for (l = 0; l < nl; l++) {                       /* the lanes: HITS / STEPS (DRONE, ALL) */
            int32_t yy = nl > 4u ? 80 + (int32_t)l * 10 : 84 + (int32_t)l * 12;
            if (e->hits[l] > e->steps[l])
                str_cpy(b, l ? "ALL" : "DRONE", 8);
            else {
                fmt_int(b, e->hits[l]);
                str_cpy(b + str_len(b), "/", 2);
                fmt_int(b + str_len(b), e->steps[l]);
            }
            cv_text(2, yy, &AF_S, AB[l], pl == l ? tc : e->hits[l] ? E_RED : E_DARK);
            cv_text_r(EU_LX, yy, &AF_S, b, pl == l ? tc : E_MID, E_BLACK);
        }
    } else {                                             /* QUILL (or EUCLID not on yet): the steps, by their pitch */
        for (i = 0; i < len; i++)
            if (t->step[i].time == ST_NOTE && t->step[i].n) {
                lo = t->step[i].note[0] < lo ? t->step[i].note[0] : lo;
                hi = t->step[i].note[0] > hi ? t->step[i].note[0] : hi;
            }
        for (l = 0, i = 0; i < len; i++) {               /* the line, in order */
            const step_t *s = &t->step[i];
            int32_t r;
            if (s->time != ST_NOTE || !s->n)
                continue;
            r = hi > lo ? EU_ROSE + 8 + (s->note[0] - lo) * (EU_RMAX - EU_ROSE - 15) / (hi - lo) : (EU_ROSE + EU_RMAX) / 2;
            eu_at(i, len, r, &x, &y);
            if (l++)
                cv_line(x0, y0, x, y, midc);
            else
                xf = x, yf = y;
            x0 = x, y0 = y;
        }
        if (l > 2)
            cv_line(x0, y0, xf, yf, dimc);
        for (i = 0; i < len; i++) {                      /* the notes; the held ones trailing along the ring */
            const step_t *s = &t->step[i];
            int32_t r, a;
            uint32_t now = playing && i == ph, on = s->time == ST_NOTE && s->n;
            eu_at(i, len, EU_RMAX, &x, &y);
            if (s->time == ST_TIE)
                for (a = (int32_t)((i + len - 1u) % len * 360u / len); a <= (int32_t)(i * 360u / len) || (!i && a < 360);
                     a += 3) {
                    eu_at_a(a, EU_RMAX, &x0, &y0);
                    cv_pset(x0, y0, midc);
                }
            else if (on)
                esper_disc(x, y, s->flags & SF_ACCENT ? 3 : 2, now ? E_WHITE : s->flags & SF_ACCENT ? ec.rose1 : tc);
            else
                cv_pset(x, y, E_MID);
            if (!on)
                continue;
            r = hi > lo ? EU_ROSE + 8 + (s->note[0] - lo) * (EU_RMAX - EU_ROSE - 15) / (hi - lo) : (EU_ROSE + EU_RMAX) / 2;
            eu_at(i, len, r, &x, &y);
            esper_disc(x, y, s->n > 1u ? 3 : 2, now ? E_WHITE : s->flags & SF_SLIDE ? ec.rose1 : tc);
        }
        if (!quill) {                                    /* (EUCLID not on yet: the melody's rhythm, the key) */
            str_cpy(b, "HITS ", 8);
            fmt_int(b + 5, e->hits[0]);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), e->steps[0]);
            if (e->hits[0] > e->steps[0])
                str_cpy(b, "DRONE", 8);
            cv_text(2, 84, &AF_S, b, e->on ? E_RED : E_DARK);
        }
    }
    if (quill) {                                         /* the step edited, ringed (red: recording) */
        eu_at(cur, len, drum ? eu_lane_r(ui.lane % NLANE) : EU_RMAX, &x, &y);
        esper_circ(x, y, 5, rec ? E_RED : E_WHITE, 1);
        if (!drum) {                                     /* (and what the keys do here) */
            cv_text(2, 84, &AF_S, "KEYS", E_RED);
            cv_text_r(EU_LX, 84, &AF_S, rec ? "REC" : "PLAY", rec ? E_RED : E_MID, E_BLACK);
            cv_text(2, 96, &AF_S, "STEP", E_RED);
            fmt_int(b, (int32_t)cur + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)len);
            cv_text_r(EU_LX, 96, &AF_S, b, E_MID, E_BLACK);
        }
    } else if (!drum) {                                  /* the key, where it came from (esper_gen.c) */
        eu_title(b);
        cv_text(2, 134, &AF_S, b, tc);
        eu_sub(b);
        cv_text(2, 145, &AF_S, b, E_MID);
    }
    if (!drum)
        eu_prog(t, 157, tc);
    esper_circ(EU_CX, EU_CY, EU_RIM, E_RED, 0);          /* the rim, solid; its studs */
    for (l = 0; l < 360u; l += 45u) {
        eu_at_a((int32_t)l, EU_RIM, &x, &y);
        cv_pset(x, y, st);
    }
    if (!quill) {   /* under the rings: the variation, VARY's turns */
        uint32_t turns = e->vary > 50u ? (len >= 4u && len % 4u == 0u ? 4u : 1u) : 1u, k;
        str_cpy(b, "VAR ", 8);
        fmt_int(b + 4, e->hp + 1);
        cv_text(2, EU_CARD_Y - 15, &AF_S, e->on ? b : "", E_MID);
        if (turns == 4u) {
            static const char *const T[4] = {"A", "A'", "A''", "B"};
            int32_t xr = 238;
            uint32_t now = playing ? ph / (len / 4u) : 9u;
            for (k = 4u; k-- > 0u;) {
                int32_t w = text_w(&AF_S, T[k]);
                cv_text(xr - w, EU_CARD_Y - 15, &AF_S, T[k], k == now ? tc : E_MID);
                if (k == now)
                    cv_rect(xr - w, EU_CARD_Y - 2, w, 1, tc);
                xr -= w + 6;
            }
        }
    } else if (rec)
        cv_text_r(238, EU_CARD_Y - 15, &AF_S, "REC", E_RED, E_BLACK);
    /* the rose in the middle, as the window's */
    if (hot < 8u && esper_k[hot].used)
        esper_disc(EU_CX, EU_CY, EU_ROSE - 1, tc);
    else
        esper_disc(EU_CX, EU_CY, EU_ROSE - 1, E_BLACK);
    esper_circ(EU_CX, EU_CY, EU_ROSE, hot < 8u ? tc : E_RED, 1);
    esper_circ(EU_CX, EU_CY, EU_ROSE - 1, hot < 8u ? E_WHITE : E_DARK, 1);
    for (l = 0; l < 360u; l += 45u) {                    /* (its studs) */
        eu_at_a((int32_t)l, EU_ROSE + 3, &x, &y);
        cv_pset(x, y, st);
    }
    if (hot < 8u && esper_k[hot].used) {
        esper_text_c(EU_CX, EU_CY - 12, &AF_S, esper_k[hot].label, 7, E_BLACK);
        esper_text_c(EU_CX, EU_CY - 1, &AF_S, esper_k[hot].val, 7, E_BLACK);
    } else {
        esper_text_c(EU_CX, EU_CY - 12, &AF_S, quill ? "QUILL" : "WHEEL", 7, tc);
        if (quill && rec)
            str_cpy(b, "REC", 8);
        else
            fmt_int(b, (int32_t)len);
        esper_text_c(EU_CX, EU_CY - 1, &AF_S, b, 7, quill && rec ? E_RED : E_MID);
    }
    eu_window();
    eu_cards(tc, hot);
}
/* QUILL's K5..K8 (SEQ > STEP has no partner page): the step's FORCE (velocity), ODDS (its chance), ROLL (ratchet), the
 * track's SPAN (LEN); ui_input.c esper_knobs_lo turns them */
static void esper_step_lo(void)
{
    const step_t *s = &TSEL->step[ui.cursor % NSTEP];
    uint32_t v = s->vel ? s->vel : 100u, ch = step_chance(s), rt = step_ratchet(s);
    char b[8];
    uint16_t vc = step_on(s) ? T_THEME : T_DIM;
    fmt_int(b, (int32_t)v);
    esper_store(0, "FORCE", b, "", vc, (int32_t)(v * 1000u / 127u));
    fmt_int(b, (int32_t)ch);
    str_cpy(b + str_len(b), "%", 2);
    esper_store(1, "ODDS", b, "", vc, (int32_t)(ch * 10u));
    b[0] = 'x', b[1] = (char)('0' + rt), b[2] = 0;
    esper_store(2, "ROLL", b, "", vc, (int32_t)((rt - 1u) * 333u));
    fmt_int(b, TSEL->p[P_SLEN]);
    esper_store(3, "SPAN", b, "", T_THEME, TSEL->p[P_SLEN] * 1000 / NSTEP);
}

/* VOICE's LYRIC (esper_lyric.c): its lines, the one written on bright, the word at the cursor boxed, a line too long
 * slid to keep it in sight; the group under them, the words either side of the pick; the knobs' cards below */
static void ly_screen(uint16_t tc, uint32_t hot)
{
    uint32_t l0, k, i, a, here;
    int32_t y, x, cx0 = 0, cx1 = 0;
    char b[40];
    if (!ly_ncand)
        ly_build();
    cv_text(4, 17, &AF_S, "LYRIC", E_RED);
    str_cpy(b, "LINE ", sizeof b);
    fmt_int(b + 5, ly_ln + 1);
    str_cpy(b + str_len(b), " / 8", 5);
    cv_text_r(236, 17, &AF_S, b, E_MID, E_BLACK);
    l0 = ly_ln < 2u ? 0u : ly_ln > LY_NL - 3u ? LY_NL - 5u : ly_ln - 2u;
    for (k = 0; k < 5u; k++) {
        uint32_t l = l0 + k, n = ly_len(l), cur = l == ly_ln;
        int32_t off = 0;
        y = 34 + (int32_t)k * 19;
        if (cur)
            cv_rect(0, y + 5, 2, 8, tc);
        for (a = 0; a < 2u; a++) {               /* (twice: the cursor's place, then drawn slid) */
            x = 6 - off;
            for (i = 0; i < (cur ? (n > ly_pos ? n : ly_pos + 1u) : n); i++) {
                uint32_t w = ly_word(l, i), e = ly_w[l][i] >> 12 & 3u;
                int32_t ww;
                str_cpy(b, w < LX_NW ? LX_NAME[w] : "_", sizeof b);
                if (e)
                    str_cpy(b + str_len(b), LY_END[e], 2);
                ww = text_w(&AF_S, b);
                here = cur && i == ly_pos;
                if (here)
                    cx0 = x, cx1 = x + ww;
                if (a) {
                    if (here)
                        cv_rect(x - 2, y + 2, ww + 4, 14, tc);
                    if (x + ww > 0 && x < 240)
                        cv_text(x, y + 1, &AF_S, b, here ? E_BLACK : cur ? ec.rose1 : E_MID);
                }
                x += ww + 6;
            }
            if (!a && cur && cx1 > 232)
                off = cx1 - 232;
        }
        if (!n && !cur)
            cv_text(6, y + 1, &AF_S, ".", E_DARK);
    }
    (void)cx0;
    str_cpy(b, ly_kind == LG_NKIND - 1u ? "" : LG_FAMN[ly_fam], sizeof b);   /* the group */
    if (b[0])
        str_cpy(b + str_len(b), "  ", 3);
    str_cpy(b + str_len(b), LG_KINDN[ly_kind], sizeof b - str_len(b));
    if (ly_rhy)
        str_cpy(b + str_len(b), ly_rhy_none == 2u ? "  NO RHYME" : ly_rhy_none ? "  NEAR RHYMES" : "  RHYMES", sizeof b - str_len(b));
    cv_text(120 - text_w(&AF_S, b) / 2, 132, &AF_S, b, tc);
    here = ly_at();
    if (ly_ncand > 1u) {                         /* the pick and its neighbours */
        uint32_t c = here ? here : 0u;
        if (c > 1u)
            cv_text_r(70, 150, &AF_S, LX_NAME[ly_cand[c - 1u]], E_MID, E_BLACK);
        esper_text_c(120, 150, &AF_S, c ? LX_NAME[ly_cand[c]] : "--", 14, c ? E_WHITE : E_MID);
        if (c + 1u < ly_ncand)
            cv_text(170, 150, &AF_S, LX_NAME[ly_cand[c + 1u]], E_MID);
    } else
    {
        const char *q = ly_fam == LG_NFAM - 1u ? "YOURS: FROM THE PHONE" : "NO WORDS HERE";
        cv_text(120 - text_w(&AF_S, q) / 2, 150, &AF_S, q, E_MID);
    }
    eu_cards(tc, hot);
}
static void esper_strip(int32_t y0, uint32_t hot)
{
    uint32_t i, sel = song.sel % NTRK, n, m;
    uint16_t tc = esper_tcol(sel);
    int32_t pk[NTRK], r;
    char b[24];
    cv_begin(240, 120, E_BLACK);
    cv_oy = -y0;
    if ((ui.home || !BOARD_SMK37) && esper_list_on()) {   /* HOME's < / > (the FM-1: PRESETS): the selector, the whole screen */
        esper_selector(tc);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
        return;
    }
    if (lyr_page()) {                             /* VOICE's LYRIC: its own screen */
        ly_screen(tc, hot);
        goto header;
    }
    r = (int32_t)(fm1_ms / 60u % 24u);           /* the rings, widening (dotted, inside the outer one) */
    for (i = 0; i < 3u && !esq_on(); i++)       /* (not round the sequencer's circle) */
        if (40 + r + (int32_t)i * 24 < E_RO + 2)
            esper_circ(E_CX, E_CY, 40 + r + (int32_t)i * 24, i ? E_RIP2 : E_RIP1, 1);
    for (i = 0; i < NTRK; i++)
        pk[i] = esper_pk[i];
    for (i = 0; i < NTRK && !esq_on(); i++)     /* the tracks' waves, bright, the selected one last */
        if (i != sel && pk[i] > 16)
            esper_wave(i, esper_dim(esper_tcol(i), 140u));
    if (pk[sel] > 16 && !esq_on())
        esper_wave(sel, esper_dim(tc, 235u));
    if (!ui.home && !ui.menu && !page_over && cur_page()->graph == GR_ADSR)   /* the envelope: its own page only */
        esper_env(esper_dim(tc, 160u));
    if (!esq_on())
        esper_circ(E_CX, E_CY, E_RO, E_RIP2, 1);
    if (esq_on())                               /* STEP, EUCLID: the sequencer's screen (the circle, the lanes, the cards) */
        esper_seq(tc, hot);
    else {
        for (i = 0; i < 8u; i++) {               /* the star, {8/2}: two squares; brighter on the scene's action */
            const int16_t *a = ESPER_POS[ESPER_RING[i]], *b2 = ESPER_POS[ESPER_RING[(i + 2u) % 8u]];
            cv_line(a[0], a[1], b2[0], b2[1], sc_pulse ? E_WHITE : E_STAR1);
        }
        esper_window(tc, hot);
    }
    for (i = 0; i < 8u && !esq_on(); i++)
        esper_knob(i, tc, i == hot);
header:
    /* the header: the track (Pixelify), its sound's name (Jacquard); a message (Pixelify) in its place */
    b[0] = 'T', b[1] = (char)('1' + sel), b[2] = 0;
    if (ui.msg_t && ui.msg[0]) {
        const char *q = ui.msg;
        b[2] = ' ';
        for (n = 3; *q && n + 1u < sizeof b; q++)       /* (its [KEY] marks: the key's name plain) */
            if (*q != '[' && *q != ']')
                b[n++] = *q;
        b[n] = 0;
        cv_text(4, 1, &AF_S, b + 3, tc);
    } else {
        char nm[20], tn[20];
        int32_t x = 4 + text_w(&AF_S, b) + 4;
        cv_text(4, 1, &AF_S, b, tc);
        sound_name(TSEL, nm);
        esper_tcase(tn, nm, sizeof tn);
        if ((esper_mod >> sel) & 1u)                 /* modified since loaded */
            str_cpy(tn + str_len(tn), "*", 2);
        cv_text(x, -3, &AF_J, tn, tc);
    }
    fmt_int(b, song.g[G_BPM]);
    cv_text_r(236, 1, &AF_S, b, E_RED, E_BLACK);
    /* the footer: the tracks' dots left of the bottom knob (the sequencer: the cards are there) */
    if (!esq_on() && !lyr_page()) {   /* the keys' track: a bar under its dot; when it is not the selected one (the drums selected), named too */
        uint32_t kt = esper_key_trk() % NTRK;
        if (kt != sel) {
            str_cpy(b, "KEYS T", sizeof b);
            fmt_int(b + 6, (int32_t)kt + 1);
            cv_text(4, 222, &AF_S, b, esper_tcol(kt));
        } else
            cv_text(4, 222, &AF_S, "ESPER", E_DARK);
        cv_rect(58 + (int32_t)kt * 12 - 3, 236, 7, 2, esper_tcol(kt));
    }
    for (i = 0; i < NTRK && !esq_on() && !lyr_page(); i++)
        esper_disc(58 + (int32_t)i * 12, 230, i == sel ? 4 : 2, i == sel ? esper_tcol(i) : pk[i] > 16 ? esper_dim(esper_tcol(i), 160u) : E_DARK);
    if (esq_on() || lyr_page()) {
    } else if (ui.home) {                        /* what < / > do here: the sounds (the kits on DRUM) */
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

#if !BOARD_SMK37
/* ---------------------------------------------------------------- the Rose --- */
/* ESPER on the FM-1 (ESPER, not BOARD_SMK37): four knobs a page, so the page is a church front, not a ring:
 *   - the header: the four tracks as diamonds (the selected one larger, lit; a playing one brighter), the sound's name
 *     (Jacquard) in the track's colour (a message in its place while there is one); the octave when moved; the tempo;
 *   - behind it all the {8/2} star (two squares) of the SMK's ring, flashing with the scene's action;
 *   - in the middle a round-headed window (R_L..R_R, its head a half circle over the transom R_TR, its sill R_SILL):
 *     the selected track's scene (esper_scene.c) at 2x under the transom; in its head the rose (as the ring's): the
 *     page's name and the track or PAGE n/m, or, while a knob turns, lit in the track's colour with that knob's name
 *     and value;
 *   - the left aisle: a rosary of 16 beads, the selected track's steps on the page of 16 it plays (the playhead the lit
 *     bead, every fourth larger), the page and beat over it, a cross under it;
 *   - the right aisle: the chord the keys play (NOTE NAMES' names, ui_input.c names_of), fading once they are up; under
 *     it the track's scope, falling down a colonnette;
 *   - the four knobs along the bottom: each its name (Jacquard), a dotted value arc (lit to the value in the track's
 *     colour), a needle and the value (Pixelify); the knob turned filled with the track's colour;
 *   - the footer: ESPER (or the keys' track), the engine, PAGE n/m.
 * EUCLID and the presets' list keep the ring's screens (esper_strip). Mockup: the "ESPER FM-1 Layouts" artifact. */
#define R_L 63
#define R_R 177
#define R_TR 73                     /* the transom (the head's springline); the scene from R_TR + 1 */
#define R_SILL 170
#define R_CX 120
#define R_HR 56                     /* the head's radius: its crown at y 17 */
#define R_RY 46                     /* the rose */
#define R_KY 206                    /* the knobs' centres */
#define R_KR 16
static uint32_t names_mask(uint32_t *bass);         /* (ui_input.c: NOTE NAMES) */
static void names_of(uint32_t m, uint32_t bass, char *out);
static char rose_chord[12];
static uint32_t rose_chord_t;
static int32_t rose_head(int32_t y, int32_t e)   /* the head's left edge at y, e px out (999: above it) */
{
    int32_t dy = R_TR - y, r = R_HR + e;
    if (dy <= 0)
        return R_L - e;
    if (dy >= r)
        return 999;
    return R_CX - (int32_t)sc_isqrt((uint32_t)(r * r - dy * dy));
}
static void rose_diamond(int32_t x, int32_t y, int32_t r, uint16_t c, int fill)
{
    int32_t i;
    for (i = 0; i <= r; i++) {
        if (fill)
            cv_rect(x - (r - i), y - i, 2 * (r - i) + 1, 1, c), cv_rect(x - (r - i), y + i, 2 * (r - i) + 1, 1, c);
        else {
            cv_pset(x - (r - i), y - i, c), cv_pset(x + (r - i), y - i, c);
            cv_pset(x - (r - i), y + i, c), cv_pset(x + (r - i), y + i, c);
        }
    }
}
static void rose_window(uint16_t tc, uint32_t hot)
{
    int32_t y, x, a;
    uint16_t st = sc_pulse ? E_WHITE : ec.rose1;
    uint32_t n, m;
    char b[24];
    for (y = R_TR - R_HR; y <= R_TR; y++) {      /* the head's panel */
        x = rose_head(y, 0);
        if (x <= R_CX)
            cv_rect(x, y, 2 * R_CX - 2 * x + 1, 1, E_BLACK);
    }
    for (y = R_TR - R_HR - 2; y <= R_SILL + 2; y++) {   /* the echo, dotted, 2 px out */
        x = rose_head(y, 2);
        if (x <= R_CX && !(y % 3))
            cv_pset(x, y, E_DARK), cv_pset(2 * R_CX - x, y, E_DARK);
    }
    for (y = R_TR - R_HR; y < R_TR; y++) {       /* the head's line */
        int32_t x0 = rose_head(y, 0), x1 = rose_head(y + 1, 0);
        if (x1 > R_CX)
            continue;
        if (x0 > R_CX)
            x0 = R_CX;
        cv_line(x0, y, x1, y + 1, E_RED), cv_line(2 * R_CX - x0, y, 2 * R_CX - x1, y + 1, E_RED);
    }
    cv_line(R_L, R_TR, R_L, R_SILL, E_RED);      /* the jambs, the transom, the sill */
    cv_line(R_R, R_TR, R_R, R_SILL, E_RED);
    cv_line(R_L - 2, R_TR, R_R + 2, R_TR, E_RED);
    cv_line(R_L - 2, R_SILL, R_R + 2, R_SILL, E_RED);
    for (x = R_L; x <= R_R; x += 3)
        cv_pset(x, R_TR - 2, E_DARK);
    esper_scene_blit2(R_L + 1, R_TR + 1);   /* the scene, 2x: 112 x 96 */
    for (a = 0; a < 6; a++)                      /* the studs */
        cv_pset(a % 3 == 0 ? R_L : a % 3 == 1 ? R_R : R_CX, a < 3 ? R_TR : R_SILL, st);
    cv_pset(R_CX, R_TR - R_HR - 1, st), cv_pset(R_CX - 1, R_TR - R_HR - 2, st), cv_pset(R_CX + 1, R_TR - R_HR - 2, st);
    cv_rect(R_CX - 1, R_TR - 6, 3, 3, tc);       /* the keystone over the transom */
    /* the rose */
    if (hot < 4u && esper_k[hot].used)
        esper_disc(R_CX, R_RY, E_CR - 1, tc);
    esper_circ(R_CX, R_RY, E_CR, hot < 4u ? tc : E_RED, 1);
    esper_circ(R_CX, R_RY, E_CR - 1, hot < 4u ? E_WHITE : E_DARK, 1);
    for (a = 0; a < 360; a += 45)
        cv_pset(R_CX + esper_cos(a - 90) * (E_CR + 3) / 256, R_RY + esper_sin(a - 90) * (E_CR + 3) / 256, st);
    if (hot < 4u && esper_k[hot].used) {         /* the knob turning: its name, its value */
        const esper_knob_t *k = &esper_k[hot];
        esper_name_fit(R_CX, R_RY - 21, k->label, 2 * E_CR - 4, E_BLACK);
        esper_text_c(R_CX, R_RY - 1, &AF_M, k->val, 6, E_BLACK);
        return;
    }
    if (ui.home)
        esper_name_fit(R_CX, R_RY - 20, "HOME", 2 * E_CR + 6, E_RED);
    else if (dxp_page(cur_page()->graph)) {      /* the drum editor: the struck drum */
        dxp_title(b, cur_page()->graph);
        esper_name_fit(R_CX, R_RY - 20, b, 2 * E_CR - 4, tc);
    } else
        esper_name_fit(R_CX, R_RY - 20, cur_page()->title, 2 * E_CR - 4, E_RED);
    if (eng_mem_is(TSEL, 13u) && spk_of(TSEL)->run && spk_of(TSEL)->word < LX_NW)
        esper_text_c(R_CX, R_RY + 1, &AF_S, LX_NAME[spk_of(TSEL)->word], 7, tc);   /* (VOICE: the word it says) */
    else if (eng_mem_is(TSEL, 3u) && sm_of(TSEL)->gated && sm_of(TSEL)->name)
        esper_text_c(R_CX, R_RY + 1, &AF_S, sm_of(TSEL)->name, 4, tc);   /* (SOLMIZED: the syllable it sings) */
    else if (ui.home) {
        b[0] = 'T', b[1] = (char)('1' + song.sel % NTRK), b[2] = 0;
        esper_text_c(R_CX, R_RY + 1, &AF_S, b, 4, tc);
    } else {
        esper_page_of(&n, &m);
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)m);
        esper_text_c(R_CX, R_RY + 1, &AF_S, b, 5, E_MID);
    }
}
static void rose_rosary(uint16_t tc)             /* the left aisle */
{
    const track_t *t = TSEL;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, 64), i = t->seq_idx % len, k;
    int on = song.playing != 0;
    char b[8];
    if (on) {
        fmt_int(b, (int32_t)(i / 16u) + 1);
        str_cpy(b + str_len(b), ".", 2);
        fmt_int(b + str_len(b), (int32_t)(i % 16u / 4u) + 1);
        esper_text_c(40, 58, &AF_S, b, 5, ec.rose1);
    }
    for (k = 0; k < 16u; k++) {
        int32_t y = 82 + (int32_t)k * 5, x = 40 + esper_sin((int32_t)k * 180 / 15) * 2 / 256;
        uint32_t step = i / 16u * 16u + k;
        uint16_t c = !on || step >= len ? E_DARK : step == i ? tc : step < i ? esper_dim(tc, 110u) : E_MID;
        cv_rect(x, y - 3, 1, 3, E_RIP1);          /* the chain */
        if (k % 4u == 0u) {
            cv_rect(x - 1, y - 1, 3, 3, c);
            if (on && step == i)
                cv_pset(x, y, E_WHITE);
        } else
            cv_rect(x, y, 2, 2, c);
    }
    cv_rect(40, 161, 1, 9, E_RED);               /* the cross */
    cv_rect(38, 164, 5, 1, E_RED);
}
static void rose_scope(uint16_t tc)              /* the right aisle */
{
    uint32_t sel = song.sel % NTRK, bass, mk, y, w0 = esper_sw;
    int32_t pk = esper_pk[sel], sc = pk > 4000 ? pk : 4000;
    if ((mk = names_mask(&bass)) != 0) {         /* the keys' chord, while held; fading after */
        names_of(mk, bass, rose_chord);
        rose_chord_t = fm1_ms | 1u;
    }
    if (rose_chord_t && fm1_ms - rose_chord_t < 2500u && rose_chord[0]) {
        uint32_t f = fm1_ms - rose_chord_t < 400u ? 256u : 256u - (fm1_ms - rose_chord_t - 400u) * 200u / 2100u;
        esper_name_fit(200, 52, rose_chord, 40, esper_dim(mk ? tc : ec.rose1, f));
    }
    cv_rect(197, 80, 7, 1, E_MID), cv_rect(198, 81, 5, 1, E_MID), cv_rect(199, 82, 3, 1, E_MID);   /* the colonnette */
    cv_rect(199, 166, 3, 1, E_MID), cv_rect(198, 167, 5, 1, E_MID), cv_rect(197, 168, 7, 1, E_MID);
    cv_rect(200, 84, 1, 81, E_RIP1);
    if (pk <= 16)
        return;
    for (y = 0; y < 80u; y++) {
        int32_t v = esper_scope[sel][(w0 + y * ESPER_SCN / 80u) & (ESPER_SCN - 1u)];
        cv_pset(200 + v * 9 / sc, 85 + (int32_t)y, esper_dim(tc, 235u));
    }
}
static void rose_knob(uint32_t i, uint16_t tc, int hot)
{
    const esper_knob_t *k = &esper_k[i];
    int32_t x = 30 + (int32_t)i * 60, a;
    int dim = k->vc == T_DIM;
    if (!k->used) {
        esper_circ(x, R_KY, R_KR, E_DARK, 1);
        esper_text_c(x, R_KY - 8, &AF_S, "--", 2, E_DARK);
        return;
    }
    esper_name_fit(x, R_SILL + 1, k->label, 58, hot ? tc : dim ? E_MID : E_RED);
    for (a = 0; a <= 20; a++) {                   /* the value arc: 135 .. 405 degrees, 21 dots */
        int32_t th = 135 + a * 270 / 20, px = x + esper_cos(th) * R_KR / 256, py = R_KY + esper_sin(th) * R_KR / 256;
        int lit = k->ratio >= 0 && a * 1000 / 20 <= k->ratio;
        if (lit)
            cv_rect(px - 1, py - 1, 2, 2, hot ? tc : dim ? E_MID : esper_dim(tc, 200u));
        else
            cv_pset(px, py, E_RIP1);
    }
    if (hot)
        esper_disc(x, R_KY, R_KR - 5, tc);
    else
        esper_circ(x, R_KY, R_KR - 5, E_DARK, 0);
    if (k->ratio >= 0) {                          /* the value's bead, on the arc (a needle crossed the value) */
        int32_t th = 135 + k->ratio * 270 / 1000;
        cv_rect(x + esper_cos(th) * R_KR / 256 - 1, R_KY + esper_sin(th) * R_KR / 256 - 1, 3, 3, E_WHITE);
    }
    esper_text_c(x, R_KY - 8, &AF_S, k->val, 6, hot ? E_BLACK : dim ? E_MID : ec.rose1);
}
static void rose_strip(int32_t y0, uint32_t hot)
{
    uint32_t i, sel = song.sel % NTRK, n, m;
    uint16_t tc = esper_tcol(sel);
    char b[24];
    cv_begin(240, 120, E_BLACK);
    cv_oy = -y0;
    for (i = 0; i < 8u; i++) {                   /* the star, {8/2}: two squares; brighter on the scene's action */
        int32_t a0 = (int32_t)i * 45 - 90, a1 = a0 + 90;
        cv_line(R_CX + esper_cos(a0) * 104 / 256, 112 + esper_sin(a0) * 104 / 256,
                R_CX + esper_cos(a1) * 104 / 256, 112 + esper_sin(a1) * 104 / 256, sc_pulse ? E_WHITE : E_STAR1);
    }
    rose_window(tc, hot);
    rose_rosary(tc);
    rose_scope(tc);
    for (i = 0; i < 4u; i++)
        rose_knob(i, tc, i == hot);
    /* the header: the tracks' diamonds, the sound's name (a message in its place), the octave, the tempo */
    cv_rect(0, 0, 240, 17, E_BLACK);
    for (i = 0; i < NTRK; i++) {
        uint16_t c = esper_tcol(i);
        if (i == sel)
            rose_diamond(6 + (int32_t)i * 8, 8, 3, c, 1);
        else
            rose_diamond(6 + (int32_t)i * 8, 8, 1, esper_pk[i] > 16 ? esper_dim(c, 200u) : esper_dim(c, 110u), 0);
    }
    if (ui.msg_t && ui.msg[0]) {
        const char *q = ui.msg;
        for (n = 0; *q && n + 1u < sizeof b; q++)       /* (its [KEY] marks: the key's name plain) */
            if (*q != '[' && *q != ']')
                b[n++] = *q;
        b[n] = 0;
        cv_text(38, 1, &AF_S, b, tc);
    } else {
        char nm[20], tn[20];
        sound_name(TSEL, nm);
        esper_tcase(tn, nm, sizeof tn);
        if ((esper_mod >> sel) & 1u)
            str_cpy(tn + str_len(tn), "*", 2);
        cv_text(38, -3, &AF_J, tn, tc);
    }
    fmt_int(b, song.g[G_BPM]);
    cv_text_r(236, 1, &AF_S, b, E_RED, E_BLACK);
    if (song.octave) {
        b[0] = song.octave > 0 ? '+' : '-';
        fmt_int(b + 1, song.octave > 0 ? song.octave : -song.octave);
        cv_text_r(236 - text_w(&AF_S, "000") - 6, 1, &AF_S, b, tc, E_BLACK);
    }
    cv_rect(0, 17, 240, 1, E_DARK);
    /* the footer */
    {
        uint32_t kt = esper_key_trk() % NTRK;
        if (kt != sel) {
            str_cpy(b, "KEYS T", sizeof b);
            fmt_int(b + 6, (int32_t)kt + 1);
            cv_text(4, 224, &AF_S, b, esper_tcol(kt));
        } else
            cv_text(4, 224, &AF_S, "ESPER", E_DARK);
    }
    esper_text_c(R_CX, 224, &AF_S, ENGINES[TSEL->eng_req % NENGINES]->name, 9, E_MID);
    if (ui.home)
        cv_text_r(236, 224, &AF_S, "HOME", E_MID, E_BLACK);
    else {
        esper_page_of(&n, &m);
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)m);
        cv_text_r(236, 224, &AF_S, b, E_MID, E_BLACK);
    }
    cv_oy = 0;
    cv_blit(0, (uint32_t)y0);
}
#endif

static void esper_draw(void)
{
    static uint32_t last;
    static uint8_t was_sel;
    uint32_t hot = ui.hot_t && ui.hot_col < 8u ? ui.hot_col : 8u;
    int sel = (ui.home || !BOARD_SMK37) && esper_list_on();   /* (the FM-1: PRESETS opens it on any page drawn here) */
    if (sel != was_sel)                          /* (the selector opened or closed: at once) */
        ui.force = 1, was_sel = (uint8_t)sel;
    if (sel && esper_sel_moving() && fm1_ms - last >= 30u)
        ui.force = 1;                            /* (the selector sliding: a frame each 30 ms) */
    if (!ui.force && !ui.hot_t && esper_was_ring && fm1_ms - last < E_FPS_MS)
        return;
    if (!ui.force && esper_was_ring && fm1_ms - last < E_FPS_MS / 2u)
        return;                                  /* (turning: ~25 frames a second, else ~12) */
    last = fm1_ms;
    esper_was_ring = 1;
    if (sel)
        esper_sel_step();                        /* (both strips draw the list at the same place) */
    esper_snap();                                /* (both strips draw the same waves) */
    esper_collect();
    if (!sel)
        esper_scene_frame(fm1_ms);               /* (both strips blit the same scene) */
#if !BOARD_SMK37
    if (!sel && !esq_on()) {                     /* (the FM-1: the Rose; the sequencer (STEP, EUCLID) and the list keep the ring's) */
        rose_strip(0, hot < 4u ? hot : 8u);
        rose_strip(120, hot < 4u ? hot : 8u);
        return;
    }
#endif
    esper_strip(0, hot);
    esper_strip(120, hot);
}

#include "esper_house.c"                        /* the idle dollhouse (after the ring: its strips, E_FPS_MS) */
