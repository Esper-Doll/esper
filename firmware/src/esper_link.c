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
 * MIR_HEAL ms. Strips that come out as they were last sent are not sent again (a hash per strip). */
#define ED_HDR0 0x7D
#define ED_HDR1 0x46
#define ED_HDR2 0x4C
enum { ED_INFO = 1, ED_PING = 25, ED_BACKUP_LIST = 65, ED_BACKUP_GET, ED_BACKUP_PUT, ED_MIRROR = 80, ED_ROWS, ED_PAGE,
       ED_KNOB };
#define ESPER_LINK_VER 2u
#define ESPER_LINK_CAPS 7u                               /* bit 0: the backup; 1: the mirror; 2: PAGE and KNOB */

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
        ed_knob(a[0], (int32_t)a[1] - 64);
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
    }                                                    /* (anything else of the editor's: unanswered) */
}
/* main loop: ESPER's frames; anything else stays for ota_service() */
static void ed_service(void)
{
    const uint8_t *p;
    uint32_t n;
    mir_pump();
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_HDR0 || p[1] != ED_HDR1 || p[2] != ED_HDR2)
        return;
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
