/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER LINK, version 2 (2026-12-06): the phone's SEANCE page. The screen mirrored (MIRROR, ROWS), rebuilt here from
 * the messages alone and compared with the emulator's own screen, pixel for pixel: on a fast link and on one as slow
 * as the SMK's USB MIDI (48 SysEx bytes a millisecond); the page's knobs (PAGE); a knob turned from the phone (KNOB);
 * the mirror stopping by itself when the phone goes quiet.
 * The SMK-37 Pro (BOARD_SMK37=1, its bench's helpers) or ESPER on the FM-1 (ESPER=1, no BOARD_SMK37: four knobs a page,
 * its own buttons); build/gen from the same board (tools/build.py --gen-only).
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/seance_test tests/seance_test.c -lm && build/seance_test
 * RECORD=file: also writes a demo (the companion's ?demo SEANCE): the messages a session sends, timed.
 * Link version 3 (web/ESPER_LINK.md): HELLO, NO, and places: GET / SET / DESC of a track's parameter, a global, a MENU
 * setting and the page's knob. Steps 2 and 3: HANDS (taken away by the phone, locked on the keyboard), a write lighting
 * its knob, WATCH (places pushed as they change, the events), and the watch stopping when the phone goes quiet. */
#if BOARD_SMK37
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"
#define NAV_EDIT() tap(13u)                              /* (EDIT) */
#define NAV_NEXT() tap(SMK_BTN_RIGHT)                    /* (the next page; on HOME: the next preset) */
#define NKNOBS 8u
#else
#include "../web/emu/felucca_web.c"
static int fails;
static void run_ms(uint32_t ms)
{
    uint32_t n = (uint32_t)(ms * 44.1 + 0.5), k;
    for (k = 0; k < n; k += 128u)
        web_render(n - k < 128u ? n - k : 128u);
}
static void result(const char *what, int ok, const char *note)
{
    printf("%-5s %s%s%s\n", ok ? "PASS" : "FAIL", what, note ? "  -- " : "", note ? note : "");
    fails += !ok;
}
static void press(uint32_t label)                        /* an FM-1 button pressed and let go */
{
    web_buttons(1u << label), run_ms(40);
    web_buttons(0), run_ms(300);
}
#define NAV_EDIT() press(B_EDIT)                         /* (EDIT; again: its next page) */
#define NAV_NEXT() (ui.home ? web_enc(EN_PRESET, 1), run_ms(60) : press(B_EDIT))
#define NKNOBS 4u
#endif

/* ---- the USB side: one frame in; every message out kept (the replies, and the mirror's own) */
static uint8_t lk_in[1024];
static uint32_t lk_inn, lk_have, sx_room = 100000u;
#define ED_SX_ROOM() sx_room
static uint8_t *out;                                     /* all messages: u32 ms, u16 n, the bytes */
static uint32_t outn, outcap, rx_at;
static int ota_frame_get(const uint8_t **p, uint32_t *n)
{
    if (!lk_have) return 0;
    *p = lk_in, *n = lk_inn;
    return 1;
}
static void ota_frame_done(void) { lk_have = 0; }
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    if (outn + n + 6u > outcap)
        out = realloc(out, outcap = (outcap + n + 6u) * 2u);
    out[outn] = (uint8_t)fm1_ms, out[outn + 1] = (uint8_t)(fm1_ms >> 8), out[outn + 2] = (uint8_t)(fm1_ms >> 16),
    out[outn + 3] = (uint8_t)(fm1_ms >> 24), out[outn + 4] = (uint8_t)n, out[outn + 5] = (uint8_t)(n >> 8);
    memcpy(out + outn + 6, p, n);
    outn += n + 6u;
    if (sx_room < 100000u)
        sx_room -= sx_room >= (n + 2u) / 3u ? (n + 2u) / 3u : sx_room;
    return 0;
}
#include "../firmware/src/esper_link.c"

/* ---- the phone: the screen rebuilt from ROWS, the page from PAGE */
static uint16_t ph_fb[240 * 240], ph_pal[64];
static char ph_title[16], ph_label[8][8], ph_val[8][8];
static int ph_ratio[8], ph_used[8];
static uint32_t ph_rows, ph_pages, ph_bytes;
static void phone_take(void)                             /* every message not yet read */
{
    while (rx_at < outn) {
        uint32_t n = out[rx_at + 4] | out[rx_at + 5] << 8;
        const uint8_t *m = out + rx_at + 6, *a = m + 5;
        rx_at += n + 6u;
        if (m[4] == ED_ROWS) {
            uint32_t x = (uint32_t)a[0] << 7 | a[1], y = (uint32_t)a[2] << 7 | a[3], w = (uint32_t)a[4] << 7 | a[5];
            uint32_t i = 6, px = 0, last = 0;
            ph_rows++, ph_bytes += n;
            while (px < w && i < n - 6u) {
                if (a[i] == 64) {
                    ph_pal[a[i + 1] & 63] = (uint16_t)(a[i + 2] << 9 | a[i + 3] << 2 | a[i + 4]);
                    i += 5;
                } else {
                    uint32_t t = a[i++], r, j;
                    if (t < 64u) last = t, r = 1;
                    else if (t == 127u) r = a[i++];
                    else r = t - 64u;
                    for (j = 0; j < r && px < w; j++, px++)
                        if (x + px < 240u && y < 240u)
                            ph_fb[y * 240u + x + px] = ph_pal[last];
                }
            }
        } else if (m[4] == ED_PAGE) {
            uint32_t i = 0, k, j;
            ph_pages++, ph_bytes += n;
            for (j = 0; a[i] && j < 15u; ) ph_title[j++] = (char)a[i++];
            ph_title[j] = 0, i++;
            i++;                                         /* (the track) */
            for (k = 0; k < 8u; k++) {
                ph_used[k] = a[i++];
                ph_ratio[k] = (int)(a[i] << 7 | a[i + 1]) - 1, i += 2;
                for (j = 0; a[i] && j < 7u; ) ph_label[k][j++] = (char)a[i++];
                ph_label[k][j] = 0, i++;
                for (j = 0; a[i] && j < 7u; ) ph_val[k][j++] = (char)a[i++];
                ph_val[k][j] = 0, i++;
            }
        }
    }
}
/* the emulator's screen every 10 ms, the last HIST of them: how old what the phone shows is */
#define HIST 50u
static uint16_t hist[HIST][240 * 240];
static uint32_t hist_n;
static uint32_t stale(uint32_t ms)                       /* phone pixels matching none of the screens of the last ms */
{
    uint32_t i, k, d = 0, n = ms / 10u + 1u;
    if (n > hist_n) n = hist_n;
    if (n > HIST) n = HIST;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t v = (uint16_t)(ph_fb[i] >> 8 | ph_fb[i] << 8);
        for (k = 0; k < n && hist[(hist_n - 1u - k) % HIST][i] != v; k++)
            ;
        d += k == n;
    }
    return d;
}
static uint32_t screen_diff(void)                        /* pixels the phone has wrong */
{
    uint32_t i, d = 0;
    for (i = 0; i < 240u * 240u; i++)
        d += ph_fb[i] != (uint16_t)(web_fb[i] >> 8 | web_fb[i] << 8);
    return d;
}
static void diff_box(void)
{
    uint32_t i, x0 = 999, y0 = 999, x1 = 0, y1 = 0;
    for (i = 0; i < 240u * 240u; i++)
        if (ph_fb[i] != (uint16_t)(web_fb[i] >> 8 | web_fb[i] << 8)) {
            uint32_t x = i % 240u, y = i / 240u;
            x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
        }
    printf("debug diff box %u,%u .. %u,%u\n", x0, y0, x1, y1);
}
static void send(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    lk_in[0] = 0x7D, lk_in[1] = 0x46, lk_in[2] = 0x4C, lk_in[3] = (uint8_t)cmd;
    memcpy(lk_in + 4, a, na);
    lk_inn = 4 + na, lk_have = 1;
    ed_service();
}
/* time passes with the link served every ms; slow: USB takes 16 packets (48 bytes) a ms, as the SMK's endpoint */
#define SXQ_TEST 64u                                     /* (the SMK: SXQ, 64 packets) */
static int slow;
static const char *shots;                                /* (RECSHOTS=dir: the keyboard's own screen every 500 ms) */
static uint32_t shot_t0, shot_next;
static void rec_shot(void)
{
    char fn[300];
    FILE *f;
    uint32_t i;
    snprintf(fn, sizeof fn, "%s/k%05u.ppm", shots, fm1_ms - shot_t0);
    if (!(f = fopen(fn, "wb"))) return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t v = (uint16_t)(web_fb[i] >> 8 | web_fb[i] << 8);
        uint8_t rgb[3] = {(uint8_t)((v >> 11 & 31) * 255 / 31), (uint8_t)((v >> 5 & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void link_ms(uint32_t ms)
{
    uint32_t t;
    for (t = 0; t < ms; t++) {
        if (t % 5u == 0u)
            run_ms(5);
        sx_room = slow ? (sx_room + 16u > SXQ_TEST ? SXQ_TEST : sx_room + 16u) : 100000u;
        ed_service();
        if (t % 10u == 0u)
            memcpy(hist[hist_n++ % HIST], web_fb, sizeof hist[0]);
        if (shots && shot_next && fm1_ms - shot_t0 >= shot_next)
            rec_shot(), shot_next += 500u;
        if (t % 1000u == 999u) {                         /* (the phone's keep-alive) */
            uint8_t on = 2;
            send(ED_MIRROR, &on, 1);
        }
    }
    phone_take();
}
/* ---- link v3: the last reply (its arguments, their count; 0: none since the request) */
static const uint8_t *reply(uint32_t from, uint32_t cmd, uint32_t *na)
{
    const uint8_t *r = 0;
    uint32_t at = from, n;
    while (at < outn) {
        n = out[at + 4] | out[at + 5] << 8;
        if (out[at + 6 + 4] == cmd)
            r = out + at + 6 + 5, *na = n - 6u;
        at += n + 6u;
    }
    return r;
}
static const uint8_t *ask(uint32_t cmd, const uint8_t *a, uint32_t n, uint32_t want, uint32_t *na)
{
    uint32_t from = outn;
    send(cmd, a, n);
    return reply(from, want, na);
}
static int32_t v14(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 7) - 8192; }
static void places(void)
{
    uint8_t a[8];
    const uint8_t *r;
    uint32_t n, i;
    int32_t v;
    char note[200];
    const param_desc_t *d;
    track_t *t = &trk[1];
    /* HELLO */
    r = ask(ED_HELLO, a, 0, ED_HELLO, &n);
    {
        int ok = r && n > 12u && !memcmp(r, "ESPER ", 6), places = 0;
        i = ok ? (uint32_t)strlen((const char *)r) + 1u : 0u;
        ok = ok && r[i] == 3 && r[i + 2] == NKNOBS && r[i + 3] == NTRK && r[i + 4] == P_COUNT && r[i + 5] == P_E0 &&
             r[i + 6] == G_COUNT;
        for (i += 9; ok && i + 1u < n && r[i]; i += 2)
            places |= r[i] == 4 && r[i + 1] == 1;
        snprintf(note, sizeof note, "%u bytes", n);
        result("LINK 3: HELLO: version 3, the board's knobs, the counts, the places feature", ok && places, note);
    }
    /* NO: an unknown command, a known one too short */
    r = ask(99, a, 0, ED_NO, &n);
    result("LINK 3: an unknown command is answered NO 0", r && n == 2 && r[0] == 99 && r[1] == NO_UNKNOWN, 0);
    a[0] = 0;
    r = ask(ED_GET, a, 1, ED_NO, &n);
    result("LINK 3: a short GET is answered NO 1", r && n == 2 && r[0] == ED_GET && r[1] == NO_LENGTH, 0);
    a[0] = 1, a[1] = 0, a[2] = G_COUNT;
    r = ask(ED_GET, a, 3, ED_NO, &n);
    result("LINK 3: no such place: NO 4", r && r[1] == NO_RANGE, 0);
    /* a track's parameter, not the selected track's: GET, SET, SET clamped, SET add */
    song.sel = 0;
    a[0] = 0, a[1] = 1, a[2] = P_LEVEL;
    r = ask(ED_GET, a, 3, ED_GET, &n);
    result("LINK 3: GET track 2's LEVEL", r && n == 5 && r[0] == 0 && r[1] == 1 && r[2] == P_LEVEL && v14(r + 3) == t->p[P_LEVEL], 0);
    a[3] = (uint8_t)((50 + 8192) & 127), a[4] = (uint8_t)((50 + 8192) >> 7);
    r = ask(ED_SET, a, 5, ED_SET, &n);
    snprintf(note, sizeof note, "reply %d, LEVEL %d, selected %u", r ? v14(r + 3) : -1, t->p[P_LEVEL], song.sel);
    result("LINK 3: SET track 2's LEVEL 50; the selection unchanged", r && v14(r + 3) == 50 && t->p[P_LEVEL] == 50 && song.sel == 0, note);
    d = param_desc_of(t->eng_req % NENGINES, P_LEVEL);
    a[3] = (uint8_t)((8000 + 8192) & 127), a[4] = (uint8_t)((8000 + 8192) >> 7);
    r = ask(ED_SET, a, 5, ED_SET, &n);
    result("LINK 3: SET past the top: clamped to its max", r && v14(r + 3) == d->max && t->p[P_LEVEL] == d->max, 0);
    a[3] = (uint8_t)((-10 + 8192) & 127), a[4] = (uint8_t)((-10 + 8192) >> 7), a[5] = 1;
    r = ask(ED_SET, a, 6, ED_SET, &n);
    result("LINK 3: SET add -10", r && v14(r + 3) == d->max - 10 && t->p[P_LEVEL] == d->max - 10, 0);
    a[5] = 2;
    r = ask(ED_SET, a, 6, ED_NO, &n);
    result("LINK 3: SET ask (not built): NO 0, nothing changed", r && r[1] == NO_UNKNOWN && t->p[P_LEVEL] == d->max - 10, 0);
    /* DESC */
    r = ask(ED_DESC, a, 3, ED_DESC, &n);
    snprintf(note, sizeof note, "fmt %u, %d..%d, label \"%s\"", r ? r[3] : 0, r ? v14(r + 4) : 0, r ? v14(r + 6) : 0,
             r ? (const char *)r + 10 : "");
    result("LINK 3: DESC of LEVEL: its format, range, default, label", r && r[3] == d->fmt && v14(r + 4) == d->min &&
           v14(r + 6) == d->max && v14(r + 8) == d->def && !strcmp((const char *)r + 10, d->label), note);
    /* an F_ENUM's names: the selected track's engine (a global) */
    a[0] = 1, a[1] = 0, a[2] = G_ENGSEL;
    r = ask(ED_DESC, a, 3, ED_DESC, &n);
    {
        uint32_t k = 10, names = 0;
        if (r) {
            k += (uint32_t)strlen((const char *)r + k) + 1u;
            k += (uint32_t)strlen((const char *)r + k) + 1u;
            for (; k < n; k += (uint32_t)strlen((const char *)r + k) + 1u)
                names++;
        }
        snprintf(note, sizeof note, "%u names of %d", names, r ? v14(r + 6) - v14(r + 4) + 1 : 0);
        result("LINK 3: DESC of the engine: an F_ENUM with every name", r && r[3] == F_ENUM &&
               (int32_t)names == v14(r + 6) - v14(r + 4) + 1, note);
    }
    /* a MENU setting: TUNE (id 23), a number in cents, kept with the project */
    a[0] = 2, a[1] = 0, a[2] = 23;
    r = ask(ED_DESC, a, 3, ED_DESC, &n);
    result("LINK 3: DESC of MENU TUNE: a number, -50..50, unit ct", r && r[3] == F_INT && v14(r + 4) == -50 &&
           v14(r + 6) == 50 && !strcmp((const char *)r + 10, "TUNE") && !strcmp((const char *)r + 15, "ct"), 0);
    a[3] = (uint8_t)((12 + 8192) & 127), a[4] = (uint8_t)((12 + 8192) >> 7);
    r = ask(ED_SET, a, 5, ED_SET, &n);
    snprintf(note, sizeof note, "reply %d, G_TUNE %d", r ? v14(r + 3) : -99, song.g[G_TUNE]);
    result("LINK 3: SET MENU TUNE 12 cents", r && v14(r + 3) == 12 && song.g[G_TUNE] == 12, note);
    a[3] = (uint8_t)(8192 & 127), a[4] = (uint8_t)(8192 >> 7);
    (void)ask(ED_SET, a, 5, ED_SET, &n);
    /* the page's knob: on HOME, K1 is the engine's first knob, named as its place */
    go_home(), run_ms(200);
    a[0] = 3, a[1] = 0, a[2] = 0;
    r = ask(ED_GET, a, 3, ED_GET, &n);
    {
        uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[0];
        snprintf(note, sizeof note, "place %u %u %u, want 0 %u %u", r ? r[0] : 9, r ? r[1] : 9, r ? r[2] : 99, song.sel, id);
        result("LINK 3: GET the page's K1 on HOME: the engine's first knob, named as its place",
               r && r[0] == 0 && r[1] == song.sel && r[2] == id && v14(r + 3) == TSEL->p[id], note);
        v = TSEL->p[id];
        a[3] = 1, a[4] = 64, a[5] = 1;                   /* (add +1 - 8192 + 8192: 1 << 0 in v14 is 1, 64 << 7) */
        a[3] = (uint8_t)((1 + 8192) & 127), a[4] = (uint8_t)((1 + 8192) >> 7);
        r = ask(ED_SET, a, 6, ED_SET, &n);
        d = param_desc_of(TSEL->eng_req % NENGINES, id);
        result("LINK 3: SET add 1 on the page's K1 moves its place", r && r[0] == 0 && TSEL->p[id] == (v < d->max ? v + 1 : v), 0);
    }
    a[2] = 7;
    r = ask(ED_GET, a, 3, ED_NO, &n);
    result("LINK 3: the page's K8: no place (NO 4)", r && r[1] == NO_RANGE, 0);
}

/* ---- link 3 steps 2 and 3: hands, watch */
static void tick(uint32_t ms)                            /* time passes; the link served every ms; the phone says nothing */
{
    uint32_t t;
    for (t = 0; t < ms; t++) {
        if (t % 5u == 0u)
            run_ms(5);
        ed_service();
    }
}
static uint32_t count_from(uint32_t from, uint32_t cmd, uint32_t kind, int k)   /* messages cmd (and kind = first byte) */
{
    uint32_t at = from, n, c = 0;
    while (at < outn) {
        n = out[at + 4] | out[at + 5] << 8;
        if (out[at + 6 + 4] == cmd && (k < 0 || out[at + 6 + 5] == kind))
            c++;
        at += n + 6u;
    }
    return c;
}
static void both_octs(uint32_t ms)                       /* OCT- and OCT+ held together ms, then let go */
{
    uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    fm1_in.buttons |= both;
    hands_keys();
    fm1_ms += ms;
    hands_keys();
    fm1_in.buttons &= ~both;
    hands_keys();
}
static void hands_watch(void)
{
    uint8_t a[64];
    const uint8_t *r;
    uint32_t n, from;
    char note[200];
    uint32_t sel0 = song.sel;
    int16_t lvl0 = trk[1].p[P_LEVEL];
    /* hands */
    r = ask(ED_HANDS, a, 0, ED_HANDS, &n);
    result("LINK 3: HANDS: on, not locked, at first", r && n == 2 && r[0] == 1 && r[1] == 0, 0);
    a[0] = 0;
    r = ask(ED_HANDS, a, 1, ED_HANDS, &n);
    result("LINK 3: HANDS 0 takes them away", r && r[0] == 0 && r[1] == 0, 0);
    a[0] = 0, a[1] = 1, a[2] = P_LEVEL, a[3] = (uint8_t)((40 + 8192) & 127), a[4] = (uint8_t)((40 + 8192) >> 7);
    {
        int16_t was = trk[1].p[P_LEVEL];
        r = ask(ED_SET, a, 5, ED_NO, &n);
        result("LINK 3: hands off: SET refused (NO 3), nothing changed", r && r[0] == ED_SET && r[1] == NO_HANDS && trk[1].p[P_LEVEL] == was, 0);
    }
    a[0] = 0, a[1] = 64 + 3;
    r = ask(ED_KNOB, a, 2, ED_NO, &n);
    result("LINK 3: hands off: KNOB refused (NO 3)", r && r[0] == ED_KNOB && r[1] == NO_HANDS, 0);
    a[0] = 0, a[1] = 1, a[2] = P_LEVEL;
    r = ask(ED_GET, a, 3, ED_GET, &n);
    result("LINK 3: hands off: GET still answered", r && n == 5, 0);
    a[0] = 1;
    r = ask(ED_HANDS, a, 1, ED_HANDS, &n);
    result("LINK 3: HANDS 1 gives them back", r && r[0] == 1 && r[1] == 0, 0);
    /* the keyboard's lock: OCT- + OCT+ held a second */
    both_octs(300);
    result("LINK 3: a brush of OCT- + OCT+ (0.3 s): nothing", ed_hands == 1 && ed_lock == 0, 0);
    both_octs(2600);
    result("LINK 3: OCT- + OCT+ held past 2 s (UPDATE MODE's countdown, let go): nothing", ed_hands == 1 && ed_lock == 0, 0);
    from = outn;
    both_octs(1000);
    tick(5);
    result("LINK 3: OCT- + OCT+ held 1 s: hands off and locked, the phone told unasked",
           ed_hands == 0 && ed_lock == 1 && count_from(from, ED_HANDS, 0, 0) == 1, 0);
    a[0] = 1;
    r = ask(ED_HANDS, a, 1, ED_HANDS, &n);
    result("LINK 3: locked: HANDS 1 from the phone refused (still off, locked)", r && r[0] == 0 && r[1] == 1, 0);
    from = outn;
    both_octs(1000);
    tick(5);
    result("LINK 3: OCT- + OCT+ held 1 s again: hands back, unlocked, the phone told",
           ed_hands == 1 && ed_lock == 0 && count_from(from, ED_HANDS, 1, 0) == 1, 0);
    /* a write lights its knob */
    go_home(), run_ms(200);
    ui.hot_t = 0, ui.hot_col = 3;
    {
        uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[0];
        a[0] = 0, a[1] = (uint8_t)song.sel, a[2] = (uint8_t)id, a[3] = (uint8_t)((TSEL->p[id] + 8192) & 127), a[4] = (uint8_t)((TSEL->p[id] + 8192) >> 7);
        r = ask(ED_SET, a, 5, ED_SET, &n);
        result("LINK 3: a SET of the page's K1 lights K1, as if turned", r && ui.hot_col == 0 && ui.hot_t > 0, 0);
    }
    /* watch: track 2's LEVEL, the page's K1; transport and track events */
    from = outn;
    a[0] = 0, a[1] = 1, a[2] = P_LEVEL, a[3] = 3, a[4] = 0, a[5] = 0, a[6] = (1u << EV_TRANSPORT) | (1u << EV_TRACK);
    r = ask(ED_WATCH, a, 7, ED_WATCH, &n);
    result("LINK 3: WATCH two places and two events", r && r[0] == 2 && r[1] == ((1u << EV_TRANSPORT) | (1u << EV_TRACK)), 0);
    tick(120);
    snprintf(note, sizeof note, "%u CHANGED, %u transport, %u track", count_from(from, ED_CHANGED, 0, -1),
             count_from(from, ED_EVENT, EV_TRANSPORT, 0), count_from(from, ED_EVENT, EV_TRACK, 0));
    result("LINK 3: WATCH: each place and event sent at once, as it stands",
           count_from(from, ED_CHANGED, 0, -1) == 2 && count_from(from, ED_EVENT, EV_TRANSPORT, 0) == 1 && count_from(from, ED_EVENT, EV_TRACK, 0) == 1, note);
    from = outn;
    tick(300);
    result("LINK 3: WATCH: nothing again while nothing changes", count_from(from, ED_CHANGED, 0, -1) == 0 && count_from(from, ED_EVENT, 0, -1) == 0, 0);
    from = outn;
    trk[1].p[P_LEVEL] = 33;                              /* (changed on the keyboard) */
    tick(120);
    {
        uint32_t na = 0;
        r = reply(from, ED_CHANGED, &na);
        result("LINK 3: WATCH: a change on the keyboard comes unasked", r && r[0] == 0 && r[1] == 1 && r[2] == P_LEVEL && v14(r + 3) == 33 &&
               count_from(from, ED_CHANGED, 0, -1) == 1, 0);
    }
    from = outn;
    song.sel = (song.sel + 1u) % NTRK, ui.force = 1;
    tick(150);
    {
        uint32_t na = 0;
        r = reply(from, ED_CHANGED, &na);
        snprintf(note, sizeof note, "track event %u; K1 now %u %u %u", count_from(from, ED_EVENT, EV_TRACK, 0), r ? r[0] : 9, r ? r[1] : 9, r ? r[2] : 99);
        result("LINK 3: WATCH: another track selected: the event, and K1 as the place it stands for now",
               count_from(from, ED_EVENT, EV_TRACK, 0) == 1 && r && r[0] == 0 && r[1] == song.sel, note);
    }
    from = outn;
    song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 1);
    tick(120);
    result("LINK 3: WATCH: the tempo changed: a transport event", count_from(from, ED_EVENT, EV_TRANSPORT, 0) == 1, 0);
    song.g[G_BPM] = (int16_t)(song.g[G_BPM] - 1);
    tick(W_TIMEOUT + 200u);
    result("LINK 3: WATCH stops when the phone has said nothing for a while", !w_n && !w_mask, 0);
    song.sel = sel0, trk[1].p[P_LEVEL] = lvl0, ui.force = 1;   /* (the keyboard as it was, for the tests after) */
    go_home(), run_ms(300);
}

int main(void)
{
    uint8_t a[4];
    uint32_t d, b0, t0, i;
    const char *rec = getenv("RECORD");
    int ok;
    char note[200];
    web_nor_erase(), web_boot(), run_ms(800), go_home();
    web_lcd_hook = mir_rect;

    /* INFO: version 2, mirror and knobs */
    send(ED_INFO, a, 0);
    {
        const uint8_t *m = out + outn - 0, *r = 0;
        uint32_t at = 0, n = 0;
        while (at < outn) { n = out[at + 4] | out[at + 5] << 8; r = out + at + 6; at += n + 6u; }
        (void)m;
        i = (uint32_t)strlen((const char *)r + 5) + 1u;
        snprintf(note, sizeof note, "link v%u caps %u", r[5 + i + 1], r[5 + i + 2]);
        result("SEANCE: INFO says link 3, mirror, knobs, places, hands, watch", r[5 + i + 1] == 3 && r[5 + i + 2] == 63, note);
    }
    rx_at = outn;
    places();
    hands_watch();
    rx_at = outn;

    /* the mirror on, a fast link: the phone's screen is the keyboard's */
    a[0] = 1, send(ED_MIRROR, a, 1);
    b0 = ph_bytes;
    link_ms(600);
    d = screen_diff();
    if (d) diff_box();
    snprintf(note, sizeof note, "%u pixels differ; %u rows, %u bytes for the whole screen", d, ph_rows, ph_bytes - b0);
    result("SEANCE: mirrored, every pixel (HOME)", d == 0, note);
    {   /* a phone that opens while the mirror runs (a reload): MIRROR 1 starts afresh, every pixel and colour sent */
        link_ms(300);
        phone_take(), memset(ph_fb, 0, sizeof ph_fb), memset(ph_pal, 0, sizeof ph_pal);
        a[0] = 1, send(ED_MIRROR, a, 1);
        link_ms(800);
        d = screen_diff();
        snprintf(note, sizeof note, "%u pixels differ", d);
        result("SEANCE: MIRROR 1 while mirroring: a new phone gets the whole screen", d == 0, note);
    }
    snprintf(note, sizeof note, "title %s, knob 1 %s %s", ph_title, ph_label[0], ph_val[0]);
    result("SEANCE: PAGE sent by itself, the ring's knobs", ph_pages > 0 && ph_title[0] && ph_used[0] && ph_label[0][0], note);

    /* a knob turned from the phone, as by hand: its value moves, the page says so, the screen follows */
    {
        char before[8];
        memcpy(before, ph_val[0], 8);
        a[0] = 0, a[1] = 64 + 6, send(ED_KNOB, a, 2);
        link_ms(400);
        snprintf(note, sizeof note, "%s -> %s; screen %u pixels off", before, ph_val[0], screen_diff());
        result("SEANCE: KNOB 1 turned from the phone", strcmp(before, ph_val[0]) != 0 && screen_diff() == 0, note);
        memcpy(before, ph_val[5], 8);
        a[0] = 5, a[1] = 64 - 4, send(ED_KNOB, a, 2);
        link_ms(400);
        snprintf(note, sizeof note, "%s %s -> %s", ph_label[5], before, ph_val[5]);
        if (NKNOBS > 5u)
            result("SEANCE: KNOB 6 (below the ring) turned from the phone", !ph_used[5] || strcmp(before, ph_val[5]) != 0, note);
        else
            result("SEANCE: KNOB 6 on four knobs: nothing (the page has none)", !ph_used[5] && !strcmp(before, ph_val[5]), note);
    }

    /* the slow link, as the SMK's: a still page exact; pages that animate nearly so; a knob's change fast */
    slow = 1;
    {   /* a phone that opens on the slow link: the whole screen reaches it, the bottom too, though the top animates */
        uint32_t t;
        go_home(), link_ms(500);
        phone_take(), memset(ph_fb, 0, sizeof ph_fb), memset(ph_pal, 0, sizeof ph_pal);
        a[0] = 1, send(ED_MIRROR, a, 1);
        for (t = 0; t < 4000u && stale(400) >= 60u; t += 100u)
            link_ms(100);
        d = stale(400);
        snprintf(note, sizeof note, "%u ms until under 60 pixels were older than 400 ms (%u)", t, d);
        result("SEANCE: slow link, a new phone: the whole screen within 2.5 s", t <= 2500u, note);
    }
    go_home(), link_ms(1500);
    d = stale(300);
    snprintf(note, sizeof note, "%u pixels older than 300 ms (%u differ from this instant)", d, screen_diff());
    result("SEANCE: slow link, HOME: under 5 % of it older than 300 ms", d < 2880u, note);
    for (i = 0; i < 3u; i++) {
        if (i) NAV_NEXT(); else NAV_EDIT();             /* (EDIT, then its next pages) */
        b0 = ph_bytes, t0 = fm1_ms;
        link_ms(1500);
        d = stale(400);
        snprintf(note, sizeof note, "page %s: %u pixels older than 400 ms (%.2f %%); %u bytes in %u ms", ph_title, d,
                 d / 576.0, ph_bytes - b0, fm1_ms - t0);
        result("SEANCE: slow link, a page that moves: under 5 % of it older than 400 ms", d < 2880u, note);
    }
    {   /* a knob turned on the slow link: the phone knows its new value, and its screen follows */
        uint32_t t = 0;
        char before[8];
        memcpy(before, ph_val[0], 8);
        a[0] = 0, a[1] = 64 + 3, send(ED_KNOB, a, 2);
        do link_ms(10), t += 10; while (!strcmp(before, ph_val[0]) && t < 2000u);
        snprintf(note, sizeof note, "%s %s -> %s in %u ms; screen %.1f %% off", ph_label[0], before, ph_val[0], t,
                 screen_diff() / 576.0);
        result("SEANCE: slow link, a knob's new value on the phone within 300 ms", t <= 300u, note);
    }
    slow = 0;

    /* quiet phone: the mirror stops by itself */
    for (i = 0; i < 7000u; i += 5u)
        run_ms(5), ed_service();
    result("SEANCE: the mirror stops when the phone goes quiet", !mir_on, mir_on ? "still on" : 0);

    /* RECORD: a short session for the companion's demo (HOME, knobs, the pages after it), every message timed */
    if (rec) {
        FILE *f = fopen(rec, "wb");
        slow = 1;                                        /* (as a phone sees it) */
        uint32_t start;
        go_home(), run_ms(200);
        a[0] = 1, send(ED_MIRROR, a, 1);
        rx_at = outn, start = outn, t0 = fm1_ms;
        if ((shots = getenv("RECSHOTS")) != 0)
            shot_t0 = t0, shot_next = 500u;
        link_ms(1500);
        for (i = 0; i < 10u; i++) { a[0] = 0, a[1] = 64 + 2, send(ED_KNOB, a, 2); link_ms(120); }
        for (i = 0; i < 6u; i++) { a[0] = 2, a[1] = 64 - 3, send(ED_KNOB, a, 2); link_ms(120); }
        link_ms(1000);
        NAV_NEXT(), link_ms(1500);                       /* (HOME: the next preset) */
        for (i = 0; i < 4u; i++) {
            if (i) NAV_NEXT(); else NAV_EDIT();
            link_ms(1600);                               /* (EDIT, then its pages) */
            for (d = 0; d < 6u; d++) { a[0] = (uint8_t)(d % 4u), a[1] = 64 + (d & 1u ? -2 : 3), send(ED_KNOB, a, 2); link_ms(150); }
        }
        go_home(), link_ms(1500);
        fwrite("SEAN", 1, 4, f);
        for (i = start; i < outn;) {                     /* each: ms from the start (u32), length (u16), the bytes */
            uint32_t n = out[i + 4] | out[i + 5] << 8, ms = (out[i] | out[i + 1] << 8 | out[i + 2] << 16 | (uint32_t)out[i + 3] << 24) - t0;
            if (out[i + 6 + 4] == ED_ROWS || out[i + 6 + 4] == ED_PAGE) {
                uint8_t h[6] = {(uint8_t)ms, (uint8_t)(ms >> 8), (uint8_t)(ms >> 16), (uint8_t)(ms >> 24), (uint8_t)n, (uint8_t)(n >> 8)};
                fwrite(h, 1, 6, f), fwrite(out + i + 6, 1, n, f);
            }
            i += n + 6u;
        }
        fclose(f);
        printf("info  RECORD: %s, %u ms of the session\n", rec, fm1_ms - t0);
    }
    (void)ok;
    printf("%s\n", fails ? "SEANCE: FAILED" : "SEANCE: all passed");
    return fails;
}
