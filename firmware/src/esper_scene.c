/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro): the engine scenes in the ring's gothic window (esper_ring.c). After the mockups in
 * esper-visualizer-scenes.html (2026-11-20): a stick-figure alt girl in a tiny occult scene doing the labour that makes
 * the selected track's instrument sound; the player plays, she suffers. One scene at a time, the selected track's
 * engine's: DRUM (DRUM-X under a gallows), FM6 (gears laid out as the algorithm, cranked), GURDY (the drone wheel,
 * cranked), WHEEL (the organ's bellows lever), VOICE (the mouth altar, bowing), NOISE (the haunted tube TV); any other
 * engine an empty altar.
 *
 * A 56 x 48 sprite, 4 bits a pixel (sc_buf, 1344 bytes), drawn once a ring frame into palette indices and blitted
 * at (92,114) into the window's lower panel (esper_ring.c esper_window). MONO: every index but the girl (white) and
 * black is a step of the track colour's ramp (18 35 55 75 95 %, the colour itself, and "hot": 55 % on toward white,
 * for flashes, sparks, flames, sweat), the panel's ground ~6 % of it (sc_palette).
 *
 * What drives them, all read from the UI: each track's note-ons (voice.c esper_non), DRUM-X's lanes' hits
 * (eng_drumx.c esper_lhit), the held notes (the track's gated voices), the engine's own knobs (VOICE's VOWL, NOISE's
 * FREQ), FM6's algorithm as it plays (fm6_eff) and the operator being edited (ui_fm6op.c fop_op). Integer only: Q8
 * coordinates, esper_sin in degrees, an integer square root for the limbs' two-bone IK (sc_ik), an LCG for the dice.
 * The motion steps at ~60 a second (SC_STEP_MS) however often a frame is drawn, so it moves as the mockup moves. */

#define SC_W 56
#define SC_H 48
#define SC_X0 92                                 /* the sprite on the screen */
#define SC_Y0 114
#define SC_STEP_MS 17u
enum { SC_BG, SC_R1, SC_R2, SC_R3, SC_R4, SC_R5, SC_TC, SC_HOT, SC_WH, SC_BK, SC_AC, SC_ACH, SC_ACD, SC_NPAL };   /* (AC: the theme's
                                                  * main colour, out of the track's ramp: BLADE's evil sword) */
static uint8_t sc_buf[SC_H][SC_W / 2];
static uint16_t sc_pal[SC_NPAL];
static uint8_t sc_pulse;                         /* the scene's action frame (the star and the studs flash) */
static uint32_t sc_rng = 0x2545F491u;

static uint32_t sc_rand(void)
{
    sc_rng = sc_rng * 1664525u + 1013904223u;
    return sc_rng >> 8;
}
static int sc_chance(uint32_t p16) { return (sc_rand() & 65535u) < p16; }   /* p16 / 65536 */
static int32_t sc_r(int32_t n) { return n > 0 ? (int32_t)(sc_rand() % (uint32_t)n) : 0; }
static uint32_t sc_isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
        b >>= 2;
    }
    return r;
}
#define Q(v) ((int32_t)((v) * 256))              /* a constant into Q8 */
static int32_t sc_rd(int32_t q) { return (q + 128) >> 8; }   /* Q8 to a pixel, rounded */
static int32_t sc_ceil(int32_t q) { return (q + 255) >> 8; }
#ifndef ENGI_VOICE
#define ENGI_VOICE 5u                            /* (engines.c: FORMANT, "VOICE") */
#endif
#ifndef ENGI_WHEEL
#define ENGI_WHEEL 7u
#endif
#ifndef ENGI_NOISE
#define ENGI_NOISE 11u
#endif
static int32_t sc_sinr(int32_t ms, int32_t div)  /* round(sin(ms / div)) of the mockup (radians): -1, 0, 1 */
{
    int32_t s = esper_sin((int32_t)(((int64_t)ms * 57 / div) % 360));
    return s > 128 ? 1 : s < -128 ? -1 : 0;
}

/* ------------------------------------------------------------- drawing --- */
static int8_t sc_clip[4] = {0, 0, SC_W - 1, SC_H - 1};   /* (x0 y0 x1 y1: CHORUS's ghosts, inside their mirrors) */
static uint8_t sc_sparse;                        /* (1: every other pixel: a ghost THIN made thin) */
static void sc_px(int32_t x, int32_t y, uint32_t c)
{
    uint8_t *b;
    if (x < sc_clip[0] || y < sc_clip[1] || x > sc_clip[2] || y > sc_clip[3] || (sc_sparse && ((x + y) & 1)))
        return;
    b = &sc_buf[y][x >> 1];
    *b = (uint8_t)(x & 1 ? (*b & 0x0Fu) | c << 4 : (*b & 0xF0u) | c);
}
static void sc_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int32_t e = dx + dy, n = 0;
    for (;;) {
        sc_px(x0, y0, c);
        int32_t e2 = 2 * e;
        if ((x0 == x1 && y0 == y1) || ++n > 200)
            break;
        if (e2 >= dy)
            e += dy, x0 += sx;
        if (e2 <= dx)
            e += dx, y0 += sy;
    }
}
static void sc_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    int32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            sc_px(x + i, y + j, c);
}
static void sc_disc(int32_t cx, int32_t cy, int32_t r, uint32_t c)
{
    int32_t x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r)
                sc_px(cx + x, cy + y, c);
}
static void sc_ring(int32_t cx, int32_t cy, int32_t r, uint32_t c)
{
    int32_t a, n = r * 8 < 24 ? 24 : r * 8;
    for (a = 0; a < n; a++) {
        int32_t d = a * 360 / n;
        sc_px(cx + sc_rd(r * esper_cos(d)), cy + sc_rd(r * esper_sin(d)), c);
    }
}
static void sc_skull(int32_t x, int32_t y, uint32_t c, int horns)
{
    static const char *const R[5] = {"xxxxx", "x.x.x", "xxxxx", ".xxx.", ".x.x."};
    int32_t i, j;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++)
            if (R[j][i] == 'x')
                sc_px(x + i, y + j, c);
            else if (j == 1)
                sc_px(x + i, y + j, SC_BK);
    if (horns) {
        sc_px(x, y - 1, c), sc_px(x - 1, y - 2, c), sc_px(x + 4, y - 1, c), sc_px(x + 5, y - 2, c);
    }
}
static void sc_candle(int32_t x, int32_t y, uint32_t now)
{
    uint32_t f = (now / 110u + (uint32_t)x) % 3u;
    sc_line(x, y, x, y - 2, SC_R2);
    sc_px(x, y - 3, SC_R5);
    sc_px(x + (f == 2u), y - 4, SC_HOT);
    if (!f)
        sc_px(x, y - 5, SC_HOT);
}
static void sc_floor(void)                       /* the dotted ritual floor */
{
    int32_t x;
    for (x = 0; x < SC_W; x += 2)
        sc_px(x, 45, x % 6 ? SC_R1 : SC_R2);
    for (x = 1; x < SC_W; x += 4)
        sc_px(x, 46, SC_R1);
}
static void sc_chain(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    int32_t n = (x1 > x0 ? x1 - x0 : x0 - x1), i, m = (y1 > y0 ? y1 - y0 : y0 - y1);
    n = n > m ? n : m;
    for (i = 0; i <= n; i++)
        if (i % 3 != 2)
            sc_px(x0 + (n ? (x1 - x0) * i / n : 0), y0 + (n ? (y1 - y0) * i / n : 0), i % 3 ? SC_R3 : SC_R4);
}
static void sc_digit(uint32_t d, int32_t x, int32_t y, uint32_t c)   /* 3 x 5, 1..6 */
{
    static const uint16_t G[7] = {0, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF};   /* rows of 3 bits, top first */
    int32_t i, j;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 3; i++)
            if ((G[d % 7u] >> (14 - j * 3 - i)) & 1u)
                sc_px(x + i, y + j, c);
}

/* ------------------------------------------------------------- the girl --- */
typedef struct { int32_t x, y; } sc_pt;          /* Q8 */
typedef struct { sc_pt h, n, hip, kl, kr, fl, fr, el, hl, er, hr; uint8_t eye; } sc_fig_t;
static sc_pt P(int32_t x, int32_t y) { sc_pt p = {x * 256, y * 256}; return p; }
static void sc_lineq(sc_pt a, sc_pt b, uint32_t c) { sc_line(sc_rd(a.x), sc_rd(a.y), sc_rd(b.x), sc_rd(b.y), c); }
/* white, the silhouette reads: skirt, boots, a head block with side bangs, one black eye (two shut when she winces),
 * an iron collar; d her facing (1 right, -1 left). Returns her head (pixels). (sc_wh: her colour; a ghost's not white) */
static uint32_t sc_wh = SC_WH;
static sc_pt sc_girl(const sc_fig_t *f, int32_t d)
{
    int32_t j, i, x, y, hx = sc_rd(f->hip.x), hy = sc_rd(f->hip.y), nx = sc_rd(f->n.x), ny = sc_rd(f->n.y);
    static const char *const H[5] = {" xxx ", "xxxxx", "xxxxx", "xxxxx", " xxx "};
    sc_pt r;
    sc_lineq(f->n, f->hip, sc_wh);
    for (j = 0; j < 3; j++)
        sc_line(hx - j - 1, hy + j, hx + j + 1, hy + j, sc_wh);
    {
        sc_pt hl = {f->hip.x, f->hip.y + 512};
        const sc_pt *ft[2] = {&f->fl, &f->fr};
        sc_lineq(hl, f->kl, sc_wh), sc_lineq(f->kl, f->fl, sc_wh);
        sc_lineq(hl, f->kr, sc_wh), sc_lineq(f->kr, f->fr, sc_wh);
        for (j = 0; j < 2; j++) {
            x = sc_rd(ft[j]->x), y = sc_rd(ft[j]->y);
            sc_px(x, y, sc_wh), sc_px(x + 1, y, sc_wh), sc_px(x, y - 1, sc_wh), sc_px(x + 1, y - 1, sc_wh);
        }
    }
    sc_lineq(f->n, f->el, sc_wh), sc_lineq(f->el, f->hl, sc_wh);
    {
        sc_pt n1 = {f->n.x, f->n.y + 256};
        sc_lineq(n1, f->er, sc_wh), sc_lineq(f->er, f->hr, sc_wh);
    }
    x = sc_rd(f->h.x), y = sc_rd(f->h.y);
    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++)
            if (H[j][i] == 'x')
                sc_px(x - 2 + i, y - 2 + j, sc_wh);
    sc_px(x - 3 * d, y - 1, sc_wh), sc_px(x - 3 * d, y, sc_wh), sc_px(x - 4 * d, y + 1, sc_wh), sc_px(x - 4 * d, y + 2, sc_wh);
    if (f->eye)
        sc_px(x + d, y, SC_BK);
    else
        sc_px(x, y + 1, SC_BK), sc_px(x + d, y + 1, SC_BK);
    sc_px(nx, ny, SC_R4), sc_px(nx - 1, ny, SC_R4), sc_px(nx + 1, ny, SC_R4);
    r.x = x, r.y = y;
    return r;
}
/* two-bone IK (Q8): the joint between a and b with bones l1, l2 (it reaches as far as it can); mode 0 the elbow down
 * (the larger y), 1 the knee forward (x d the larger), 2 out (the larger x) */
static sc_pt sc_ik(sc_pt a, sc_pt b, int32_t l1, int32_t l2, int mode, int32_t d)
{
    int32_t dx = b.x - a.x, dy = b.y - a.y, D = (int32_t)sc_isqrt((uint32_t)(dx * dx + dy * dy)), dd, a1, h, ux, uy;
    sc_pt p, e1, e2;
    if (D < 1)
        D = 1;
    dd = D < l1 + l2 - 3 ? D : l1 + l2 - 3;
    a1 = (l1 * l1 - l2 * l2 + dd * dd) / (2 * dd);
    h = (int32_t)sc_isqrt((uint32_t)(l1 * l1 - a1 * a1 > 0 ? l1 * l1 - a1 * a1 : 0));
    ux = dx * 256 / D, uy = dy * 256 / D;
    p.x = a.x + ux * a1 / 256, p.y = a.y + uy * a1 / 256;
    e1.x = p.x - uy * h / 256, e1.y = p.y + ux * h / 256;
    e2.x = p.x + uy * h / 256, e2.y = p.y - ux * h / 256;
    if (mode == 0)
        return e1.y > e2.y ? e1 : e2;
    if (mode == 1)
        return e1.x * d > e2.x * d ? e1 : e2;
    return e1.x > e2.x ? e1 : e2;
}
/* she puts her back into a crank or a lever (the mockup's crankGirl): the handle at angle ang (degrees) on a circle
 * of R px round hub; the hip planted at hip0, dropping on the down-stroke; the torso leaning toward the handle (lean
 * = base + reach x how far the handle is on the far side + push x how low it is, radians, Q8), the head following at
 * 60 %, wincing past wince; arms and legs two-bone IK. *hd her head, returns the handle (Q8); *push how low it is */
typedef struct { int16_t base, reach, push, drop, wince; } sc_crank_k;
static sc_pt sc_crank_girl(sc_pt hub, int32_t R, int32_t ang, sc_pt hip0, sc_pt f0, sc_pt f1, int32_t d,
                           const sc_crank_k *k, sc_pt *hd, int32_t *pushp)
{
    sc_pt H, hip, sh, s1, hl;
    sc_fig_t f;
    int32_t push, reach, phi, deg;
    H.x = hub.x + R * esper_cos(ang), H.y = hub.y + R * esper_sin(ang);
    push = (H.y - hub.y) / R, reach = -(H.x - hub.x) * d / R;
    phi = k->base + k->reach * reach / 256 + k->push * push / 256;
    hip.x = hip0.x, hip.y = hip0.y + (push > 0 ? push : 0) * k->drop;
    deg = phi * 917 / 4096;                      /* (Q8 radians to degrees) */
    sh.x = hip.x + d * 9 * esper_sin(deg), sh.y = hip.y - 9 * esper_cos(deg);
    hd->x = sh.x + d * 7 * esper_sin(deg * 6 / 10) / 2 + d * 128, hd->y = sh.y - 7 * esper_cos(deg * 6 / 10) / 2;
    s1.x = sh.x, s1.y = sh.y + 256;
    hl.x = hip.x, hl.y = hip.y + 512;
    f.h = *hd, f.n = sh, f.hip = hip, f.fl = f0, f.fr = f1;
    f.kl = sc_ik(hl, f0, Q(6), Q(6), 1, d), f.kr = sc_ik(hl, f1, Q(6), Q(6), 1, d);
    f.el = sc_ik(sh, H, Q(5.5), Q(5.5), 0, d), f.hl = H;
    f.er = sc_ik(s1, H, Q(5), Q(5.5), 0, d), f.hr = H;
    f.eye = push <= k->wince;
    *hd = sc_girl(&f, d);
    hd->x *= 256, hd->y *= 256;
    sc_px(sc_rd(H.x), sc_rd(H.y), SC_R4);
    *pushp = push;
    return H;
}

/* ----------------------------------------------------- particles (Q8) --- */
typedef struct { int16_t x, y, vx, vy; uint8_t l, k; } sc_part_t;
#define SC_NP 16
static sc_part_t sc_drops[SC_NP], sc_puffs[SC_NP];
static sc_part_t sc_notes[SC_NP] __attribute__((section(".pool")));   /* (SOLMIZED: the shape notes she sings, k the
                                                  * shape; the pool: cleared as its scene begins) */
static uint8_t sc_nseen, sc_nsync;               /* (.. the syllables seen; 1: catch up, none drawn) */
static void sc_add(sc_part_t *a, int32_t x, int32_t y, int32_t vx, int32_t vy, uint32_t l, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < SC_NP && a[i].l; i++)
        ;
    if (i < SC_NP)
        a[i].x = (int16_t)x, a[i].y = (int16_t)y, a[i].vx = (int16_t)vx, a[i].vy = (int16_t)vy, a[i].l = (uint8_t)l,
        a[i].k = (uint8_t)k;
}
static void sc_drops_step(int32_t g)            /* sweat, tears: falling (g: Q8 a step), gone at the floor */
{
    uint32_t i;
    for (i = 0; i < SC_NP; i++)
        if (sc_drops[i].l) {
            sc_drops[i].x += sc_drops[i].vx, sc_drops[i].y += sc_drops[i].vy, sc_drops[i].vy += (int16_t)g;
            if (--sc_drops[i].l == 0 || sc_drops[i].y >= Q(45))
                sc_drops[i].l = 0;
        }
}
static void sc_drops_draw(void)
{
    uint32_t i;
    for (i = 0; i < SC_NP; i++)
        if (sc_drops[i].l)
            sc_px(sc_rd(sc_drops[i].x), sc_rd(sc_drops[i].y), SC_HOT);
}

/* -------------------------------------------------------- the scenes --- */
static struct {
    uint8_t eng, tr, seen, lseen[NLANE];
    uint32_t last, t;                             /* the last step; the last note-on */
    int32_t s, amp, a, b, c;                      /* each scene's own (Q8) */
    uint32_t fl[NLANE], lt, rt;                   /* DRUM: the lanes' flashes; the arms' strikes */
    uint8_t lp, rp, held, keys[7];
    uint32_t kt[7], ghost;
} sc;
static uint32_t sc_held(const track_t *t, uint32_t *pc)   /* the track's held notes: how many; *pc their pitch classes */
{
    uint32_t i, n = 0, m = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate) {
            n++;
            m |= 1u << (t->v[i].note % 12u);
        }
    if (pc)
        *pc = m;
    return n;
}

/* DRUM-X: eight pieces under a gallows, one a lane; her left arm the hats, the snare and the rim, the right the tom,
 * the bell and the clap; the kick a jolt of her body */
enum { L_KICK, L_SNARE, L_CLAP, L_HATCL, L_HATOP, L_TOM, L_RIM, L_BELL };
static void sc_drum_hit(uint32_t l, uint32_t now)
{
    static const uint8_t PL[8] = {0, 4, 0, 1, 2, 0, 3, 0}, PR[8] = {0, 0, 3, 0, 0, 2, 0, 1};
    sc.fl[l] = now;
    if (PL[l] && (now - sc.lt > 40u || PL[l] > PL[sc.lp]))
        sc.lp = (uint8_t)l, sc.lt = now;
    if (PR[l] && (now - sc.rt > 40u || PR[l] > PR[sc.rp]))
        sc.rp = (uint8_t)l, sc.rt = now;
    sc.t = now;
    if (l == L_KICK)
        sc_pulse = 1;
}
static void sc_drum(uint32_t now)
{
#define ON(l) (now - sc.fl[l] < 160u)
#define COL(l, idle) (ON(l) ? SC_HOT : (idle))
    int32_t sw = ON(L_HATOP) ? sc_sinr((int32_t)now, 40) : 0, hd = now - sc.t < 90u, tr = (now / 80u) & 1u && !hd, x, i;
    uint32_t L = now - sc.lt < 160u ? sc.lp : 0xFFu, R = now - sc.rt < 160u ? sc.rp : 0xFFu, bc = COL(L_BELL, SC_R4), cc;
    sc_fig_t f;
    sc_pt ls = P(18, 15 - tr), rs = P(36, 15 - tr);
    sc_floor();
    sc_line(52, 3, 52, 44, SC_R2), sc_line(10, 3, 52, 3, SC_R2), sc_line(46, 3, 52, 9, SC_R2);
    sc_line(14, 3, 14, 6, SC_R3);
    sc_line(10 + sw, 7, 18 + sw, 7, COL(L_HATOP, SC_R4)), sc_line(11 + sw, 8, 17 + sw, 8, COL(L_HATOP, SC_R3));
    sc_px(14 + sw, 6, SC_R5);
    sc_line(40, 3, 40, 5, SC_R3);
    sc_px(40, 6, bc), sc_line(39, 7, 41, 7, bc), sc_line(38, 8, 42, 8, bc), sc_line(38, 9, 42, 9, bc), sc_line(37, 10, 43, 10, bc);
    sc_px(40, 11 + (ON(L_BELL) ? sc_sinr((int32_t)now, 30) : 0), SC_R5);
    f.h = P(27, 14 + hd), f.n = P(27, 17 + hd), f.hip = P(27, 27), f.kl = P(23, 29), f.kr = P(31, 29), f.fl = P(22, 35);
    f.fr = P(32, 35), f.eye = !hd, f.el = P(23, 21), f.hl = P(20, 19 - tr), f.er = P(31, 21), f.hr = P(34, 19 - tr);
    if (L == L_HATCL) f.el = P(22, 22), f.hl = P(12, 24), ls = P(8, 23);
    if (L == L_HATOP) f.el = P(22, 16), f.hl = P(17, 11), ls = P(14, 8);
    if (L == L_SNARE) f.el = P(23, 24), f.hl = P(19, 29), ls = P(17, 31);
    if (L == L_RIM) f.el = P(22, 22), f.hl = P(18, 24), ls = P(15, 23);
    if (R == L_TOM) f.er = P(31, 23), f.hr = P(33, 24), rs = P(35, 26);
    if (R == L_BELL) f.er = P(32, 16), f.hr = P(36, 13), rs = P(39, 9);
    if (R == L_CLAP) f.er = P(34, 23), f.hr = P(40, 26), rs = P(44, 27);
    sc_rect(25, 28, 5, 2, SC_R2), sc_line(27, 30, 27, 44, SC_R2);
    sc_girl(&f, 1);
    sc_lineq(f.hl, ls, SC_R5), sc_lineq(f.hr, rs, SC_R5);
    sc_line(5, 25, 5, 44, SC_R3), sc_line(3, 44, 7, 44, SC_R3);
    sc_line(1, 23, 9, 23, COL(L_HATCL, SC_R4)), sc_line(1, 24, 9, 24, COL(L_HATCL, SC_R3));
    sc_line(14, 26, 14, 30, SC_R2), sc_skull(12, 21, COL(L_RIM, SC_R5), 1);
    sc_rect(14, 31, 8, 3, SC_R1), sc_line(14, 31, 21, 31, COL(L_SNARE, SC_R5)), sc_line(15, 34, 14, 40, SC_R3), sc_line(20, 34, 21, 40, SC_R3);
    cc = COL(L_CLAP, SC_R5);
    sc_line(45, 33, 45, 44, SC_R2);
    for (i = 0; i < 2; i++) {
        int32_t dx = i ? 1 : -1;
        x = i ? 47 - ON(L_CLAP) : 44 + ON(L_CLAP);
        sc_line(x, 24, x, 32, cc), sc_px(x + dx, 24, cc), sc_px(x + dx, 32, cc);
    }
    sc_chain(35, 41, 51, 44);
    sc_disc(28, 38, 7, SC_R1), sc_ring(28, 38, 7, COL(L_KICK, SC_R3)), sc_ring(28, 38, 5, SC_R1);
    sc_skull(26, 36, ON(L_KICK) ? SC_HOT : SC_R2, 0);
    sc_rect(31, 26, 7, 3, SC_R1), sc_line(31, 26, 37, 26, COL(L_TOM, SC_R5)), sc_line(34, 29, 31, 31, SC_R3);
    sc_candle(41, 44, now), sc_candle(48, 44, now);
#undef ON
#undef COL
}

/* FM6: the six operators as gears, laid out as the algorithm (fm6_core.c FM6_ALG, its buses followed): the carriers
 * on the drive shaft she cranks, each modulator above the one it modulates (meshed straight above, a dotted link
 * otherwise), the op number in each; the feedback op a small loop; the op being edited (FM6's operator pages)
 * outlined, blinking. A note-on turns them a sixth */
static void sc_fm_layout(uint32_t alg, int8_t *col, int8_t *row, uint8_t *tgt, uint8_t *fbop, uint32_t *ncol, uint32_t *nrow)
{
    const uint8_t *a = FM6_ALG[alg & 31u];
    uint32_t bus[3] = {0, 0, 0}, k, m, r, c, used[6] = {0};
    for (k = 0; k < 6u; k++)
        tgt[k] = 0xFF, col[k] = row[k] = -1;
    *fbop = 0xFF;
    for (k = 0; k < 6u; k++) {                    /* (k 0 is OP 6: msfa's order) */
        uint32_t f = a[k], in = (f >> 4) & 3u, out = f & 3u;
        if (in)
            for (m = 0; m < 6u; m++)
                if ((bus[in] >> m) & 1u && tgt[m] == 0xFF)
                    tgt[m] = (uint8_t)k;
        if ((f & 0xC0u) == 0xC0u)
            *fbop = (uint8_t)k;
        if (out)
            bus[out] = f & 4u ? bus[out] | 1u << k : 1u << k;
    }
    *ncol = *nrow = 0;
    for (k = 6u; k-- > 0;)                        /* the carriers, OP 1 first, on the bottom row */
        if (!(a[k] & 3u))
            row[k] = 0, col[k] = (int8_t)(*ncol)++, used[0] |= 1u << col[k];
    for (r = 0; r < 6u; r++)                      /* each modulator above its target, the next free column on */
        for (k = 6u; k-- > 0;)
            if (row[k] < 0 && tgt[k] != 0xFF && row[tgt[k]] == (int8_t)r) {
                for (c = (uint32_t)col[tgt[k]]; c < 6u && (used[r + 1u] >> c) & 1u; c++)
                    ;
                row[k] = (int8_t)(r + 1u), col[k] = (int8_t)(c < 6u ? c : 5u), used[r + 1u] |= 1u << col[k];
                if ((uint32_t)col[k] + 1u > *ncol)
                    *ncol = (uint32_t)col[k] + 1u;
                if (r + 1u > *nrow)
                    *nrow = r + 1u;
            }
}
static void sc_fm(uint32_t now)
{
    int8_t col[6], row[6];
    uint8_t tgt[6], fb;
    uint32_t nc, nr, k, alg = fm6_eff[sc.tr].alg, fl = now - sc.t < 120u, sel = 0xFF;
    int32_t cs, rs, gr, x, y;
    sc_pt hd, H;
    int32_t push;
    static const sc_crank_k K = {Q(0.35), Q(0.35), Q(0.45), 3, Q(0.4)};
    if (!ui.home && !ui.menu && fop_page(cur_page()->graph) && (fm1_ms / 250u) & 1u)
        sel = 5u - fop_op % 6u;                   /* (fop_op 0 is OP 1: msfa's k 5) */
    sc_fm_layout(alg, col, row, tgt, &fb, &nc, &nr);
    cs = nc <= 3u ? 10 : 20 / (int32_t)(nc - 1u);
    rs = nr <= 3u ? 10 : 33 / (int32_t)nr;
    gr = cs >= 10 && rs >= 10 ? 4 : cs >= 7 && rs >= 7 ? 3 : 2;
    sc_floor();
    for (x = 19; x < 52; x += 2)
        sc_px(x, 39, SC_R2);
    for (k = 0; k < 6u; k++)                      /* the links not straight above: dotted */
        if (tgt[k] != 0xFF && col[k] != col[tgt[k]]) {
            int32_t ax = 31 + col[k] * cs, ay = 39 - row[k] * rs, bx = 31 + col[tgt[k]] * cs, by = 39 - row[tgt[k]] * rs, n, i;
            n = (bx > ax ? bx - ax : ax - bx) > (by > ay ? by - ay : ay - by) ? (bx > ax ? bx - ax : ax - bx) : (by > ay ? by - ay : ay - by);
            for (i = 0; i <= n; i += 2)
                sc_px(ax + (n ? (bx - ax) * i / n : 0), ay + (n ? (by - ay) * i / n : 0), fl ? SC_HOT : SC_R2);
        }
    for (k = 0; k < 6u; k++) {
        int car = row[k] == 0, j;
        uint32_t c = car ? (fl ? SC_WH : SC_TC) : (fl ? SC_HOT : SC_R3);
        int32_t r = sc.a * ((col[k] + row[k]) & 1 ? -1 : 1) * (car ? 2 : 3) / 512;   /* (degrees, Q8 in sc.a) */
        x = 31 + col[k] * cs, y = 39 - row[k] * rs;
        sc_disc(x, y, gr - 1, SC_R1), sc_ring(x, y, gr, c);
        if (gr >= 3)
            for (j = 0; j < 8; j++)
                sc_px(x + sc_rd((gr + 1) * esper_cos(r + j * 45)), y + sc_rd((gr + 1) * esper_sin(r + j * 45)), c);
        if (gr >= 4)
            sc_digit(6u - k, x - 1, y - 2, k == sel ? SC_WH : car ? SC_TC : SC_R4);
        if (k == sel)
            sc_ring(x, y, gr + 2, SC_WH);
        if (k == fb)
            sc_ring(x + gr + 1, y - gr - 1, 2, fl ? SC_TC : SC_R3);
    }
    if (sc.b - sc.a > Q(3))                       /* turning: sparks */
        for (k = 0; k < 2u; k++)
            sc_px(26 + sc_r(28), 4 + sc_r(36), SC_HOT);
    sc_line(19, 36, 19, 44, SC_R2), sc_ring(19, 36, 5, SC_R2);
    H = sc_crank_girl(P(19, 36), 5, sc.a * 2 / 256, P(11, 34), P(8, 44), P(15, 44), 1, &K, &hd, &push);
    sc_line(19, 36, sc_rd(H.x), sc_rd(H.y), SC_R3);
    sc_chain(9, 43, 18, 44), sc_candle(25, 44, now), sc_candle(2, 44, now);
    sc.c = hd.x, sc.s = hd.y;                     /* (her head: the sweat) */
}

/* GURDY: the drone wheel, cranked; chained by the wrist to its handle. Melody keys pop up as notes come, the melody
 * strings glow, the drones buzz, the trompette's bridge hops; with nothing held the wheel winds down and she slumps */
static void sc_gurdy(uint32_t now)
{
    uint32_t k, playing = sc.held != 0;
    int32_t x, y, w = sc.a / 256;
    sc_pt hd, H;
    int32_t push;
    static const sc_crank_k K = {Q(0.25), Q(0.3), Q(0.15), 1, Q(0.4)};
    sc_floor();
    sc_line(7, 30, 5, 44, SC_R2), sc_line(30, 30, 32, 44, SC_R2);
    sc_disc(28, 26, 8, SC_R1), sc_ring(28, 26, 8, SC_R3);
    for (k = 0; k < 6u; k++)
        sc_line(28, 26, 28 + sc_rd(7 * esper_cos(w + (int32_t)k * 60)), 26 + sc_rd(7 * esper_sin(w + (int32_t)k * 60)), SC_R2);
    sc_rect(3, 22, 33, 8, SC_R1), sc_line(3, 22, 35, 22, SC_R2), sc_line(3, 29, 35, 29, SC_R2), sc_line(35, 22, 35, 29, SC_R2);
    for (x = 6; x < 34; x += 4)
        sc_px(x, 26, playing ? SC_R2 : SC_R1);
    sc_rect(6, 14, 16, 4, SC_R1), sc_line(6, 14, 21, 14, SC_R2);
    for (k = 0; k < 7u; k++) {
        int pr = now - sc.kt[k] < 160u;
        sc_line(8 + (int32_t)k * 2, pr ? 11 : 12, 8 + (int32_t)k * 2, 13, pr ? SC_TC : SC_R3);
    }
    for (y = 16; y <= 17; y++)
        sc_line(4, y, 39, y, playing ? SC_TC : SC_R3);
    for (y = 19; y <= 20; y++)
        for (x = 4; x <= 39; x++)
            sc_px(x, y + (playing && sc_chance(16384) ? (sc_chance(32768) ? -1 : 1) : 0), playing ? SC_HOT : SC_R3);
    sc_line(39, 15, 39, 21, SC_R2);
    sc_skull(0, 15, SC_R5, 1);
    sc_px(34, 18 - (int32_t)(playing && (now / 70u) & 1u), playing ? SC_WH : SC_R4);
    if (sc.b < Q(1.15)) {                         /* wound down (under 0.02 rad a step): slumped over the handle */
        sc_fig_t f;
        H.x = Q(28) + 4 * esper_cos(w), H.y = Q(26) + 4 * esper_sin(w);
        sc_line(28, 26, sc_rd(H.x), sc_rd(H.y), SC_R3);
        f.h = P(33, 25), f.n = P(35, 27), f.hip = P(38, 36), f.kl = P(36, 40), f.kr = P(42, 40), f.fl = P(33, 44), f.fr = P(41, 44);
        f.el = P(34, 30), f.hl = H, f.er = P(35, 31), f.hr = H, f.eye = 0;
        hd = sc_girl(&f, -1);
        hd.x *= 256, hd.y *= 256;
    } else {
        H.x = Q(28) + 4 * esper_cos(w), H.y = Q(26) + 4 * esper_sin(w);
        sc_line(28, 26, sc_rd(H.x), sc_rd(H.y), SC_R3);
        H = sc_crank_girl(P(28, 26), 4, w, P(37, 34), P(33, 44), P(41, 44), -1, &K, &hd, &push);
    }
    sc_chain(sc_rd(H.x), sc_rd(H.y) + 1, 38, 44), sc_chain(42, 43, 55, 44);
    sc_candle(13, 44, now), sc_candle(22, 44, now);
    sc.c = hd.x, sc.s = hd.y;
}

/* WHEEL (the organ): six pointed pipes under a horned skull, a console of 12 keys; she throws her weight on the
 * bellows lever, chained by the ankle; a new chord snaps a down-stroke, held she keeps pumping; held pipes glow and
 * breathe puffs */
static const uint8_t SC_PX[6] = {32, 36, 40, 44, 48, 52}, SC_PT[6] = {21, 15, 10, 10, 15, 21};
static uint32_t sc_pipes(uint32_t pc)            /* the pitch classes held, as pipes (two semitones a pipe) */
{
    uint32_t i, m = 0;
    for (i = 0; i < 12u; i++)
        if ((pc >> i) & 1u)
            m |= 1u << (i / 2u);
    return m;
}
static void sc_organ(uint32_t now)
{
    uint32_t i, pipes = sc.held ? sc_pipes(sc.lt) : 0;
    int32_t a, bt, y;
    sc_pt hd, H, st;
    int32_t push;
    static const sc_crank_k K = {Q(0.1), Q(0.15), Q(0.5), 3, Q(0.25)};
    sc_floor();
    for (i = 0; i < 6u; i++) {
        int32_t x = SC_PX[i], top = SC_PT[i];
        int on = (pipes >> i) & 1u;
        sc_rect(x, top, 3, 30 - top, SC_R1);
        sc_line(x, top, x, 29, on ? SC_TC : SC_R3), sc_line(x + 2, top, x + 2, 29, on ? SC_TC : SC_R2);
        sc_px(x + 1, top - 1, on ? SC_HOT : SC_R4), sc_px(x, top, on ? SC_TC : SC_R4), sc_px(x + 2, top, on ? SC_TC : SC_R4);
        sc_px(x + 1, top + 4, SC_BK), sc_px(x, top + 4, on ? SC_HOT : SC_R4), sc_px(x + 2, top + 4, on ? SC_HOT : SC_R4);
    }
    sc_skull(41, 3, SC_R5, 1);
    for (i = 0; i < SC_NP; i++)
        if (sc_puffs[i].l) {
            int32_t l = sc_puffs[i].l;
            sc_px(sc_rd(sc_puffs[i].x) + (esper_sin(l * 52) > 160 ? 1 : esper_sin(l * 52) < -160 ? -1 : 0), sc_rd(sc_puffs[i].y),
                  l > 10 ? SC_HOT : l > 5 ? SC_TC : SC_R1);
        }
    sc_rect(31, 30, 25, 7, SC_R1), sc_line(31, 30, 55, 30, SC_R3), sc_line(31, 36, 55, 36, SC_R3);
    for (i = 0; i < 12u; i++)
        sc_px(32 + (int32_t)i * 2, 33, (pipes >> (i >> 1)) & 1u && !(i & 1u) ? SC_HOT : SC_R5);
    sc_line(33, 37, 33, 44, SC_R3), sc_line(53, 37, 53, 44, SC_R3);
    bt = 36 + sc.s * 3 / 256;
    sc_rect(25, bt, 6, 44 - bt + 1, SC_R1);
    for (y = bt + 1; y < 44; y += 2)
        sc_line(25, y, 30, y, SC_R2);
    sc_line(25, bt, 30, bt, SC_R4);
    sc_line(24, 30, 24, 44, SC_R2), sc_line(22, 44, 26, 44, SC_R2);
    a = 151 + sc.s * 52 / 256 + (sc.held ? 0 : (esper_sin((int32_t)(now * 57u / 80u % 360u)) > 0 ? 1 : -1));
    H.x = Q(24) + 9 * esper_cos(a), H.y = Q(30) + 9 * esper_sin(a);
    st.x = Q(24) - 3 * esper_cos(a), st.y = Q(30) - 3 * esper_sin(a);
    sc_line(sc_rd(st.x), sc_rd(st.y), 28, bt, SC_R3);
    sc_lineq(H, st, SC_R3), sc_px(24, 30, SC_R5);
    sc_crank_girl(P(24, 30), 9, a, P(8, 34), P(5, 44), P(12, 44), 1, &K, &hd, &push);
    sc_chain(7, 43, 23, 44), sc_candle(38, 44, now), sc_candle(46, 44, now);
    sc.c = hd.x, sc.b = hd.y;
}

/* VOICE: the mouth altar. A mouth floats in a dotted mandorla over an altar; she kneels and bows on each note,
 * rising slowly to pray; the mouth shapes the vowel VOWL says while a note sounds, breathing hot particles */
static const int8_t SC_VUP[22] = {14, 26, 13, 29, 10, 38, 15, 43, 14, 43, 8, 44, 7, 44, 16, 34, 17, 30, 15, 35, 17, 31};
static const int8_t SC_VDN[22] = {21, 40, 18, 39, 10, 39, 15, 43, 14, 43, 8, 44, 7, 44, 22, 42, 26, 43, 21, 43, 26, 44};
static const uint8_t SC_VOW[6][3] = {{14, 9, 0}, {18, 4, 1}, {17, 2, 1}, {10, 10, 0}, {7, 6, 0}, {17, 0, 0}};   /* A E I O U, shut */
#define SC_MX 40
#define SC_MY 21
static void sc_mouth(int32_t w, int32_t h, int teeth, int glow)   /* w, h Q8 */
{
    int32_t rx = w / 2, ry = h / 2, up = ry + Q(3), dn = ry + Q(2), orx = rx + Q(2), y, x, hx;   /* (the upper lip full,
                                                   * the lower one two rows slimmer) */
    uint32_t lip = glow ? SC_R3 : SC_R2, edge = glow ? SC_R2 : SC_R1;
    for (y = -sc_ceil(up); y <= sc_ceil(dn); y++) {   /* (pointed at the corners: the width falls straight off the
                                                       * middle line, then rounds; its ends a shade darker) */
        int32_t o = y < 0 ? up : dn, u = (y < 0 ? -y : y) * 65536 / (o ? o : 1);
        hx = u >= 256 ? 0 : orx * (256 - (110 * u >> 8) - (146 * u * u >> 16)) >> 8;
        if (hx <= 0)
            continue;
        for (x = -sc_rd(hx); x <= sc_rd(hx); x++)
            sc_px(SC_MX + x, SC_MY + y, lip);
    }
    sc_px(SC_MX - sc_rd(orx) - 1, SC_MY, lip), sc_px(SC_MX + sc_rd(orx) + 1, SC_MY, lip);   /* (the corners' points) */
    sc_px(SC_MX, SC_MY - sc_rd(up), SC_BG), sc_px(SC_MX, SC_MY - sc_rd(up) + 1, lip);
    sc_px(SC_MX - 3, SC_MY - sc_rd(up) - 1, lip), sc_px(SC_MX + 3, SC_MY - sc_rd(up) - 1, lip);
    if (h < Q(0.8)) {
        sc_line(SC_MX - sc_rd(rx), SC_MY, SC_MX + sc_rd(rx), SC_MY, SC_R1);
        sc_px(SC_MX - sc_rd(rx) - 1, SC_MY, SC_R1), sc_px(SC_MX + sc_rd(rx) + 1, SC_MY, SC_R1);
    } else {
        for (y = -sc_ceil(ry); y <= sc_ceil(ry); y++) {
            int32_t in = ry * ry - y * 256 * y * 256;
            hx = in > 0 ? rx * (int32_t)sc_isqrt((uint32_t)in) / ry : 0;
            for (x = -sc_rd(hx); x <= sc_rd(hx); x++)
                sc_px(SC_MX + x, SC_MY + y, SC_BK);
        }
        if (teeth)
            for (x = -sc_rd(rx * 7 / 10); x <= sc_rd(rx * 7 / 10); x++)
                sc_px(SC_MX + x, SC_MY - ry / 256, x % 3 ? SC_R5 : SC_R3);
        else if (h > Q(5))
            for (x = -2; x <= 2; x++)
                sc_px(SC_MX + x, SC_MY + ry / 256 - 1, SC_R2);
    }
    for (x = -2; x <= 2; x++)                     /* the bottom lip's shine, its crevice in the middle */
        sc_px(SC_MX + x, SC_MY + sc_rd(ry) + 1, x ? SC_HOT : edge);
    sc_px(SC_MX - 1, SC_MY - sc_rd(ry) - 1, SC_HOT), sc_px(SC_MX + 2, SC_MY - sc_rd(ry) - 1, SC_HOT);
}
/* SOLMIZED: the shape notes (5 x 5: do a triangle up, re a bowl, mi a diamond, fa a right triangle, sol round, la
 * square, ti a cone), rising over her head and fading; the ison a light going round the mandorla for each drone, the
 * fifth's 3:2 the root's, the octave under's 1:2 (they turn as the drones' pitches do) */
static const char *const SC_SHAPE[7] = {
    "..#.. .###. .###. ##### #####", "##### ##### ##### .###. .....", "..#.. .###. ##### .###. ..#..",
    "#.... ##... ###.. ####. #####", ".###. ##### ##### ##### .###.", "####. ####. ####. ####. .....",
    ".###. ##### ##### .###. ..#.."};
static void sc_solmi(uint32_t now)
{
    static const uint8_t SPD[3] = {2, 3, 1};
    const sm_t *s = sm_of(TSEL);
    uint32_t i, j, msk;
    if (!eng_mem_is(TSEL, 3u))
        return;
    msk = SM_ISO_M[clamp(TSEL->p[P_E7], 0, SMI_N_ - 1)];
    if (msk && s->iamp > 400)
        for (j = 0; j < 3u; j++)
            if ((msk >> j) & 1u) {
                int32_t a = (int32_t)((now * SPD[j] / 22u + j * 120u) % 360u);
                for (i = 4u; i-- > 0u;) {         /* (its tail, then the light: 2 x 2) */
                    int32_t b = (a + 360 - (int32_t)i * 7) % 360, x = SC_MX + sc_rd(16 * esper_cos(b)), y = SC_MY + 1 + sc_rd(16 * esper_sin(b));
                    if (i)
                        sc_px(x, y, i == 1u ? SC_TC : SC_R3);
                    else
                        sc_rect(x - 1, y - 1, 2, 2, SC_HOT);
                }
            }
    for (i = 0; i < SC_NP; i++)
        if (sc_notes[i].l) {
            const char *m = SC_SHAPE[sc_notes[i].k % 7u];
            uint32_t l = sc_notes[i].l, c = l > 56u ? SC_HOT : l > 30u ? SC_TC : l > 12u ? SC_R3 : SC_R2;
            int32_t x = sc_rd(sc_notes[i].x) - 2, y = sc_rd(sc_notes[i].y) - 2, r, k;
            for (r = 0; r < 5; r++)
                for (k = 0; k < 5; k++)
                    if (m[r * 6 + k] == '#')
                        sc_px(x + k, y + r, c);
        }
}
static sc_pt sc_stand(int32_t hx, int32_t d, sc_pt h1, sc_pt h2, int32_t lean, int wince);   /* (below) */
static void sc_head_out(sc_pt h);
static uint8_t sc_vox_stand, sc_mirror;          /* (ESPER: CHOIR: she stands and sways; the window mirrored) */
static void sc_vox(uint32_t now)
{
    uint32_t singing = sc.held != 0, since = now - sc.t, i;
    int32_t a, tr;
    sc_fig_t f;
    sc_pt hp;
    int32_t *jp = &f.h.x;
    sc_floor();
    for (a = 0; a < 360; a += 4) {                /* the mandorla: two arcs, 2 px apart */
        int32_t x1 = Q(SC_MX - 1) + 15 * esper_cos(a), y1 = Q(SC_MY + 1) + 15 * esper_sin(a);
        int32_t x2 = Q(SC_MX + 1) + 15 * esper_cos(a);
        if (x1 >= Q(SC_MX) - 128)
            sc_px(sc_rd(x1), sc_rd(y1), singing ? SC_HOT : SC_R2);
        if (x2 <= Q(SC_MX) + 128)
            sc_px(sc_rd(x2), sc_rd(y1), singing ? SC_HOT : SC_R2);
    }
    for (a = 0; a < 360; a += 60)
        sc_px(SC_MX + sc_rd(17 * esper_cos(a)), SC_MY + 1 + sc_rd(16 * esper_sin(a)), singing && (now / 120u) & 1u ? SC_HOT : SC_R3);
    sc_mouth(sc.a + (singing && since > 250u ? esper_sin((int32_t)(now * 57u / 45u % 360u)) * 6 / 10 : 0), sc.b,
             SC_VOW[sc.lp][2], singing);
    for (i = 0; i < SC_NP; i++)
        if (sc_puffs[i].l)
            sc_px(sc_rd(sc_puffs[i].x), sc_rd(sc_puffs[i].y), sc_puffs[i].l > 8 ? SC_HOT : SC_TC);
    if (TSEL->eng_req % NENGINES == 3u)
        sc_solmi(now);
    sc_rect(27, 37, 27, 8, SC_R2), sc_line(26, 37, 54, 37, SC_R3);
    sc_rect(33, 38, 15, 7, SC_R1);
    for (a = 33; a < 48; a += 2)
        sc_px(a, 44, SC_R2);
    sc_skull(38, 39, SC_R5, 0);
    sc_candle(29, 36, now), sc_candle(51, 36, now), sc_candle(3, 44, now);
    if (sc_vox_stand) {                           /* CHOIR: she stands before it and sways while it sings, a hand
                                                   * lifted to the mouth */
        int32_t sw = singing ? esper_sin((int32_t)(now * 9u / 50u % 360u)) : 0;   /* (Q8: +-1 px) */
        sc_fig_t g;                               /* (a doll's stance: feet together, the arms down and a little out
                                                   * from the dress; the sway in her head and shoulders) */
        g.h = P(16, 20), g.h.x += sw * 2;
        g.n = P(16, 24), g.n.x += sw;
        g.hip = P(16, 33);
        g.kl = P(15, 39), g.kr = P(17, 39), g.fl = P(15, 43), g.fr = P(17, 43);
        g.el = P(13, 28), g.el.x += sw, g.hl = P(12, 32), g.hl.x += sw / 2;
        g.er = P(19, 28), g.er.x += sw, g.hr = P(20, 32), g.hr.x += sw / 2;
        g.eye = 1;
        sc_head_out(sc_girl(&g, 1));
        return;
    }
    tr = sc.s < Q(0.1) ? (int32_t)((now / 90u) & 1u) : 0;
    for (i = 0; i < 11u; i++) {                   /* the pose: kneeling .. bowed, by sc.s */
        jp[2 * i] = Q(SC_VUP[2 * i]) + (Q(SC_VDN[2 * i]) - Q(SC_VUP[2 * i])) * sc.s / 256;
        jp[2 * i + 1] = Q(SC_VUP[2 * i + 1]) + (Q(SC_VDN[2 * i + 1]) - Q(SC_VUP[2 * i + 1])) * sc.s / 256;
    }
    f.h.y += tr * 256;
    f.eye = !(sc.s > Q(0.3) || singing);
    hp = sc_girl(&f, 1);
    sc.c = hp.x * 256, sc.rt = (uint32_t)(hp.y * 256);
}

/* NOISE: the haunted tube TV, oversized, front-facing with a sliver of side; she smacks it on each note (it jolts,
 * sparks), twists the channel dial while the note holds; 1 px static always, FREQ its smear (low: streaks down the
 * columns), a dark line rolling; ~30 % of notes a face in the static; idle she sits hugging her knees */
static void sc_tv(uint32_t now)
{
    uint32_t on = sc.held != 0, since = now - sc.t;
    int smack = since < 170u, ghost = now - sc.ghost < 420u && ((now - sc.ghost) / 60u) % 3u != 2u;
    int32_t s = smack ? (sc_chance(32768) ? -1 : 1) : 0, x, y, br, smear, dial = sc.a / 256;
    sc_fig_t f;
    sc_pt hp;
    sc_floor();
    sc_line(3, 30, 0, 44, SC_R2);
    for (y = 8; y <= 44; y++) {                   /* the side, stepped where the tube's back tapers */
        int32_t x0 = y >= 17 && y <= 35 ? 3 : y >= 13 && y <= 39 ? 5 : y >= 10 && y <= 42 ? 7 : 9;
        for (x = x0; x < 9; x++)
            sc_px(x + s, y, SC_R1);
        sc_px(x0 + s, y, SC_R2);
    }
    for (y = 20; y <= 32; y += 2)
        sc_line(4 + s, y, 7 + s, y, SC_BK);
    sc_rect(9 + s, 8, 30, 37, SC_R2);
    sc_line(9 + s, 8, 38 + s, 8, SC_R3), sc_line(9 + s, 8, 9 + s, 44, SC_R3), sc_line(38 + s, 8, 38 + s, 44, SC_R2), sc_line(9 + s, 44, 38 + s, 44, SC_R1);
    sc_rect(11 + s, 10, 24, 22, SC_R1);
    sc_line(11 + s, 10, 34 + s, 10, SC_R2), sc_line(11 + s, 10, 11 + s, 31, SC_R2);
    sc_line(12 + s, 11, 12 + s, 30, SC_R4);
    br = 31 + sc.amp * 141 / 256 + (smack ? 90 : 0);  /* (/256) */
    smear = (127 - trk[sc.tr].p[P_E2]) * 192 / 127;   /* FREQ low: streaks (/256) */
    for (x = 13; x <= 33; x++) {
        uint32_t prev = 0xFF;
        for (y = 11; y <= 30; y++) {
            uint32_t c, r;
            if ((x == 13 || x == 33) && (y == 11 || y == 30))
                continue;
            r = sc_rand();
            if (prev != 0xFF && (int32_t)(r & 255u) < smear)
                c = prev;
            else {
                int32_t q = (int32_t)((r >> 8) & 255u);
                c = q < br * 45 / 100 ? SC_R5 : q < br ? SC_R3 : SC_R1;
            }
            prev = c;
            if (y - 11 == sc.b / 256)
                c = SC_BK;
            if (ghost) {
                int32_t dx = x - 23, dy2 = 2 * y - 41;
                if (dx * dx * 306 + dy2 * dy2 * 46 < 14132 && (r >> 16 & 255u) < 166u)
                    c = SC_R5;
                if (((x >= 19 && x <= 21) || (x >= 25 && x <= 27)) && (y == 18 || y == 19))
                    c = SC_BK;
                if (x >= 22 && x <= 24 && y >= 23 && y <= 25)
                    c = SC_BK;
            }
            sc_px(x + s, y, c);
        }
    }
    sc_px(31 + s, 12, SC_R5), sc_px(30 + s, 12, SC_R4), sc_px(31 + s, 13, SC_R4);
    sc_ring(37 + s, 20, 1, SC_R4), sc_px(37 + s + (esper_cos(dial) > 128) - (esper_cos(dial) < -128), 20 + (esper_sin(dial) > 128) - (esper_sin(dial) < -128), SC_R5);
    sc_ring(37 + s, 26, 1, SC_R3), sc_px(36 + s, 25, SC_R5);
    for (y = 34; y <= 41; y++)
        for (x = 12; x <= 20; x++)
            if (!((x + y) & 1))
                sc_px(x + s, y, SC_R1);
    sc_line(24 + s, 37, 34 + s, 37, SC_R1), sc_line(24 + s, 38, 34 + s, 38, SC_R3);
    {
        int32_t aj = on ? sc_sinr((int32_t)now, 50) : 0;
        sc_line(24 + s, 7, 16 + aj, 0, SC_R4), sc_line(24 + s, 7, 32 - aj, 0, SC_R4);
        sc_px(24 + s, 6, SC_R5), sc_px(23 + s, 7, SC_R3), sc_px(25 + s, 7, SC_R3);
    }
    sc_candle(11 + s, 7, now), sc_candle(37 + s, 7, now);
    if (!on && since > 400u) {                    /* idle: sitting, hugging her knees */
        int32_t tr = (int32_t)((now / 90u) & 1u);
        f.h = P(46, 30 + tr), f.n = P(47, 33 + tr), f.hip = P(49, 41), f.kl = P(44, 37), f.kr = P(45, 38), f.fl = P(43, 43);
        f.fr = P(44, 44), f.el = P(46, 36), f.hl = P(44, 37), f.er = P(47, 37), f.hr = P(44, 38), f.eye = 1;
    } else {                                      /* smacking the set, or twisting the dial */
        int32_t d = -1, deg = smack ? 34 : 29;   /* (0.6, 0.5 rad) */
        sc_pt hip = P(46, 34), sh, H1, H2, s1, hl;
        sh.x = hip.x + d * 9 * esper_sin(deg), sh.y = hip.y - 9 * esper_cos(deg);
        f.h.x = sh.x + d * 7 * esper_sin(deg * 6 / 10) / 2 + d * 128, f.h.y = sh.y - 7 * esper_cos(deg * 6 / 10) / 2;
        if (smack)
            H1 = P(39 + s, 16), H2 = P(45, 31);
        else {
            H1.x = Q(36.5) + esper_cos(dial) * 8 / 10, H1.y = Q(20) + esper_sin(dial) * 8 / 10;
            H2 = P(39, 30);
        }
        s1.x = sh.x, s1.y = sh.y + 256, hl.x = hip.x, hl.y = hip.y + 512;
        f.n = sh, f.hip = hip, f.fl = P(42, 44), f.fr = P(49, 44);
        f.kl = sc_ik(hl, f.fl, Q(6), Q(6), 1, d), f.kr = sc_ik(hl, f.fr, Q(6), Q(6), 1, d);
        f.el = sc_ik(sh, H1, Q(5.5), Q(5.5), smack ? 2 : 0, d), f.hl = H1;
        f.er = sc_ik(s1, H2, Q(5), Q(5.5), 0, d), f.hr = H2, f.eye = !smack;
    }
    hp = sc_girl(&f, -1);
    sc_chain(sc_rd(f.fr.x) + 1, 43, 39, 44);
    if (smack && since < 60u)
        for (x = 0; x < 4; x++)
            sc_px(38 + sc_r(3), 12 + sc_r(7), SC_HOT);
    sc.c = hp.x * 256, sc.rt = (uint32_t)(hp.y * 256);
}

/* ---- the placeholders (2026-11-20): the other engines, the same girl at the same kind of labour ---- */
/* standing at hip (hx, 34) facing d, leaning lean degrees, both hands to h1 / h2 (IK), feet planted (sc_step px of
 * stride while she walks); her head */
static int32_t sc_step;
static sc_pt sc_shoulder(int32_t hx, int32_t d, int32_t lean)
{
    sc_pt n;
    n.x = Q(hx) + d * 9 * esper_sin(lean), n.y = Q(34) - 9 * esper_cos(lean);
    return n;
}
static sc_pt sc_reach(sc_pt s, sc_pt t, int32_t len)   /* t, or as near it as an arm of len (Q8) from s gets */
{
    int32_t dx = t.x - s.x, dy = t.y - s.y, D = (int32_t)sc_isqrt((uint32_t)(dx * dx + dy * dy));
    if (D > len)
        t.x = s.x + dx * len / D, t.y = s.y + dy * len / D;
    return t;
}
static sc_pt sc_stand(int32_t hx, int32_t d, sc_pt h1, sc_pt h2, int32_t lean, int wince)
{
    sc_fig_t f;
    sc_pt hip = P(hx, 34), hl = P(hx, 36), s1;
    f.hip = hip;
    f.n.x = hip.x + d * 9 * esper_sin(lean), f.n.y = hip.y - 9 * esper_cos(lean);
    f.h.x = f.n.x + d * 7 * esper_sin(lean * 6 / 10) / 2 + d * 128, f.h.y = f.n.y - 7 * esper_cos(lean * 6 / 10) / 2;
    s1.x = f.n.x, s1.y = f.n.y + 256;
    f.fl = P(hx - 3 + sc_step, 44 - (sc_step > 0)), f.fr = P(hx + 4 - sc_step, 44 - (sc_step < 0));
    f.kl = sc_ik(hl, f.fl, Q(6), Q(6), 1, d), f.kr = sc_ik(hl, f.fr, Q(6), Q(6), 1, d);
    f.el = sc_ik(f.n, h1, Q(5.5), Q(5.5), 0, d), f.hl = h1;
    f.er = sc_ik(s1, h2, Q(5), Q(5.5), 0, d), f.hr = h2;
    f.eye = !wince;
    return sc_girl(&f, d);
}
static void sc_head_out(sc_pt h) { sc.c = h.x * 256, sc.rt = (uint32_t)(h.y * 256); }   /* (her sweat) */

/* ANALOG: the switchboard, as wide as the window, the jacks at her height. Each note she steps along the board to the
 * note's jack (15: five columns, three rows) and plugs a cord in: it sparks and its lamp burns; the last three cords
 * stay patched, hanging to the desk; her iron collar is wired into the desk's end. sc.s her hip (Q8), sc.keys[0..2]
 * the patched jacks (+1, newest first), sc.keys[3] a plug on its way, sc.kt[0] when it went in */
#define SC_JX(j) (10 + (int32_t)((j) % 5u) * 9)
#define SC_JY(j) (16 + (int32_t)((j) / 5u) * 5)
static int32_t sc_analog_hip(void) { return Q(SC_JX(sc.lp % 15u) > 13 ? SC_JX(sc.lp % 15u) - 6 : 7); }
static void sc_analog_plug(uint32_t now)         /* (a step) she walks to the jack; at it, it goes in */
{
    int32_t tgt = sc_analog_hip(), d = tgt - sc.s;
    if (!sc.s)
        sc.s = Q(22);
    sc.s += d / 5 + (d > 0) - (d < 0);
    if (sc.keys[3] && (d < 0 ? -d : d) < Q(1.5)) {
        sc.keys[3] = 0, sc.kt[0] = now;
        if (sc.keys[0] != sc.lp % 15u + 1u)
            sc.keys[2] = sc.keys[1], sc.keys[1] = sc.keys[0], sc.keys[0] = (uint8_t)(sc.lp % 15u + 1u);
    }
}
static void sc_analog(uint32_t now)
{
    int32_t k, j = (int32_t)(sc.lp % 15u), jx = SC_JX(j), jy = SC_JY(j), in = (int32_t)(now - sc.kt[0]);
    int32_t hx = sc_rd(sc.s ? sc.s : Q(22)), walk = sc.s && (sc.s - sc_analog_hip() > Q(1) || sc_analog_hip() - sc.s > Q(1));
    int reach = sc.keys[3] || in < 260;
    sc_pt hd, s0, h1, h2;
    sc_floor();
    sc_rect(3, 4, 51, 30, SC_R1);                 /* the board */
    sc_line(3, 4, 53, 4, SC_R3), sc_line(3, 4, 3, 33, SC_R3), sc_line(53, 4, 53, 33, SC_R2);
    for (k = 6; k < 52; k += 2)
        sc_px(k, 10, SC_R2);                      /* the designation strip */
    sc_skull(26, 0, SC_R5, 1);
    for (k = 0; k < 15; k++) {                    /* the jacks, a lamp over each */
        int32_t x = SC_JX(k), y = SC_JY(k), pat = sc.keys[0] == k + 1 || sc.keys[1] == k + 1 || sc.keys[2] == k + 1;
        uint32_t lamp = sc.keys[0] == k + 1 && in < 700 ? SC_HOT : pat ? SC_R4 : SC_R2;
        sc_px(x, y, SC_BK), sc_px(x - 1, y, SC_R3), sc_px(x + 1, y, SC_R3);
        sc_px(x, y - 2, lamp);
    }
    for (k = 2; k >= 0; k--)                      /* the patched cords, hanging to the desk */
        if (sc.keys[k]) {
            uint32_t q = sc.keys[k] - 1u;
            int32_t x = SC_JX(q), y = SC_JY(q);
            sc_line(x, y + 1, x + 1, 32, k ? SC_R3 : SC_TC);
        }
    sc_rect(1, 33, 54, 3, SC_R2), sc_line(1, 33, 54, 33, SC_R3);   /* the desk, its plugs */
    for (k = 4; k < 54; k += 4)
        sc_px(k, 34, SC_R4);
    sc_line(3, 36, 3, 44, SC_R2), sc_line(52, 36, 52, 44, SC_R2);
    sc_step = walk ? ((now / 90u) & 1u ? 2 : -2) : 0;
    s0 = sc_shoulder(hx, 1, reach ? 12 : 5);
    if (reach) {
        h1 = sc_reach(s0, P(jx, jy), Q(10));
        h2 = sc_reach(s0, P(jx - 2, jy + 3), Q(9));
    } else
        h1 = P(hx + 6, 33), h2 = P(hx + 5, 34);   /* resting on the desk */
    hd = sc_stand(hx, 1, h1, h2, reach ? 12 : 5, reach && in < 120);
    sc_step = 0;
    if (sc.keys[3])                                /* the cord in her hand, from the desk */
        sc_line(sc_rd(h1.x), sc_rd(h1.y) + 1, sc_rd(h1.x) + 2, 33, SC_TC);
    sc_line(hd.x - 1, hd.y + 4, hx - 3, 33, SC_R4);   /* her collar's wire, into the desk behind her */
    if (in < 80)
        for (k = 0; k < 3; k++)
            sc_px(jx - 1 + sc_r(3), jy - 1 + sc_r(3), SC_HOT);
    sc_candle(8, 44, now), sc_candle(47, 44, now);
    sc_head_out(hd);
}
/* PHASE: she floats cross-legged over the ritual circle, eyes shut; above her a wave bends (the phase distorted),
 * harder on each note; she weeps on the hits */
static void sc_phase(uint32_t now)
{
    int32_t x, since = (int32_t)(now - sc.t), lift = sc.held ? 3 + (int32_t)((now / 300u) & 1u) : 0, bend = sc.amp * 50 / 256 + 10;
    int32_t py = -1, cy = 30 - lift;
    sc_fig_t f;
    sc_pt hd;
    sc_floor();
    for (x = 0; x < 360; x += 20)                 /* the circle on the floor, candles round it */
        sc_px(28 + sc_rd(20 * esper_cos(x)), 42 + sc_rd(3 * esper_sin(x)), SC_R2);
    sc_candle(9, 43, now), sc_candle(47, 43, now), sc_candle(16, 41, now), sc_candle(40, 41, now);
    for (x = 8; x <= 48; x++) {                   /* the bent wave */
        int32_t ph = (x * 18 + (int32_t)(now / 6u)) % 360, y = 9 + sc_rd(5 * esper_sin(ph + bend * esper_sin(ph) / 256));
        if (py >= 0)
            sc_line(x - 1, py, x, y, since < 200 ? SC_HOT : SC_TC);
        py = y;
    }
    f.h = P(28, cy - 10), f.n = P(28, cy - 7), f.hip = P(28, cy + 1), f.eye = 0;   /* lotus: knees out, hands joined */
    f.kl = P(22, cy + 4), f.kr = P(34, cy + 4), f.fl = P(31, cy + 5), f.fr = P(25, cy + 5);
    f.el = P(24, cy - 2), f.hl = P(28, cy - 3), f.er = P(32, cy - 2), f.hr = P(28, cy - 3);
    if (since < 140)
        f.h.x += 256;                             /* the jolt */
    hd = sc_girl(&f, 1);
    if (lift)
        sc_line(24, cy + 7, 32, cy + 7, SC_R2);
    if (since < 60 && sc_chance(32768))
        sc_add(sc_drops, Q(hd.x + 1), Q(hd.y + 1), 0, 0, 20, 0);
    sc.c = (hd.x + 1) * 256, sc.rt = (uint32_t)((hd.y + 1) * 256);
}
/* SAMPLE: the hamster wheel belted to a reel-to-reel deck; she runs while a note sounds (a four-pose stride kept in
 * step with the wheel), the belt and the reels turn, the tape runs past the glowing head, winding from the left reel
 * onto the right (sc.b); she slumps when it stops */
static const int8_t SC_RUN[4][16] = {           /* the limbs, (x, y) each: kl fl kr fr el hl er hr */
    {23, 36, 25, 41, 15, 36, 13, 39, 18, 29, 16, 32, 24, 28, 26, 26},
    {21, 37, 20, 41, 23, 34, 20, 38, 20, 29, 20, 32, 22, 29, 23, 31},
    {15, 36, 13, 39, 23, 36, 25, 41, 24, 28, 26, 26, 18, 29, 16, 32},
    {23, 34, 20, 38, 21, 37, 20, 41, 22, 29, 23, 31, 20, 29, 20, 32},
};
static void sc_sample(uint32_t now)
{
    int32_t w = sc.a / 256, k, run = sc.held != 0, fr = (w / 30) & 3, bob = fr & 1, p = sc.b >> 4, i;
    sc_pt hd;
    sc_fig_t f;
    sc_floor();
    sc_line(20, 30, 13, 44, SC_R1), sc_line(20, 30, 27, 44, SC_R1);   /* the wheel's A-frame */
    sc_ring(20, 30, 13, SC_R3), sc_ring(20, 30, 12, SC_R2);
    for (k = 0; k < 12; k++)                       /* the rungs */
        sc_px(20 + sc_rd(12 * esper_cos(w + k * 30)), 30 + sc_rd(12 * esper_sin(w + k * 30)), k % 3 ? SC_R4 : SC_R5);
    sc_disc(20, 30, 1, SC_R3);
    sc_rect(33, 3, 22, 17, SC_R1);                /* the deck */
    sc_line(33, 3, 54, 3, SC_R3), sc_line(33, 3, 33, 19, SC_R2), sc_line(54, 3, 54, 19, SC_R2), sc_line(33, 19, 54, 19, SC_R3);
    sc_line(43, 20, 43, 44, SC_R2), sc_line(45, 20, 45, 44, SC_R2), sc_line(40, 44, 48, 44, SC_R2);
    for (k = 0; k < 2; k++) {                     /* the reels: the tape on them, three spokes turning */
        int32_t x = 38 + k * 11, pk = k ? 1 + p * 3 / 16 : 4 - p * 3 / 16, a;
        sc_disc(x, 10, pk, SC_R2);
        sc_ring(x, 10, 5, SC_R4);
        for (a = 0; a < 3; a++)
            sc_line(x, 10, x + sc_rd(4 * esper_cos(w * 2 + (int32_t)a * 120)), 10 + sc_rd(4 * esper_sin(w * 2 + (int32_t)a * 120)),
                    a ? SC_R3 : SC_R5);
        sc_px(x, 10, SC_WH);
    }
    sc_line(38, 15, 43, 17, run ? SC_TC : SC_R3), sc_line(44, 17, 49, 15, run ? SC_TC : SC_R3);   /* the tape, the head */
    sc_rect(42, 16, 3, 2, run && (now / 60u) & 1u ? SC_HOT : SC_R4);
    for (i = 0; i <= 18; i++) {                   /* the belt, both runs, its dashes moving with the wheel */
        uint32_t c = (i + (uint32_t)w / 8u) % 3u ? SC_R2 : SC_R4;
        sc_px(22 + i * 14 / 18, 17 - i * 11 / 18, c);        /* the wheel's top to the reel's top */
        sc_px(32 + i * 5 / 18, 25 - i * 11 / 18, c);         /* the wheel's side to the reel's foot */
    }
    if (run) {                                    /* running: four poses, a step every 30 degrees of the wheel */
        const int8_t *R = SC_RUN[fr];
        f.h = P(23, 22 - bob), f.n = P(21, 25 - bob), f.hip = P(19, 32), f.eye = 1;
        f.kl = P(R[0], R[1]), f.fl = P(R[2], R[3]), f.kr = P(R[4], R[5]), f.fr = P(R[6], R[7]);
        f.el = P(R[8], R[9]), f.hl = P(R[10], R[11]), f.er = P(R[12], R[13]), f.hr = P(R[14], R[15]);
    } else {                                      /* slumped in it */
        f.h = P(17, 36), f.n = P(18, 38), f.hip = P(22, 41), f.eye = 0;
        f.fl = P(27, 41), f.fr = P(28, 42), f.kl = P(25, 38), f.kr = P(26, 39);
        f.el = P(19, 41), f.hl = P(21, 42), f.er = P(20, 41), f.hr = P(22, 42);
    }
    hd = sc_girl(&f, 1);
    sc_candle(31, 44, now), sc_candle(53, 44, now);
    sc_head_out(hd);
}

/* TRIO: the engine as it runs. Three spirit jars, the three oscillators, each showing its own wave as the engine makes
 * it (eng_trio.c: WAVE's set, INT2 / INT3 the jars' periods, PW, the AND waves, the noise held 16 times a cycle): the
 * RING a chain from jar 3 to jar 1 (jar 1's wave flips where jar 3's is in its top half; a jar 3 that only modulates
 * dim), SYNC a bolt between jars 1 and 2 (jar 2's wave restarts where jar 1's does). The three pour into the cauldron,
 * the filter: MODE its rune, CUT the fire under it, RES how hard it froths; she stirs it. The waves scroll while a note
 * sounds. sc.a the scroll (Q8 px), sc.s the stir (degrees), sc.b the noise's seed (a note's) */
static const uint16_t SC_SEMI[12] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732};
static uint32_t sc_semi_inc(uint32_t inc, int32_t s)   /* inc up s semitones */
{
    int32_t o = s >= 0 ? s / 12 : -((11 - s) / 12);
    uint64_t v = (uint64_t)inc * SC_SEMI[s - o * 12] >> 12;
    return (uint32_t)(o >= 0 ? (o > 3 ? v << 3 : v << o) : v >> (-o > 8 ? 8 : -o));
}
static int32_t sc_trio_wave(uint32_t w, uint64_t c, const trio_pw_t *q)   /* c: cycles, Q32 */
{
    if (w == TW_NOI) {                            /* held for 1/16 of a cycle */
        uint32_t h = (uint32_t)(c >> 28) * 2654435761u ^ (uint32_t)sc.b;
        h ^= h >> 15, h *= 2246822519u, h ^= h >> 13;
        return (int32_t)(h >> 16) - 32768;
    }
    return trio_naive(w, (uint32_t)c, q);
}
static void sc_trio(uint32_t now)
{
    static const char *const RUNE[4] = {"xxx...x....x", "..x..x.xx..x", "..xxx.x.x...", "x..x.x.x..x."};   /* LP BP HP NOT, 4 x 3 */
    const int16_t *p = TSEL->p;
    const trio_set_t *ws = &TRIO_SETS[(uint32_t)p[P_E0] & 15u];
    uint32_t ring = ws->flags & TRIO_RING, sync = ws->flags & TRIO_SYNC, inc[3], mode = (uint32_t)p[P_E4] & 3u;
    int32_t k, i, on = sc.held != 0, since = (int32_t)(now - sc.t), cut = clamp(p[P_E5], 0, 127), res = clamp(p[P_E6], 0, 127);
    trio_pw_t q;
    sc_pt hd, T, E;
    sc_floor();
    q.pw = (uint32_t)clamp(p[P_E7] << 8, 768, 32000) << 17, q.pdc = q.psm = 0;   /* (the shape's 64 put back) */
    inc[0] = 0x20000000u;                         /* jar 1: a cycle every 8 px */
    inc[1] = sc_semi_inc(inc[0], clamp(p[P_E1], -36, 36)), inc[2] = sc_semi_inc(inc[0], clamp(p[P_E2], -36, 36));
    for (k = 0; k < 3; k++) {                     /* the jars */
        int32_t cx = 7 + k * 12, live = ws->g[k] != 0, dim = !live && !(k == 2 && ring), py = -1;
        uint32_t c = dim ? SC_R1 : !live ? SC_R2 : !on ? SC_R3 : since < 120 ? SC_HOT : SC_TC;
        sc_rect(cx - 4, 5, 9, 12, SC_R1);
        sc_line(cx - 3, 3, cx + 3, 3, SC_R3), sc_px(cx - 4, 4, SC_R3), sc_px(cx + 4, 4, SC_R2), sc_px(cx, 2, SC_R4);
        sc_line(cx - 5, 5, cx - 5, 16, SC_R3), sc_line(cx + 5, 5, cx + 5, 16, SC_R2), sc_line(cx - 5, 17, cx + 5, 17, SC_R4);
        if (dim) {                                /* an empty jar: dust */
            sc_px(cx - 2, 16, SC_R2), sc_px(cx + 1, 16, SC_R2);
            continue;
        }
        for (i = 0; i < 9; i++) {
            uint64_t u = (uint64_t)(Q(i) + sc.a), c1 = u * inc[0] >> 8, cw;
            int32_t v, y;
            if (k == 1 && sync)                   /* restarted with jar 1's every cycle */
                cw = (c1 & 0xFFFFFFFFu) * (inc[1] >> 8) / (inc[0] >> 8);
            else
                cw = u * inc[k] >> 8;
            v = sc_trio_wave(ws->w[k], cw, &q);
            if (k == 0 && ring && ((u * inc[2] >> 8) & 0x80000000u))
                v = -v;
            y = 11 - v * 5 / 32768;
            sc_line(cx - 4 + i, py < 0 ? y : py, cx - 4 + i, y, c);
            py = y;
        }
    }
    if (ring) {                                   /* the chain, jar 3 to jar 1 */
        sc_chain(31, 1, 7, 1);
        if (on && (now / 80u) & 1u)
            sc_px(19, 1, SC_HOT);
    }
    if (sync) {                                   /* the bolt, jar 1 to jar 2 */
        uint32_t c = on && (now / 60u) & 1u ? SC_HOT : SC_R4;
        sc_px(12, 9, c), sc_px(13, 10, c), sc_px(12, 11, c), sc_px(13, 12, c);
    }
    for (k = 0; k < 3; k++) {                     /* the three pouring in */
        int32_t x0 = 7 + k * 12, x1 = 15 + k * 4;
        for (i = 0; i <= 10; i++) {
            int32_t x = x0 + (x1 - x0) * i / 10, y = 18 + i;
            if (ws->g[k] && on && (i + (int32_t)(now / 50u)) % 3 == 0)
                sc_px(x, y, SC_TC);
            else if (!(i & 1))
                sc_px(x, y, SC_R1);
        }
    }
    for (i = 0; i <= 10; i++) {                   /* the cauldron */
        int32_t y = 30 + i, hw = 9 - i * i / 14;
        sc_line(19 - hw, y, 19 + hw, y, SC_R2), sc_px(19 - hw, y, SC_R3), sc_px(19 + hw, y, SC_R3);
    }
    sc_line(9, 29, 29, 29, SC_R4);
    for (i = 0; i < 12; i++)                      /* (MODE's rune) */
        if (RUNE[mode][i] == 'x')
            sc_px(17 + i % 4, 33 + i / 4, SC_R5);
    for (i = 10; i <= 28; i++)                    /* the froth: RES */
        if (sc_chance((uint32_t)(on ? 6000 + res * 300 : 1500)))
            sc_px(i, 28 - (res > 80 && sc_chance(32768)), on ? SC_HOT : SC_R3);
    sc_line(12, 40, 11, 44, SC_R3), sc_line(26, 40, 27, 44, SC_R3);
    for (i = 14; i <= 24; i++) {                  /* the fire: CUT */
        int32_t h = 1 + cut * 4 / 127 - sc_r(2), y;
        for (y = 0; y < h; y++)
            sc_px(i, 44 - y, y == h - 1 ? SC_HOT : SC_TC);
    }
    for (i = 0; i < SC_NP; i++)                   /* the bubbles */
        if (sc_puffs[i].l)
            sc_px(sc_rd(sc_puffs[i].x), sc_rd(sc_puffs[i].y), sc_puffs[i].l > 6 ? SC_TC : SC_R3);
    T.x = Q(35) + 2 * esper_cos(sc.s), T.y = Q(23) + esper_sin(sc.s);   /* the paddle: its top in her hands */
    E.x = Q(23) - 3 * esper_cos(sc.s), E.y = Q(29);
    sc_line(sc_rd(T.x) + 1, sc_rd(T.y) - 2, sc_rd(E.x), sc_rd(E.y), SC_R4);
    sc_px(sc_rd(E.x), 29, on ? SC_HOT : SC_R5);
    {
        sc_pt T2 = {T.x + 128, T.y - 256};
        hd = sc_stand(44, -1, T, T2, 8 + (esper_cos(sc.s) > 0 ? 3 : 0), 0);
    }
    sc_chain(28, 43, 43, 44);
    sc_candle(4, 44, now), sc_candle(52, 44, now);
    sc_head_out(hd);
}
/* GRAIN: the great hourglass; she flips it on each note, the sand pours grain by grain while the note holds */
static void sc_grain(uint32_t now)
{
    int32_t y, up = sc.b & 1, since = (int32_t)(now - sc.t), i;
    sc_pt hd;
    sc_floor();
    sc_line(26, 6, 46, 6, SC_R4), sc_line(26, 42, 46, 42, SC_R4), sc_line(27, 6, 27, 42, SC_R2), sc_line(45, 6, 45, 42, SC_R2);
    for (y = 7; y <= 41; y++) {                   /* the glass: two cones meeting at the neck (y 24) */
        int32_t hw = y < 24 ? (24 - y) * 7 / 17 + 1 : (y - 24) * 7 / 17 + 1, fill = up ? y >= 34 || (y < 24 && y > 18) : y <= 14 || (y > 24 && y < 30);
        sc_px(36 - hw, y, SC_R3), sc_px(36 + hw, y, SC_R3);
        if (fill)
            sc_line(37 - hw, y, 35 + hw, y, SC_R4);
    }
    for (i = 0; i < SC_NP; i++)
        if (sc_puffs[i].l)
            sc_px(sc_rd(sc_puffs[i].x), sc_rd(sc_puffs[i].y), SC_HOT);
    sc_skull(34, 1, SC_R5, 1);
    hd = since < 200 ? sc_stand(16, 1, P(26, 10), P(26, 38), 20, 1) : sc_stand(15, 1, P(25, 20), P(25, 26), 6, 0);
    sc_chain(14, 43, 26, 44), sc_candle(5, 44, now), sc_candle(51, 44, now);
    sc_head_out(hd);
}

/* PHYS: the great harp strung with sinew; she plucks a string each note, it shakes hot, her fingers bleed */
static void sc_phys(uint32_t now)
{
    int32_t k, since = (int32_t)(now - sc.t), st = sc.lp % 7u, sx = 21 + st * 4, top, bot, strum = since < 400;
    sc_pt hd;
    sc_floor();
    sc_line(17, 4, 17, 44, SC_R3), sc_line(16, 4, 16, 44, SC_R2);             /* the pillar */
    sc_skull(14, -1, SC_R5, 1);
    sc_line(17, 5, 30, 8, SC_R3), sc_line(30, 8, 46, 4, SC_R3);               /* the neck, curving */
    sc_line(17, 42, 48, 14, SC_R3), sc_line(18, 43, 49, 15, SC_R2);           /* the soundboard */
    for (k = 0; k < 7; k++) {
        int32_t x = 21 + k * 4, j = k == st && strum ? ((now / 40u) & 1u ? 1 : -1) : 0;
        top = x < 30 ? 5 + (x - 17) * 3 / 13 : 8 - (x - 30) * 4 / 16;
        bot = 42 - (x - 17) * 28 / 31;
        sc_line(x, top + 1, x + j, (top + bot) / 2, k == st && strum ? SC_HOT : SC_R4);
        sc_line(x + j, (top + bot) / 2, x, bot - 1, k == st && strum ? SC_HOT : SC_R4);
    }
    hd = since < 220 ? sc_stand(48, -1, P(sx + 1, 22), P(sx + 2, 24), 26, 1) : sc_stand(49, -1, P(44, 27), P(45, 29), 8, 0);
    sc_chain(48, 43, 55, 44), sc_candle(7, 44, now), sc_candle(53, 44, now);
    if (since < 120 && sc_chance(26214))
        sc_add(sc_drops, Q(sx + 1), Q(23), 0, 0, 30, 0);   /* blood from her fingers */
    sc_head_out(hd);
}

/* ------------------------------------------------ the effects' scenes --- */
/* On the FX rings (FOLD, DELAY, REVERB: params.c GR_EFOLD ..) the window shows the effect, not the engine. */
#define SC_FX0 100u                              /* (sc.eng for them: SC_FX0 + 0 FOLD, 1 DELAY, 2 REVERB) */

/* FOLD: the press. The selected track's sound as a sine, at its own level (as the insert hears it: fx.c track_fold),
 * through the insert's own fold (fold_sine: FOLD as it is now, its motion in it, BIAS; MIX towards the dry): bright,
 * between two iron plates, the fold's walls. Behind it, dim and dotted, the wave the fold is given (driven, biased):
 * how far past the plates it reaches is how many times it folds. SPACE: the right ear's fold beside the left's, dim
 * (apart to 64, then rising: an octave up). BODY: under the press, the waveguide: a pipe (a TUBE, -) or a string
 * (+), as long as TUNE is low, lit as it rings. She works the press's crank at the left: it turns as FOLD turns (by
 * hand or by its motion); the wave runs while a note sounds */
static void sc_fx_fold(uint32_t now)
{
    const track_t *t = TSEL;
    uint32_t k = (uint32_t)(t - trk) % NPART, on = sc.held != 0;
    int32_t f = t->p[P_ITYPE] > 0 ? (fold_now[k] ? fold_now[k] : t->p[P_ITYPE]) : 0, dph = fold_dph(f);
    int32_t w = clamp(t->p[P_IC], 0, 127), bias = t->p[P_ED_FX] * 128, body = t->p[P_IA], mix = t->p[P_IMIX];
    int32_t ws = fold_ws(w), e = w > 64 ? (w - 64) * 4 : 0, dl = dph * (512 + ws) >> 9, dr = dph * (512 - ws) >> 9;
    int32_t x, py = -1, len, push;
    sc_pt hd, H;
    static const sc_crank_k K = {Q(0.3), Q(0.3), Q(0.4), 2, Q(0.35)};
    sc_floor();
    sc_rect(19, 7, 36, 2, SC_R2), sc_line(19, 7, 54, 7, SC_R4);   /* the plates (the fold's walls: the peak) */
    sc_rect(19, 33, 36, 2, SC_R2), sc_line(19, 34, 54, 34, SC_R4);
    for (x = 21; x < 54; x += 6)
        sc_px(x, 8, SC_R5), sc_px(x, 33, SC_R5);  /* (rivets) */
    sc_line(18, 4, 18, 37, SC_R3), sc_line(55, 4, 55, 37, SC_R3);   /* the press's posts */
    sc_skull(34, 0, f ? SC_R5 : SC_R3, 1);
    for (x = 0; x <= 35; x++) {                  /* 1.5 cycles across, running while a note sounds */
        int32_t ph = (x * 15 + sc.a / 256) % 360, s = 15000 * esper_sin(ph) / 256, v, y, yi;
        if (f) {
            int32_t u = ((s * dl) >> 8) + bias + ws * 64;   /* the wave given, unfolded (16384: the plate) */
            yi = 20 - (int32_t)((int64_t)u * 13 / 16384);
            if (yi >= 1 && yi <= 42 && !(x & 1))
                sc_px(19 + x, yi, SC_R2);
            v = fold_sine(s, dl, bias + ws * 64);
            if (w && x & 1) {                    /* the right ear's, beside it */
                int32_t vr = fold_sine(e ? fold_up(s, e) : s, dr, bias - ws * 64);   /* (past 64: rising, an octave up) */
                vr = s + (vr - s) * mix / 127;
                sc_px(19 + x, 20 - vr * 13 / 16384, SC_R4);
            }
        } else
            v = s;
        v = s + (v - s) * mix / 127;             /* MIX */
        y = 20 - v * 13 / 16384;
        sc_line(19 + x, py < 0 ? y : py, 19 + x, y, on ? (sc_pulse || now - sc.t < 100u ? SC_HOT : SC_TC) : SC_R4);
        py = y;
    }
    len = 32 - t->p[P_IB] * 22 / 127;            /* BODY: the waveguide under the press, TUNE its length */
    if (body < 0) {                              /* a TUBE */
        uint32_t c = f && on ? (sc_pulse ? SC_HOT : SC_TC) : SC_R3;
        sc_line(21, 38, 21 + len, 38, c), sc_line(21, 41, 21 + len, 41, c);
        sc_line(21, 38, 21, 41, SC_R4), sc_line(21 + len, 38, 21 + len, 41, SC_R4);   /* (its closed ends) */
        for (x = 0; x < -body / 8; x++)          /* (rings: how long it sounds) */
            sc_px(23 + x * 3, 39 + (x & 1), SC_R5);
    } else if (body > 0) {                       /* a STRING, its pegs */
        int32_t j, vib = f && on ? esper_sin((int32_t)(sc.a / 32) % 360) / 128 : 0;
        sc_px(21, 39, SC_R5), sc_px(21 + len, 39, SC_R5);
        for (j = 0; j < len - 1; j++)
            sc_px(22 + j, 39 + (j > 2 && j < len - 3 ? vib * (j & 1 ? 1 : -1) * (body > 32 ? 1 : 0) : 0),
                  f && on ? SC_TC : SC_R3);
    }
    sc_disc(10, 38, 4, SC_R1), sc_ring(10, 38, 4, SC_R3);   /* the crank: its angle FOLD's */
    sc_line(14, 38, 18, 36, SC_R3), sc_chain(10, 34, 18, 22);
    H = sc_crank_girl(P(10, 38), 4, f * 5 - 90, P(4, 35), P(2, 44), P(8, 44), 1, &K, &hd, &push);
    sc_line(10, 38, sc_rd(H.x), sc_rd(H.y), SC_R4);
    sc_candle(15, 44, now), sc_candle(52, 44, now);
    sc_head_out(hd);
}

/* DELAY: the belfry. Seven bells hung from a beam, smaller and further each: she strikes the first with a mallet on
 * each note of a track sending to the delay, and the echoes ring down the row as the delay makes them: bell k at k
 * x TIME after the strike (fx.c delay_samples), as loud as FDBK^k x MIX; WOW sways them, THIN makes them slighter,
 * GRIT throws sparks off the ringing ones, DUCK hushes the echoes while she is striking. sc.kt[0..3] the strikes */
static const uint8_t SC_BX[7] = {13, 22, 30, 37, 43, 48, 52}, SC_BR[7] = {5, 4, 4, 3, 3, 2, 2};
static void sc_bell(int32_t cx, int32_t top, int32_t r, uint32_t c, int32_t sw)
{
    int32_t h = 2 * r, j;
    for (j = 0; j < h; j++) {
        int32_t hw = j == h - 1 ? r + 1 : (j * r + h / 2) / h + (j > 0);
        sc_line(cx - hw, top + j, cx + hw, top + j, c);
    }
    sc_px(cx, top - 1, SC_R3);
    sc_px(cx + sw, top + h, c == SC_HOT ? SC_WH : SC_R4);   /* the clapper */
}
static void sc_fx_delay(uint32_t now)
{
    uint32_t D = delay_samples() * 1000u / FS, j, k;
    int32_t fv = song.g[G_DFDBK], fb = fv <= 120 ? fv * 230 : fv <= 127 ? 27600 + (fv - 120) * 738 : 32767;
    int32_t mix = song.g[G_DMIX], wow = song.g[G_DWOW], thin = song.g[G_DTHIN], grit = song.g[G_DGRIT];
    int32_t duck = song.g[G_DDUCK], since = (int32_t)(now - sc.t), strike = since < 160, x;
    sc_pt hd;
    sc_floor();
    sc_line(4, 2, 55, 2, SC_R4), sc_line(4, 3, 55, 3, SC_R2);   /* the beam, its posts */
    sc_line(55, 3, 55, 44, SC_R2), sc_line(54, 3, 50, 7, SC_R2);
    sc_skull(28, -3, SC_R5, 1);
    for (k = 0; k < 7u; k++) {
        int32_t a = 0, amp = 32767, r = SC_BR[k] - (thin > 64 && SC_BR[k] > 2) - (thin > 110 && SC_BR[k] > 3), sw = 0;
        int32_t bx = SC_BX[k], top = 13 + (5 - SC_BR[k]) * 2 - (int32_t)k;   /* (the row hung lower, rising away) */
        uint32_t c;
        for (j = 0; j < k; j++)                  /* FDBK^k x MIX */
            amp = (int32_t)(((int64_t)amp * fb) >> 15);
        if (k)
            amp = amp * mix / 127;
        if (k && duck && since < 400)            /* DUCK */
            amp = amp * (127 - duck * 9 / 10) / 127;
        for (j = 0; j < 4u; j++) {               /* the strikes: this bell's ring of each */
            int32_t tk = (int32_t)(now - sc.kt[j]) - (int32_t)(k * D), l;
            if (tk < 0 || tk >= 450)
                continue;
            l = (int32_t)(((int64_t)amp * (450 - tk)) / 450);
            a = l > a ? l : a;
        }
        if (a > 3000)
            sw = (now / 60u) & 1u ? 1 : -1;
        if (wow)                                 /* WOW: the row sways */
            bx += sc_rd(wow * esper_sin((int32_t)(now / 5u + k * 50u) % 360) / 90);
        c = a > 19000 ? SC_HOT : a > 9000 ? SC_TC : a > 3000 ? SC_R5 : k ? SC_R3 : SC_R4;
        sc_line(SC_BX[k], 3, bx, top - 1, SC_R2);   /* its rope */
        sc_bell(bx + (a > 3000 ? sw : 0), top, r, c, sw);
        if (grit && a > 6000 && sc_chance((uint32_t)grit * 300u))   /* GRIT */
            sc_px(bx - r + sc_r(2 * r + 1), top + sc_r(2 * r + 2), SC_HOT);
        if (a > 12000)                           /* the sound off it */
            for (x = 0; x < 3; x++)
                sc_px(bx + r + 2, top + 1 + x * 2, SC_R4);
    }
    {   /* she strikes the first with a mallet: up, then on the bell's lip */
        sc_pt hm = strike ? P(9, 27) : P(9, 32), hm2 = strike ? P(8, 28) : P(8, 33);
        int32_t mx = strike ? 11 : 13, my = strike ? 24 : 27;
        hd = sc_stand(5, 1, hm, hm2, strike ? 8 : 3, strike);
        sc_line(sc_rd(hm.x), sc_rd(hm.y), mx, my, SC_R3);
        sc_rect(mx - 1 + (strike ? 0 : 0), my - 1, 3, 2, SC_R4);
    }
    sc_chain(6, 43, 18, 44), sc_candle(24, 44, now), sc_candle(40, 44, now);
    sc_head_out(hd);
}

/* REVERB: the crypt. She rings a hand bell on each note of a track sending to the reverb; the sound goes out from it
 * as rings, through the crypt TYPE makes (ROOM: round arches; SPRING: a coil that shudders; HALL: tall pointed
 * arches; TUBE: a pipe that hums; STRING: a string that trembles at TUNE). The rings start after PRE, live as long as
 * SIZE says (DAMP shortens them), dotted sparser with THIN, gone at once when the GATE shuts (fx.c rv_gate), as
 * bright as LEVEL; the mist on the floor the tail as it is heard (fx.c rv_oenv). sc.kt[0..5] the rings' births */
static void sc_fx_reverb(uint32_t now)
{
    int32_t type = clamp(song.g[G_RTYPE], 0, 4), size = song.g[G_RSIZE], damp = song.g[G_RDAMP];
    int32_t pre = clamp(song.g[G_RPRE], 0, 127) * 32 * 1000 / FS, thin = song.g[G_RTHIN], lvl = song.g[G_RLVL];
    int32_t T = (300 + size * 25) * (254 - damp) / 254, since = (int32_t)(now - sc.t), ring = since < 200, x, y, j;
    int32_t mist = clamp(rv_oenv / 40, 0, 40), shut = song.g[G_RGATE] && rv_gate < 4000;
    sc_pt hd, hb = ring ? P(16, 17) : P(13, 25);
    sc_floor();
    switch (type) {                              /* the crypt */
    case 0:                                      /* ROOM: round arches on pillars */
        for (x = 0; x < 2; x++) {
            int32_t cx = 28 + x * 18;
            sc_line(cx - 8, 44, cx - 8, 18, SC_R2), sc_line(cx + 8, 44, cx + 8, 18, SC_R2);
            for (j = 0; j <= 180; j += 12)
                sc_px(cx + sc_rd(8 * esper_cos(180 + j)), 18 + sc_rd(8 * esper_sin(180 + j)), SC_R3);
        }
        break;
    case 1: {                                    /* SPRING: a coil from the vault, shuddering with the tail */
        int32_t sh = mist > 4 ? ((now / 40u) & 1u ? 1 : -1) : 0;
        sc_line(26, 1, 54, 1, SC_R3);
        for (y = 2; y < 22; y++)
            sc_px(40 + sh * (y & 1) + ((y >> 1) & 1 ? 2 : -2), y, y & 1 ? SC_R4 : SC_R3);
        sc_rect(37, 22, 7, 2, SC_R3);
        break;
    }
    case 2:                                      /* HALL: tall pointed arches */
        for (x = 0; x < 3; x++) {
            int32_t cx = 26 + x * 12;
            sc_line(cx - 5, 44, cx - 5, 14, SC_R2), sc_line(cx + 5, 44, cx + 5, 14, SC_R2);
            sc_line(cx - 5, 14, cx, 4, SC_R3), sc_line(cx + 5, 14, cx, 4, SC_R3);
        }
        break;
    case 3:                                      /* TUBE: the pipe, humming */
        sc_rect(22, 6, 33, 5, SC_R1), sc_line(22, 6, 54, 6, SC_R3), sc_line(22, 10, 54, 10, SC_R3);
        for (x = 24; x < 54; x += 3)
            sc_px(x, 8 + (mist > 3 && ((x + (int32_t)(now / 30u)) & 2) ? 1 : 0), mist > 3 ? SC_HOT : SC_R2);
        break;
    default: {                                   /* STRING: trembling at TUNE */
        int32_t n = 1 + song.g[G_RTUNE] / 32, a = mist / 6;
        for (y = 2; y <= 42; y++)
            sc_px(46 + sc_rd(a * esper_sin(y * 180 * n / 40) * ((now / 35u) & 1u ? 1 : -1)), y, a ? SC_TC : SC_R4);
        sc_line(43, 1, 49, 1, SC_R4), sc_line(43, 43, 49, 43, SC_R4);
        break;
    }
    }
    for (j = 0; j < 6 && lvl && !shut; j++) {     /* the rings */
        int32_t age = (int32_t)(now - sc.kt[j]) - pre, r, a, ry;
        uint32_t c;
        if (age < 0 || age >= T)
            continue;
        r = 2 + age * 6 / 100;
        if (r > 44)
            continue;
        ry = r * 2 / 3;
        c = (age * 4 / T) == 0 ? SC_HOT : (age * 4 / T) == 1 ? SC_TC : (age * 4 / T) == 2 ? SC_R4 : SC_R2;
        if (lvl < 64 && c != SC_R2)
            c = c == SC_HOT ? SC_TC : c == SC_TC ? SC_R4 : SC_R2;
        for (a = 0; a < 360; a += 360 / (8 + r * 2) + 1 + thin / 32)
            sc_px(sc_rd(hb.x) + sc_rd(r * esper_cos(a)), sc_rd(hb.y) + sc_rd(ry * esper_sin(a)), c);
    }
    for (j = 0; j < mist; j++)                   /* the mist: the tail */
        sc_px(sc_r(56), 40 + sc_r(5), sc_chance(16384) ? SC_R3 : SC_R2);
    hd = sc_stand(8, 1, hb, ring ? P(5, 29) : P(5, 30), ring ? 6 : 2, ring);
    sc_disc(sc_rd(hb.x) + 1, sc_rd(hb.y) - 2, 1, ring ? SC_HOT : SC_R4);   /* the hand bell */
    sc_candle(3, 44, now), sc_candle(53, 44, now);
    sc_head_out(hd);
}

/* CHORUS: the mirrors. She dances before gothic mirrors; in them her ghosts dance what she danced a moment ago, each
 * as late as its tap of the chorus is (fx.c: the tap's delay, its sweep the chorus's own LFO, fx.cho_ph, deepened by
 * ENV as fx.c deepens it), drifting with the sweep: the copies sliding out of step is what a chorus is. CHORUS one
 * mirror, one ghost; FLANGE one mirror, the ghost close on her heels and the glass striped by the comb the flanger
 * makes (the stripes' spacing its delay, sweeping); ENSEMBLE three mirrors, three ghosts a third of a cycle apart.
 * FDBK trails fainter ghosts behind (twice, three times as late), THIN makes them thin, TONE dims them, LEVEL is how
 * bright they are (0: empty glass). Her pose is kept a step at a time (sc_pose: 64 steps, ~1 s) for the ghosts */
static int8_t sc_pose[64][3];                    /* each step's left arm, right arm (degrees / 2), lean */
static uint8_t sc_pi;
static void sc_dancer(int32_t hx, int32_t d, int32_t A, int32_t B, int32_t lean, sc_pt *hd)
{
    sc_pt s = sc_shoulder(hx, d, lean), h1, h2;
    h1.x = s.x + d * 9 * esper_cos(A), h1.y = s.y + 9 * esper_sin(A);
    h2.x = s.x + d * 9 * esper_cos(B), h2.y = s.y + 256 + 9 * esper_sin(B);
    *hd = sc_stand(hx, d, h1, h2, lean, 0);
}
static void sc_fx_chorus(uint32_t now)
{
    static const int8_t MX[3][3] = {{24, 50, 0}, {24, 50, 0}, {19, 29, 0}};   /* (a mirror's x0, x1) */
    int32_t type = clamp(song.g[G_CTYPE], 0, 2), fb = song.g[G_CFDBK], thin = song.g[G_CTHIN], tone = song.g[G_CTONE];
    int32_t lvl = song.g[G_CLVL], d = song.g[G_CDEPTH] * 6, nm = type == 2 ? 3 : 1, m, g, k;
    uint32_t on = sc.held != 0, ph = fx.cho_ph;
    sc_pt hd;
    if (song.g[G_CENV])
        d += clamp((cho_env >> 6) * song.g[G_CENV] >> 6, 0, 762);
    sc_floor();
    for (m = 0; m < nm; m++) {                   /* the mirrors */
        int32_t x0 = type == 2 ? 19 + m * 12 : MX[type][0], x1 = type == 2 ? 29 + m * 12 : MX[type][1], cx = (x0 + x1) / 2;
        int32_t top = type == 2 ? 12 : 10, lag, tap, sway;
        sc_rect(x0, top, x1 - x0 + 1, 43 - top, SC_R1);   /* the glass */
        sc_line(x0, top, cx, top - (x1 - x0) / 2, SC_R3), sc_line(x1, top, cx, top - (x1 - x0) / 2, SC_R3);
        sc_line(x0 - 1, top, x0 - 1, 43, SC_R3), sc_line(x1 + 1, top, x1 + 1, 43, SC_R2), sc_line(x0 - 1, 43, x1 + 1, 43, SC_R4);
        if (type == 2)                           /* the tap's delay, as fx.c sweeps it (samples) */
            tap = 400 + (int32_t)((((int64_t)osc_sine(ph + (uint32_t)m * 0x55555555u) + 32768) * (d * 2 / 3)) >> 16);
        else if (type == 1)
            tap = 12 + (int32_t)((((int64_t)osc_sine(ph) + 32768) * (d >> 2)) >> 16);
        else
            tap = 400 + (int32_t)((((int64_t)osc_sine(ph) + 32768) * d) >> 16);
        if (type == 1) {                         /* FLANGE: the comb on the glass, its teeth the delay apart */
            int32_t sp = 2 + tap / 24, x;
            for (x = x0 + (int32_t)(now / 40u) % sp; x <= x1; x += sp)
                sc_line(x, top + 1, x, 42, SC_R2);
        }
        lag = type == 1 ? 1 + tap / 60 : tap / 50;   /* (steps of 17 ms: the ghost as late as the tap, slowed to be seen) */
        sway = esper_sin((int32_t)(((uint64_t)(ph + (uint32_t)m * 0x55555555u) * 360u) >> 32)) * (d / 64 + 1) / 256;
        if (!lvl)
            continue;
        sc_clip[0] = (int8_t)x0, sc_clip[1] = (int8_t)(top - (x1 - x0) / 2 + 1), sc_clip[2] = (int8_t)x1, sc_clip[3] = 42;
        sc_sparse = thin > 64;
        for (g = (fb + 42) / 43; g >= 0; g--) {  /* the trail first (FDBK: up to three), the ghost on top */
            const int8_t *P0 = sc_pose[(sc_pi - (uint32_t)(lag * (g + 1)) - 1u) & 63u];
            uint32_t c = g ? SC_R2 : on ? SC_TC : SC_R4;
            if (!g && (tone < 64 || lvl < 64))
                c = c == SC_TC ? SC_R4 : SC_R3;
            if (!g && tone < 24)
                c = SC_R2;
            sc_wh = c;
            sc_dancer(cx + sway - g * 2, -1, P0[0] * 2, P0[1] * 2, P0[2], &hd);
            sc_wh = SC_WH;
        }
        sc_sparse = 0;
        sc_clip[0] = 0, sc_clip[1] = 0, sc_clip[2] = SC_W - 1, sc_clip[3] = SC_H - 1;
    }
    if (type != 2)
        sc_skull(35, 0, on ? SC_R5 : SC_R3, 1);
    k = (int32_t)((sc_pi - 1u) & 63u);
    sc_dancer(10, 1, sc_pose[k][0] * 2, sc_pose[k][1] * 2, sc_pose[k][2], &hd);   /* she, now */
    sc_candle(3, 44, now), sc_candle(53, 44, now);
    sc_head_out(hd);
}

#if ESPER_BLADE
/* BLADE (ESPER, 2026-11-22): the armoury. A crest (a shield, a fleur-de-lis, two swords crossed), racks of swords and
 * an axe, an amp stack; she plays air guitar on an evil sword, one boot up on a horned skull. A note: she strums at the
 * guard and her head whips down, hair flung back, the racks rattle. BLOOM (the engine's, bl_t.vis): the blade glows
 * hot and flickers, a haze crawls along it, the eye in its guard opens and burns, her eyes close and she keeps banging
 * on her own, the amp's light goes hot. SPARK: each hot drop of static the amp spits (bl_t.sparks) falls off the blade.
 * (2026-11-25) The six hung weapons are the six strings, low E on the left: each shakes while its string rings (bl_t.sv),
 * slow and wide low, a fast shiver high, still once it is muted; a glint at its point when it is picked (bl_t.shit: a
 * strum runs across the racks). The crest is the chord's diagram (its dots the frets held, the top edge the nut). CHORDS:
 * a candle a chord of the progression along the floor, the one now lit. BLOOM: a thread of feedback from the amp to
 * the evil sword, shimmering */
typedef struct { int32_t x, y, vx, vy, l; } sc_bsp_t;   /* Q8 */
static sc_bsp_t sc_bsp[12] __attribute__((section(".pool")));
static uint32_t sc_bsparks;
static void sc_bl_emit(int32_t x, int32_t y)
{
    uint32_t i;
    for (i = 0; i < 12u && sc_bsp[i].l; i++)
        ;
    if (i < 12u)
        sc_bsp[i].x = x * 256, sc_bsp[i].y = y * 256, sc_bsp[i].vx = sc_r(400) - 200, sc_bsp[i].vy = -sc_r(300) - 60,
        sc_bsp[i].l = 10 + sc_r(14);
}
static void sc_bl_hung(int32_t x, int32_t len, int kind, int32_t sw, int glint, int lit)   /* a weapon on a rack,
                                                  * point down; sw: its point swung (pixels; the hilt half as far);
                                                  * lit 0..3: how hot it glows (its string ringing) */
{
    static const uint8_t BC[4] = {SC_R2, SC_R4, SC_TC, SC_HOT}, EC[4] = {SC_R3, SC_R4, SC_R5, SC_HOT};
    int32_t h = sw / 2, px, py;
    uint32_t bc = BC[lit & 3], ec = EC[lit & 3];
    if (kind == 2) {                                     /* an axe: its haft, a crescent head */
        sc_line(x + h, 8, x + sw, 12 + len, lit ? SC_R3 : SC_R2);
        sc_line(x + h + 1, 10, x + h + 3, 9, ec), sc_line(x + h + 3, 9, x + h + 4, 12, bc);
        sc_line(x + h + 4, 12, x + h + 3, 15, bc), sc_line(x + h + 3, 15, x + h + 1, 14, ec);
        if (lit >= 2)                                    /* (its edge's glow) */
            sc_line(x + h + 5, 10, x + h + 5, 14, lit == 3 ? SC_R5 : SC_R3);
        px = x + h + 4, py = 12;                         /* (its glint on the edge) */
    } else {
        sc_px(x, 8, SC_R3), sc_px(x + h, 9, SC_R2), sc_line(x - 2 + h, 10, x + 2 + h, 10, SC_R3);
        if (kind == 1) {
            if (lit >= 2)                                /* (the glow beside it, as the evil sword's) */
                sc_line(x + h + 1, 11, x + 2 + (h + sw) / 2, 11 + len / 2, ec), sc_line(x + 2 + (h + sw) / 2, 11 + len / 2, sw + x, 11 + len, ec);
            sc_line(x + h, 11, x + 1 + (h + sw) / 2, 11 + len / 2, bc), sc_line(x + 1 + (h + sw) / 2, 11 + len / 2, x - 1 + sw, 11 + len, bc);
        } else {
            if (lit >= 2)
                sc_line(x + h + 1, 11, x + sw + 1, 11 + len, ec);
            sc_line(x + h, 11, x + sw, 11 + len, bc), sc_px(x + sw, 12 + len, lit ? ec : SC_R1);
        }
        sc_px(x + h, 12, SC_R4);
        px = x + sw - (kind == 1), py = 12 + len - (kind == 1);
    }
    if (glint) {                                         /* picked: a glint at its point */
        sc_px(px, py, SC_HOT);
        if (glint > 1)
            sc_px(px - 1, py, SC_R5), sc_px(px + 1, py, SC_R5), sc_px(px, py - 1, SC_R5), sc_px(px, py + 1, SC_R5);
    }
}
static void sc_bl_shield(int32_t cx, const int8_t *fr)   /* fr: the six strings' frets (-1 none), 0: the lis */
{
    static const char *const F[7] = {"..x..", ".xxx.", "x.x.x", "x.x.x", "xxxxx", "..x..", ".x.x."};
    int32_t i, j, lo = 99, hi = 0, base;
    sc_line(cx - 8, 0, cx + 8, 14, SC_R2), sc_line(cx + 8, 0, cx - 8, 14, SC_R2);
    sc_line(cx - 5, 2, cx + 5, 2, SC_R3), sc_line(cx - 5, 2, cx - 5, 7, SC_R3), sc_line(cx + 5, 2, cx + 5, 7, SC_R3);
    sc_line(cx - 5, 7, cx, 12, SC_R3), sc_line(cx + 5, 7, cx, 12, SC_R3);
    if (fr) {                                            /* the chord: a string a column (low E left), a fret a row */
        for (j = 3; j < 12; j++)                         /* (the field cleared of the swords behind: the strings) */
            for (i = cx - 4; i <= cx + 4; i++)
                if (j < 7 || (i - cx < 12 - j && cx - i < 12 - j))
                    sc_px(i, j, (i - cx + 5) % 2 || j > 9 ? SC_BG : SC_R1);
        for (i = 0; i < 6; i++)
            if (fr[i] > 0)
                lo = fr[i] < lo ? fr[i] : lo, hi = fr[i] > hi ? fr[i] : hi;
        base = hi <= 4 ? 1 : lo;                         /* (in open position the top edge is the nut) */
        if (base == 1)
            sc_line(cx - 5, 2, cx + 5, 2, SC_R5);
        for (i = 0; i < 6; i++) {
            int32_t x = cx - 5 + i * 2, f = fr[i];
            if (f < 0)
                continue;
            if (f == 0)
                sc_px(x, 1, SC_R5);                      /* (open: over the nut) */
            else if (f - base < 4)
                sc_px(x, 3 + (f - base) * 2, SC_HOT), sc_px(x, 4 + (f - base) * 2, SC_HOT);
        }
        return;
    }
    for (j = 0; j < 7; j++)
        for (i = 0; i < 5; i++)
            if (F[j][i] == 'x')
                sc_px(cx - 2 + i, 3 + j, j == 4 ? SC_R5 : SC_R4);
}
static void sc_blade(uint32_t now)
{
    static const int8_t WX[6] = {4, 10, 16, 39, 45, 51}, WL[6] = {11, 14, 10, 10, 13, 9}, WK[6] = {0, 1, 0, 0, 1, 0};   /* (all swords, two curved) */
    static uint8_t seen[6];
    static uint32_t gl[6];
    int8_t fr[6];
    const bl_t *B = bl_of(TSEL);
    int own = eng_mem_is(TSEL, ENGI_DIGITAL);   /* (its state, once claimed) */
    uint32_t k = now - sc.t, i, ns;
    int32_t bloom = own ? B->vis >> 7 : 0, gx = 28, gy = 32, tx = 8, ty = 21, j, b, hx, hy, back, cy0 = 26;
    int strum = k < 90u, rattle = k < 260u;
    uint32_t bc = (bloom > 128 && now / 60u % 2u) || bloom > 200 ? SC_AC : SC_TC;    /* (the evil sword: the track's, flaring in the main colour) */
    sc_fig_t f;
    int any = 0, picked = 0;
    sc_floor();
    for (i = 0; i < 6u; i++) {                           /* the chord held: each string's fret (-1: not in it) */
        const bl_str_t *S = &B->s[i];
        fr[i] = (int8_t)(own && S->on && !S->damp && S->own != BL_NONE ? (int32_t)S->note - BL_OPEN[i] : -1);
        any |= fr[i] >= 0;
    }
    sc_bl_shield(28, any ? fr : 0);
    sc_line(1, 7, 19, 7, SC_R2), sc_line(36, 7, 54, 7, SC_R2);
    for (i = 0; i < 6u; i++) {                           /* the racks: the six strings */
        int32_t sw, g = 0, lit = 0;
        sc_px(WX[i], 6, SC_R3);
        if (own) {                                       /* ringing: it shakes, by its level, at its pitch */
            int32_t lv = B->sv[i], amp = lv > 150 && i < 2u ? 2 : lv > 40 ? 1 : 0, per;   /* (a pixel; the low two
                                                  * strings two when loud) */
            per = clamp(300 - ((int32_t)B->s[i].note - 40) * 6, 70, 300);
            sw = amp * esper_sin((int32_t)(((now + i * 41u) % (uint32_t)per) * 360u / (uint32_t)per)) / 200;
            sw = clamp(sw, -2, 2);
            if (B->shit[i] != seen[i])                   /* picked since the last frame: its glint */
                seen[i] = B->shit[i], gl[i] = now, picked = 1;
            g = now - gl[i] < 70u ? 2 : now - gl[i] < 170u ? 1 : 0;
            lit = lv > 110 ? 3 : lv > 45 ? 2 : lv > 10 ? 1 : 0;   /* (it glows while it rings, as the one she holds) */
            lit = g == 2 ? 3 : lit;
        } else {                                         /* (its state not claimed yet: the racks rattle on a note) */
            sw = rattle ? ((int32_t)(i % 3u + now / 50u) % 2 ? 1 : -1) * (i < 3u ? 1 : -1) : 0;
        }
        sc_bl_hung(WX[i], WL[i], WK[i], sw, g, (int)lit);
    }
    if (own && B->pidx != 0xFF && bl_prog(TSEL)) {       /* CHORDS: a candle a chord, the one now lit */
        uint32_t n = bl_prog(TSEL)->n, c;
        for (c = 0; c < n; c++) {
            int32_t x = 2 + (int32_t)(c * 38u / (n > 1u ? n - 1u : 1u));   /* (left of the amp) */
            if (c == B->pidx) {
                uint32_t f = (now / 110u + c) % 3u;
                sc_line(x, 47, x, 46, SC_WH), sc_px(x, 45, SC_HOT), sc_px(x + (f == 2u), 44, SC_HOT);
                sc_px(x - 1, 45, SC_R4), sc_px(x + 1, 45, SC_R4);
                if (!f)
                    sc_px(x, 43, SC_R5);
            } else {
                sc_line(x, 47, x, 46, SC_R4), sc_px(x, 45, SC_R2);
            }
        }
    }
    {                                                    /* the amp: its cab by CAB (a practice amp, a 1x12 combo, a
                                                          * 2x12, the 4x12), its speakers kick on a strum */
        static const int8_t AX[4] = {46, 43, 42, 42}, AY[4] = {36, 31, 31, 26};
        uint32_t c = own ? (uint32_t)clamp(TSEL->p[P_E7], 0, 127) / 32u : 3u, sp, lit = bloom > 100 ? SC_HOT : SC_TC;
        int32_t ax = AX[c], ay = AY[c];
        sc_line(ax, ay, 54, ay, SC_R4), sc_line(ax, ay, ax, 44, SC_R4), sc_line(54, ay, 54, 44, SC_R4);
        sc_line(ax, ay + 3, 54, ay + 3, SC_R4), sc_line(ax, 44, 54, 44, SC_R3);
        sc_px(ax + 2, ay + 1, lit);
        for (sp = 0; sp < (c ? 3u : 1u); sp++)          /* (its knobs) */
            sc_px(ax + 4 + (int32_t)sp * 2, ay + 1, SC_R3);
        if (c == 0u) {
            sc_ring(50, 41, 2, SC_R3);
            if (strum)
                sc_px(50, 41, SC_R5);
        } else if (c == 1u) {
            sc_ring(48, 39, 4, SC_R3), sc_ring(48, 39, 1, SC_R2);
            if (strum)
                sc_ring(48, 39, 3, SC_R5);
        } else if (c == 2u) {
            sc_ring(45, 39, 2, SC_R3), sc_ring(51, 39, 2, SC_R3);
            if (strum)
                sc_ring(45, 39, 1, SC_R5), sc_ring(51, 39, 1, SC_R5);
        } else {
            sc_ring(45, 34, 2, SC_R3), sc_ring(51, 34, 2, SC_R3), sc_ring(45, 40, 2, SC_R3), sc_ring(51, 40, 2, SC_R3);
            if (strum)
                sc_ring(45, 34, 1, SC_R5), sc_ring(51, 40, 1, SC_R5);
        }
        cy0 = ay;
    }
    if (bloom > 60)                                      /* BLOOM: the thread of feedback, amp to the evil sword */
        for (j = 0; j <= 24; j++) {
            int32_t u = j * 256 / 24, v = 256 - u, wob = sc_sinr((int32_t)now + j * 70, 25);
            int32_t x = (v * v * 48 + 2 * u * v * 30 + u * u * 10) >> 16, y = (v * v * cy0 + 2 * u * v * 3 + u * u * 20) >> 16;
            if (bloom > 120 || sc_r(120) < bloom)        /* (whole once it is deep, broken while it builds) */
                sc_px(x, y + wob, (uint32_t)(j + 24 - (int32_t)(now / 40u % 24u)) % 6u < 2u ? SC_HOT : SC_R4);
        }
    if (picked && k > 140u)                              /* (a strum the pattern played, no key: she bangs to it too) */
        sc.t = now, k = 0, strum = 1;
    sc_skull(29, 39, SC_R3, 1);                          /* (her boot's) */
    b = k < 80u ? 4 : k < 160u ? 3 : k < 240u ? 1 : 0;  /* the headbang: down on the note */
    back = bloom > 120 && b < 3;                         /* deep in a bloom: her head thrown back (a note still bangs) */
    if (back) {
        hx = 21, hy = 18;                                /* (behind her neck, tipped up) */
        sc_line(hx - 3, hy + 1, hx - 3, hy + 5, sc_wh);  /* the hair hanging straight down her back (a pixel wide) */
        b = 0;
    } else {
        hx = 24 + b, hy = 20 + b / 2;                    /* (the head ahead of her neck: the collar under it) */
    }
    if (b >= 2)                                          /* her hair flung back: one strand, a pixel wide */
        sc_line(hx - 3, hy - 1, hx - 5 - b / 2, hy - 2 - b / 2, sc_wh);
    f.h = P(hx, hy), f.n = P(back ? 23 : 24 + b / 3, back ? 23 : 23 + (b + 1) / 2 + 1), f.hip = P(23, 33);
    f.kl = P(20, 38), f.fl = P(18, 44), f.kr = P(28, 34), f.fr = P(30, 38);
    f.el = P(19, 27), f.hl = P(15, 25), f.er = P(29, 28), f.hr = strum ? P(30, 35) : P(30, 30);
    f.eye = bloom > 170 || back ? 0 : 1;
    sc_girl(&f, 1);
    {                                                    /* the evil sword, all one piece in the track's colour, glowing in
                                                          * the theme's main colour as it blooms; its blade by
                                                          * AMP: TUBE straight, FUZZ a flamberge's waves, RECTFY
                                                          * serrated, LEAD a long thin rapier, HEX barbed and hooked
                                                          * (horns on its guard), GLASS a slim curved katana, VELVET
                                                          * broad and smooth */
        static const int8_t WV[4] = {0, -1, 0, 1};
        uint32_t am = own ? (uint32_t)TSEL->p[P_E4] % BLA_N_ : BLA_TUBE, top = bloom > 60 ? SC_AC : SC_R4;
        uint32_t low = bloom > 60 ? SC_ACD : SC_R5;
        int32_t L = am == BLA_LEAD ? 24 : 20, x = gx, y = gy, w = 0;
        for (j = 0; j <= L; j++) {
            int32_t r = am == BLA_FUZZ && j > 1 && j < L - 1 ? WV[(j / 2) % 4] : 0;   /* (a flamberge: its edges ripple) */
            x = gx - j, y = gy - (j * 11 + 10) / 20, w = 0;
            if (am == BLA_GLASS)                                 /* (its curve) */
                w = j > L / 4 && j < L * 3 / 4 ? -1 : 0;
            if (am != BLA_LEAD && j < L - 1)
                sc_px(x, y - 1 + w + (r < 0 ? -1 : 0), am == BLA_GLASS ? (bloom > 60 ? SC_AC : SC_HOT) : top);
            if (r < 0)
                sc_px(x, y - 1, top);
            sc_px(x, y + w, bc);
            if ((j < L - 1 || am == BLA_LEAD) && am != BLA_GLASS)
                sc_px(x, y + 1 + w + (r > 0 ? 1 : 0), low);
            if (r > 0)
                sc_px(x, y + 1, low);
            if (am == BLA_VELVET && j > 1 && j < L - 3)          /* (broad) */
                sc_px(x, y + 2, bloom > 60 ? SC_ACD : SC_R3);
            if (am == BLA_RECT && j % 3 == 1 && j > 2 && j < L - 2)   /* (its teeth) */
                sc_px(x, y - 2, top);
            if (am == BLA_HEX && j % 4 == 2 && j > 3 && j < L - 2)   /* (its barbs, raked back to the hilt) */
                sc_px(x, y - 2, top), sc_px(x + 1, y - 3, low);
        }
        tx = x, ty = y + w;
        sc_px(tx - 1, ty - 1, bloom > 60 ? SC_AC : SC_R5);
        if (am == BLA_HEX)                                       /* (its hooked point, its horns) */
            sc_px(tx - 1, ty + 1, top), sc_px(tx, ty + 2, low), sc_px(gx + 4, gy - 6, top),
            sc_px(gx + 3, gy - 5, SC_R5), sc_px(gx - 4, gy + 6, top), sc_px(gx - 3, gy + 5, SC_R5);
    }
    sc_line(gx, gy, gx + 4, gy + 2, SC_R3), sc_px(gx + 5, gy + 3, SC_R4);   /* its grip, its pommel */
    sc_line(gx + 2, gy - 3, gx - 2, gy + 3, SC_R5), sc_px(gx + 3, gy - 4, SC_TC), sc_px(gx - 3, gy + 4, SC_TC);   /* its guard */
    if (bloom < 70) {                                    /* its eye: shut, open, burning */
        sc_px(gx - 1, gy, SC_R3), sc_px(gx, gy, SC_R3), sc_px(gx + 1, gy, SC_R3);
    } else {
        sc_px(gx - 1, gy, SC_AC), sc_px(gx + 1, gy, SC_AC), sc_px(gx, gy - 1, SC_AC), sc_px(gx, gy + 1, SC_AC);
        sc_px(gx, gy, SC_BK);
        if (bloom > 200 && now / 90u % 2u)
            sc_ring(gx, gy, 3, SC_AC);
    }
    if (bloom > 60)                                      /* the haze along the blade */
        for (j = 0; j < 10; j++) {
            int32_t t = (j * 26 + (int32_t)(now / 40u) * 7) % 256, x = gx + (tx - gx) * t / 256, y = gy + (ty - gy) * t / 256;
            int32_t o = sc_r(3) - 1 + (j % 2 ? 2 : -2);
            if (sc_r(256) < bloom)
                sc_px(x + o / 2, y - o, j % 3 ? SC_ACD : SC_AC);    /* (the main colour's haze) */
        }
    ns = own ? B->sparks - sc_bsparks : 0;               /* the static the amp spat since the last frame */
    sc_bsparks = own ? B->sparks : sc_bsparks;
    for (i = 0; i < (ns > 3u ? 3u : ns); i++) {
        int32_t t = sc_r(256);
        sc_bl_emit(gx + (tx - gx) * t / 256, gy + (ty - gy) * t / 256);
    }
    for (i = 0; i < 12u; i++)
        if (sc_bsp[i].l) {
            sc_bsp_t *s = &sc_bsp[i];
            s->x += s->vx, s->y += s->vy, s->vy += 40, s->l--;
            sc_px(sc_rd(s->x), sc_rd(s->y), SC_HOT);
            if (s->vy < 0)
                sc_px(sc_rd(s->x - s->vx), sc_rd(s->y - s->vy), SC_R5);
        }
}
#endif
static void sc_altar(uint32_t now)               /* any other engine: an empty altar, candles burning */
{
    sc_floor();
    sc_rect(18, 34, 20, 11, SC_R2), sc_line(17, 34, 38, 34, SC_R3);
    sc_skull(26, 27, SC_R4, 1);
    sc_candle(20, 33, now), sc_candle(36, 33, now), sc_candle(8, 44, now), sc_candle(48, 44, now);
}

/* the palette: the track colour's ramp (the mono style) */
static void sc_palette(uint16_t tc)
{
    static const uint8_t K[5] = {46, 90, 141, 192, 243};
    uint32_t i, r = tc >> 11, g = (tc >> 5) & 63u, b = tc & 31u;
    sc_pal[SC_BG] = esper_dim(tc, 16u);
    for (i = 0; i < 5u; i++)
        sc_pal[SC_R1 + i] = esper_dim(tc, K[i]);
    sc_pal[SC_TC] = tc;
    sc_pal[SC_HOT] = (uint16_t)((r + (31u - r) * 140u / 256u) << 11 | (g + (63u - g) * 140u / 256u) << 5 | (b + (31u - b) * 140u / 256u));
    sc_pal[SC_WH] = 0xFFFF;
    sc_pal[SC_BK] = 0;
    sc_pal[SC_AC] = ec.red;                       /* (the theme main colour, its frame: lit toward white, dimmed) */
    sc_pal[SC_ACH] = ux_mix(ec.red, 0xFFFF, 55);
    sc_pal[SC_ACD] = esper_dim(ec.red, 150u);
    if (ux.light) {                               /* ESPER: a light theme (VELLUM): she in its ink, her shadows the
                                                   * page, the hot things darker (legible on the paper) */
        sc_pal[SC_WH] = ec.white;
        sc_pal[SC_BK] = ec.black;
        sc_pal[SC_HOT] = ux_mix(tc, ec.white, 45);
        sc_pal[SC_ACH] = ux_mix(ec.red, ec.white, 35);
    }
}

/* once a ring frame (esper_draw): the motion stepped on to now, then the scene drawn into sc_buf */
static uint8_t sc_bseen[NTRK], sc_blseen[NLANE];
/* the note-ons since the last frame of the tracks sending to a bus (send: P_DLY or P_REV), the drum track's lanes too */
static uint32_t sc_bus_non(uint32_t send)
{
    uint32_t k, n = 0, d;
    for (k = 0; k < NTRK; k++) {
        d = (uint8_t)(esper_non[k] - sc_bseen[k]);
        sc_bseen[k] = esper_non[k];
        if (trk[k].p[send] > 0)
            n += d;
    }
    for (k = 0; k < NLANE; k++) {
        d = (uint8_t)(esper_lhit[k] - sc_blseen[k]);
        sc_blseen[k] = esper_lhit[k];
        if (esper_drum_t < NTRK && trk[esper_drum_t].p[send] > 0)
            n += d;
    }
    return n;
}
/* EUCLID (SEQ > EUCLID, EUCLID 2: esper_gen.c), its picture as JIANT's: DRUM-X each lane a ring (the kick outside), its
 * hits lit (the lane picked bright, the others dim; ALL: all of them), accents a dot more, ghosts dim, ratchets a dot
 * outward; melodic one ring of the steps, each note a dot set in by its pitch (higher further in). The playhead goes
 * round while it plays, the step it is on white */
__attribute__((unused)) static void sc_euclid(uint32_t now)   /* (2026-11-25: the sequencer's screen shows the track's
                                                  * own scene, its Toiler at work; kept) */
{
    const track_t *t = TSEL;
    const eu_t *e = &eu[song.sel % NTRK];
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i, l, ph = t->seq_idx % len, drum = (uint32_t)drum_track(t);
    int32_t cx = 28, cy = 24, lo = 127, hi = 0;
    (void)now;
    for (l = 0; l < (drum ? (uint32_t)NLANE : 1u); l++)
        sc_ring(cx, cy, drum ? 22 - (int32_t)l * 5 / 2 : 21, SC_R1);
    if (song.playing) {                                  /* the playhead */
        int32_t a = ((int32_t)(ph * 360u / len) + 270) % 360;
        sc_line(cx, cy, cx + 23 * esper_sin((a + 90) % 360) / 256, cy + 23 * esper_sin(a) / 256, SC_R2);
    }
    for (i = 0; i < len; i++)
        if (!drum && t->step[i].time == ST_NOTE && t->step[i].n) {
            lo = t->step[i].note[0] < lo ? t->step[i].note[0] : lo;
            hi = t->step[i].note[0] > hi ? t->step[i].note[0] : hi;
        }
    for (i = 0; i < len; i++) {
        const step_t *s = &t->step[i];
        int32_t a = ((int32_t)(i * 360u / len) + 270) % 360, ca = esper_sin((a + 90) % 360), sa = esper_sin(a);
        int cur = song.playing && i == ph;
        if (drum) {
            for (l = 0; l < NLANE; l++) {
                int32_t r = 22 - (int32_t)l * 5 / 2;
                uint32_t c, lit = !e->lane || e->lane == l + 1u;
                if (s->time != ST_NOTE || !((s->hit >> l) & 1u))
                    continue;
                c = cur ? SC_WH : s->vel < 64u ? SC_R2 : !lit ? SC_R3 : (s->acc >> l) & 1u ? SC_HOT : SC_TC;
                sc_px(cx + r * ca / 256, cy + r * sa / 256, c);
                if ((s->acc >> l) & 1u && lit)
                    sc_px(cx + (r - 1) * ca / 256, cy + (r - 1) * sa / 256, c);
                if (step_ratchet(s) > 1u && lit)
                    sc_px(cx + (r + 1) * ca / 256, cy + (r + 1) * sa / 256, SC_R4);
            }
        } else {
            sc_px(cx + 21 * ca / 256, cy + 21 * sa / 256, s->time == ST_NOTE && s->n ? SC_R4 : s->time == ST_TIE ? SC_R3 : SC_R1);
            if (s->time == ST_NOTE && s->n) {
                int32_t r = 17 - (hi > lo ? (s->note[0] - lo) * 12 / (hi - lo) : 6);
                uint32_t c = cur ? SC_WH : s->flags & SF_SLIDE ? SC_HOT : SC_TC;
                sc_px(cx + r * ca / 256, cy + r * sa / 256, c);
                if (s->n > 1u)                           /* (a chord: a dot more) */
                    sc_px(cx + (r - 2) * ca / 256, cy + (r - 2) * sa / 256, c);
            }
        }
    }
    sc_disc(cx, cy, 2, e->on ? SC_TC : SC_R2);
}
static uint32_t sc_fx_page(void)                 /* the FX ring on screen: 0 FOLD, 1 DELAY, 2 REVERB, 3 CHORUS; 4 none */
{
    uint32_t g;
    if (ui.home || ui.menu || page_over)
        return 4u;
    g = cur_page()->graph;
    return g == GR_EFOLD ? 0u : g == GR_EDLY ? 1u : g == GR_EREV ? 2u : g == GR_ECHO ? 3u : 4u;
}
static void esper_scene_frame(uint32_t now)
{
    uint32_t tr = song.sel % NTRK, eng = TSEL->eng_req % NENGINES, n, i, pc = 0, held, non, fxp = sc_fx_page(), bn;
    if (eng == 13u || eng == 3u)
        eng = ENGI_VOICE;                        /* (ESPER: VOICE speaking: the singer's scene, her mouth its words;
                                                  * SOLMIZED: CHOIR's, she stands and sings its syllables) */
    bn = sc_bus_non(fxp == 2u ? P_REV : fxp == 3u ? P_CHOR : P_DLY);   /* (every frame: the counts kept up) */
    if (fxp < 4u)
        eng = SC_FX0 + fxp;
    if (eng != sc.eng || tr != sc.tr) {          /* another scene: from rest */
        for (i = 0; i < 64u; i++)                /* (CHORUS: her pose, at rest) */
            sc_pose[i][0] = 40, sc_pose[i][1] = 50, sc_pose[i][2] = 2;
        memset(&sc, 0, sizeof sc);
        memset(sc_drops, 0, sizeof sc_drops), memset(sc_puffs, 0, sizeof sc_puffs);
        memset(sc_notes, 0, sizeof sc_notes), sc_nsync = 1;
        sc.eng = (uint8_t)eng, sc.tr = (uint8_t)tr, sc.last = now, sc.t = now - 10000u;
        sc.seen = esper_non[tr];
        for (i = 0; i < NLANE; i++)
            sc.lseen[i] = esper_lhit[i];
        sc.lt = sc.rt = now - 10000u, sc.ghost = now - 10000u;
        for (i = 0; i < 7u; i++)
            sc.kt[i] = now - 10000u;
    }
    sc_pulse = 0;
    held = sc_held(TSEL, &pc);
    non = (uint8_t)(esper_non[tr] - sc.seen);
    sc.seen = esper_non[tr];
    if (eng == SC_FX0 + 1u || eng == SC_FX0 + 2u) {   /* DELAY, REVERB: a strike / a ring per note sent */
        if (bn) {
            for (i = (eng == SC_FX0 + 1u ? 3u : 5u); i > 0; i--)
                sc.kt[i] = sc.kt[i - 1u];
            sc.kt[0] = now, sc.t = now, sc_pulse = 1;
        }
    } else if (eng == SC_FX0) {                  /* FOLD: the selected track's notes */
        if (non)
            sc.t = now, sc_pulse = 1;
    } else if (eng == SC_FX0 + 3u) {             /* CHORUS: a note sent, her arms flung up */
        if (bn)
            sc.t = now, sc_pulse = 1;
    } else if (eng == ENGI_DRUM) {
        for (i = 0; i < NLANE; i++)
            if (esper_lhit[i] != sc.lseen[i]) {
                sc.lseen[i] = esper_lhit[i];
                sc_drum_hit(i, now);
            }
    } else if (non) {                            /* a note-on (this frame) */
        sc.t = now;
        sc_pulse = 1;
        if (eng == ENGI_FM6)
            sc.b += Q(60);                        /* (the gears' aim: a sixth on) */
        else if (eng == ENGI_GURDY) {
            for (i = 0; i < NVOICE; i++)
                if (TSEL->v[i].active && TSEL->v[i].gate)
                    sc.kt[TSEL->v[i].note % 7u] = now;
        } else if (eng == ENGI_WHEEL) {
            for (i = 0; i < 12u; i++)
                if ((pc >> i) & 1u)
                    sc_add(sc_puffs, Q(SC_PX[i / 2u] + 1), Q(SC_PT[i / 2u] - 2), 0, -115, 16, 0);
        } else if (eng == ENGI_NOISE && sc_chance(19661))
            sc.ghost = now;
        else if (eng == 2u)
            sc.amp = 256;                         /* PHASE: the wave bent hard */
        else if (eng == 0u || eng == 9u) {         /* the jack, the string of the note */
            for (i = 0; i < NVOICE; i++)
                if (TSEL->v[i].active && TSEL->v[i].gate)
                    sc.lp = (uint8_t)(TSEL->v[i].note % (eng == 0u ? 15u : 7u));
            if (eng == 0u)
                sc.keys[3] = 1;                   /* ANALOG: a plug on its way */
        } else if (eng == 6u)
            sc.b = (int32_t)sc_rand();            /* TRIO: the noise reseeded */
        else if (eng == 8u && !ESPER_CARNYX)
            sc.b ^= 1;                            /* GRAIN: the glass flipped */
    }
    sc.held = (uint8_t)(held > 255u ? 255u : held);
    if (eng == ENGI_WHEEL)
        sc.lt = pc;                               /* (the organ's held pitch classes) */
    if (eng == ENGI_VOICE && eng_mem_is(TSEL, 13u)) {   /* (ESPER: VOICE speaking: her mouth its words) */
        const spk_t *s = spk_of(TSEL);
        uint32_t f1 = (uint32_t)s->cf[0] >> 4, f2 = (uint32_t)s->cf[1] >> 4;
        sc.lp = (uint8_t)(!held || s->cav < 6000 ? 5u : f1 > 600u ? 0u : f2 > 1950u ? 2u : f2 > 1500u ? 1u : f1 > 450u ? 3u : 4u);
    } else if (eng == ENGI_VOICE && eng_mem_is(TSEL, 3u)) {   /* (SOLMIZED: the syllable's vowel) */
        sc.lp = (uint8_t)(held && sm_of(TSEL)->gated ? sm_of(TSEL)->vow % 5u : 5u);
    } else if (eng == ENGI_VOICE) {
        uint32_t v = (uint32_t)clamp(TSEL->p[P_E0], 0, 127) * 5u / 128u;
        sc.lp = (uint8_t)(held ? v : 5u);         /* the vowel, or shut */
    }
    if (eng == ENGI_VOICE && eng_mem_is(TSEL, 3u)) {   /* (SOLMIZED: each syllable sung, its shape note rising
                                                  * over her head: a chord's, a few at once) */
        const sm_t *s = sm_of(TSEL);
        if (sc_nsync || (uint8_t)(s->nsung - sc_nseen) > 4u)
            sc_nseen = (uint8_t)(s->nsung - (sc_nsync ? 0u : 4u)), sc_nsync = 0;
        while (sc_nseen != s->nsung) {
            sc_add(sc_notes, Q(16) + sc_r(Q(6)) - Q(3), Q(14), sc_r(140) - 70, -50 - sc_r(20), 84,
                   s->shp[sc_nseen & 7u]);
            sc_nseen++;
        }
    }
    n = (now - sc.last) / SC_STEP_MS;
    if (n > 12u)
        n = 12u, sc.last = now;
    sc.last += n * SC_STEP_MS;
    while (n--) {                                 /* the motion, a step at a time (the mockup's frames) */
        uint32_t since = now - sc.t;
        sc_drops_step(31);
        for (i = 0; i < SC_NP; i++)
            if (sc_puffs[i].l) {
                sc_puffs[i].x += sc_puffs[i].vx, sc_puffs[i].y += sc_puffs[i].vy;
                if (--sc_puffs[i].l == 0 || sc_puffs[i].y < 0 || sc_puffs[i].y > Q(40))
                    sc_puffs[i].l = 0;
            }
        for (i = 0; i < SC_NP; i++)               /* (SOLMIZED: the shape notes rise, slowing, and fade) */
            if (sc_notes[i].l) {
                sc_notes[i].x += sc_notes[i].vx, sc_notes[i].y += sc_notes[i].vy;
                sc_notes[i].vx = (int16_t)(sc_notes[i].vx * 31 / 32), sc_notes[i].vy = (int16_t)(sc_notes[i].vy * 127 / 128);
                if (--sc_notes[i].l == 0 || sc_notes[i].y < -Q(3))
                    sc_notes[i].l = 0;
            }
        switch (eng) {
        case ENGI_FM6:
            sc.a += (sc.b - sc.a) * 31 / 256;     /* the gears ease to their aim (0.12) */
            if (sc_chance(1638))
                sc_add(sc_drops, sc.c - 256, sc.s - 256, sc_r(103) - 51, -77, 30, 0);
            break;
        case ENGI_GURDY: {
            int32_t tgt = held ? Q(7.45) : 0;     /* (0.13 rad a step) */
            sc.b += (tgt - sc.b) * (held ? 20 : 8) / 256;
            sc.a = (sc.a + sc.b) % Q(360);
            if (sc_chance(held ? 1966 : 524))
                sc_add(sc_drops, sc.c - 256, sc.s - 256, sc_r(103) - 51, -77, 30, 0);
            break;
        }
        case ENGI_WHEEL: {
            int32_t tgt = 0;
            if (held)
                tgt = since < 150u ? (int32_t)(since * 256u / 150u) : 128 + esper_cos((int32_t)((since - 150u) * 360u / 700u % 360u)) / 2;
            sc.s += (tgt - sc.s) * (held ? 128 : 20) / 256;
            if (held)
                for (i = 0; i < 6u; i++)
                    if ((sc_pipes(pc) >> i) & 1u && sc_chance(7864))
                        sc_add(sc_puffs, Q(SC_PX[i] + 1), Q(SC_PT[i] - 2), 0, -115, 16, 0);
            if (sc_chance(held ? 2293 : 655))
                sc_add(sc_drops, sc.c - 256, sc.b - 256, sc_r(103) - 51, -77, 30, 0);
            break;
        }
        case ENGI_VOICE: {
            const uint8_t *V = SC_VOW[sc.lp];
            int32_t tgt = held && TSEL->eng_req % NENGINES == 13u ? 256 : 0;   /* VOICE: she bows while it speaks, slowly
                                                   * into it, and stays; up again slowly when it stops (CHOIR: no bow) */
            sc.a += (Q(V[0]) - sc.a) * 90 / 256, sc.b += (Q(V[1]) - sc.b) * 90 / 256;
            if (tgt != sc.s)                      /* (~0.5 s into the bow, ~0.6 s back up; a step at least: all the way) */
                sc.s += ((tgt - sc.s) * (tgt ? 9 : 7) + (tgt > sc.s ? 255 : -255)) / 256;
            if (held && sc_chance(22938))
                sc_add(sc_puffs, Q(SC_MX) + (sc_r(sc.a * 6 / 10 / 256 + 1) - sc.a * 3 / 10 / 256) * 256, Q(SC_MY) + sc.b / 2,
                       sc_r(128) - 64, -64 - sc_r(77), 14, 0);
            if ((sc.s > Q(0.6) && sc_chance(1310)) || (sc.s < Q(0.2) && !held && sc_chance(524)))   /* (bowed a while: fewer) */
                sc_add(sc_drops, sc.c + 512, (int32_t)sc.rt + 512, 0, 0, 20, 0);
            break;
        }
        case ENGI_NOISE:
            sc.amp += ((held ? 256 : 38) - sc.amp) * (held ? 102 : 13) / 256;
            if (held && since >= 170u)
                sc.a = (sc.a + Q(6.9)) % Q(360);
            sc.b = (sc.b + (held ? 128 : 51)) % Q(24);
            if (sc_chance(held ? 1638 : 655))
                sc_add(sc_drops, sc.c - 256, (int32_t)sc.rt + 256, 0, 0, 24, 0);
            break;
        case 0u:                                  /* ANALOG: she walks to the jack, plugs it */
            sc_analog_plug(now);
            if (sc_chance(1311))
                sc_add(sc_drops, sc.c - 256, (int32_t)sc.rt, 0, 0, 24, 0);
            break;
        case 2u: case 9u:                         /* PHASE, PHYS: the swing settles */
            sc.amp -= sc.amp / 90 + (sc.amp > 0);
            break;
        case 4u:                                  /* SAMPLE: the wheel turns while she runs */
            if (held)
                sc.a = (sc.a + Q(9)) % Q(360), sc.b = (sc.b + 1) & 255;   /* (sc.b: the tape wound across) */
            if (sc_chance(held ? 1966 : 524))
                sc_add(sc_drops, sc.c, (int32_t)sc.rt, sc_r(103) - 51, -77, 30, 0);
            break;
        case 6u: {                                /* TRIO: the waves scroll, she stirs, it bubbles */
            int32_t res = clamp(TSEL->p[P_E6], 0, 127);
            if (held)
                sc.a = (sc.a + 128) % Q(8 * 4096);
            sc.s = (sc.s + (held ? 14 : 4)) % 360;
            if (sc_chance((uint32_t)(held ? 1500 + res * 60 : 300)))
                sc_add(sc_puffs, Q(11 + sc_r(17)), Q(28), 0, -40 - sc_r(40), 10 + (uint32_t)res / 16u, 0);
            if (sc_chance(held ? 1311 : 400))
                sc_add(sc_drops, sc.c - 256, (int32_t)sc.rt, sc_r(103) - 51, -77, 30, 0);
            break;
        }
        case 8u:                                  /* GRAIN: the sand, grain by grain */
            if (held && !ESPER_CARNYX && sc_chance(19661))
                sc_add(sc_puffs, Q(36), Q(25), sc_r(64) - 32, 96, 14, 0);
            break;
        case ENGI_DRUM:
            if (sc_chance(1311))
                sc_add(sc_drops, Q(26), Q(13), sc_r(103) - 51, -77, 30, 0);
            break;
        case SC_FX0 + 3u: {                      /* CHORUS: she dances; each step's pose kept for the ghosts */
            int32_t A, B, L;
            if (held)
                sc.s = (sc.s + 9) % 360;
            if (since < 150u)
                A = -70, B = -110, L = 0;
            else if (held)
                A = -40 + 60 * esper_sin(sc.s) / 256, B = -140 - 60 * esper_sin(sc.s + 90) / 256, L = 5 * esper_sin(sc.s / 2) / 256;
            else
                A = 80, B = 100, L = 2;
            sc_pose[sc_pi & 63u][0] = (int8_t)(A / 2), sc_pose[sc_pi & 63u][1] = (int8_t)(B / 2), sc_pose[sc_pi & 63u][2] = (int8_t)L;
            sc_pi = (uint8_t)((sc_pi + 1u) & 63u);
            if (sc_chance(held ? 1311 : 300))
                sc_add(sc_drops, sc.c - 256, (int32_t)sc.rt, sc_r(103) - 51, -77, 30, 0);
            break;
        }
        case SC_FX0:                             /* FOLD: the wave runs while a note sounds */
            if (held)
                sc.a = (sc.a + Q(4)) % Q(360);
            if (sc_chance(held ? 1311 : 300))
                sc_add(sc_drops, sc.c - 256, (int32_t)sc.rt, sc_r(103) - 51, -77, 30, 0);
            break;
        default:
            break;
        }
    }
    if (eng == ENGI_WHEEL && non)
        sc_pulse = 1;
    sc_palette(esper_tcol(tr));
    memset(sc_buf, 0, sizeof sc_buf);             /* (SC_BG) */
    switch (eng) {
    case ENGI_DRUM: sc_drum(now); break;
    case ENGI_FM6: sc_fm(now); break;
    case ENGI_GURDY: sc_gurdy(now); break;
    case ENGI_WHEEL: sc_organ(now); break;
    case ENGI_VOICE:                              /* (ESPER: VOICE speaking: the altar as it was; CHOIR: mirrored, she
                                                   * stands and sways) */
        sc_vox_stand = TSEL->eng_req % NENGINES != 13u;
        sc_vox(now);
        sc_mirror = sc_vox_stand, sc_vox_stand = 0;
        break;
    case ENGI_NOISE: sc_tv(now); break;
    case 0u: sc_analog(now); break;
    case 2u: sc_phase(now); break;
#if ESPER_BLADE
    case 1u: sc_blade(now); break;                  /* (ESPER: BLADE) */
#endif
    case 4u: sc_sample(now); break;
    case 6u: sc_trio(now); break;
#if !ESPER_CARNYX
    case 8u: sc_grain(now); break;                  /* (ESPER's CARNYX: the altar, default) */
#endif
    case 9u: sc_phys(now); break;
    case SC_FX0: sc_fx_fold(now); break;
    case SC_FX0 + 1u: sc_fx_delay(now); break;
    case SC_FX0 + 2u: sc_fx_reverb(now); break;
    case SC_FX0 + 3u: sc_fx_chorus(now); break;
    case SC_FX0 + 5u: sc_euclid(now); break;
    default: sc_altar(now); break;
    }
    sc_drops_draw();
    if (sc_mirror) {                              /* (CHOIR: the window turned left for right) */
        int32_t y, x;
        for (y = 0; y < SC_H; y++)
            for (x = 0; x < SC_W / 2; x++) {
                uint8_t *pa = &sc_buf[y][x >> 1], *pb = &sc_buf[y][(SC_W - 1 - x) >> 1];
                uint32_t sa = (uint32_t)(x & 1) * 4u, sb = (uint32_t)((SC_W - 1 - x) & 1) * 4u;
                uint32_t ca = (*pa >> sa) & 15u, cb = (*pb >> sb) & 15u;
                *pa = (uint8_t)((*pa & ~(15u << sa)) | cb << sa);
                *pb = (uint8_t)((*pb & ~(15u << sb)) | ca << sb);
            }
        sc_mirror = 0;
    }
}
/* the sprite into the strip being drawn, its rows y0 .. y1 (screen) only: the window's panel */
#if !BOARD_SMK37
static void esper_scene_blit2(int32_t x0, int32_t y0)   /* the FM-1's Rose: the scene at 2x, its top left at x0, y0 */
{
    int32_t y, x;
    for (y = 0; y < SC_H; y++)
        for (x = 0; x < SC_W;) {
            uint32_t c = (sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u, xs = (uint32_t)x;
            while (++x < SC_W && ((sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u) == c)
                ;
            cv_rect(x0 + 2 * (int32_t)xs, y0 + 2 * y, 2 * (x - (int32_t)xs), 2, sc_pal[c]);
        }
}
#endif
static void esper_scene_blit_at(int32_t x0, int32_t y0)   /* the scene with its corner at x0, y0 (the sequencer's window) */
{
    int32_t y, x;
    for (y = 0; y < SC_H; y++)
        for (x = 0; x < SC_W;) {
            uint32_t c = (sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u, xs = (uint32_t)x;
            while (++x < SC_W && ((sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u) == c)
                ;
            cv_rect(x0 + (int32_t)xs, y0 + y, x - (int32_t)xs, 1, sc_pal[c]);
        }
}
static void esper_scene_blit(int32_t y0, int32_t y1)
{
    int32_t y, x;
    for (y = 0; y < SC_H; y++) {
        int32_t sy = SC_Y0 + y;
        if (sy < y0 || sy > y1)
            continue;
        for (x = 0; x < SC_W;) {
            uint32_t c = (sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u, x0 = (uint32_t)x;
            while (++x < SC_W && ((sc_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u) == c)
                ;
            cv_rect(SC_X0 + (int32_t)x0, sy, x - (int32_t)x0, 1, sc_pal[c]);
        }
    }
}
