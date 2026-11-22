/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): the idle dollhouse. When nobody plays, the girl from the engine scenes goes home: a cutaway
 * six-room tower under a gabled roof (after the "ESPER idle dollhouse" mockup, 2026-11-22). Each room has a few things
 * she likes doing; the activity and the room are picked at random, and she walks between rooms through the doors in
 * the side walls (to another floor: out through the outer wall to an offstage stair, the camera following).
 *
 * Shown (dh.on): after 3 minutes with no panel input and the sequencer stopped (DH_IDLE), or HOME tapped on HOME
 * (DH_PAGE). Any key, button or knob closes it, and that input is swallowed like the screen's wake gesture (ui_input.c).
 * It opens on the whole house at 1x, then glides in to her floor at 2x.
 *
 * The house is drawn into dh_buf (120 x 190, 4 bits a pixel, palette indices as the scenes': the theme frame colour's
 * ramp, hot, the girl in the theme's text colour, two accents from the theme's track colours), then zoomed into the
 * ring's two 240 x 120 strips. The motion steps every 66 ms, as the mockup's did. Six rooms, three things to do in each
 * and a rare spooky moment (about 1 in 3): the music room, the bedroom / the bathroom, the parlour / the kitchen, the
 * cellar. */

#define DH_W 120
#define DH_H 190
#define DH_RT 39                                  /* the top floor's ceiling */
#define DH_ROWS 3
#define DH_HOUSE (DH_RT + 50 * DH_ROWS)           /* the house's height (rows drawn) */
#define DH_STEP 66u
#define DH_IDLE_MS 180000u
enum { DH_L1 = SC_R1, DH_L2, DH_L3, DH_L4, DH_L5 };
enum { DH_HT = SC_HOT, DH_WH = SC_WH, DH_K = SC_BK, DH_A = SC_NPAL, DH_B, DH_NPAL };
enum { DH_OFF, DH_IDLE, DH_PAGE };
enum { DHR_MUSIC, DHR_BED, DHR_BATH, DHR_PARLOUR, DHR_KITCHEN, DHR_CELLAR, DHR_N };   /* (col i % 2, row i / 2) */
enum { DHP_ACT, DHP_GO };
enum { DHS_WALK, DHS_WAIT, DHS_ROOM };
#define DH_NP 16
static uint8_t dh_buf[DH_H][DH_W / 2] __attribute__((section(".pool")));
static int16_t dh_hx[240] __attribute__((section(".pool")));
static uint16_t dh_pal[DH_NPAL];
typedef struct { uint8_t w, spot; int8_t d; } dh_act_t;
static const dh_act_t DH_ACTS[DHR_N][4] = {
    [DHR_MUSIC] = {{3, 23, 1}, {1, 23, 1}, {1, 30, 1}},        /* playing the SMK-37, headbanging, by the amp */
    [DHR_BED] = {{3, 40, -1}, {2, 40, -1}, {2, 35, -1}, {2, 35, -1}},   /* asleep, reading, her dolls, a joint */
    [DHR_BATH] = {{3, 34, 1}, {2, 7, 1}, {2, 25, -1}},         /* a bath, reading on the loo, brushing her hair */
    [DHR_PARLOUR] = {{3, 38, -1}, {2, 28, 1}, {1, 38, -1}, {1, 28, 1}},   /* static, dancing, dozing, jumping jacks */
    [DHR_KITCHEN] = {{3, 20, -1}, {2, 22, 1}, {1, 38, 1}, {2, 35, 1}},   /* cauldron, soup, fridge, on the table */
    [DHR_CELLAR] = {{3, 7, 1}, {2, 25, 1}, {2, 10, 1}, {2, 50, -1}},   /* seance, sweeping, bowing, in the coffin */
};
static const uint8_t DH_NACT[DHR_N] = {3, 4, 3, 4, 4, 4};
typedef struct { uint8_t k, room; int16_t v; } dh_step_t;
typedef struct { int16_t x, y, vx, vy; uint8_t l, k, c; } dh_part_t;   /* Q8; k: 0 a dot, 1 a Z, 2 a note, 3 a bubble */
static struct {
    uint8_t on, room, ph, act, goal, ns, rare;
    int8_t d;
    int32_t x, s, cam;                            /* Q8: her x in the room, the bow, the camera's top row */
    int32_t ez;                                   /* (every(): the last period seen) */
    uint32_t open, t0, dur, rare_t, tick, wt;
    dh_step_t path[4];
    dh_part_t p[DH_NP];
} dh;

/* ------------------------------------------------------------- drawing --- */
static int32_t dh_ox, dh_oy;
static int16_t dh_cl[4] = {0, 0, DH_W - 1, DH_H - 1};
static void dh_clip(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    dh_cl[0] = (int16_t)x0, dh_cl[1] = (int16_t)y0, dh_cl[2] = (int16_t)x1, dh_cl[3] = (int16_t)y1;
}
static void dh_noclip(void) { dh_ox = dh_oy = 0, dh_clip(0, 0, DH_W - 1, DH_H - 1); }
static void dh_px(int32_t x, int32_t y, uint32_t c)
{
    uint8_t *b;
    x += dh_ox, y += dh_oy;
    if (x < dh_cl[0] || y < dh_cl[1] || x > dh_cl[2] || y > dh_cl[3])
        return;
    b = &dh_buf[y][x >> 1];
    *b = (uint8_t)(x & 1 ? (*b & 0x0Fu) | c << 4 : (*b & 0xF0u) | c);
}
static void dh_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int32_t e = dx + dy, n = 0;
    for (;;) {
        int32_t e2 = 2 * e;
        dh_px(x0, y0, c);
        if ((x0 == x1 && y0 == y1) || ++n > 300)
            break;
        if (e2 >= dy)
            e += dy, x0 += sx;
        if (e2 <= dx)
            e += dx, y0 += sy;
    }
}
static void dh_hl(int32_t a, int32_t b, int32_t y, uint32_t c) { for (; a <= b; a++) dh_px(a, y, c); }
static void dh_vl(int32_t x, int32_t a, int32_t b, uint32_t c) { for (; a <= b; a++) dh_px(x, a, c); }
static void dh_dotl(int32_t a, int32_t b, int32_t y, uint32_t c, int32_t s) { for (; a <= b; a += s) dh_px(a, y, c); }
static void dh_box(int32_t a, int32_t b, int32_t c2, int32_t d, uint32_t c)
{
    dh_hl(a, c2, b, c), dh_hl(a, c2, d, c), dh_vl(a, b, d, c), dh_vl(c2, b, d, c);
}
static void dh_fill(int32_t a, int32_t b, int32_t c2, int32_t d, uint32_t c) { for (; b <= d; b++) dh_hl(a, c2, b, c); }
static int32_t dh_rnd(int32_t q) { return (q + 128) >> 8; }   /* Q8 to a pixel, rounded (as Math.round) */
static void dh_ring(int32_t cx, int32_t cy, int32_t r, uint32_t c, int32_t n)   /* centre, radius Q8; n points */
{
    int32_t i;
    for (i = 0; i < n; i++) {
        int32_t a = i * 360 / n;
        dh_px(dh_rnd(cx + ((r * esper_cos(a)) >> 8)), dh_rnd(cy + ((r * esper_sin(a)) >> 8)), c);
    }
}
/* a glyph: 'x' c, 'e' ec (an eye), 'f' the dimmest fill */
static void dh_glyph(const char *const *rows, int32_t nr, int32_t x, int32_t y, uint32_t c, uint32_t ec)
{
    int32_t i, j;
    for (j = 0; j < nr; j++)
        for (i = 0; rows[j][i]; i++) {
            char ch = rows[j][i];
            if (ch == 'x')
                dh_px(x + i, y + j, c);
            else if (ch == 'e')
                dh_px(x + i, y + j, ec);
            else if (ch == 'f')
                dh_px(x + i, y + j, DH_L1);
        }
}
static const char *const DG_Z[4] = {"xxxx", "..x.", ".x..", "xxxx"};
static const char *const DG_DOLL[6] = {"xxx.", "xexx", "xxx.", ".x..", "xxx.", "x.x."};
static const char *const DG_BUNNY[6] = {"x.x", "x.x", "xxx", "exe", "xxx", "xxx"};
static const char *const DG_GHOST[7] = {"..xxx..", ".xfffx.", "xfefefx", "xfffffx", "xfffffx", "xfffffx", "x.x.x.x"};
static const char *const DG_FACE[5] = {".xxx.", "xxxxx", "xexex", "xxxxx", ".xex."};
static const char *const DG_NOTE[4] = {".xx", ".x.", ".x.", "xx."};

/* sin(ms / div) of the mockup (radians), Q8 (one period: 2 pi div ms; no 64-bit division) */
static int32_t dh_sin(uint32_t ms, uint32_t div)
{
    uint32_t per = div * 6283u / 1000u;
    return esper_sin((int32_t)((ms % per) * 360u / per));
}
static int32_t dh_cos(uint32_t ms, uint32_t div)
{
    uint32_t per = div * 6283u / 1000u;
    return esper_cos((int32_t)((ms % per) * 360u / per));
}
static int32_t dh_sgn1(int32_t q) { return q > 128 ? 1 : q < -128 ? -1 : 0; }   /* round(sin) */
static uint32_t dh_blink(uint32_t now) { return now % 4300u < 140u ? 0u : 1u; }

static void dh_candle(int32_t x, int32_t y, uint32_t now, int big)
{
    uint32_t f = (now / 110u + (uint32_t)x * 7u) % 3u;
    dh_vl(x, y - 2, y, DH_L2);
    dh_px(x, y - 3, DH_L4);
    dh_px(x + (f == 2u), y - 4, DH_A);
    if (f == 0u || big)
        dh_px(x, y - 5, big ? DH_HT : DH_A);
    if (big)
        dh_px(x, y - 6, DH_A);
}
static void dh_skull(int32_t x, int32_t y, uint32_t c, uint32_t ey)
{
    static const char *const R[5] = {"xxxxx", "x.x.x", "xxxxx", ".xxx.", ".x.x."};
    int32_t i, j;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++)
            if (R[j][i] == 'x')
                dh_px(x + i, y + j, c);
            else if (j == 1)
                dh_px(x + i, y + j, ey);
    dh_px(x, y - 1, c), dh_px(x - 1, y - 2, c), dh_px(x + 4, y - 1, c), dh_px(x + 5, y - 2, c);   /* (horns) */
}
static void dh_chain(int32_t x, int32_t y0, int32_t y1)   /* (straight down) */
{
    int32_t i;
    for (i = 0; i <= y1 - y0; i++)
        if (i % 3 != 2)
            dh_px(x, y0 + i, i % 3 ? DH_L2 : DH_L4);
}
static void dh_star82(int32_t cx, int32_t cy, int32_t r, uint32_t c)   /* the {8/2} star of the HOME ring (centre Q8) */
{
    int32_t i, px[8], py[8];
    for (i = 0; i < 8; i++) {
        int32_t a = i * 45 + 22;
        px[i] = dh_rnd(cx + r * esper_cos(a)), py[i] = dh_rnd(cy + r * esper_sin(a));
    }
    for (i = 0; i < 8; i++)
        dh_line(px[i], py[i], px[(i + 2) % 8], py[(i + 2) % 8], c);
}

/* ------------------------------------------------------------- the girl --- */
enum { DF_H, DF_N, DF_HIP, DF_KL, DF_KR, DF_FL, DF_FR, DF_EL, DF_HL, DF_ER, DF_HR, DF_N_ };
typedef struct { int16_t p[DF_N_][2]; uint8_t eye, legs; } dh_fig_t;
static void dh_fset(dh_fig_t *f, uint32_t k, int32_t x, int32_t y) { f->p[k][0] = (int16_t)x, f->p[k][1] = (int16_t)y; }
static void dh_fl(const dh_fig_t *f, uint32_t a, uint32_t b)
{
    dh_line(f->p[a][0], f->p[a][1], f->p[b][0], f->p[b][1], DH_WH);
}
/* her head: a block, side bangs, the eye (1 open, 0 shut, 2 glowing) */
static void dh_head(int32_t x, int32_t y, int32_t d, uint32_t eye, uint32_t c)
{
    static const char *const R[5] = {" xxx ", "xxxxx", "xxxxx", "xxxxx", " xxx "};
    int32_t i, j;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++)
            if (R[j][i] == 'x')
                dh_px(x - 2 + i, y - 2 + j, c);
    dh_px(x - 3 * d, y - 1, c), dh_px(x - 3 * d, y, c), dh_px(x - 4 * d, y + 1, c), dh_px(x - 4 * d, y + 2, c);
    if (eye == 1u)
        dh_px(x + d, y, DH_K);
    else if (eye == 2u)
        dh_px(x + d, y, DH_A);
    else
        dh_px(x, y + 1, DH_K), dh_px(x + d, y + 1, DH_K);
}
static void dh_girl(const dh_fig_t *f, int32_t d)
{
    int32_t j, hx = f->p[DF_HIP][0], hy = f->p[DF_HIP][1], nx = f->p[DF_N][0], ny = f->p[DF_N][1];
    dh_fl(f, DF_N, DF_HIP);
    for (j = 0; j < 3 && f->legs; j++)           /* the skirt (not under the blanket: it showed through the bed) */
        dh_line(hx - j - 1, hy + j, hx + j + 1, hy + j, DH_WH);
    if (f->legs) {
        static const uint8_t K[2] = {DF_KL, DF_KR}, FT[2] = {DF_FL, DF_FR};
        for (j = 0; j < 2; j++) {
            int32_t x = f->p[FT[j]][0], y = f->p[FT[j]][1];
            dh_line(hx, hy + 2, f->p[K[j]][0], f->p[K[j]][1], DH_WH);
            dh_fl(f, K[j], FT[j]);
            dh_px(x, y, DH_WH), dh_px(x + 1, y, DH_WH), dh_px(x, y - 1, DH_WH), dh_px(x + 1, y - 1, DH_WH);
        }
    }
    dh_fl(f, DF_N, DF_EL), dh_fl(f, DF_EL, DF_HL);
    dh_line(nx, ny + 1, f->p[DF_ER][0], f->p[DF_ER][1], DH_WH), dh_fl(f, DF_ER, DF_HR);
    dh_head(f->p[DF_H][0], f->p[DF_H][1], d, f->eye, DH_WH);
    dh_px(nx - 1, ny, DH_L4), dh_px(nx, ny, DH_L4), dh_px(nx + 1, ny, DH_L4);   /* (her collar) */
}
static void dh_stand(dh_fig_t *f, int32_t x, int walk, uint32_t now)
{
    static const int8_t S[DF_N_][2] = {{0, 21}, {0, 24}, {0, 33}, {-1, 39}, {1, 39}, {-2, 44}, {1, 44},
                                      {-2, 28}, {-2, 32}, {2, 28}, {2, 32}};
    int32_t k, s = walk ? (int32_t)(now / 150u % 2u) : -1;
    for (k = 0; k < DF_N_; k++)
        dh_fset(f, (uint32_t)k, x + S[k][0], S[k][1]);
    f->eye = (uint8_t)dh_blink(now), f->legs = 1;
    if (s == 0) {
        dh_fset(f, DF_FL, x - 3, 44), dh_fset(f, DF_FR, x + 2, 44), dh_fset(f, DF_KL, x - 2, 39), dh_fset(f, DF_KR, x + 2, 39);
        dh_fset(f, DF_HL, x - 3, 31), dh_fset(f, DF_HR, x + 3, 32);
    } else if (s == 1) {
        dh_fset(f, DF_FL, x - 1, 44), dh_fset(f, DF_FR, x, 44), dh_fset(f, DF_H, x, 22), dh_fset(f, DF_N, x, 25);
    }
}
static void dh_sit(dh_fig_t *f, int32_t x, int32_t d, int32_t S)
{
    dh_fset(f, DF_H, x, S - 15), dh_fset(f, DF_N, x, S - 12), dh_fset(f, DF_HIP, x, S - 3);
    dh_fset(f, DF_KL, x + 4 * d, S - 1), dh_fset(f, DF_KR, x + 5 * d, S - 1), dh_fset(f, DF_FL, x + 4 * d, 44);
    dh_fset(f, DF_FR, x + 5 * d, 44), dh_fset(f, DF_EL, x + 2 * d, S - 8), dh_fset(f, DF_HL, x + 4 * d, S - 5);
    dh_fset(f, DF_ER, x + 3 * d, S - 7), dh_fset(f, DF_HR, x + 5 * d, S - 5);
    f->eye = 1, f->legs = 1;
}
/* kneeling, s (Q8) from upright (0) to bowed low (256) */
static void dh_kneel(dh_fig_t *f, int32_t x, int32_t d, int32_t s)
{
    static const int8_t UP[DF_N_][2] = {{4, -12}, {3, -9}, {0, 0}, {5, 5}, {4, 5}, {-2, 6}, {-3, 6}, {6, -4}, {7, -8},
                                       {5, -3}, {7, -7}};
    static const int8_t DN[DF_N_][2] = {{11, 2}, {8, 1}, {0, 1}, {5, 5}, {4, 5}, {-2, 6}, {-3, 6}, {12, 4}, {16, 5},
                                       {11, 5}, {16, 6}};
    int32_t k;
    for (k = 0; k < DF_N_; k++) {
        int32_t ox = UP[k][0] * 256 + (DN[k][0] - UP[k][0]) * s, oy = UP[k][1] * 256 + (DN[k][1] - UP[k][1]) * s;
        dh_fset(f, (uint32_t)k, dh_rnd(x * 256 + d * ox), dh_rnd(38 * 256 + oy));
    }
    f->eye = 1, f->legs = 1;
}

/* ------------------------------------------------------------- particles --- */
static void dh_emit(int32_t x, int32_t y, int32_t vx, int32_t vy, uint32_t l, uint32_t k, uint32_t c)
{
    uint32_t i;
    for (i = 0; i < DH_NP && dh.p[i].l; i++)
        ;
    if (i < DH_NP) {
        dh_part_t *p = &dh.p[i];
        p->x = (int16_t)(x * 256), p->y = (int16_t)(y * 256), p->vx = (int16_t)vx, p->vy = (int16_t)vy;
        p->l = (uint8_t)l, p->k = (uint8_t)k, p->c = (uint8_t)c;
    }
}
static void dh_parts_step(void)
{
    uint32_t i;
    for (i = 0; i < DH_NP; i++)
        if (dh.p[i].l)
            dh.p[i].x = (int16_t)(dh.p[i].x + dh.p[i].vx), dh.p[i].y = (int16_t)(dh.p[i].y + dh.p[i].vy), dh.p[i].l--;
}
static void dh_parts_draw(void)
{
    uint32_t i;
    for (i = 0; i < DH_NP; i++) {
        const dh_part_t *p = &dh.p[i];
        if (!p->l)
            continue;
        int32_t x = dh_rnd(p->x), y = dh_rnd(p->y);
        if (p->k == 1u)
            dh_glyph(DG_Z, 4, x, y, p->c, DH_K);
        else if (p->k == 2u)
            dh_glyph(DG_NOTE, 4, x, y, p->c, DH_K);
        else if (p->k == 3u)
            dh_px(x, y - 1, p->c), dh_px(x - 1, y, p->c), dh_px(x + 1, y, p->c), dh_px(x, y + 1, p->c);
        else
            dh_px(x, y, p->c);
    }
}
static int dh_every(uint32_t ms, uint32_t t)
{
    int32_t n = (int32_t)(t / ms);
    if (n == dh.ez)
        return 0;
    dh.ez = n;
    return 1;
}
static int dh_inrare(uint32_t t) { return dh.rare && t > dh.rare_t && t < dh.rare_t + 1600u; }

/* ------------------------------------------------------------- the rooms --- */
static void dh_sky(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t now, int ev)   /* ev 1 a face, 2 a bat */
{
    static const int8_t BL[4][3] = {{1, 3, 4}, {4, 3, 7}, {7, 2, 5}, {9, 4, 9}};
    int32_t bot = y + h - 1, i, xx, yy, tx, ty;
    dh_box(x, y, x + w, y + h, DH_L4);
    dh_hl(x - 1, x + w + 1, y + h + 1, DH_L3);
    dh_px(x + 3, y + 2, DH_L5), dh_px(x + 2, y + 3, DH_L5), dh_px(x + 2, y + 4, DH_L5), dh_px(x + 3, y + 5, DH_L5);
    for (i = 0; i < 4; i++) {                    /* the night city, windows lit and going out */
        int32_t X = x + BL[i][0], bw = BL[i][1], T = bot - BL[i][2] + 1;
        dh_vl(X, T, bot, DH_L2), dh_vl(X + bw, T, bot, DH_L2), dh_hl(X, X + bw, T, DH_L2);
        for (yy = T + 2; yy < bot; yy += 2)
            for (xx = X + 1; xx < X + bw; xx++) {
                uint32_t k = (uint32_t)(xx * 73 + yy * 151) % 17u;
                if (k < 2u)
                    dh_px(xx, yy, (now / 3000u + k + (uint32_t)xx) % 5u ? DH_A : DH_L1);
            }
    }
    tx = x + BL[3][0] + 2, ty = bot - BL[3][2] + 1;
    dh_vl(tx, ty - 2, ty - 1, DH_L3);
    if (now / 700u % 2u)
        dh_px(tx, ty - 3, DH_B);                 /* (the skyscraper's beacon) */
    dh_vl(x + (w >> 1), y + 1, y + h - 1, DH_L3);
    if (ev == 1 && now / 90u % 3u != 2u)
        dh_glyph(DG_FACE, 5, x + (w >> 1) - 2, y + 4, DH_L5, DH_K);
    if (ev == 2) {
        int32_t bx = x + 2 + (int32_t)(now / 70u % (uint32_t)(w - 3));
        dh_px(bx, y + 5, DH_L5), dh_px(bx - 1, y + 4, DH_L5), dh_px(bx + 1, y + 4, DH_L5);
    }
}
static void dh_blanket(int32_t bt)
{
    dh_fill(32, bt, 47, 39, DH_K);
    dh_hl(32, 47, bt, DH_L5), dh_vl(32, bt, 39, DH_L4), dh_hl(32, 47, 39, DH_L3), dh_line(36, bt + 2, 41, bt + 3, DH_L2);
}
static void dh_mag(int32_t x, int32_t y, uint32_t t)
{
    uint32_t pf = t % 3000u;
    dh_fill(x, y, x + 4, y + 5, DH_K);
    dh_box(x, y, x + 4, y + 5, DH_L5);
    dh_vl(x + 2, y + 1, y + 4, DH_L3);
    if (pf < 240u)
        dh_vl(x + 2 - (int32_t)((pf + 40u) / 80u), y, y + 5, DH_HT);   /* (a page turned) */
}
/* the bedroom: a canopy bed, the night window, a doll shelf, a toy chest, a candle on the nightstand */
static void dh_bed(uint32_t now, int a, uint32_t t)
{
    int ev = a >= 0 && dh_inrare(t);
    int32_t x, y;
    dh_sky(13, 7, 14, 14, now, ev && a == 0 ? 1 : ev && a == 1 ? 2 : 0);
    dh_hl(1, 11, 22, DH_L4), dh_px(2, 23, DH_L3), dh_px(10, 23, DH_L3);
    dh_glyph(DG_DOLL, 6, 2, 16, DH_L5, ev && a == 2 ? DH_A : DH_K);
    dh_glyph(DG_BUNNY, 6, 7, 16, DH_L4, DH_K);
    dh_box(2, 38, 11, 44, DH_L3), dh_hl(2, 11, 40, DH_L3), dh_px(6, 41, DH_L4);
    dh_box(21, 37, 27, 44, DH_L3), dh_hl(21, 27, 40, DH_L2), dh_px(24, 42, DH_L4);
    dh_candle(24, 36, now, 0);
    dh_vl(31, 15, 44, DH_L4), dh_vl(53, 15, 44, DH_L4), dh_hl(31, 53, 15, DH_L4);
    for (x = 32; x <= 52; x++)
        dh_px(x, 16 + ((x >> 1) % 2), DH_L2);
    for (y = 17; y <= 33; y += 2)
        dh_px(32, y, DH_L2), dh_px(52, y, DH_L2);
    dh_hl(31, 53, 35, DH_L4), dh_hl(32, 52, 40, DH_L3), dh_box(46, 32, 52, 34, DH_L5);
}
static void dh_bed_act(uint32_t now, uint32_t t)
{
    dh_fig_t f;
    switch (dh.act) {
    case 0:                                      /* asleep */
        dh_head(49, 30, -1, 0, DH_WH);
        dh_blanket(33 + (int32_t)(t / 1600u % 2u));
        dh_parts_draw();
        break;
    case 1:                                      /* reading in bed */
        dh_fset(&f, DF_H, 48, 27), dh_fset(&f, DF_N, 47, 30), dh_fset(&f, DF_HIP, 46, 36), dh_fset(&f, DF_EL, 44, 33);
        dh_fset(&f, DF_HL, 42, 31), dh_fset(&f, DF_ER, 45, 34), dh_fset(&f, DF_HR, 42, 32);
        f.eye = (uint8_t)(dh_inrare(t) ? 0u : dh_blink(now)), f.legs = 0;
        dh_girl(&f, -1);
        dh_mag(37, 27, t);
        dh_blanket(35);
        break;
    case 3: {                                    /* a joint: a drag, held, a slow cloud out; then just chilling */
        uint32_t c = t % 6000u;
        int32_t tx, ty;
        dh_sit(&f, 35, -1, 36);
        f.eye = (uint8_t)dh_blink(now);
        if (c < 900u) {                          /* the drag: at her lips */
            dh_fset(&f, DF_ER, 34, 27), dh_fset(&f, DF_HR, 33, 23), f.eye = 0;
        } else if (c < 1500u) {                  /* held */
            dh_fset(&f, DF_H, 36, 20), f.eye = 0;
        } else if (c < 3000u) {
            dh_fset(&f, DF_H, 36, 20), f.eye = 1;
        }
        dh_girl(&f, -1);
        tx = f.p[DF_HR][0] - 2, ty = f.p[DF_HR][1] - 1;   /* the joint, in her hand */
        dh_line(f.p[DF_HR][0] - 1, f.p[DF_HR][1], tx, ty, DH_HT);
        dh_px(tx - 1, ty, c < 900u ? DH_A : now / 300u % 2u ? DH_A : DH_L4);   /* (its tip: flaring on the drag) */
        if (dh_inrare(t) && c >= 1500u && c < 3000u)   /* (rare: the smoke curls into a face) */
            dh_glyph(DG_FACE, 5, 28, 15 - (int32_t)((c - 1500u) * 10u / 1500u), DH_HT, DH_K);
        dh_parts_draw();
        break;
    }
    default:                                     /* on the edge of the bed with her dolls */
        dh_sit(&f, 35, -1, 36);
        f.eye = (uint8_t)(dh_inrare(t) ? 0u : dh_blink(now));
        if (dh_inrare(t))
            f.p[DF_H][0] = (int16_t)(f.p[DF_H][0] + (int32_t)(now / 60u % 2u));   /* (startled: a shiver) */
        dh_girl(&f, -1);
        break;
    }
}
static int32_t dh_sweep_x(uint32_t t) { return 25 + dh_rnd(10 * dh_sin(t, 1800u)); }
/* the cellar: chains, the horned skull on its shelf, a standing coffin, the ash circle and its candles */
static void dh_cellar(uint32_t now, int a, uint32_t t)
{
    int fl = a == 0 && (t % 5000u < 3200u || dh_inrare(t)), cof = a == 2 && dh_inrare(t);
    static const int8_t C[6][2] = {{47, 14}, {52, 14}, {54, 21}, {53, 44}, {46, 44}, {45, 21}};
    int32_t i;
    dh_chain(5, 0, 20), dh_ring(5 * 256, 22 * 256, 384, DH_L3, 10);
    dh_chain(38, 0, 10), dh_ring(38 * 256, 12 * 256, 384, DH_L3, 10);
    dh_hl(13, 35, 16, DH_L4), dh_px(14, 17, DH_L3), dh_px(34, 17, DH_L3);
    dh_skull(22, 10, DH_L5, a == 2 && dh.s > 154 ? DH_A : DH_K);
    dh_candle(16, 15, now, fl), dh_candle(32, 15, now, fl);
    for (i = 0; i < 6; i++)
        dh_line(C[i][0], C[i][1], C[(i + 1) % 6][0], C[(i + 1) % 6][1], DH_L4);
    dh_line(47, 16, 52, 16, DH_L2), dh_px(49, 28, DH_L3), dh_px(50, 28, DH_L3);
    if (cof) {                                   /* (the coffin opens a crack, and something looks out) */
        dh_line(53, 22, 52, 43, DH_K), dh_line(52, 22, 51, 43, DH_L2);
        if (now / 300u % 3u)
            dh_px(51, 25, DH_A), dh_px(51, 27, DH_A);
    }
    for (i = 0; i < 360; i += 20)
        dh_px(dh_rnd(25 * 256 + 13 * esper_cos(i)), dh_rnd(43 * 256 + 2 * esper_sin(i)), fl ? DH_A : DH_L3);
    dh_candle(11, 44, now, fl), dh_candle(39, 44, now, fl);
}
static void dh_cellar_act(uint32_t now, uint32_t t)
{
    dh_fig_t f;
    int32_t x, d;
    switch (dh.act) {
    case 0: {                                    /* a seance: the ghost rises from the circle */
        int lk = dh_inrare(t);
        uint32_t c = t % 5000u;
        dh_kneel(&f, 7, 1, 0);
        f.eye = (uint8_t)lk;
        if (lk)
            f.p[DF_H][0] = (int16_t)(f.p[DF_H][0] + (int32_t)(now / 60u % 2u));
        dh_girl(&f, 1);
        if (lk) {                                /* (rare: it turns and drifts to her) */
            uint32_t k = t - dh.rare_t < 900u ? t - dh.rare_t : 900u;
            dh_glyph(DG_GHOST, 7, 21 - (int32_t)((7u * k + 450u) / 900u), 17, DH_HT, DH_A);
        } else if (c < 3200u) {
            dh_glyph(DG_GHOST, 7, 21 + dh_sgn1(dh_sin(now, 300u)), 34 - (int32_t)((c * 20u + 1600u) / 3200u),
                     c > 2560u ? DH_L3 : DH_HT, DH_K);
        }
        break;
    }
    case 1:                                      /* sweeping the ash circle */
        x = dh_sweep_x(t), d = dh_cos(t, 1800u) >= 0 ? 1 : -1;
        dh_stand(&f, x, 1, now);
        dh_fset(&f, DF_EL, x + d, 28), dh_fset(&f, DF_HL, x + 3 * d, 30), dh_fset(&f, DF_ER, x + 2 * d, 29);
        dh_fset(&f, DF_HR, x + 4 * d, 33);
        dh_girl(&f, d);
        dh_line(x + 2 * d, 28, x + 7 * d, 43, DH_L4), dh_line(x + 5 * d, 44, x + 9 * d, 44, DH_L3);
        dh_px(x + 6 * d, 43, DH_L3), dh_px(x + 8 * d, 43, DH_L3);
        dh_parts_draw();
        break;
    case 3: {                                    /* lounging in the open coffin, arms crossed (rare: one eye, glowing) */
        static const int8_t C[6][2] = {{47, 14}, {52, 14}, {54, 21}, {53, 44}, {46, 44}, {45, 21}};
        int32_t i;
        dh_fill(47, 15, 52, 21, DH_K), dh_fill(46, 22, 53, 43, DH_K);
        dh_stand(&f, 50, 0, now);
        dh_fset(&f, DF_EL, 48, 28), dh_fset(&f, DF_HL, 52, 27), dh_fset(&f, DF_ER, 52, 29), dh_fset(&f, DF_HR, 48, 28);
        f.eye = dh_inrare(t) ? 2 : 0;
        dh_girl(&f, -1);
        for (i = 0; i < 6; i++)
            dh_line(C[i][0], C[i][1], C[(i + 1) % 6][0], C[(i + 1) % 6][1], DH_L4);
        dh_line(45, 15, 41, 17, DH_L3), dh_line(45, 44, 41, 44, DH_L3), dh_vl(41, 17, 44, DH_L3);   /* (the lid, swung) */
        dh_parts_draw();
        break;
    }
    default:                                     /* bowing to the skull */
        dh_kneel(&f, 10, 1, dh.s);
        f.eye = dh.s > 77 ? 0 : 1;
        dh_girl(&f, 1);
        break;
    }
}
static const char *const DG_DUCK[5] = {"..xx.", "..xex", "xxxx.", "xxxx.", ".xx.."};
static const char *const DG_BEAR[5] = {"x.x", "xxx", "exe", "xxx", "xxx"};
static uint32_t dh_eye(uint32_t now, uint32_t t) { return dh_inrare(t) ? 0u : dh_blink(now); }

static void dh_keys(void)                        /* the tiny SMK-37 on its stand */
{
    int32_t x;
    dh_fill(11, 29, 35, 30, DH_K);
    dh_box(10, 28, 36, 31, DH_L4);
    for (x = 14; x <= 35; x++)
        dh_px(x, 30, x % 2 ? DH_L5 : DH_L2);
    dh_px(12, 29, DH_A), dh_dotl(16, 34, 29, DH_L3, 3);
}
/* the music room: the night window, the {8/2} star, a tiny SMK-37 on its stand, the amp with a doll on it, a flying-V */
static void dh_music(uint32_t now, int a, uint32_t t)
{
    int32_t beat = a >= 0 && (t / (a == 1 ? 160u : 300u)) % 2u, nod = a == 0 && dh_inrare(t) ? (int32_t)(now / 300u % 2u) : 0;
    dh_sky(22, 5, 14, 13, now, 0);
    dh_box(3, 6, 11, 17, DH_L3), dh_star82(7 * 256, 11 * 256 + 128, 3, DH_L4);
    dh_keys();
    dh_line(13, 32, 31, 44, DH_L3), dh_line(31, 32, 13, 44, DH_L3);
    dh_box(38, 30, 45, 44, DH_L4), dh_ring(41 * 256 + 128, 37 * 256, beat ? 768 : 614, DH_L3, 20), dh_px(41, 37, DH_L4);
    dh_line(36, 31, 38, 41, DH_L2);
    dh_glyph(DG_DOLL, 6, 40, 24 + nod, DH_L5, nod ? DH_A : DH_K);   /* (rare: the doll nods along) */
    dh_vl(51, 16, 31, DH_L4), dh_px(50, 15, DH_L5), dh_px(52, 15, DH_L5), dh_px(51, 14, DH_L5);
    dh_line(51, 32, 47, 42, DH_L4), dh_line(51, 32, 54, 42, DH_L4), dh_line(49, 35, 51, 40, DH_L3), dh_line(53, 35, 51, 40, DH_L3);
    dh_px(47, 43, DH_L3), dh_px(54, 43, DH_L3), dh_hl(46, 55, 44, DH_L3);
}
static void dh_music_act(uint32_t now, uint32_t t)
{
    static const int8_t HUG[DF_N_][2] = {{3, -11}, {2, -8}, {0, 0}, {5, -4}, {4, -3}, {6, 2}, {5, 3}, {3, -5}, {5, -4},
                                         {2, -4}, {5, -3}};
    dh_fig_t f;
    int32_t k, i;
    switch (dh.act) {
    case 0: {                                    /* playing the SMK-37 */
        int32_t lx, rx;
        k = (int32_t)(t / 300u), lx = 18 + k % 3, rx = 25 + (k * 7) % 4;   /* (behind it, centred: her hands on it) */
        dh_stand(&f, 23, 0, now);
        dh_fset(&f, DF_EL, 20, 27), dh_fset(&f, DF_HL, lx, 29), dh_fset(&f, DF_ER, 26, 27), dh_fset(&f, DF_HR, rx, 29);
        dh_fset(&f, DF_H, 23, 21 + k % 2), f.eye = 1;
        dh_girl(&f, 1);
        dh_keys();
        dh_px(lx, 29, DH_WH), dh_px(rx, 29, DH_WH), dh_px(lx, 30, DH_A), dh_px(rx, 30, DH_A);
        break;
    }
    case 1:                                      /* headbanging */
        k = (int32_t)(t / 160u);
        dh_stand(&f, 23, 0, now);
        dh_fset(&f, DF_H, 23 + k % 2, 20 + (k % 2) * 3);
        dh_fset(&f, DF_EL, 20, 27), dh_fset(&f, DF_HL, 19, 29), dh_fset(&f, DF_ER, 26, 27), dh_fset(&f, DF_HR, 27, 29);
        f.eye = 0;
        dh_girl(&f, 1);
        dh_keys();
        dh_px(19, 29, DH_WH), dh_px(27, 29, DH_WH);
        if (k % 2)
            dh_px(18, 22, DH_WH);
        if (dh_inrare(t))                        /* (rare: the amp sparks) */
            for (i = 0; i < 5; i++)
                dh_px(37 + sc_r(10), 27 + sc_r(12), DH_A);
        break;
    default:                                     /* hugging her knees by the amp */
        for (k = 0; k < DF_N_; k++)
            dh_fset(&f, (uint32_t)k, 30 + HUG[k][0], 41 + HUG[k][1]);
        f.eye = (uint8_t)dh_blink(now), f.legs = 1;
        if (now / 1400u % 2u)
            f.p[DF_H][1]++;
        dh_girl(&f, 1);
        break;
    }
    dh_parts_draw();
}

static void dh_tub(void)
{
    static const int8_t FX[2] = {30, 50};
    int32_t i;
    dh_fill(28, 34, 52, 40, DH_K);
    dh_line(27, 33, 29, 40, DH_L4), dh_line(53, 33, 51, 40, DH_L4), dh_hl(29, 51, 41, DH_L4);
    for (i = 0; i < 2; i++)
        dh_px(FX[i], 42, DH_L3), dh_px(FX[i] - 1, 43, DH_L3), dh_px(FX[i] + 1, 43, DH_L3);   /* (claw feet) */
    dh_hl(27, 53, 33, DH_L5);
}
/* the bathroom: tiles, the loo and its roll, the mirror over the sink, a clawfoot tub */
static void dh_bath(uint32_t now, int a, uint32_t t)
{
    int32_t x, y;
    for (y = 23; y <= 31; y += 4)
        for (x = 28; x <= 53; x += 4)
            dh_px(x, y, DH_L1);
    dh_box(2, 24, 6, 31, DH_L4), dh_px(5, 26, DH_L5), dh_vl(4, 32, 35, DH_L3), dh_hl(3, 11, 36, DH_L5);
    dh_line(4, 37, 6, 41, DH_L4), dh_line(11, 37, 9, 41, DH_L4), dh_hl(6, 9, 41, DH_L4), dh_vl(6, 42, 44, DH_L3), dh_vl(9, 42, 44, DH_L3);
    dh_ring(9 * 256 + 128, 27 * 256, 384, DH_L3, 10);
    dh_hl(15, 19, 8, DH_L4), dh_px(14, 9, DH_L4), dh_px(20, 9, DH_L4), dh_vl(13, 10, 21, DH_L4), dh_vl(21, 10, 21, DH_L4);
    dh_hl(13, 21, 21, DH_L4);
    if (a == 1 && dh_inrare(t) && now / 90u % 3u)
        dh_glyph(DG_FACE, 5, 15, 12, DH_L5, DH_K);   /* (rare: a face in the mirror) */
    dh_hl(12, 22, 29, DH_L4), dh_hl(14, 20, 31, DH_L3), dh_px(13, 30, DH_L3), dh_px(21, 30, DH_L3), dh_vl(17, 26, 28, DH_L4);
    dh_px(18, 26, DH_L4), dh_vl(16, 32, 44, DH_L3), dh_vl(18, 32, 44, DH_L3);
    dh_vl(52, 29, 32, DH_L4), dh_px(51, 29, DH_L4);
    if (a != 0)
        dh_tub();
}
static void dh_bath_act(uint32_t now, uint32_t t)
{
    dh_fig_t f;
    switch (dh.act) {
    case 0:                                      /* a bubble bath, the duck bobbing */
        dh_head(37, 30, 1, t % 6000u < 3000u ? 0u : 1u, DH_WH);
        dh_px(42, 32, DH_WH), dh_px(43, 32, DH_WH);
        dh_glyph(DG_DUCK, 5, 45, 29 + dh_sgn1(dh_sin(now, 500u)), DH_L5, dh_inrare(t) ? DH_A : DH_K);
        dh_tub();
        break;
    case 1:                                      /* reading on the loo, feet swinging */
        dh_sit(&f, 6, 1, 37);
        dh_fset(&f, DF_HL, 11, 30), dh_fset(&f, DF_HR, 12, 31), dh_fset(&f, DF_EL, 9, 29), dh_fset(&f, DF_ER, 9, 30);
        dh_fset(&f, DF_FL, 9 + (int32_t)(t / 700u % 2u), 44), f.eye = (uint8_t)dh_eye(now, t);
        dh_girl(&f, 1);
        dh_mag(11, 25, t);
        break;
    default: {                                   /* brushing her hair at the mirror (rare: her reflection doesn't blink) */
        int32_t b = (int32_t)(t / 220u % 3u), odd = dh_inrare(t);
        dh_stand(&f, 25, 0, now);
        dh_fset(&f, DF_ER, 27, 22), dh_fset(&f, DF_HR, 28, 18 + b * 2), dh_fset(&f, DF_EL, 23, 28), dh_fset(&f, DF_HL, 22, 30);
        dh_girl(&f, -1);
        dh_px(29, 18 + b * 2, DH_L5);
        dh_head(17, 15 + odd, 1, odd ? 2u : f.eye, DH_L5), dh_vl(17, 18, 20, DH_L5);
        break;
    }
    }
    dh_parts_draw();
}

static void dh_arm(void) { dh_fill(32, 33, 35, 40, DH_K), dh_box(32, 33, 35, 40, DH_L4); }   /* the wingback's arm */
/* the parlour: the night window, a bookcase (a doll on top, a bear inside), the haunted TV, the wingback, a gramophone */
static void dh_parlour(uint32_t now, int a, uint32_t t)
{
    static const int8_t BK[3][7] = {{13, 3, 4, 6, 8, 9, 0}, {21, 3, 5, 6, 7, 0, 0}, {37, 3, 4, 5, 7, 8, 9}};
    int32_t i, j, x, y;
    dh_sky(30, 5, 14, 13, now, 0);
    dh_box(2, 12, 10, 44, DH_L4), dh_hl(2, 10, 20, DH_L4), dh_hl(2, 10, 28, DH_L4), dh_hl(2, 10, 36, DH_L4);
    for (i = 0; i < 3; i++)
        for (j = 1; j < 7 && BK[i][j]; j++)
            x = BK[i][j], dh_vl(x, BK[i][0] + (x * 5) % 3, BK[i][0] + 6, x % 2 ? DH_L3 : DH_L2);
    dh_glyph(DG_BEAR, 5, 4, 31, DH_L4, DH_K), dh_glyph(DG_DOLL, 6, 4, 6, DH_L5, DH_K);
    dh_box(12, 27, 24, 44, DH_L4), dh_vl(11, 29, 42, DH_L2), dh_box(14, 29, 21, 37, DH_L3), dh_px(23, 31, DH_L5);
    dh_px(23, 34, DH_L4), dh_dotl(14, 21, 40, DH_L2, 2), dh_dotl(15, 21, 42, DH_L2, 2);
    dh_line(18, 27, 15, 21, DH_L3), dh_line(18, 27, 21, 21, DH_L3);
    if (a == 0 || a == 2) {                      /* the static */
        for (x = 15; x <= 20; x++)
            for (y = 30; y <= 36; y++) {
                int32_t r = sc_r(100);
                dh_px(x, y, r < 22 ? DH_L5 : r < 50 ? DH_L3 : DH_L1);
            }
        if (a == 0 && dh_inrare(t) && now / 80u % 3u)
            dh_glyph(DG_FACE, 5, 16, 31, DH_L5, DH_K);   /* (rare: a face in the static) */
    } else if (a == 3) {                         /* the aerobics video */
        int32_t k = (int32_t)(t / 320u % 2u);
        dh_fill(15, 30, 20, 36, DH_L1);
        if (dh_inrare(t)) {
            dh_glyph(DG_FACE, 5, 16, 31, DH_L5, DH_K);   /* (rare: it stops, and looks out at her) */
        } else {
            dh_px(17, 31, DH_B), dh_vl(17, 32, 34, DH_B);
            if (k)
                dh_px(16, 32, DH_B), dh_px(15, 31, DH_B), dh_px(18, 32, DH_B), dh_px(19, 31, DH_B),
                dh_px(16, 35, DH_B), dh_px(15, 36, DH_B), dh_px(18, 35, DH_B), dh_px(19, 36, DH_B);
            else
                dh_px(16, 33, DH_B), dh_px(18, 33, DH_B), dh_px(17, 35, DH_B), dh_px(17, 36, DH_B);
        }
    } else {
        dh_px(20, 30, DH_L3);
    }
    dh_vl(43, 25, 41, DH_L4), dh_vl(44, 26, 41, DH_L2), dh_px(42, 25, DH_L4), dh_hl(33, 43, 37, DH_L4), dh_hl(33, 43, 41, DH_L3);
    dh_vl(34, 42, 44, DH_L3), dh_vl(42, 42, 44, DH_L3);
    dh_hl(46, 54, 36, DH_L4), dh_vl(50, 37, 43, DH_L3), dh_hl(48, 52, 44, DH_L3), dh_box(47, 33, 53, 35, DH_L3), dh_hl(48, 52, 32, DH_L4);
    if (a == 1)
        dh_px(48 + (int32_t)(now / 100u % 5u), 32, DH_A);   /* (the record turning) */
    dh_line(50, 31, 47, 24, DH_L4), dh_line(51, 31, 55, 24, DH_L4), dh_hl(47, 55, 24, DH_L3);
}
static void dh_parlour_act(uint32_t now, uint32_t t)
{
    dh_fig_t f;
    int32_t k, d, i;
    switch (dh.act) {
    case 0:                                      /* watching the static */
        dh_sit(&f, 38, -1, 37);
        f.eye = (uint8_t)dh_eye(now, t);
        if (dh_inrare(t))
            f.p[DF_H][0] = (int16_t)(f.p[DF_H][0] + (int32_t)(now / 60u % 2u));
        dh_girl(&f, -1);
        if (!dh_inrare(t) && sc_r(10) < 3)
            dh_px(36, 22, DH_B);                 /* (the TV's glow on her) */
        dh_arm();
        break;
    case 1:                                      /* dancing to the records */
        k = (int32_t)(t / 450u), d = k % 4 < 2 ? 1 : -1;
        dh_stand(&f, 28, 0, now);
        if (k % 2) {
            dh_fset(&f, DF_EL, 25, 23), dh_fset(&f, DF_HL, 25, 18), dh_fset(&f, DF_ER, 31, 23), dh_fset(&f, DF_HR, 31, 18);
        } else {
            dh_fset(&f, DF_EL, 25, 27), dh_fset(&f, DF_HL, 23, 25), dh_fset(&f, DF_ER, 31, 27), dh_fset(&f, DF_HR, 33, 25);
            for (i = 0; i < DF_N_; i++)
                f.p[i][1]--;
        }
        f.eye = 1;
        dh_girl(&f, d);
        break;
    case 3:                                      /* jumping jacks */
        dh_stand(&f, 28, 0, now);
        f.eye = 1;
        if (t / 320u % 2u) {
            dh_fset(&f, DF_H, 28, 20), dh_fset(&f, DF_N, 28, 23), dh_fset(&f, DF_HIP, 28, 32);
            dh_fset(&f, DF_KL, 25, 38), dh_fset(&f, DF_KR, 31, 38), dh_fset(&f, DF_FL, 24, 44), dh_fset(&f, DF_FR, 31, 44);
            dh_fset(&f, DF_EL, 25, 20), dh_fset(&f, DF_HL, 24, 16), dh_fset(&f, DF_ER, 31, 20), dh_fset(&f, DF_HR, 32, 16);
        } else {
            dh_fset(&f, DF_HL, 26, 32), dh_fset(&f, DF_HR, 30, 32), dh_fset(&f, DF_EL, 26, 28), dh_fset(&f, DF_ER, 30, 28);
        }
        dh_girl(&f, 1);
        break;
    default:                                     /* dozing in the wingback */
        dh_sit(&f, 38, -1, 37);
        dh_fset(&f, DF_H, 37, 23), f.eye = 0;
        dh_girl(&f, -1);
        dh_arm();
        break;
    }
    dh_parts_draw();
}

/* the kitchen: the cauldron on its fire, a shelf of jars and a horned skull, the clock, the table, a stool, the fridge */
static void dh_kitchen(uint32_t now, int a, uint32_t t)
{
    dh_vl(15, 1, 22, DH_L3), dh_box(3, 30, 17, 44, DH_L4), dh_box(6, 34, 14, 41, DH_L3), dh_hl(7, 13, 32, DH_L4);
    dh_px(5, 31, DH_L5), dh_px(8, 31, DH_L5);
    dh_hl(5, 13, 23, DH_L5), dh_line(5, 24, 6, 28, DH_L4), dh_line(13, 24, 12, 28, DH_L4), dh_hl(7, 11, 29, DH_L4);
    dh_hl(21, 40, 12, DH_L3), dh_px(22, 13, DH_L3), dh_px(39, 13, DH_L3), dh_box(23, 8, 25, 11, DH_L3), dh_box(28, 9, 31, 11, DH_L3);
    dh_skull(33, 7, DH_L4, a == 3 && dh_inrare(t) && now / 150u % 4u ? DH_A : DH_K);   /* (rare: it wakes) */
    dh_ring(44 * 256, 6 * 256, 768, DH_L4, 20), dh_px(44, 4, DH_L5);
    dh_line(44, 6, dh_rnd(44 * 256 + 2 * dh_cos(now, 3000u)), dh_rnd(6 * 256 + 2 * dh_sin(now, 3000u)), DH_L3);
    dh_hl(26, 38, 35, DH_L4), dh_vl(27, 36, 44, DH_L3), dh_vl(37, 36, 44, DH_L3), dh_hl(30, 33, 34, DH_L5);
    dh_px(29, 33, DH_L5), dh_px(34, 33, DH_L5);
    dh_hl(20, 24, 38, DH_L4), dh_vl(21, 39, 44, DH_L3), dh_vl(23, 39, 44, DH_L3);
    dh_hl(46, 53, 14, DH_L4), dh_vl(45, 15, 44, DH_L4), dh_vl(54, 15, 44, DH_L4), dh_hl(45, 54, 24, DH_L3), dh_vl(47, 17, 21, DH_L5);
    if (a == 2) {                                /* the fridge open, lit */
        dh_fill(46, 25, 53, 44, DH_L1), dh_hl(46, 53, 31, DH_L3), dh_hl(46, 53, 37, DH_L3);
        dh_box(47, 28, 48, 30, DH_L4), dh_box(50, 34, 52, 36, DH_L4), dh_px(52, 26, DH_B), dh_px(51, 26, DH_B);
        if (dh_inrare(t) && now / 200u % 4u)     /* (rare: a jar looking back) */
            dh_box(48, 39, 50, 41, DH_L5), dh_px(49, 40, DH_A);
        dh_line(45, 25, 41, 27, DH_L4), dh_line(45, 44, 41, 44, DH_L4), dh_vl(41, 27, 44, DH_L4), dh_px(42, 34, DH_L5);
    } else {
        dh_vl(47, 27, 33, DH_L5);
    }
}
static void dh_kitchen_act(uint32_t now, uint32_t t)
{
    dh_fig_t f;
    int32_t c, hx, i;
    switch (dh.act) {
    case 0:                                      /* stirring the cauldron (rare: eyes in the pot) */
        c = dh_cos(t, 380u), hx = dh_rnd(11 * 256 + 3 * c / 2);
        dh_stand(&f, 20, 0, now);
        dh_fset(&f, DF_EL, 16, 26), dh_fset(&f, DF_HL, hx + 1, 21), dh_fset(&f, DF_ER, 17, 27), dh_fset(&f, DF_HR, hx + 2, 22);
        f.eye = (uint8_t)dh_eye(now, t);
        dh_girl(&f, -1);
        dh_line(hx, 21, dh_rnd(9 * 256 + 2 * c), 26, DH_L5);
        if (dh_inrare(t) && now / 200u % 4u)
            dh_px(8, 25, DH_A), dh_px(11, 25, DH_A);
        for (i = 7; i <= 13; i += 2)
            if (sc_r(2))
                dh_px(i, 40, DH_A);              /* (the fire) */
        break;
    case 1: {                                    /* having soup (rare: something reaches out of the pot) */
        uint32_t cc = t % 1800u;
        int32_t u = cc < 900u ? 0 : esper_sin((int32_t)(cc - 900u) / 5), sx = dh_rnd(30 * 256 - 5 * u), sy = dh_rnd(32 * 256 - 7 * u);
        dh_sit(&f, 22, 1, 38);
        dh_fset(&f, DF_HL, sx, sy), dh_fset(&f, DF_EL, dh_rnd(26 * 256 - u), dh_rnd(32 * 256 - 3 * u));
        dh_fset(&f, DF_HR, 28, 34), dh_fset(&f, DF_ER, 25, 31), f.eye = (uint8_t)dh_eye(now, t);
        dh_girl(&f, 1);
        dh_px(sx + 1, sy, DH_L5);
        if (dh_inrare(t)) {
            uint32_t m = t - dh.rare_t < 450u ? t - dh.rare_t : 450u, n = (9u * m + 449u) / 450u, per = 754u;
            int32_t d0 = (int32_t)((now % per) * 360u / per);
            for (i = 0; i < (int32_t)n; i++)
                dh_px(dh_rnd(9 * 256 + 3 * esper_sin(d0 + i * 46) / 2), 22 - i, i ? DH_HT : DH_L4);
        }
        break;
    }
    case 3: {                                    /* sat on the table, swinging her legs, an apple */
        int32_t sw = (int32_t)(t / 400u % 2u), up = t % 3000u < 700u;
        dh_fset(&f, DF_H, 34, 22 + up), dh_fset(&f, DF_N, 34, 25), dh_fset(&f, DF_HIP, 34, 32);
        dh_fset(&f, DF_KL, 37, 36), dh_fset(&f, DF_KR, 38, 36), dh_fset(&f, DF_FL, 36 + sw, 42), dh_fset(&f, DF_FR, 39 - sw, 41);
        dh_fset(&f, DF_EL, 32, 29), dh_fset(&f, DF_HL, 31, 34);
        if (up)
            dh_fset(&f, DF_ER, 38, 27), dh_fset(&f, DF_HR, 36, 24);
        else
            dh_fset(&f, DF_ER, 37, 29), dh_fset(&f, DF_HR, 38, 31);
        f.eye = up ? 0 : (uint8_t)dh_blink(now), f.legs = 1;
        dh_girl(&f, 1);
        dh_px(f.p[DF_HR][0] + 1, f.p[DF_HR][1], DH_A), dh_px(f.p[DF_HR][0] + 1, f.p[DF_HR][1] - 1, DH_A);   /* (the apple) */
        dh_px(f.p[DF_HR][0] + 1, f.p[DF_HR][1] - 2, DH_L3);
        break;
    }
    default:                                     /* raiding the fridge */
        dh_stand(&f, 38, 0, now);
        dh_fset(&f, DF_EL, 41, 27), dh_fset(&f, DF_HL, 44, 28), dh_fset(&f, DF_H, 39, 22);
        f.eye = dh_inrare(t) ? 0 : 1;
        dh_girl(&f, 1);
        break;
    }
    dh_parts_draw();
}

static void dh_room_frame(void)
{
    dh_dotl(0, 55, 1, DH_L2, 2);
    dh_hl(0, 3, 2, DH_L3), dh_hl(0, 1, 4, DH_L3), dh_hl(52, 55, 2, DH_L3), dh_hl(54, 55, 4, DH_L3);
    dh_hl(0, 55, 45, DH_L3), dh_dotl(1, 55, 47, DH_L1, 3);
}

/* ------------------------------------------------------------- the house --- */
static int32_t dh_rowy(uint32_t r) { return DH_RT + 50 * (int32_t)r; }
static int32_t dh_slq(int32_t x)                 /* the roof's outer slope at x (Q8) */
{
    int32_t T = 4, m = x <= 59 ? x : 119 - x;
    return (T + 33) * 256 - m * 30 * 512 / 119;
}
static int32_t dh_inq(int32_t x)                 /* .. its inner slope */
{
    int32_t T = 4, m = x <= 59 ? x - 7 : 112 - x;
    return (T + 33) * 256 - m * 25 * 512 / 105;
}
static void dh_roof(uint32_t now)
{
    int32_t T = 4, x, y, k = (int32_t)(now / 250u % 8u);
    uint32_t sb = now / 1800u % 2u ? DH_A : DH_L4;
    dh_vl(92, T + 4, dh_slq(92) >> 8, DH_L4), dh_vl(98, T + 4, dh_slq(98) >> 8, DH_L4);   /* the chimney, smoking */
    dh_hl(91, 99, T + 4, DH_L4), dh_hl(90, 100, T + 2, DH_L3), dh_vl(90, T + 2, T + 4, DH_L3), dh_vl(100, T + 2, T + 4, DH_L3);
    if (k < 6)
        dh_px((950 + k * 3 + 5) / 10, (10 * (T + 1) - k * 6 + 5) / 10, DH_L2),
        dh_px((960 + k * 5 + 5) / 10, (10 * T - k * 7 + 5) / 10, DH_L1);
    for (y = T + 12; y <= T + 31; y += 3)        /* the shingles, round the rose window and the vents */
        for (x = (y % 2 ? 8 : 10); x <= 111; x += 4) {
            int32_t a = x - 60, b = y - T - 21, c = x - 30, e = y - T - 26, g = x - 89;
            if (y * 256 > dh_inq(x) + 512 && a * a + b * b > 72 && c * c + e * e > 12 && g * g + e * e > 12)
                dh_px(x, y, DH_L2);
        }
    dh_line(0, T + 33, 59, T + 3, DH_L4), dh_line(60, T + 3, 119, T + 33, DH_L4);
    dh_line(7, T + 33, 59, T + 8, DH_L3), dh_line(60, T + 8, 112, T + 33, DH_L3);
    for (x = 10; x <= 56; x += 4) {              /* the gingerbread trim, the cresting */
        y = dh_rnd(dh_inq(x));
        dh_px(x, y + 2, DH_L3), dh_px(119 - x, y + 2, DH_L3);
    }
    for (x = 4; x <= 56; x += 4) {
        y = dh_rnd(dh_slq(x));
        dh_px(x, y - 2, DH_L3), dh_px(119 - x, y - 2, DH_L3);
    }
    dh_vl(60, T - 3, T + 3, DH_L4), dh_px(59, T - 1, DH_L5), dh_px(61, T - 1, DH_L5);   /* the finial */
    dh_px(60, T - 4, now / 2200u % 2u ? DH_A : DH_L5);
    dh_hl(0, 119, T + 33, DH_L4), dh_dotl(1, 118, T + 32, DH_L2, 3);
    dh_ring(60 * 256, (T + 21) * 256, 6 * 256, DH_L4, 36), dh_star82(60 * 256, (T + 21) * 256, 5, DH_L3);
    dh_px(60, T + 13, sb), dh_px(52, T + 21, sb), dh_px(68, T + 21, sb);
    dh_ring(30 * 256, (T + 26) * 256, 512, DH_L3, 12), dh_ring(89 * 256, (T + 26) * 256, 512, DH_L3, 12);   /* vents */
}
static void dh_walls(void)
{
    int32_t bot = DH_HOUSE - 2, y;
    uint32_t r;
    dh_vl(2, DH_RT - 1, bot, DH_L4), dh_vl(117, DH_RT - 1, bot, DH_L4), dh_vl(59, DH_RT, bot, DH_L4);
    for (y = DH_RT - 1; y <= bot; y += 2)
        dh_px(0, y, DH_L2), dh_px(119, y, DH_L2), dh_px(60, y + 1, DH_L2);
    dh_hl(2, 117, DH_RT - 1, DH_L4);
    for (r = 0; r < DH_ROWS; r++) {
        int32_t fy = dh_rowy(r) + 48, top = dh_rowy(r) + 17, bt = dh_rowy(r) + 44;
        dh_hl(2, 117, fy, DH_L4), dh_dotl(3, 116, fy + 1, DH_L2, 2);
        dh_px(2, fy, DH_L5), dh_px(59, fy, DH_L5), dh_px(117, fy, DH_L5);
        dh_fill(0, top, 2, bt, 0), dh_fill(59, top, 60, bt, 0), dh_fill(117, top, 119, bt, 0);   /* the doorways */
        dh_hl(0, 3, top - 1, DH_L4), dh_hl(58, 61, top - 1, DH_L4), dh_hl(116, 119, top - 1, DH_L4);
        dh_px(1, top - 2, DH_L3), dh_px(118, top - 2, DH_L3), dh_px(59, top - 2, DH_L3), dh_px(60, top - 2, DH_L3);
    }
}
static void dh_doors(void)                       /* each doorway's door: swung open as she nears it */
{
    uint32_t c = dh.room % 2u, r = dh.room / 2u, rr, i;
    int32_t gx2 = 2 * (3 + (int32_t)c * 58) + 2 * dh_rnd(dh.x);   /* (doubled: the middle door is at 59.5) */
    for (rr = 0; rr < DH_ROWS; rr++) {
        int32_t top = dh_rowy(rr) + 17, bt = dh_rowy(rr) + 44;
        for (i = 0; i < 3u; i++) {
            static const int16_t H2[3] = {4, 119, 234};
            int32_t dir = i == 0u ? 1 : i == 2u ? -1 : (c == 0u ? -1 : 1), x = (H2[i] + 1) / 2, dd = gx2 - H2[i];
            if (dh.ph == DHP_GO && rr == r && dd < 20 && dd > -20) {
                dh_line(x, top, x + 5 * dir, top + 2, DH_L3), dh_line(x, bt, x + 5 * dir, bt, DH_L3);
                dh_vl(x + 5 * dir, top + 2, bt, DH_L3), dh_px(x + 4 * dir, top + 15, DH_L4);
            } else {
                dh_vl(x, top, bt, DH_L2), dh_px(x + (dir > 0 ? 1 : -1), top + 15, DH_L4);
            }
        }
    }
}

/* ------------------------------------------------------------- her day --- */
static uint32_t dh_wpick(uint32_t room, uint32_t excl)
{
    uint32_t i, s = 0, n = DH_NACT[room];
    int32_t r;
    for (i = 0; i < n; i++)
        if (i != excl)
            s += DH_ACTS[room][i].w;
    r = sc_r((int32_t)s);
    for (i = 0; i < n; i++)
        if (i != excl && (r -= DH_ACTS[room][i].w) < 0)
            return i;
    return 0;
}
static void dh_begin(uint32_t now, uint32_t act)
{
    const dh_act_t *a = &DH_ACTS[dh.room][act];
    dh.ph = DHP_ACT, dh.act = (uint8_t)act, dh.t0 = now;
    dh.dur = 9000u + (uint32_t)sc_r(9000);
    dh.x = a->spot * 256, dh.d = a->d, dh.ns = 0, dh.s = 0, dh.ez = -1;
    dh.rare = (uint8_t)sc_chance(22938u);        /* (about 1 in 3) */
    dh.rare_t = 1500u + (uint32_t)sc_r((int32_t)dh.dur - 3500);
    memset(dh.p, 0, sizeof dh.p);
}
static void dh_path(uint32_t k, uint32_t room, int32_t v)
{
    if (dh.ns < 4u)
        dh.path[dh.ns].k = (uint8_t)k, dh.path[dh.ns].room = (uint8_t)room, dh.path[dh.ns++].v = (int16_t)v;
}
static void dh_pick(uint32_t now)
{
    uint32_t r = dh.room, a, i, n = 0, other[DHR_N];
    for (i = 0; i < DHR_N; i++)
        if (DH_NACT[i] && i != dh.room)
            other[n++] = i;
    if (!n || (DH_NACT[dh.room] > 1u && sc_chance(22938u))) {
        a = dh_wpick(r, dh.act);                 /* (35 %: something else here) */
    } else {
        r = other[sc_r((int32_t)n)];
        a = dh_wpick(r, 0xFFu);
    }
    if (dh.room == DHR_CELLAR && dh.act == 1u)    /* (from where the sweeping left her) */
        dh.x = dh_sweep_x(now - dh.t0) * 256;
    dh.ns = 0;
    if (r != dh.room) {
        uint32_t c0 = dh.room % 2u, r0 = dh.room / 2u, c1 = r % 2u, r1 = r / 2u;
        if (r0 == r1) {                          /* through the middle wall */
            dh_path(DHS_WALK, 0, c0 == 0u ? 57 : -1);
            dh_path(DHS_ROOM, r, c0 == 0u ? -1 : 57);
        } else {                                 /* out to the stair, up or down, and in */
            dh_path(DHS_WALK, 0, c0 == 0u ? -7 : 62);
            dh_path(DHS_WAIT, 0, 900);
            dh_path(DHS_ROOM, r, c1 == 0u ? -7 : 62);
        }
    }
    dh_path(DHS_WALK, 0, DH_ACTS[r][a].spot);
    dh.ph = DHP_GO, dh.goal = (uint8_t)a, dh.wt = 0;
}
static void dh_step(uint32_t now)                /* every DH_STEP ms */
{
    uint32_t t = now - dh.t0;
    int32_t tgt, r;
    if (dh.ph == DHP_ACT) {
        if (dh.room == DHR_BED && dh.act == 0u && dh_every(1500u, t))
            dh_emit(43, 24, -31, -46, 45, 1, DH_B);   /* (Z's) */
        if (dh.room == DHR_MUSIC && dh.act == 0u && dh_every(600u, t))
            dh_emit(43, 21, sc_r(51) - 25, -56, 36, 2, sc_r(10) < 7 ? DH_A : DH_B);   /* (notes from the amp) */
        if (dh.room == DHR_MUSIC && dh.act == 1u && dh_every(300u, t))
            dh_emit(43, 21, sc_r(103) - 51, -77, 30, 2, DH_A);
        if (dh.room == DHR_MUSIC && dh.act == 2u && dh_every(1300u, t))
            dh_emit(43, 21, -13, -31, 50, 2, DH_B);
        if (dh.room == DHR_BATH && dh.act == 0u && sc_r(100) < 15)
            dh_emit(30 + sc_r(20), 32, sc_r(27) - 13, -31, 18u + (uint32_t)sc_r(12), 3, DH_B);   /* (bubbles) */
        if (dh.room == DHR_PARLOUR && dh.act == 1u && dh_every(650u, t))
            dh_emit(49, 20, -64, -31, 40, 2, DH_A);   /* (the gramophone's notes) */
        if (dh.room == DHR_PARLOUR && dh.act == 2u && dh_every(1700u, t))
            dh_emit(34, 15, -26, -38, 40, 1, DH_B);
        if (dh.room == DHR_KITCHEN && dh.act == 0u && sc_r(100) < 25)
            dh_emit(6 + sc_r(8), 23, 0, -64, 10u + (uint32_t)sc_r(8), 0, sc_r(2) ? DH_HT : DH_L3);   /* (steam) */
        if (dh.room == DHR_BED && dh.act == 3u && t % 6000u >= 1500u && t % 6000u < 3000u && sc_r(100) < 70)
            dh_emit(33 + sc_r(2), 21, -(sc_r(26) + 6), -(sc_r(20) + 18), 30u + (uint32_t)sc_r(16), 0,
                    sc_r(3) ? DH_HT : DH_L5);    /* (the exhale, drifting) */
        if (dh.room == DHR_BED && dh.act == 3u && t % 6000u >= 3000u && dh_every(500u, t))
            dh_emit(27, 29, sc_r(13) - 6, -26, 24, 0, DH_L5);   /* (a wisp from the tip, resting on her knee) */
        if (dh.room == DHR_PARLOUR && dh.act == 3u && dh_every(1100u, t))
            dh_emit(30, 21, sc_r(40) - 20, 40, 9, 0, DH_B);   /* (a drop of sweat) */
        if (dh.room == DHR_CELLAR && dh.act == 3u && dh_every(1800u, t))
            dh_emit(46, 17, -26, -38, 40, 1, DH_B);
        if (dh.room == DHR_KITCHEN && dh.act == 1u && dh_every(900u, t))
            dh_emit(31 + sc_r(3), 31, 0, -51, 14, 0, DH_L2);   /* (the soup's steam) */
        if (dh.room == DHR_CELLAR && dh.act == 1u && sc_chance(19661u)) {
            int32_t x = dh_sweep_x(t), d = dh_cos(t, 1800u) >= 0 ? 1 : -1;
            dh_emit(x + 8 * d + sc_r(3) - 1, 43, sc_r(77) - 38, -38, 12, 0, DH_L2);   /* (ash) */
        }
        if (dh.room == DHR_CELLAR && dh.act == 2u) {
            int32_t tg = t % 3200u < 220u ? 256 : 0;
            dh.s += (tg - dh.s) * (tg ? 115 : 15) / 256;
        }
        dh_parts_step();
        if (t > dh.dur)
            dh_pick(now);
    } else if (!dh.ns) {
        dh_begin(now, dh.goal);
    } else {
        dh_step_t *s = &dh.path[0];
        int done = 0;
        if (s->k == DHS_WALK) {
            int32_t st = 18 * 256 * (int32_t)DH_STEP / 1000, dx = s->v * 256 - dh.x;
            if (dx <= st && dx >= -st)
                dh.x = s->v * 256, done = 1;
            else
                dh.x += dx > 0 ? st : -st, dh.d = dx > 0 ? 1 : -1;
        } else if (s->k == DHS_WAIT) {
            if (!dh.wt)
                dh.wt = now;
            if (now - dh.wt > (uint32_t)s->v)
                done = 1, dh.wt = 0;
        } else {
            dh.room = s->room, dh.x = s->v * 256, done = 1;
        }
        if (done) {
            uint32_t i;
            for (i = 1; i < dh.ns; i++)
                dh.path[i - 1u] = dh.path[i];
            dh.ns--;
        }
    }
    r = dh_rowy(dh.room / 2u) - 36;              /* the camera, gliding to her floor */
    tgt = dh.room / 2u == 0u ? 0 : r < 0 ? 0 : r > DH_HOUSE - 120 ? DH_HOUSE - 120 : r;
    dh.cam += (tgt * 256 - dh.cam) * 31 / 256;
}

static void dh_palette(void)
{
    static const uint8_t K[5] = {18, 35, 55, 75, 95};
    uint32_t i;
    dh_pal[SC_BG] = ec.black;
    for (i = 0; i < 5u; i++)
        dh_pal[DH_L1 + i] = ux_mix(ec.black, ec.red, K[i]);
    dh_pal[SC_TC] = ec.red;
    dh_pal[DH_HT] = ux_mix(ec.red, ec.white, 55);
    dh_pal[DH_WH] = ec.white;
    dh_pal[DH_K] = ec.black;
    dh_pal[DH_A] = ec.tc[0];
    dh_pal[DH_B] = ec.tc[1];
}
static void dh_draw(uint32_t now)                /* the whole house into dh_buf */
{
    uint32_t i, t = now - dh.t0;
    dh_fig_t f;
    memset(dh_buf, 0, sizeof dh_buf);
    dh_noclip();
    dh_roof(now);
    dh_walls();
    for (i = 0; i < DHR_N; i++) {
        int a = dh.ph == DHP_ACT && dh.room == i ? (int)dh.act : -1;
        dh_ox = 3 + (int32_t)(i % 2u) * 58, dh_oy = dh_rowy(i / 2u);
        dh_clip(dh_ox, dh_oy, dh_ox + 55, dh_oy + 47);
        dh_room_frame();
        switch (i) {
        case DHR_MUSIC: dh_music(now, a, t); if (a >= 0) dh_music_act(now, t); break;
        case DHR_BED: dh_bed(now, a, t); if (a >= 0) dh_bed_act(now, t); break;
        case DHR_BATH: dh_bath(now, a, t); if (a >= 0) dh_bath_act(now, t); break;
        case DHR_PARLOUR: dh_parlour(now, a, t); if (a >= 0) dh_parlour_act(now, t); break;
        case DHR_KITCHEN: dh_kitchen(now, a, t); if (a >= 0) dh_kitchen_act(now, t); break;
        default: dh_cellar(now, a, t); if (a >= 0) dh_cellar_act(now, t); break;
        }
    }
    dh_noclip();
    dh_doors();
    if (dh.ph == DHP_GO) {                        /* on her way: free of her room's walls, not of the house's */
        dh_ox = 3 + (int32_t)(dh.room % 2u) * 58, dh_oy = dh_rowy(dh.room / 2u);
        dh_clip(3, dh_oy, 116, dh_oy + 47);
        dh_stand(&f, dh_rnd(dh.x), 1, now);
        dh_girl(&f, dh.d);
        dh_noclip();
    }
}

/* the view: the opening shot (the whole house, 1x), the glide in, then her floor at 2x. z Q8 (256 1x), cy Q8 */
static int32_t dh_z, dh_cy;
static void dh_view(uint32_t now)
{
    uint32_t e = now - dh.open;
    int32_t sx, home = 95 * 256, cam = dh.cam + 60 * 256;
    if (e < 1000u) {
        dh_z = 256, dh_cy = home;
    } else if (e < 2500u) {
        int32_t k = (int32_t)((e - 1000u) * 256u / 1500u), k2 = (k * k >> 8) * (768 - 2 * k) >> 8;
        dh_z = 256 + k2, dh_cy = home + (cam - home) * k2 / 256;
    } else {
        dh_z = 512, dh_cy = cam;
    }
    for (sx = 0; sx < 240; sx++) {
        int32_t hx = (60 * 256 + (sx - 120) * 65536 / dh_z) >> 8;
        dh_hx[sx] = (int16_t)(hx >= 0 && hx < DH_W ? hx : -1);
    }
}
static uint32_t dh_at(int32_t sx, int32_t hy)    /* the palette index at screen x on house row hy */
{
    int32_t hx = dh_hx[sx];
    return hx < 0 ? 0u : (dh_buf[hy][hx >> 1] >> ((hx & 1) * 4)) & 15u;
}
static int32_t dh_row(int32_t sy)                /* the house row at screen row sy, or -1 */
{
    int32_t hy = (dh_cy + (sy - 120) * 65536 / dh_z) >> 8;
    return hy >= 0 && hy < DH_HOUSE ? hy : -1;
}
static void dh_strip(int32_t y0)
{
    int32_t sy, sx;
    cv_begin(240, 120, dh_pal[0]);
    cv_oy = -y0;
    for (sy = y0; sy < y0 + 120; sy++) {
        int32_t hy = dh_row(sy);
        if (hy < 0)
            continue;
        for (sx = 0; sx < 240;) {
            uint32_t c = dh_at(sx, hy);
            int32_t x0 = sx;
            while (++sx < 240 && dh_at(sx, hy) == c)
                ;
            if (c)
                cv_rect(x0, sy, sx - x0, 1, dh_pal[c]);
        }
    }
    cv_oy = 0;
    cv_blit(0, (uint32_t)y0);
}
/* the motion stepped on to now, the house drawn, the view set */
static void dh_frame(uint32_t now)
{
    uint32_t n = 0;
    while (now - dh.tick >= DH_STEP && n++ < 30u)
        dh.tick += DH_STEP, dh_step(dh.tick);
    if (now - dh.tick >= DH_STEP)
        dh.tick = now;                           /* (far behind: caught up at once) */
    dh_palette();
    dh_draw(now);
    dh_view(now);
}

static void dh_open(uint32_t mode, uint32_t now)
{
    if (dh.on)
        return;
    memset(&dh, 0, sizeof dh);
    dh.on = (uint8_t)mode, dh.open = dh.tick = now, dh.room = DHR_BED;
    dh_begin(now, 0);
    ui.force = 1;
}
static void dh_close(void)
{
    dh.on = DH_OFF;
    ui.force = 1;
}
/* ui_draw: the dollhouse on the whole screen, ~12 frames a second */
static void esper_house_draw(void)
{
    static uint32_t last;
    if (!ui.force && fm1_ms - last < E_FPS_MS)
        return;
    last = fm1_ms;
    esper_was_ring = 1;                          /* (a page after it is drawn whole) */
    dh_frame(fm1_ms);
    dh_strip(0);
    dh_strip(120);
}
