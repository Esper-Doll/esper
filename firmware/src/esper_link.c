/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER LINK (2026-12-03): the SysEx a phone (or a computer) talks to ESPER with, over USB MIDI: who it is, and the
 * backup: every project slot, the settings, the user presets and ESPER's project companions (the WHEELs) listed,
 * read and written back (editor_backup.c, the web editor's own archive, unchanged). The web editor itself stays out
 * (it knows none of ESPER's rings; ~14 KB of code): its other frames are dropped unanswered, as before, so they never
 * sit in the frame buffer the firmware update reads.
 *   F0 7D 46 4C cmd args.. F7 (as the editor's: web/EDITOR_PROTOCOL.md); the commands ESPER answers:
 *   1 INFO      -> "FELUCCA <v> ESPER <v>" 0, NTRK, the link's version (1), its capabilities (bit 0: the backup)
 *   25 PING     -> 0
 *   65 BACKUP_LIST, 66 BACKUP_GET, 67 BACKUP_PUT: as the editor's (editor_backup.c), the ids ED_BK_IDS lists
 * 2026-12-06, link version 2: the phone's SEANCE page (web/esper): the screen, the page's knobs, the knobs turned
 *   80 MIRROR on      -> 80 0; then, unasked, the screen as it is drawn: 81 ROWS (below), every part that changes.
 *                        on: 1 start afresh (a new palette, the whole screen drawn again: always, mirroring or
 *                        not, as a phone that has just opened knows nothing), 2 still here (a keep-alive: starts
 *                        afresh only if the mirror had stopped), 0 stop. It stops by itself when the phone is
 *                        quiet for MIR_TIMEOUT ms: the phone sends MIRROR 2 now and then
 *   81 ROWS           (keyboard -> phone) a piece of one row: x (2 bytes, 7 bits each, high first), y (2), w (2),
 *                        then tokens until w pixels: t < 64: one pixel of palette colour t; 65..126: t - 64 more
 *                        pixels of the last colour; 127 n: n more (1..127); 64 k c0 c1 c2: palette slot k is
 *                        RGB565 c0 << 9 | c1 << 2 | c2. The palette (64) is the stream's: empty at MIRROR 1, slots
 *                        replaced in turn
 *   82 PAGE           -> the page: its name 0, the selected track, then the 8 knobs as the ring shows them: used,
 *                        ratio + 1 (0 none; 2 bytes, 0..1001), name 0, value 0. Also sent unasked while
 *                        mirroring, when anything on it changes
 *   83 KNOB k steps   KNOB k (0..7, as the ring's: 0..3 the top, 4..7 below) turned steps - 64 (-63..63) clicks,
 *                        exactly as by hand (on whatever page is up). No reply
 * The mirror never waits for USB: what is drawn goes into mir_q as complete messages, and only as many as fit; the
 * main loop hands them to USB as the SysEx queue empties. A piece that does not fit is lost; the 120-pixel strip it
 * was in is marked, sent again the next time it is drawn, and while anything is lost the screen is redrawn every
 * MIR_HEAL ms. Strips that come out as they were last sent are not sent again (a hash per strip).
 * 2026-12-06, link version 3 (web/ESPER_LINK.md): features asked for, not assumed; values reached by their place
 *   2 HELLO           -> "ESPER <v>" 0, the link's version (3), board (1 FM-1, 2 SMK-37), knobs a page (4 / 8), NTRK,
 *                        P_COUNT, P_E0, G_COUNT, the longest frame taken (v14), then the features: id, version .. 0
 *   3 NO              (keyboard -> phone) a frame refused: its cmd, why (0 unknown, 1 its length, 2 busy, 3 hands
 *                        off, 4 no such place / out of reach). Every frame of ours that is not answered otherwise
 *   84 GET  place     -> place, v14 (v14: two bytes, low 7 bits first, value + 8192, as the editor's)
 *   85 SET  place v14 [how: 0 set, 1 add] -> place, v14 (the value now: clamped, a fixed one unchanged)
 *   86 DESC place     -> place, format (F_*), min, max, default (v14 each), label 0, unit 0, then an F_ENUM's names 0
 *                        each (as many as fit: the rest shown as numbers)
 *   A place is three bytes: space, a, b. 0 a track's parameter (track, P_*); 1 a global (0, G_*); 2 a MENU setting (0,
 *   its id: editor_menu.c's, for good); 3 the page's knob (0, knob 0..3): the place it stands for now, and the reply
 *   names that place (a knob that is an action, or K5..K8: NO 4).
 * 2026-12-07, link 3 steps 2 and 3:
 *   90 HANDS [on]      -> hands (1: the link may write), lock (1: taken away on the keyboard). 0 takes them away; 1
 *                        gives them back, unless the keyboard locked them. Also sent unasked when the lock changes.
 *                        Hands off: SET and KNOB are refused (NO 3); reads, WATCH and the mirror go on. The lock:
 *                        OCT- and OCT+ held together 0.6 .. 2 s, then let go (longer: UPDATE MODE's countdown, main.c);
 *                        the same again gives them back. RAM only: a restart gives the hands back
 *   87 WATCH place.. mask -> count, mask. Up to W_N places, then the events wanted (a bit each, below); none: stop.
 *                        Then, unasked: 88 CHANGED place, v14 for each place at once and whenever it changes (by a
 *                        knob, motion, a song, the link); a page's knob as the place it stands for now. And 89 EVENT
 *                        kind, ..: 0 transport (playing, bpm v14), 1 page (its title 0), 2 the selected track, 3 the
 *                        song (running, its section), 4 the position (track, step v14; while playing). Checked every
 *                        W_MS; stops when the phone has sent nothing for W_TIMEOUT ms (MIRROR 2 counts)
 *   A write from the link to a value on the page lights that knob, as if turned. */
#define ED_HDR0 0x7D
#define ED_HDR1 0x46
#define ED_HDR2 0x4C
enum { ED_INFO = 1, ED_HELLO, ED_NO, ED_PING = 25, ED_BACKUP_LIST = 65, ED_BACKUP_GET, ED_BACKUP_PUT, ED_MIRROR = 80,
       ED_ROWS, ED_PAGE, ED_KNOB, ED_GET, ED_SET, ED_DESC, ED_WATCH, ED_CHANGED, ED_EVENT, ED_HANDS };
enum { NO_UNKNOWN, NO_LENGTH, NO_BUSY, NO_HANDS, NO_RANGE };
#define ESPER_LINK_VER 3u
#define ESPER_LINK_CAPS 63u                              /* bit 0: the backup; 1: the mirror; 2: PAGE and KNOB; 3: places;
                                                          * 4: hands; 5: watch */
#ifndef ED_FRAME_MAX
#define ED_FRAME_MAX 640u                                /* usb.c sx_frame: the longest frame taken */
#endif

static uint8_t ed_out[400];                              /* (a BACKUP_GET's 256 bytes, 7-bit packed: ~300) */
static uint32_t ed_n;
static void ed_begin(uint32_t cmd)
{
    ed_out[0] = 0xF0, ed_out[1] = ED_HDR0, ed_out[2] = ED_HDR1, ed_out[3] = ED_HDR2, ed_out[4] = (uint8_t)cmd;
    ed_n = 5;
}
static void ed_b(uint32_t v)
{
    if (ed_n < sizeof ed_out - 1u)
        ed_out[ed_n++] = (uint8_t)(v & 0x7Fu);
}
static void ed_str(const char *s, uint32_t max)          /* ASCII, 0-terminated */
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        ed_b((uint8_t)s[i] & 0x7Fu);
    ed_b(0);
}
static void ed_send(void)
{
    ed_out[ed_n++] = 0xF7;
    ota_wire_send(ed_out, ed_n);
}
static void ed_v(int32_t v)                              /* v14, as the editor's: low 7 bits first, + 8192 */
{
    uint32_t u = (uint32_t)(clamp(v, -8192, 8191) + 8192);
    ed_b(u);
    ed_b(u >> 7);
}
static int32_t ed_rv(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 7) - 8192; }
static void ed_no(uint32_t cmd, uint32_t why)
{
    ed_begin(ED_NO), ed_b(cmd), ed_b(why), ed_send();
}
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)   /* (as editor.c) */
{
    uint32_t n = 0;                                      /* groups: msb byte, then up to 7 bytes */
    while (na && n < max) {
        uint32_t m = *a++, j;
        na--;
        uint32_t k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static uint8_t ed_smp_buf[256] __attribute__((aligned(4)));   /* (a BACKUP_PUT's chunk, unpacked) */
static int ed_flash_stop(void)                           /* a flash write while the transport runs: stop it first */
{
    uint32_t t0 = fm1_ms;
    if (!transport_busy())
        return 0;
    transport_req = 2;
    while ((song.playing || chain_busy()) && fm1_ms - t0 < 100u)
        fm1_wdt_feed();
    return song.playing || chain_busy();
}
#include "editor_backup.c"

/* ------------------------------------------------------------ the mirror --- */
#ifndef ED_SX_ROOM
#define ED_SX_ROOM() (SXQ - (so_w - so_r))              /* USB's SysEx queue: free packets (3 bytes each) */
#endif
#ifndef ESPER_ENC_ADD                                    /* a knob turned by the link: as its encoder would */
#define ESPER_ENC_ADD(e, s)                                                                                          \
    do {                                                                                                             \
        uint32_t lk_ = fm1__lock();                                                                                  \
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + (s));                                                  \
        fm1__unlock(lk_);                                                                                            \
    } while (0)
#endif
#define MIR_SEG 120u                                     /* a row's strips: 2 x 120 pixels, one hash each */
#define MIR_NSEG (240u / MIR_SEG)
#define MIR_MSG 150u                                     /* the longest message (fits the 64-packet SysEx queue) */
#define MIR_QN 1536u
#define MIR_HEAL 40u
#define MIR_TIMEOUT 6000u
static uint16_t mir_hash[240][MIR_NSEG];   /* 0: unknown (sent again) */
static uint8_t mir_q[MIR_QN];             /* whole messages, F0 .. F7 */
static uint32_t mir_qr, mir_qw;                          /* (free-running) */
static uint16_t mir_pal[64];
static uint8_t mir_on, mir_lost;
static uint32_t mir_pn, mir_used;   /* (colours defined so far: the next slot; slots in use) */
static uint32_t mir_seen, mir_heal_t, mir_page_t, mir_page_h, mir_sent, mir_drop;

static uint16_t mir_px(const uint16_t *px, uint16_t c, uint32_t i)   /* (blits are in the panel's byte order) */
{
    return px ? (uint16_t)(px[i] >> 8 | px[i] << 8) : c;
}
/* one message: row y from x, as many pixels of px (or of c) as fit, at most w: how many it took (0: no room in the
 * queue; then nothing changed, the palette as it was) */
static uint32_t mir_msg(uint32_t x, uint32_t y, uint32_t w, const uint16_t *px, uint16_t c)
{
    uint8_t m[MIR_MSG + 8], def_k[24];
    uint16_t def_old[24];
    uint32_t n = 0, i = 0, nd = 0, j, used0 = mir_used, pn0 = mir_pn;
    m[n++] = 0xF0, m[n++] = ED_HDR0, m[n++] = ED_HDR1, m[n++] = ED_HDR2, m[n++] = ED_ROWS;
    m[n++] = (uint8_t)(x >> 7), m[n++] = (uint8_t)(x & 127u), m[n++] = (uint8_t)(y >> 7), m[n++] = (uint8_t)(y & 127u);
    n += 2;                                              /* (w: when it is known) */
    while (i < w) {
        uint16_t v = mir_px(px, c, i);
        uint32_t run = 1, k;
        while (i + run < w && run < 127u && mir_px(px, c, i + run) == v)
            run++;
        for (k = 0; k < mir_used && mir_pal[k] != v; k++)
            ;
        if (k == mir_used || k == 64u) {                 /* a new colour: the next slot, in turn */
            if (n + 7u > MIR_MSG || nd == 24u)
                break;
            k = mir_pn % 64u;
            def_k[nd] = (uint8_t)k, def_old[nd++] = mir_pal[k];
            mir_pal[k] = v, mir_pn++;
            if (mir_used < 64u)
                mir_used++;
            m[n++] = 64, m[n++] = (uint8_t)k;
            m[n++] = (uint8_t)(v >> 9), m[n++] = (uint8_t)((v >> 2) & 127u), m[n++] = (uint8_t)(v & 3u);
        }
        if (n + 3u > MIR_MSG)
            break;
        m[n++] = (uint8_t)k;                             /* one pixel, then the rest of the run */
        if (run > 63u)
            m[n++] = 127, m[n++] = (uint8_t)(run - 1u);
        else if (run > 1u)
            m[n++] = (uint8_t)(64u + run - 1u);
        i += run;
    }
    m[9] = (uint8_t)(i >> 7), m[10] = (uint8_t)(i & 127u);
    m[n++] = 0xF7;
    if (!i || MIR_QN - (mir_qw - mir_qr) < n) {         /* (no room: undone, the palette too) */
        for (j = nd; j-- > 0;)
            mir_pal[def_k[j]] = def_old[j];
        mir_used = used0, mir_pn = pn0;
        return 0;
    }
    for (j = 0; j < n; j++)
        mir_q[(mir_qw + j) % MIR_QN] = m[j];
    mir_qw += n;
    return i;
}
/* a piece of row y (x .. x+w-1) into the queue, in as many messages as it takes: 1 all of it, 0 not all */
static int mir_piece(uint32_t x, uint32_t y, uint32_t w, const uint16_t *px, uint16_t c)
{
    uint32_t i = 0, k;
    while (i < w) {
        if (!(k = mir_msg(x + i, y, w - i, px ? px + i : 0, c)))
            return 0;
        i += k;
    }
    return 1;
}
static uint16_t mir_strip_hash(const uint16_t *px, uint16_t c, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++)
        h = (h ^ mir_px(px, c, i)) * 16777619u;
    h ^= h >> 16;
    return (uint16_t)(h ? h : 1u);
}
/* the queue's whole messages to USB, as many as its SysEx queue takes now (never waiting) */
static uint8_t mir_page_due;
static void mir_drain(void)
{
    while (mir_qr != mir_qw && !mir_page_due) {
        uint8_t m[MIR_MSG + 8];
        uint32_t n = 0;
        do
            m[n] = mir_q[(mir_qr + n) % MIR_QN];
        while (m[n++] != 0xF7 && n < sizeof m);
        if ((n + 2u) / 3u > ED_SX_ROOM())
            break;
        ota_wire_send(m, n);
        mir_qr += n, mir_sent += n;
    }
}
/* lcd.c: a fill or a blit, as it goes to the panel. While nothing is lost: every changed strip, sent. At a full
 * queue: lost, and a sweep begins at that row (mir_rot): rows above it wait (a changed strip there: its hash cleared,
 * mir_behind), so the healing redraws carry on down the screen, however much the top animates; each redraw's first
 * full queue moves the sweep there. A redraw with nothing lost ends the sweep; if rows waited, one more from the top */
static uint32_t mir_rot;
static uint8_t mir_fail, mir_behind, mir_pass;
static void mir_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint16_t c)
{
    uint32_t i, a, b, s, stride = w, yy;
    if (!mir_on || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    if (y + h > 240u)
        h = 240u - y;
    if (mir_pass == 1u)
        mir_pass = 2;                                    /* (the healing redraw has begun) */
    for (i = 0; i < h; i++) {
        const uint16_t *row = px ? px + i * stride : 0;
        int wait, sent;
        yy = y + i, wait = mir_lost && yy < mir_rot;
        if (!wait)
            mir_drain();                                 /* (USB takes some while this is drawn) */
        for (a = x; a < x + w; a = b) {                 /* strip by strip */
            s = a / MIR_SEG;
            b = (s + 1u) * MIR_SEG < x + w ? (s + 1u) * MIR_SEG : x + w;
            if (a == s * MIR_SEG && b == (s + 1u) * MIR_SEG) {   /* a whole strip: sent only if it changed */
                uint16_t hh = mir_strip_hash(row ? row + (a - x) : 0, c, MIR_SEG);
                if (mir_hash[yy][s] == hh)
                    continue;
                if (wait) {
                    mir_hash[yy][s] = 0, mir_behind = 1;
                    continue;
                }
                sent = mir_piece(a, yy, MIR_SEG, row ? row + (a - x) : 0, c) != 0;
                mir_hash[yy][s] = sent ? hh : 0;
            } else {                                     /* part of one: sent; the strip's hash no longer known */
                mir_hash[yy][s] = 0;
                if (wait) {
                    mir_behind = 1;
                    continue;
                }
                sent = mir_piece(a, yy, b - a, row ? row + (a - x) : 0, c) != 0;
            }
            if (!sent) {                                 /* (the queue is full: nothing more fits this time) */
                if (!mir_fail)
                    mir_rot = yy;
                mir_lost = 1, mir_fail = 1, mir_drop++;
                return;
            }
        }
    }
}
static void mir_start(uint32_t on)
{
    mir_on = (uint8_t)on;
    mir_qr = mir_qw = 0, mir_pn = 0, mir_used = 0, mir_lost = 0, mir_page_h = 0;
    memset(mir_hash, 0, sizeof mir_hash);
    mir_seen = fm1_ms, mir_rot = 0, mir_fail = 0, mir_behind = 0, mir_pass = 0, mir_page_due = 0;
    if (on)
        ui.force = 1;                                    /* the whole screen drawn again */
}

/* the page as the ring shows it (esper_ring.c esper_k, the knobs' texts as they were last drawn) into ed_out */
static uint32_t ed_page_build(void)
{
    uint32_t k, h = 2166136261u, i;
    const char *t = ui.home ? "HOME" : ui.menu ? "MENU" : cur_page()->title;
    ed_begin(ED_PAGE);
    ed_str(t, 12);
    ed_b(song.sel % NTRK);
    for (k = 0; k < 8u; k++) {
        const esper_knob_t *q = &esper_k[k];
        int32_t r = q->used && q->ratio >= 0 ? (q->ratio > 1000 ? 1000 : q->ratio) + 1 : 0;
        ed_b(q->used);
        ed_b((uint32_t)r >> 7), ed_b((uint32_t)r & 127u);
        ed_str(q->used ? q->label : "", 7);
        ed_str(q->used ? q->val : "", 7);
    }
    for (i = 5; i < ed_n; i++)
        h = (h ^ ed_out[i]) * 16777619u;
    return h | 1u;
}
/* main loop: the mirror's queue to USB as it empties, the page when it changes, the healing redraw */
static void mir_pump(void)
{
    if (!mir_on)
        return;
    if (fm1_ms - mir_seen > MIR_TIMEOUT) {               /* (the phone has gone: stop) */
        mir_start(0);
        return;
    }
    if (fm1_ms - mir_page_t >= 50u) {                   /* the page, ahead of the screen: a knob's value first */
        mir_page_t = fm1_ms;
        if (ed_page_build() != mir_page_h)
            mir_page_due = 1;                            /* (the screen's queue waits until it has gone) */
    }
    if (mir_page_due) {
        uint32_t h = ed_page_build();
        if ((ed_n + 3u) / 3u <= ED_SX_ROOM())
            mir_page_h = h, mir_page_due = 0, ed_send();
    }
    mir_drain();
    if (mir_lost && mir_qr == mir_qw && fm1_ms - mir_heal_t >= MIR_HEAL && mir_pass != 1u) {
        if (mir_pass == 2u && !mir_fail) {               /* a whole redraw, nothing lost: the sweep is done */
            if (!mir_behind) {
                mir_lost = 0, mir_pass = 0;
                return;
            }
            mir_rot = 0, mir_behind = 0;                 /* (rows waited above it: once more, from the top) */
        }
        mir_fail = 0, mir_pass = 1, mir_heal_t = fm1_ms;
        ui.force = 1;                                    /* (drawn again; the unchanged strips skipped) */
    }
}
static void ed_knob(uint32_t k, int32_t s)              /* KNOB k turned s clicks, as by hand */
{
    uint32_t e;
    int32_t dir;
    if (!s || k > 7u)
        return;
    if (k < 4u)
        e = panel.enc[EN_K1 + k], dir = panel.dir[EN_K1 + k];
    else
#if BOARD_SMK37
        e = esper_lo_enc(k - 4u, &dir);
#else
        return;                                          /* (the FM-1: four knobs a page) */
#endif
    ESPER_ENC_ADD(e, s * dir);
}

/* ------------------------------------------------------------ places --- */
#include "editor_menu.c"                                 /* (ED_MENU: the MENU settings' ids, for good; ed_menu_save) */
enum { PL_TRACK, PL_GLOBAL, PL_MENU, PL_KNOB };
typedef struct { uint8_t s, a, b; } place_t;
static uint32_t pl_row(uint32_t id)                      /* MENU setting id: its row (MI_COUNT: none) */
{
    uint32_t i;
    for (i = 0; i < ED_MENU_N; i++)
        if (ED_MENU[i][1] == id)
            return ED_MENU[i][0];
    return MI_COUNT;
}
static int32_t pl_lo(uint32_t row) { return row == MI_TUNE ? TUNE_MIN : 0; }   /* (a number: its values from min) */
/* the page's knob k: the place it stands for now, as a knob turned by hand moves it (ui_input.c mom_turn's pages) */
static int pl_knob(uint32_t k, place_t *p)
{
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int16_t *vp = 0;
    if (k > 3u || ui.menu)
        return 0;
    if (ui.home)
        d = home_param(k, &vp);
    else {
        if (((act_cols() >> k) & 1u) || !(pg->scope == SC_TRACK || pg->scope == SC_ENGINE || pg->scope == SC_GLOBAL) ||
            pg->graph == GR_EVENTS || pg->graph == GR_SONG || pg->graph == GR_BROWSE || pg->graph == GR_USER ||
            pg->graph == GR_PATS || pg->graph == GR_SLICES || pg->graph == GR_MOD)
            return 0;
        d = page_desc(pg, k, &vp);
    }
    if (!d || !vp)
        return 0;
    if (vp >= TSEL->p && vp < TSEL->p + P_COUNT)
        p->s = PL_TRACK, p->a = (uint8_t)song.sel, p->b = (uint8_t)(vp - TSEL->p);
    else if (vp >= song.g && vp < song.g + G_COUNT)
        p->s = PL_GLOBAL, p->a = 0, p->b = (uint8_t)(vp - song.g);
    else
        return 0;
    return 1;
}
/* a track's parameter or a global: its descriptor and value (0: no such place) */
static const param_desc_t *pl_param(const place_t *p, int16_t **vp)
{
    if (p->s == PL_TRACK && p->a < NTRK && p->b < P_COUNT) {
        *vp = &trk[p->a].p[p->b];
        return param_desc_of(trk[p->a].eng_req % NENGINES, p->b);
    }
    if (p->s == PL_GLOBAL && !p->a && p->b < G_COUNT) {
        *vp = &song.g[p->b];
        return &GP[p->b];
    }
    return 0;
}
/* a place as asked (a[0..2]) into p, the page's knob resolved: 0 none */
static int pl_of(const uint8_t *a, place_t *p)
{
    int16_t *vp;
    p->s = a[0], p->a = a[1], p->b = a[2];
    if (p->s == PL_KNOB)
        return !p->a && pl_knob(p->b, p);
    if (p->s == PL_MENU)
        return !p->a && pl_row(p->b) < MI_COUNT;
    return pl_param(p, &vp) != 0;
}
static int32_t pl_get(const place_t *p)
{
    int16_t *vp;
    uint32_t row;
    if (p->s == PL_MENU)
        return (int32_t)menu_get(row = pl_row(p->b)) + pl_lo(row);
    return pl_param(p, &vp) ? *vp : 0;
}
/* the value of p set (how 0) or moved by (how 1) v: NO_* why not, or 255 done */
static uint32_t pl_set(const place_t *p, int32_t v, uint32_t how)
{
    const param_desc_t *d;
    int16_t *vp;
    uint32_t row;
    if (how > 1u)
        return NO_UNKNOWN;                               /* (2 ask: not yet) */
    if (how)
        v += pl_get(p);
    if (p->s == PL_MENU) {
        int32_t lo = pl_lo(row = pl_row(p->b));
        menu_put(row, (uint32_t)(clamp(v, lo, lo + (int32_t)menu_n(row) - 1) - lo));
        if (row == MI_SERIAL)
            menu_serial_at = fm1_ms | 1u;               /* (applied 200 ms on: usb_serial_apply) */
        if (!MI_PROJECT(row))
            (void)ed_menu_save();
        ui.force = 1;
        return 255;
    }
    if (!(d = pl_param(p, &vp)))
        return NO_RANGE;
    if (p->s == PL_TRACK && chain_busy() && chain_owns(p->b))
        return NO_BUSY;                                  /* (a song plays: its sections own LEN DIV SWING GATE QNTZ) */
    if (p->s == PL_GLOBAL && p->b == G_ENGSEL) {         /* the selected track's engine: the safe path */
        set_engine((uint32_t)clamp(v, 0, NENGINES - 1));
    } else if (d->max > d->min) {
        *vp = (int16_t)param_fit(d, enum_orig(d, clamp(v, d->min, d->max)));
        if (p->s == PL_TRACK) {
            (void)motion_capture(&trk[p->a], p->b, *vp);
            if (p->a == song.sel)
                load_extend(TSEL);                       /* (ui.c undo: an audition's values) */
        }
    }
    ui.force = 1;
    return 255;
}
static void pl_reply(uint32_t cmd, const place_t *p)
{
    ed_begin(cmd), ed_b(p->s), ed_b(p->a), ed_b(p->b);
}
static void pl_desc(const place_t *p)
{
    uint32_t i, n;
    pl_reply(ED_DESC, p);
    if (p->s == PL_MENU) {
        uint32_t row = pl_row(p->b);
        int32_t lo = pl_lo(row);
        n = menu_n(row);
        ed_b(row == MI_TUNE ? F_INT : F_ENUM);
        ed_v(lo), ed_v(lo + (int32_t)n - 1), ed_v(lo);
        ed_str(MI_NAME[row], 12);
        ed_str(row == MI_TUNE ? "ct" : "", 4);
        for (i = 0; row != MI_TUNE && i < n && ed_n + 14u < sizeof ed_out; i++)
            ed_str(menu_vname(row, i), 12);
        return;
    }
    {
        int16_t *vp;
        const param_desc_t *d = pl_param(p, &vp);
        ed_b(d->fmt);
        ed_v(d->min), ed_v(d->max), ed_v(d->def);
        ed_str(d->label, 8);
        ed_str(d->unit, 8);
        if (d->fmt == F_ENUM && d->names)                /* (as many as fit; FM6's SLOT has 41) */
            for (i = 0, n = (uint32_t)(d->max - d->min) + 1u; i < n && ed_n + 10u < sizeof ed_out; i++)
                ed_str(d->names[i], 8);
    }
}
static void ed_hello(void)
{
    ed_begin(ED_HELLO);
    ed_str("ESPER " ESPER_VERSION, 16);
    ed_b(ESPER_LINK_VER);
#if BOARD_SMK37
    ed_b(2), ed_b(8);
#else
    ed_b(1), ed_b(4);
#endif
    ed_b(NTRK), ed_b(P_COUNT), ed_b(P_E0), ed_b(G_COUNT);
    ed_b(ED_FRAME_MAX & 127u), ed_b(ED_FRAME_MAX >> 7);
    ed_b(1), ed_b(1);                                    /* the features: id, version (web/ESPER_LINK.md) */
    ed_b(2), ed_b(1);
    ed_b(3), ed_b(1);
    ed_b(4), ed_b(1);
    ed_b(5), ed_b(1);                                    /* (5 watch and events, 6 hands: ESPER_LINK.md) */
    ed_b(6), ed_b(1);
    ed_b(0);
    ed_send();
}

/* ------------------------------------------------------------ hands --- */
static uint8_t ed_hands = 1, ed_lock, ed_hands_due;
static void hands_reply(void)
{
    ed_begin(ED_HANDS), ed_b(ed_hands), ed_b(ed_lock);
}
/* main loop: OCT- + OCT+ held together 0.6 .. 2 s and let go: the keyboard's lock on, or off again */
static void hands_keys(void)
{
    static uint8_t held;
    static uint32_t t0;
    uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]), d;
    if ((fm1_in.buttons & both) == both) {
        if (!held)
            held = 1, t0 = fm1_ms;
        return;
    }
    if (!held)
        return;
    held = 0, d = fm1_ms - t0;
    if (d < 600u || d >= 2000u)
        return;                                          /* (a brush of both; or UPDATE MODE's countdown, let go) */
    ed_lock = (uint8_t)!ed_lock, ed_hands = (uint8_t)!ed_lock, ed_hands_due = 1;
    ui_message(ed_lock ? "PHONE HANDS OFF" : "PHONE HANDS ON");
}
/* a write from the link landed on place p: the page's knob showing it lit, as if turned */
static void hands_lit(const place_t *p)
{
    place_t q;
    uint32_t k;
    for (k = 0; k < 4u; k++)
        if (pl_knob(k, &q) && q.s == p->s && q.a == p->a && q.b == p->b) {
            ui.hot_col = (uint8_t)k, ui.hot_t = 40;
            return;
        }
}

/* ------------------------------------------------------------ watch --- */
#define W_N 16u
#define W_MS 50u
#define W_TIMEOUT 8000u
enum { EV_TRANSPORT, EV_PAGE, EV_TRACK, EV_SONG, EV_POS, EV_N };
static struct {
    place_t p, at;                                       /* as asked; the place it stood for when last sent */
    int16_t v;
    uint8_t sent;
} w_list[W_N];
static uint8_t w_n, w_mask, w_due;                      /* (w_due: events to send at once, a bit each) */
static uint32_t w_seen, w_t;
static struct { uint8_t playing, sel, running, row; int16_t bpm; uint16_t step; const char *title; } w_last;
static int ed_room(void) { return (ed_n + 3u) / 3u <= ED_SX_ROOM(); }
static const char *w_title(void) { return ui.home ? "HOME" : ui.menu ? "MENU" : cur_page()->title; }
static void w_start(const uint8_t *a, uint32_t na)       /* the places, then the mask (none: stop) */
{
    uint32_t i;
    w_n = 0, w_mask = 0;
    if (!na)
        return;
    for (i = 0; i + 3u < na && w_n < W_N; i += 3u, w_n++)
        w_list[w_n].p.s = a[i], w_list[w_n].p.a = a[i + 1], w_list[w_n].p.b = a[i + 2], w_list[w_n].sent = 0;
    w_mask = a[na - 1u] & ((1u << EV_N) - 1u);
    w_due = w_mask;                                      /* (every event wanted: once now, as it stands) */
    w_seen = fm1_ms;
}
/* an event into ed_out (0: nothing to say) */
static int w_event(uint32_t kind)
{
    ed_begin(ED_EVENT), ed_b(kind);
    switch (kind) {
    case EV_TRANSPORT: ed_b(song.playing != 0), ed_v(song.g[G_BPM]); break;
    case EV_PAGE: ed_str(w_title(), 12); break;
    case EV_TRACK: ed_b(song.sel % NTRK); break;
    case EV_SONG: ed_b(chain.running != 0), ed_b(chain.row); break;
    default: ed_b(song.sel % NTRK), ed_v(TSEL->seq_idx); break;
    }
    return 1;
}
/* main loop: the watched places and the events, sent as they change and as USB has room (never waiting) */
static void w_pump(void)
{
    uint32_t i, k;
    if (!w_n && !w_mask)
        return;
    if (fm1_ms - w_seen > W_TIMEOUT) {                   /* (the phone has gone: stop) */
        w_n = 0, w_mask = 0;
        return;
    }
    if (fm1_ms - w_t < W_MS)
        return;
    w_t = fm1_ms;
    for (i = 0; i < w_n; i++) {
        place_t q = w_list[i].p;
        int32_t v;
        if (q.s == PL_KNOB ? !(!q.a && pl_knob(q.b, &q)) : !pl_of(&q.s, &q))
            continue;                                    /* (no place now: a page's knob that is an action) */
        v = pl_get(&q);
        if (w_list[i].sent && v == w_list[i].v && !memcmp(&q, &w_list[i].at, sizeof q))
            continue;
        pl_reply(ED_CHANGED, &q), ed_v(v);
        if (!ed_room())
            return;                                      /* (the rest next time) */
        ed_send();
        w_list[i].at = q, w_list[i].v = (int16_t)v, w_list[i].sent = 1;
    }
    if ((w_mask >> EV_TRANSPORT & 1u) && ((song.playing != 0) != w_last.playing || song.g[G_BPM] != w_last.bpm))
        w_due |= 1u << EV_TRANSPORT;
    if ((w_mask >> EV_PAGE & 1u) && w_title() != w_last.title)
        w_due |= 1u << EV_PAGE;
    if ((w_mask >> EV_TRACK & 1u) && song.sel != w_last.sel)
        w_due |= 1u << EV_TRACK;
    if ((w_mask >> EV_SONG & 1u) && ((chain.running != 0) != w_last.running || chain.row != w_last.row))
        w_due |= 1u << EV_SONG;
    if ((w_mask >> EV_POS & 1u) && song.playing && TSEL->seq_idx != w_last.step)
        w_due |= 1u << EV_POS;
    for (k = 0; k < EV_N; k++) {
        if (!((w_due >> k) & 1u))
            continue;
        w_event(k);
        if (!ed_room())
            return;
        ed_send();
        w_due &= (uint8_t)~(1u << k);
        if (k == EV_TRANSPORT) w_last.playing = song.playing != 0, w_last.bpm = song.g[G_BPM];
        if (k == EV_PAGE) w_last.title = w_title();
        if (k == EV_TRACK) w_last.sel = song.sel;
        if (k == EV_SONG) w_last.running = chain.running != 0, w_last.row = chain.row;
        if (k == EV_POS) w_last.step = TSEL->seq_idx;
    }
}

static void ed_handle(const uint8_t *f, uint32_t n)      /* f: the bytes between F0 and F7 */
{
    uint32_t cmd;
    const uint8_t *a;
    if (n < 4u)
        return;
    cmd = f[3], a = f + 4;
    if (cmd >= ED_BACKUP_LIST && cmd <= ED_BACKUP_PUT) {
        autosave_hold();                                 /* (a transfer: no autosave meanwhile, project.c) */
        ed_begin(cmd);
        if (ed_backup_handle(cmd, a, n - 4u))
            ed_send();
        return;
    }
    if (cmd == ED_MIRROR && n == 5u) {
        if (a[0] != 2u || !mir_on)                       /* (2 while on: the phone is still there, that is all) */
            mir_start(a[0] ? 1u : 0u);
        mir_seen = fm1_ms;
        ed_begin(cmd), ed_b(0), ed_send();
        return;
    }
    if (cmd == ED_PAGE && n == 4u) {
        mir_page_h = ed_page_build();
        ed_send();
        return;
    }
    if (cmd == ED_KNOB && n == 6u) {
        if (!ed_hands) {
            ed_no(cmd, NO_HANDS);
            return;
        }
        ed_knob(a[0], (int32_t)a[1] - 64);
        return;
    }
    if (cmd == ED_HANDS && (n == 4u || n == 5u)) {
        if (n == 5u && !a[0])
            ed_hands = 0;
        else if (n == 5u && !ed_lock)
            ed_hands = 1;
        hands_reply(), ed_send();
        return;
    }
    if (cmd == ED_WATCH && (n == 4u || (n - 5u) % 3u == 0u)) {
        w_start(a, n - 4u);
        ed_begin(cmd), ed_b(w_n), ed_b(w_mask), ed_send();
        return;
    }
    if (cmd == ED_HELLO && n == 4u) {
        ed_hello();
        return;
    }
    if ((cmd == ED_GET || cmd == ED_DESC) && n == 7u) {
        place_t p;
        if (!pl_of(a, &p)) {
            ed_no(cmd, NO_RANGE);
            return;
        }
        if (cmd == ED_DESC) {
            pl_desc(&p);
        } else {
            pl_reply(cmd, &p);
            ed_v(pl_get(&p));
        }
        ed_send();
        return;
    }
    if (cmd == ED_SET && (n == 9u || n == 10u)) {
        place_t p;
        uint32_t why;
        if (!pl_of(a, &p)) {
            ed_no(cmd, NO_RANGE);
            return;
        }
        if (!ed_hands) {
            ed_no(cmd, NO_HANDS);
            return;
        }
        if ((why = pl_set(&p, ed_rv(a + 3), n == 10u ? a[5] : 0u)) != 255u) {
            ed_no(cmd, why);
            return;
        }
        hands_lit(&p);
        pl_reply(cmd, &p);
        ed_v(pl_get(&p));
        ed_send();
        return;
    }
    if ((cmd == ED_INFO || cmd == ED_PING) && n == 4u) {
        ed_begin(cmd);
        if (cmd == ED_INFO) {
            ed_str("FELUCCA " FELUCCA_VERSION " ESPER " ESPER_VERSION, 24);
            ed_b(NTRK), ed_b(ESPER_LINK_VER), ed_b(ESPER_LINK_CAPS);
        } else
            ed_b(0);
        ed_send();
        return;
    }
    ed_no(cmd, cmd == ED_INFO || cmd == ED_PING || cmd == ED_HELLO || (cmd >= ED_MIRROR && cmd <= ED_HANDS) ? NO_LENGTH
                                                                                                    : NO_UNKNOWN);
}
/* main loop: ESPER's frames; anything else stays for ota_service() */
static void ed_service(void)
{
    const uint8_t *p;
    uint32_t n;
    mir_pump();
    hands_keys();
    if (ed_hands_due) {                                  /* (the lock changed on the keyboard: the phone told) */
        hands_reply();
        if (ed_room())
            ed_send(), ed_hands_due = 0;
    }
    w_pump();
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_HDR0 || p[1] != ED_HDR1 || p[2] != ED_HDR2)
        return;
    w_seen = fm1_ms;
    if (p[3] >= ED_BACKUP_LIST) {                        /* large frames: handled in place, then freed */
        ed_handle(p, n);
        ota_frame_done();
        return;
    }
    {
        static uint8_t f[16];
        uint32_t k = n > sizeof f ? sizeof f : n, i;
        for (i = 0; i < k; i++)
            f[i] = p[i];
        ota_frame_done();                                /* free the frame buffer before replying */
        ed_handle(f, k);
    }
}
