/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER test bench: GPL-3.0-only (on GHOULBOX, Felucca and the SMK-37 port; see their notices) */
/* ESPER: the SMK-37 Pro build in the emulator (web/emu/felucca_web.c, BOARD_SMK37=1), natively, driven through
 * the controls the unit has (tests/smk_host_input.h) and checked against what the screen, the LEDs, the tracks
 * and the audio show. One function a check; each prints PASS / FAIL / TODO (a phase-1 check whose feature is not
 * built yet: reported, not failed). SHOTS=dir writes the screens as PPM (tests/esper_shots.py makes PNGs).
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/esper_test tests/esper_test.c -lm && build/esper_test
 * Exit status: the number of FAILs. */
#include "../web/emu/felucca_web.c"
#include <time.h>

static int fails, todos;
static const char *shots;
static int shot_now;                                   /* (1: the screen as it is, no time run first) */

static void run_ms(uint32_t ms)
{
    uint32_t n = (uint32_t)(ms * 44.1 + 0.5), k;
    for (k = 0; k < n; k += 128u)
        web_render(n - k < 128u ? n - k : 128u);
}
static float level_ms(uint32_t ms)                 /* peak |sample| over ms of audio */
{
    uint32_t n = (uint32_t)(ms * 44.1 + 0.5), k, i, m;
    float pk = 0;
    for (k = 0; k < n; k += m) {
        m = n - k < 128u ? n - k : 128u;
        web_render(m);
        for (i = 0; i < m; i++) {
            float a = out_l[i] < 0 ? -out_l[i] : out_l[i];
            if (a > pk)
                pk = a;
        }
    }
    return pk;
}
static void tap(uint32_t id)                       /* an SMK button pressed and let go */
{
    web_smk_buttons(1u << id);
    run_ms(40);
    web_smk_buttons(0);
    run_ms(60);
}
static void shot(const char *name)
{
    char path[256];
    FILE *f;
    uint32_t i;
    if (!shots)
        return;
    if (!shot_now)
        run_ms(40);
    snprintf(path, sizeof path, "%s/%s.ppm", shots, name);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t v = (uint16_t)(web_fb[i] >> 8 | web_fb[i] << 8);   /* (the panel's byte order) */
        uint8_t px[3] = {(uint8_t)((v >> 11) << 3), (uint8_t)(((v >> 5) & 63u) << 2), (uint8_t)((v & 31u) << 3)};
        fwrite(px, 3, 1, f);
    }
    fclose(f);
    snprintf(path, sizeof path, "%s/%s.pads", shots, name);   /* the 16 pads' colours (0..7 the top row) */
    if ((f = fopen(path, "w"))) {
        for (i = 0; i < 16u; i++)
            fprintf(f, "%06x\n", padled_rgb[i]);
        fclose(f);
    }
}
static void result(const char *what, int ok, const char *note)
{
    printf("%-5s %s%s%s\n", ok ? "PASS" : "FAIL", what, note ? "  -- " : "", note ? note : "");
    fails += !ok;
}
static void todo(const char *what, const char *now)
{
    printf("TODO  %s  -- now: %s\n", what, now);
    todos++;
}

/* --------------------------------------------------- the bench itself --- */
static void check_bench(void)
{
    int ok = 1;
    uint32_t i;
    static const uint8_t WN[SMK_NPAD] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    for (i = 0; i < SMK_NPAD; i++)                 /* the copied tables against smk_input.h's values */
        ok &= SMK_WHITE_NOTE[i] == WN[i];
    result("bench: the stand-in's pad table matches smk_input.h", ok, 0);
    result("bench: boots to the main loop", web_booted && !web_boot_ms && ui.home, 0);
    result("bench: the screen draws", web_screen_draws() > 10u, 0);
    shot("00_home");
}

/* --------------------------------------------- what the port does today --- */
static void check_baseline(void)
{
    int16_t before;
    (void)before;
    uint32_t i, lit = 0;
    float pk;
    /* a pad plays the selected track (white key) */
    run_ms(300);
    web_smk_pad(8, 110);                           /* bottom-left pad: F3 */
    pk = level_ms(200);
    web_smk_pad(8, 0);
    run_ms(400);
    result("pads: a hit sounds", pk > 0.005f, 0);
    for (i = 0; i < SMK_NPAD; i++)
        lit += web_smk_padled(i) != 0u;
    printf("info  pad LEDs lit on HOME: %u of 16\n", lit);
    /* the keys */
    web_smk_key(SMK_KEY_F3 + 7u, 100);
    pk = level_ms(200);
    web_smk_key(SMK_KEY_F3 + 7u, 0);
    run_ms(400);
    result("keys: a key sounds", pk > 0.005f, 0);
    tap(13);                                       /* PARA = EDIT */
    shot("01_edit");
    tap(3);                                        /* > : the next page of the family */
    printf("info  > on EDIT goes to %s\n", cur_page()->title);
    shot("02_edit_next");
    tap(12);                                       /* PATCH = HOME */
    run_ms(100);
    result("PATCH goes HOME", ui.home != 0u, 0);
}

/* ---------------------------------------------- phase 1 (to be built) --- */
/* the state a knob can change: the tracks, the globals, the song chain and the list pages' cursors */
static uint8_t snap_buf[sizeof trk + sizeof song.g + sizeof chain_config + 8];
static void snap(uint8_t *b)
{
    memcpy(b, trk, sizeof trk);
    b += sizeof trk;
    memcpy(b, song.g, sizeof song.g);
    b += sizeof song.g;
    memcpy(b, &chain_config, sizeof chain_config);
    b += sizeof chain_config;
    b[0] = ui.song_row, b[1] = ui.song_trk, b[2] = ui.cursor, b[3] = ui.bank, b[4] = (uint8_t)crank.strokes;
    b[5] = (uint8_t)crank.speed, b[6] = ui.act, b[7] = 0;
}
static int knob_moves(uint32_t k)                  /* knob k (0..7) changes something, one way or the other */
{
    static uint8_t a[sizeof snap_buf];
    int32_t d;
    for (d = 2; d >= -2; d -= 4) {
        snap(a);
        web_smk_knob(k, d);
        run_ms(40);
        snap(snap_buf);
        if (memcmp(a, snap_buf, sizeof a))
            return 1;
    }
    return 0;
}
static uint32_t page_slots(uint32_t i)            /* the knobs a page (and its partner) have, as a mask */
{
    uint32_t m = 0, k, p = esper_pair(i);
    for (k = 0; k < 4u; k++)
        if (PAGES[i].id[k] != 0xFFu || PAGES[i].graph != GR_NONE)
            m |= 1u << k;
    if (p != ESPER_NONE && !(p & ESPER_SECOND) && page_visible(p))
        for (k = 0; k < 4u; k++)
            if (PAGES[p].id[k] != 0xFFu || PAGES[p].graph != GR_NONE)
                m |= 1u << (k + 4u);
    return m;
}
static void check_knobs(void)
{
    uint32_t i, k, full = 0, total = 0, short8 = 0, bad = 0;
    char line[160];
    static uint8_t keep[sizeof snap_buf];
    snap(keep);                                    /* (put back at the end: the sweep turns everything) */
    go_home();
    run_ms(60);
    {
        uint32_t m = 0;
        for (k = 0; k < 8u; k++)
            m |= (uint32_t)knob_moves(k) << k;
        printf("info  HOME: knobs moving %u%u%u%u %u%u%u%u\n", m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1, m >> 4 & 1,
               m >> 5 & 1, m >> 6 & 1, m >> 7 & 1);
        result("1a HOME: all 8 knobs change something", m == 0xFFu, 0);
    }
    for (i = 0; i < NPAGES; i++) {
        uint32_t want, got = 0;
        if (!page_visible(i) || esper_skip_page(i) || PAGES[i].graph == GR_USER || PAGES[i].graph == GR_SLOTS ||
            PAGES[i].graph == GR_TOOLS || PAGES[i].graph == GR_PATS)
            continue;                              /* (SAVE's pages: a turn there is a load / save / erase action) */
        ui.home = 0;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(40);
        want = page_slots(i);
        for (k = 0; k < 8u; k++)
            if ((want >> k) & 1u)
                got |= (uint32_t)knob_moves(k) << k;
        total++;
        if (got == want && want == 0xFFu)
            full++;
        else if (got == want)
            short8++;
        else
            bad++;
        if (got != want || want != 0xFFu) {
            snprintf(line, sizeof line, "%-10s slots %u%u%u%u %u%u%u%u  moving %u%u%u%u %u%u%u%u", PAGES[i].title,
                     want & 1, want >> 1 & 1, want >> 2 & 1, want >> 3 & 1, want >> 4 & 1, want >> 5 & 1, want >> 6 & 1,
                     want >> 7 & 1, got & 1, got >> 1 & 1, got >> 2 & 1, got >> 3 & 1, got >> 4 & 1, got >> 5 & 1,
                     got >> 6 & 1, got >> 7 & 1);
            printf("%s  %s\n", got == want ? "info " : "FAIL ", line);
        }
    }
    printf("info  pages: %u with 8 live knobs, %u with fewer slots (all live), %u with a dead slot\n", full, short8, bad);
    fails += (int)bad;
    if (short8)
        todo("1b every page has 8 parameters", "the pages above have fewer than 8 (empty slots: dashed on the ring)");
    if (song.playing)
        tap(16);
    memcpy(trk, keep, sizeof trk);
    memcpy(song.g, keep + sizeof trk, sizeof song.g);
    memcpy(&chain_config, keep + sizeof trk + sizeof song.g, sizeof chain_config);
    go_home();
    run_ms(200);
}
static void check_track_cycle(void)
{
    uint32_t seen = 0, i, ok = 1;
    go_home();
    for (i = 0; i < 5u; i++) {
        seen = seen * 10u + song.sel + 1u;
        tap(SMK_BTN_KNOB_BANK);
    }
    ok = seen == 12341u || seen == 23412u || seen == 34123u || seen == 41234u;
    {
        char n[32];
        snprintf(n, sizeof n, "order %u", seen);
        result("5 KNOB BANK cycles the 4 tracks and wraps", ok && !ui.menu, n);
    }
    while (song.sel != 0u)
        tap(SMK_BTN_KNOB_BANK);
}

static void check_menu(void)
{
    uint32_t sel, tab;
    go_home();
    web_smk_buttons(1u << 12);                     /* PATCH held: the menu */
    run_ms(900);
    web_smk_buttons(0);
    run_ms(100);
    result("menu: PATCH held opens it", ui.menu == 1u, 0);
    sel = ui.menu_sel;
    web_smk_knob(4, 1);                            /* K5: PRESETS, the next row */
    run_ms(60);
    result("menu: K5 moves the row", ui.menu_sel != sel, 0);
    tab = menu_tab();
    web_smk_knob(5, 1);                            /* K6: ALGORITHM, the next tab */
    run_ms(60);
    result("menu: K6 changes the tab", menu_tab() != tab, 0);
    shot("03_menu");
    tap(SMK_BTN_KNOB_BANK);                        /* KNOB BANK in the menu: closes it */
    result("menu: KNOB BANK closes it", ui.menu == 0u, 0);
    go_home();
}

static void ring_shots(void)                       /* the ring: a knob turned, then the demo song playing */
{
    go_home();
    tap(9);                                        /* CHORD = ENV */
    web_smk_knob(1, 3);                            /* K2: DEC */
    run_ms(30);
    shot("04_env_turned");
    run_ms(900);
    web_test_heavy();                              /* T1 FM6 PAD, T2 PHYS, T3 GRAIN, T4 DRUM (hostsim) */
    trk[0].p[P_LEVEL] = 100;                       /* (the fader test turned it down) */
    if (!song.playing)
        tap(16);                                   /* SEQ PLAY */
    {
        int32_t mx[NTRK] = {0, 0, 0, 0};
        uint32_t t, k, n = 0;
        for (t = 0; t < 75u; t++) {                /* 1.5 s: each track's loudest moment */
            run_ms(20);
            for (k = 0; k < NTRK; k++)
                if (esper_peak(k) > mx[k])
                    mx[k] = esper_peak(k);
        }
        for (k = 0; k < NTRK; k++)
            n += mx[k] > 64;
        printf("info  scope peaks over 1.5 s: %d %d %d %d\n", mx[0], mx[1], mx[2], mx[3]);
        result("ring: each playing track has its own scope", song.playing && n == NTRK, 0);
    }
    shot("05_env_playing");
    web_smk_knob(5, -2);                           /* K6: ENV DEST's second */
    run_ms(30);
    shot("06_env_k6");
    go_home();
    tap(SMK_BTN_KNOB_BANK);
    tap(SMK_BTN_KNOB_BANK);
    tap(SMK_BTN_KNOB_BANK);                        /* T4: the drums */
    run_ms(600);
    {
        uint32_t i, ok = TSEL->eng_req % NENGINES == ENGI_DRUM, p0 = TSEL->preset, moved;
        tap(SMK_BTN_RIGHT);
        run_ms(200);
        moved = TSEL->preset != p0;
        for (i = 0; i < 4u; i++) {
            tap(SMK_BTN_RIGHT);
            run_ms(200);
            ok &= TSEL->eng_req % NENGINES == ENGI_DRUM;
        }
        result("3b HOME on a DRUM track: > steps the kits only", ok && moved, 0);
    }
    shot("07_home_drums");
    tap(13);                                       /* EDIT on the drums */
    run_ms(300);
    shot("08_edit_drums");
    if (song.playing)
        tap(16);                                   /* stop */
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    go_home();
    run_ms(400);
}

static void check_nav(void)
{
    uint32_t e0, p0, i, ok, seen[4], n;
    char why[64];
    /* 3: HOME's arrows step the track's sound; elsewhere the pages */
    go_home();
    run_ms(100);
    e0 = TSEL->eng_req, p0 = TSEL->preset;
    tap(SMK_BTN_RIGHT);
    run_ms(200);
    ok = ui.home && (TSEL->eng_req != e0 || TSEL->preset != p0);
    tap(SMK_BTN_LEFT);
    run_ms(200);
    ok = ok && TSEL->eng_req == e0 && TSEL->preset == p0;
    result("3a HOME: > steps the sound, < steps back, HOME stays", ok, 0);
    tap(13);                                       /* EDIT */
    p0 = ui.page;
    tap(SMK_BTN_RIGHT);
    ok = !ui.home && ui.page != p0 && PAGES[ui.page].fam == FAM_EDIT;
    tap(SMK_BTN_LEFT);
    ok = ok && ui.page == p0;
    result("3c a page: > / < step the section's pages", ok, 0);
    shot("11_edit_arrows");
    /* GLOBE: SONG, MIXER, CLOCK (HOME's pages moved there) */
    go_home();
    for (i = 0, n = 0; i < 4u; i++) {
        tap(10);                                   /* GLOBE (apart: a quick second tap locks its layer, #83) */
        run_ms(700);
        seen[i] = ui.home ? 99u : ui.page;
    }
    snprintf(why, sizeof why, "%s %s %s %s", seen[0] < NPAGES ? PAGES[seen[0]].title : "?",
             seen[1] < NPAGES ? PAGES[seen[1]].title : "?", seen[2] < NPAGES ? PAGES[seen[2]].title : "?",
             seen[3] < NPAGES ? PAGES[seen[3]].title : "?");
    ok = seen[0] < NPAGES && PAGES[seen[0]].graph == GR_SONG && seen[1] < NPAGES && PAGES[seen[1]].scope == SC_TRK &&
         seen[2] < NPAGES && str_eq(PAGES[seen[2]].title, "CLOCK") && seen[3] == seen[0];
    result("GLOBE cycles SONG, MIXER, CLOCK", ok, why);
    shot("12_clock");
    /* 4: PATCH goes HOME from anywhere, and stays there */
    {
        static const uint8_t FROM[] = {13, 9, 14, 6, 15, 10};   /* EDIT ENV FX ARP SEQ GLOBE */
        for (i = 0, ok = 1; i < sizeof FROM; i++) {
            tap(FROM[i]);
            tap(12);
            ok &= ui.home != 0u;
        }
        tap(12);
        tap(12);
        ok &= ui.home != 0u && !ui.menu;
        result("4 PATCH always returns HOME (and a tap on HOME stays HOME)", ok, 0);
    }
}

static void fad(uint32_t f, uint32_t v) { web_smk_fader(f, v); run_ms(40); }
static void check_faders(void)
{
    int32_t m0 = esper_master;
    int16_t lv;
    char why[48];
    go_home();
    result("6a FADER BANK E is the boot default", smk_fbank == 0u, 0);
    fad(0, 0);
    fad(0, 40);                                    /* below MASTER's place (~90): nothing */
    shot("13_fader_pickup");
    result("6b E fader 1 below MASTER: no jump", esper_master == m0, 0);
    fad(0, 100);                                   /* crossed it: taken over */
    fad(0, 60);
    snprintf(why, sizeof why, "master %d", (int)esper_master);
    result("6b E fader 1 sets MASTER once it reaches it", esper_master == 60 * 1023 / 127, why);
    run_ms(300);
    result("6b .. and the output level follows", song.master_q12 == master_of_pot((uint32_t)esper_master) ||
           song.master_q12 + 8u >= master_of_pot((uint32_t)esper_master), 0);
    fad(1, 0);
    fad(1, 126);                                   /* DIST's place is 127: reached */
    fad(1, 40);
    result("6c E fader 2 scales every track's DIST", esper_dist == 40u, 0);
    fad(2, 0);
    fad(2, 126);
    fad(2, 30);
    result("6d E fader 3 scales every track's REV send", esper_rev == 30u, 0);
    fad(3, 0);
    fad(3, 110);                                   /* crosses MIX's 90 */
    fad(3, 70);
    result("6e E fader 4 sets the delay's MIX", song.g[G_DMIX] == 70, 0);
    /* 2: no jumps after a bank change, nor after a value changed another way */
    tap(SMK_BTN_FADER_BANK);                       /* A: LEVEL */
    lv = trk[0].p[P_LEVEL];
    fad(0, 61);                                    /* fader 1 rests at 60 from E: a small move, far from LEVEL */
    fad(0, 64);
    result("2a after FADER BANK: a fader away from its value changes nothing", trk[0].p[P_LEVEL] == lv, 0);
    fad(0, (uint32_t)lv + 10u);                    /* crosses it */
    fad(0, (uint32_t)lv + 6u);
    result("2a .. it takes over once it crosses its value", trk[0].p[P_LEVEL] == lv + 6, 0);
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    web_smk_knob(4, -8);                           /* HOME K5: T1's LEVEL, 8 down */
    run_ms(60);
    lv = trk[0].p[P_LEVEL];
    fad(0, (uint32_t)lv + 12u);                    /* the fader, still above: let go, so no jump to it */
    result("2b a value turned by a knob: its fader lets go (no jump)", trk[0].p[P_LEVEL] == lv, 0);
    tap(SMK_BTN_LEFT);                             /* (HOME < : the sound; the fader's LEVEL may change: fine) */
    tap(SMK_BTN_RIGHT);
    while (smk_fbank)
        tap(SMK_BTN_FADER_BANK);                   /* back to E */
    fad(0, 0), fad(1, 0), fad(2, 0), fad(3, 0);
    esper_dist = esper_rev = 127;                  /* (the rest of the tests: as at power-on) */
    esper_master = m0;
    song.g[G_DMIX] = 90;
    trk[0].p[P_LEVEL] = 104;
}

static int32_t peak_after(uint32_t t, uint32_t ms)   /* track t's loudest moment over ms */
{
    int32_t pk = 0;
    uint32_t i;
    for (i = 0; i < ms / 10u; i++) {
        run_ms(10);
        if (esper_peak(t) > pk)
            pk = esper_peak(t);
    }
    return pk;
}
static void hit(uint32_t pad, int32_t *drum, int32_t *t1)  /* a pad hit: the drums' and T1's loudest after it */
{
    run_ms(400);
    web_smk_pad(pad, 110);
    *drum = peak_after(3, 60);
    *t1 = esper_peak(0);
    web_smk_pad(pad, 0);
    run_ms(300);
}
static void check_pads(void)
{
    int32_t d, t1;
    uint32_t i, ok, c0, c1, c8, c9;
    char why[64];
    if (song.playing)
        tap(16);
    web_test_heavy();                              /* T1 FM6 PAD, T2 PHYS, T3 GRAIN, T4 DRUM */
    go_home();
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    run_ms(300);
    result("7 the drum track is T4 (the first DRUM track)", esper_drum_t == 3u, 0);
    hit(0, &d, &t1);                               /* top left: KICK (phase 2: a column a drum) */
    snprintf(why, sizeof why, "drums %d, T1 %d", (int)d, (int)t1);
    result("7a HOME, T1 selected: a pad plays the drums, not T1", esper_pad_mode == 1u && d > 64 && t1 < 64, why);
    hit(8, &d, &t1);                               /* below it: KICK leaning to B (GM 24) */
    result("7a the pad below plays too (the drum, B leaning in)", d > 64, 0);
    tap(9);                                        /* CHORD: ENV */
    hit(3, &d, &t1);                               /* HAT CL */
    result("7a on ENV too", esper_pad_mode == 1u && d > 64 && t1 < 64, 0);
    tap(12);
    tap(SMK_BTN_KNOB_BANK), tap(SMK_BTN_KNOB_BANK), tap(SMK_BTN_KNOB_BANK);   /* T4 (the drums) to edit */
    run_ms(400);
    web_smk_key(SMK_KEY_F3 + 7u, 100);             /* a key: T3, the last melodic track KNOB BANK passed */
    t1 = peak_after(2, 200);
    d = esper_peak(3);
    web_smk_key(SMK_KEY_F3 + 7u, 0);
    run_ms(300);
    snprintf(why, sizeof why, "keys' track T%u, its peak %d, drums %d", esper_play_t + 1u, (int)t1, (int)d);
    result("7b the drums selected to edit: the keys play the last melodic track (T3)",
           song.sel == 3u && esper_play_t == 2u && t1 > 64 && d < 64, why);
    /* LEDs, the drums */
    run_ms(400);                                   /* (the hits' flashes out) */
    c0 = padled_rgb[0], c8 = padled_rgb[8], c1 = padled_rgb[4], c9 = padled_rgb[12];   /* KICK, HAT OP: top, below */
    #define PSUM(c) (((c) >> 16 & 255u) + ((c) >> 8 & 255u) + ((c) & 255u))
    ok = c0 == c1 && c8 == c9 && PSUM(c0) > PSUM(c8) && c8;
    {   /* a hit of HAT OP (the sequencer's or a finger's: the lane's count) flashes its pads, then they settle */
        uint32_t f1, f9;
        esper_lhit[4]++;
        run_ms(40);
        f1 = padled_rgb[4], f9 = padled_rgb[12];
        run_ms(400);
        ok = ok && PSUM(f1) > PSUM(c1) + 60u && PSUM(f9) > PSUM(c9) + 60u && padled_rgb[4] == c1 && padled_rgb[0] == c0;
        snprintf(why, sizeof why, "rest %06x low %06x (hat %06x low %06x); a hat's hit %06x low %06x", c0, c8, c1, c9, f1, f9);
    }
    #undef PSUM
    result("8a drums: every pad the theme's colour, the B-leaning one below dimmer; a hit flashes its lane's pads", ok, why);
    shot("14_pads_drums");
    /* SEQ: the DRUM grid with the drums selected; the steps with T1 */
    tap(15);                                       /* SEQ: STEP */
    run_ms(200);
    {
        uint32_t lane = ui.lane, h0 = trk[3].step[5].hit;
        web_smk_pad(5, 100), run_ms(60), web_smk_pad(5, 0), run_ms(200);
        result("7c SEQ with the drums: GHOULBOX's DRUM grid, pad 6 sets step 6 of the lane",
               esper_pad_mode == 0u && grid_on() && ((trk[3].step[5].hit ^ h0) >> lane & 1u), 0);
        web_smk_pad(5, 100), run_ms(60), web_smk_pad(5, 0), run_ms(200);   /* (back) */
    }
    tap(12);
    tap(SMK_BTN_KNOB_BANK);                        /* T1 */
    tap(15);
    run_ms(200);
    trk[0].p[P_SLEN] = 12;
    hit(6, &d, &t1);                               /* pad 7: step 7 */
    snprintf(why, sizeof why, "mode %u cursor %u drums %d T1 %d", esper_pad_mode, ui.cursor, (int)d, (int)t1);
    result("7d SEQ with T1: pad 7 puts the cursor on step 7, no sound", esper_pad_mode == 2u && ui.cursor == 6u && d < 64,
           why);
    run_ms(100);
    for (i = 12, ok = 1; i < 16u; i++)
        ok &= padled_rgb[i] == 0u;
    ok &= padled_rgb[6] != padled_rgb[2] && padled_rgb[2] != 0u;
    result("8b steps: lit in T1's colour, the cursor apart, past LEN dark", ok, 0);
    shot("15_pads_steps");
    trk[0].p[P_SLEN] = 16;
    tap(12);
    go_home();
}

static void check_modified(void)
{
    uint32_t id0, ok;
    int16_t v;
    go_home();
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    run_ms(200);
    ok = !(esper_mod & 1u);
    web_smk_knob(0, 4);                            /* HOME K1: the sound's first knob */
    run_ms(60);
    result("9a a sound knob marks the track modified", ok && (esper_mod & 1u), 0);
    shot("16_modified");
    v = TSEL->p[ENGINES[TSEL->eng_req % NENGINES]->knob[0]];
    id0 = TSEL->eng_req | (uint32_t)TSEL->preset << 8;
    tap(SMK_BTN_RIGHT);                            /* the next sound: the edit is dropped */
    run_ms(100);
    result("9b > on a modified sound: the next sound, unmodified, and the header says so",
           !(esper_mod & 1u) && (TSEL->eng_req | (uint32_t)TSEL->preset << 8) != id0 && str_eq(ui.msg, "EDITS GONE  SAVE: UNDO"), ui.msg);
    web_smk_buttons(1u << 11);                     /* BT = SAVE, held: UNDO */
    run_ms(900);
    web_smk_buttons(0);
    run_ms(200);
    result("9c SAVE held brings the edited sound back", (TSEL->eng_req | (uint32_t)TSEL->preset << 8) == id0 &&
           TSEL->p[ENGINES[TSEL->eng_req % NENGINES]->knob[0]] == v, 0);
    web_smk_knob(4, 2);                            /* HOME K5: LEVEL, the mix */
    run_ms(60);
    tap(SMK_BTN_RIGHT);
    run_ms(100);
    web_smk_knob(4, 2);
    run_ms(60);
    result("9d LEVEL (the mix) is no sound edit", !(esper_mod & 1u), 0);
    tap(SMK_BTN_LEFT);
}

static void check_phase1(void)
{
    check_modified();
    check_faders();
    check_nav();
    check_menu();
    check_knobs();
    check_track_cycle();
    check_pads();
}

/* GALLERY=1 (with SHOTS): every screen that is not the ring, for the look */
static void page_shot(const char *title, const char *name)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    if (i == NPAGES)
        return;
    ui.home = 0;
    ui.menu = 0;
    ui.page = (uint8_t)i;
    page_entered();
    ui.force = 1;
    run_ms(200);
    shot(name);
}
static void hold_shot(uint32_t id, const char *name)  /* a layer: its button held */
{
    web_smk_buttons(1u << id);
    run_ms(500);
    shot(name);
    web_smk_buttons(0);
    run_ms(300);
    go_home();
    run_ms(100);
}
static void gallery(void)
{
    uint32_t t;
    if (song.playing)
        tap(16);
    web_test_heavy();
    go_home();
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    draw_splash();
    shot_now = 1;
    shot("g00_splash");
    shot_now = 0;
    ui.force = 1;
    run_ms(100);
    for (t = 0; t < 5u; t++) {                     /* the menu's tabs */
        char n[16] = "g01_menu0";
        ui.menu = 1;
        ui.force = 1;
        run_ms(100);
        n[8] = (char)('0' + t);
        shot(n);
        web_smk_knob(5, 1);
        run_ms(60);
    }
    ui.menu = 0;
    go_home();
    page_shot("PRESETS", "g02_presets");
    page_shot("USER", "g03_user");
    page_shot("PHRASES", "g04_phrases");
    page_shot("PROJECT", "g05_project");
    page_shot("TOOLS", "g06_tools");
    page_shot("SONG", "g07_song");
    page_shot("MIXER", "g08_mixer");
    page_shot("STEP", "g09_step_t1");
    page_shot("AUTOMATION", "g10_automation");
    page_shot("MOD", "g11_mod");
    page_shot("OPERATOR", "g12_fm_operator");
    page_shot("OP ENV", "g13_fm_openv");
    page_shot("LFO DEST", "g14_lfo_dest");
    go_home();
    tap(SMK_BTN_KNOB_BANK), tap(SMK_BTN_KNOB_BANK), tap(SMK_BTN_KNOB_BANK);   /* T4 drums */
    page_shot("STEP", "g15_drum_grid");
    go_home();
    hold_shot(14, "g16_layer_fx");
    hold_shot(10, "g17_layer_glo");
    hold_shot(8, "g18_layer_scl");
    hold_shot(13, "g19_layer_edit");
    hold_shot(17, "g20_layer_rec");
    while (song.sel)
        tap(SMK_BTN_KNOB_BANK);
    ui.confirm = CF_CLEAR_SONG;                    /* a dialog */
    ui.force = 1;
    run_ms(150);
    shot("g21_confirm");
    ui.confirm = 0;
    ui.force = 1;
    name_open(NK_USER_SAVE, 0);                    /* NAME */
    run_ms(200);
    shot("g22_name");
    name_close();
    ui.force = 1;
    go_home();
    run_ms(200);
}

/* over the top: pad p struck, ms of the output: its sign changes (|x| > 0.002) and its RMS; ot_asym its peaks'
 * imbalance, the larger side over the smaller */
static float ot_asym;
static void ot_hit(uint32_t pad, uint32_t ms, float *cross, float *rms)
{
    uint32_t n = ms * 441u / 10u, k, m, j, c = 0;
    float last = 0, e = 0, hi = 0, lo = 0;
    run_ms(600);
    web_smk_pad(pad, 110);
    for (k = 0; k < n; k += m) {
        m = n - k < 128u ? n - k : 128u;
        web_render(m);
        for (j = 0; j < m; j++) {
            float x = out_l[j];
            e += x * x;
            hi = x > hi ? x : hi;
            lo = x < lo ? x : lo;
            if (x > 0.002f || x < -0.002f) {
                c += (x < 0) != (last < 0) && last != 0;
                last = x;
            }
        }
    }
    web_smk_pad(pad, 0);
    *cross = (float)c;
    *rms = sqrtf(e / (float)n);
    ot_asym = hi > -lo ? hi / (-lo + 1e-6f) : -lo / (hi + 1e-6f);
}
static void ot_take(uint32_t pad, float *buf, uint32_t n)   /* pad p struck: n samples of the output */
{
    uint32_t k, m;
    run_ms(1200);
    web_smk_pad(pad, 110);
    for (k = 0; k < n; k += m) {
        m = n - k < 128u ? n - k : 128u;
        web_render(m);
        memcpy(buf + k, out_l, m * sizeof *buf);
    }
    web_smk_pad(pad, 0);
}
static float ot_levels(uint32_t pad)               /* distinct output values over 80 ms after a hit */
{
    static float seen[4096];
    uint32_t n = 3528u, k, m, j, i, ns = 0;
    run_ms(600);
    web_smk_pad(pad, 110);
    for (k = 0; k < n; k += m) {
        m = n - k < 128u ? n - k : 128u;
        web_render(m);
        for (j = 0; j < m; j++) {
            for (i = 0; i < ns && seen[i] != out_l[j]; i++)
                ;
            if (i == ns && ns < 4096u)
                seen[ns++] = out_l[j];
        }
    }
    web_smk_pad(pad, 0);
    return (float)ns;
}

#ifndef ESPER_BENCH_MAIN                       /* (tests/esper_loud.c: the bench's helpers, its own main) */
#define ESPER_BENCH_MAIN main
#endif
int ESPER_BENCH_MAIN(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    shots = getenv("SHOTS");
    web_nor_erase();
    web_boot();
    run_ms(800);
    check_bench();
    check_baseline();
    if (getenv("GALLERY")) {
        gallery();
        printf("gallery done\n");
        return 0;
    }
    check_phase1();
    ring_shots();
    /* ABOUT (the identity and the credits): the document view, set directly (the menu's own path is GHOULBOX's) */
    ui.menu = 2;
    ui.menu_scroll = 0;
    ui.force = 1;
    shot("09_about");
    ui.menu_scroll = 200;
    ui.force = 1;
    shot("10_credits");
    ui.menu = 0;
    ui.force = 1;
    {   /* the browser page keeps the SMK store's sectors (web/emu/worklet_smk.js STORE_AREAS): every write lands there */
        uint32_t off, in = 0, out = 0;
        run_ms(4000);                              /* (the autosave: the music stopped and idle) */
        for (off = 0; off < sizeof nor; off += 4096u) {
            uint32_t i, used = 0;
            for (i = 0; i < 4096u && !used; i++)
                used = nor[off + i] != 0xFFu;
            if (!used)
                continue;
            if ((off >= 0x9D000u && off < 0xBB000u) || (off >= 0xC2000u && off < 0xEB000u))
                in++;
            else
                out++;
        }
        printf("info  flash: %u sectors written in the page's areas, %u outside\n", in, out);
        result("flash: every write in the SMK store (the page keeps it)", in > 0u && out == 0u, 0);
    }
    {   /* phase 2: the reverb's TUNE saved with a project (header byte 65: TUNE + 1; 0, every older save: 64) */
        static project_t q, r;
        static project_store_t st;
        int ok;
        memset(&q, 0, sizeof q);
        q.magic = PROJ_MAGIC;
        q.size = sizeof q;
        proj_g_rest(q.g);
        q.parts = NPART;
        q.phys = PROJ_PHYS;
        q.g[G_RTUNE] = 23;
        ok = proj_pack(&st, &q) && st.raw[65] == 24u && proj_unpack(&r, st.raw, PROJ_STORE_SIZE) && r.g[G_RTUNE] == 23;
        st.raw[65] = 0;                            /* an older save: no TUNE */
        {
            uint32_t sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u);
            memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
        }
        ok = ok && proj_unpack(&r, st.raw, PROJ_STORE_SIZE) && r.g[G_RTUNE] == GP[G_RTUNE].def;
        result("project: the reverb TUNE saved and loaded; an older save gets the default", ok, 0);
    }
    {   /* phase 2: T4 is the drum track: DRUM only there, nowhere else */
        uint32_t i, total, k, e, bad = 0, sel0 = song.sel;
        set_engine_of(&trk[1], ENGI_DRUM);         /* (as a project or a user preset might) */
        set_engine_of(&trk[3], ENGI_GURDY);
        run_ms(100);
        result("drum track: a DRUM on T2 and a GURDY on T4 put back at once",
               trk[1].eng_req != ENGI_DRUM && trk[3].eng_req == ENGI_DRUM, 0);
        for (i = 0; i < NTRK; i++) {
            song.sel = (uint8_t)i;
            preset_all_pos(&total);
            for (k = 0; k < total; k++) {
                uint32_t pk;
                e = preset_all_at(k, &pk);
                if (e == NENGINES)
                    e = up_engine(pk);
                bad += (i == 3u) != (e == ENGI_DRUM);
            }
            for (k = 0, e = trk[i].eng_req; k < 2u * NENG_SHOWN; k++)
                bad += (i == 3u) != ((e = eng_step(e, 1)) == ENGI_DRUM);
        }
        song.sel = 1;
        select_engine(ENGI_DRUM);
        bad += trk[1].eng_req == ENGI_DRUM;
        song.sel = (uint8_t)sel0;
        result("drum track: PRESETS and ENG list DRUM on T4 only; T2 refuses DRUM", !bad, 0);
    }
    {   /* the drum editor: DRUM LAYER (the pads pick the drum and its layer), DRUM PART, DRUM MIX; kept with a project,
         * reset by a preset */
        uint32_t i, kit;
        uint8_t a0, c0, b0, pk[128];
        dx_lane_t was[DV_NLANE];
        int ok;
        go_home();
        while (song.sel != 3u)
            tap(SMK_BTN_KNOB_BANK);
        apply_preset_to(&trk[3], 0);               /* DRUMX */
        run_ms(100);
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "DRUM LAYER"); i++)
            ;
        ui.home = 0;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(60);
        web_smk_pad(1, 110);                       /* SNARE's top pad: its A */
        run_ms(60);
        web_smk_pad(1, 0);
        run_ms(60);
        ok = dk_sel == DV_SNARE && dk_layer == 0u && esper_dk_page == 1u;
        a0 = dk_lane[DV_SNARE].a[DXP_PITCH];
        c0 = dk_lane[DV_SNARE].a[DXP_COLOR];
        b0 = dk_lane[DV_SNARE].b[DXP_PITCH];
        web_smk_knob(0, 3);                        /* K1: A's PITCH */
        run_ms(40);
        web_smk_knob(4, -3);                       /* K5 (the partner page): A's COLOR */
        run_ms(40);
        ok = ok && dk_lane[DV_SNARE].a[DXP_PITCH] > a0 && dk_lane[DV_SNARE].a[DXP_COLOR] < c0 &&
             dk_lane[DV_SNARE].b[DXP_PITCH] == b0 && dk_lane[DV_KICK].a[DXP_PITCH] == DX_KITS[0].lane[DV_KICK].a[DXP_PITCH];
        ui.force = 1;
        shot("11_drum_layer_a");
        web_smk_pad(9, 110);                       /* SNARE's bottom pad: its B */
        run_ms(60);
        web_smk_pad(9, 0);
        run_ms(60);
        ok = ok && dk_layer == 1u && dk_sel == DV_SNARE;
        web_smk_knob(0, 3);                        /* K1: now B's PITCH */
        run_ms(40);
        web_smk_knob(5, 4);                        /* K6: B's WAVE, up to SAW */
        run_ms(40);
        ok = ok && dk_lane[DV_SNARE].b[DXP_PITCH] > b0 && dk_lane[DV_SNARE].a[DXP_PITCH] > a0 &&
             dk_fget(DK_LAYER_B, DKL_WAVE) == (int32_t)DK_WAVES - 1 && (dk_saw[DV_SNARE] & 2u) && !(dk_saw[DV_SNARE] & 1u);
        ui.force = 1;
        shot("11_drum_layer_b");
        result("DRUM LAYER: a top pad picks the drum's A, a bottom one its B; 8 knobs edit that layer (B's WAVE to SAW)", ok, 0);
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "DRUM PART"); i++)
            ;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(60);
        web_smk_knob(1, 2);                        /* K2: DRIVE */
        run_ms(40);
        web_smk_knob(5, -5);                       /* K6: PAN to the left */
        run_ms(40);
        web_smk_knob(6, 8);                        /* K7: REV */
        run_ms(40);
        ok = esper_dk_page == 2u && dk_drv[DV_SNARE] > 0u && (dk_lane[DV_SNARE].mode & DX_DRIVE) &&
             dk_fget(DK_PART, DKP_PAN) < 0 && dk_fget(DK_PART, DKP_REV) > 0;
        ui.force = 1;
        shot("12_drum_part");
        result("DRUM PART: the drum's SNAP DRIVE BIT LAYER / FDBK PAN REV DLY (PAN, REV into the track)", ok, 0);
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "DRUM MIX"); i++)
            ;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(60);
        {
            uint8_t bk = dk_bal[DV_KICK], bs = dk_bal[DV_SNARE], bb = dk_bal[DV_BELL];   /* (the kit's own) */
            web_smk_knob(0, -20);                  /* K1: KICK toward A */
            run_ms(40);
            web_smk_knob(7, 20);                   /* K8: BELL toward B */
            run_ms(40);
            ok = dk_bal[DV_KICK] < bk && dk_bal[DV_BELL] > bb && dk_bal[DV_SNARE] == bs;
        }
        ui.force = 1;
        shot("13_drum_mix");
        result("DRUM MIX: the 8 drums' A/B on the 8 knobs", ok, 0);
        memcpy(was, dk_lane, sizeof was);          /* a project keeps it */
        dk_pack(pk);
        for (i = 0, ok = 1; i < 128u; i++)
            ok = ok && pk[i] <= 127u;
        kit = (uint32_t)dk_src;
        dk_reset();
        dk_take(kit);
        ok = ok && memcmp(was, dk_lane, sizeof was) && dk_unpack(pk, kit) && !memcmp(was, dk_lane, sizeof was);
        result("drum editor: the kit packed 7-bit into the patch slot and back the same", ok, 0);
        apply_preset_to(&trk[3], 0);               /* a preset: the factory kit again */
        run_ms(60);
        for (i = 0, ok = 1; i < DV_NLANE; i++)      /* (the mode's DRIVE bit follows the kit's drv column) */
            ok = ok && (dk_lane[i].mode & 0x7Fu) == (DX_KITS[0].lane[i].mode & 0x7Fu) &&
                 !memcmp(dk_lane[i].a, DX_KITS[0].lane[i].a, DXP_N) && !memcmp(dk_lane[i].b, DX_KITS[0].lane[i].b, DXP_N) &&
                 dk_drv[i] == DX_KITS[0].drv[i] && !(dk_lane[i].mode & DX_DRIVE) == !dk_drv[i];
        result("drum editor: loading a drum preset takes the factory kit again", ok && dk_bal[DV_KICK] == DX_KITS[0].bal[DV_KICK], 0);
        dk_layer = 0;
        go_home();
    }
    {   /* EUCLID (2026-11-21, JIANT's EUCLID and MODES): on the drum track, LANE ALL: DENSITY writes a kit; a lane its own
         * HITS; MODES; VARY's four turns, HITS exact in each; OCT+ a variation, OCT- back to the same; DENSITY 0 the
         * sequence back as it was. On a melodic track: HITS exactly the notes, in the key; MOTION 0 a pedal note;
         * HARMONY chords on the strong beats; a sequence of yours: its own notes */
        static step_t before[NSTEP], var1[NSTEP];
        uint32_t i, ok = 1, lenb, c[NLANE] = {0}, sd4 = 0, n, l, ghost = 0, rat = 0, accs = 0, turn[4] = {0}, same;
        track_t *t = &trk[3];
        eu_t *e;
        char why[200] = "";
        if (song.playing)
            tap(16);
        song.sel = 3;
        esq_wheel[3] = 1;                               /* (the track on WHEEL: its EUCLID page shown) */
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "EUCLID"); i++)
            ;
        ui.home = 0;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(60);
        memcpy(before, t->step, sizeof before), lenb = (uint32_t)t->p[P_SLEN];
        e = eu_of(t);
        web_smk_knob(0, 1), run_ms(30), web_smk_knob(0, 1), run_ms(30), web_smk_knob(0, 1), run_ms(30), web_smk_knob(0, 1);
        run_ms(60);                                     /* K1: DENSITY 4 */
        for (i = 0; i < 16u; i++)
            for (l = 0; l < NLANE; l++)
                c[l] += (t->step[i].hit >> l) & 1u;
        sd4 = ((t->step[4].hit >> 1) & 1u) && ((t->step[12].hit >> 1) & 1u);
        if (!(e->on && e->dens == 4u && t->p[P_SLEN] == 16 && c[0] == 4u && c[1] == 2u && sd4 && c[3] >= 6u && c[2] == 0u))
            ok = 0, snprintf(why, sizeof why, "DENSITY 4: on %u dens %u len %d BD %u SD %u (backbeat %u) CP %u CH %u",
                             e->on, e->dens, t->p[P_SLEN], c[0], c[1], sd4, c[2], c[3]);
        shot("17_euclid");
        web_smk_knob(3, 1), run_ms(30), web_smk_knob(3, 1), run_ms(30);   /* K4: LANE SNARE */
        web_smk_knob(0, 3), run_ms(60);                 /* K1: its HITS 2 -> 5 */
        for (i = 0, n = 0, l = 0; i < 16u; i++)
            n += (t->step[i].hit >> 1) & 1u, l += t->step[i].hit & 1u;
        if (ok && !(e->lane == 2u && e->hits[1] == 5u && n == 5u && l == 4u))
            ok = 0, snprintf(why, sizeof why, "SNARE HITS 5: lane %u hits %u, snare %u, kick %u", e->lane, e->hits[1], n, l);
        e->mode[EU_ACC] = 100, e->mode[EU_GHOST] = 100, e->mode[EU_RATCH] = 100;
        web_smk_knob(4, 1), run_ms(60);                 /* K5 (MODES): ACCENT, written */
        for (i = 0; i < 16u; i++) {
            ghost += t->step[i].hit == 2u && t->step[i].vel < 64u;
            rat += step_ratchet(&t->step[i]) > 1u;
            accs += (t->step[i].acc >> 1) & 1u && t->step[i].vel >= 64u;
        }
        if (ok && !(ghost && rat && accs == 5u))
            ok = 0, snprintf(why, sizeof why, "MODES: ghosts %u ratchets %u snare accents %u", ghost, rat, accs);
        e->mode[EU_GHOST] = e->mode[EU_RATCH] = 0, e->mode[EU_ACC] = 0;
        e->vary = 80;
        web_smk_knob(7, 1), run_ms(60);                 /* K8: VARY 81: four turns, a pass each (2026-11-26 POLYMETER:
                                                         * the loop stays 16, not 64) */
        {
            static step_t pass[NSTEP];
            uint32_t pl, ep;
            for (ep = 0; ep < 4u; ep++) {
                eu_epoch = ep, eu_gen(t, e, pass, &pl);
                for (i = 0; i < pl && i < 16u; i++)
                    turn[ep] += pass[i].hit & 1u;
            }
            eu_epoch = 0;
        }
        if (ok && !(t->p[P_SLEN] == 16 && turn[0] == 4u && turn[1] == 4u && turn[2] == 4u && turn[3] == 4u))
            ok = 0, snprintf(why, sizeof why, "VARY 81: len %d, kicks a turn %u %u %u %u", t->p[P_SLEN], turn[0], turn[1],
                             turn[2], turn[3]);
        memcpy(var1, t->step, sizeof var1);
        {                                                /* (POLYMETER: a variation shows over its four passes) */
            static step_t pa[4][NSTEP], pb[NSTEP];
            uint32_t pl, ep;
            for (ep = 0; ep < 4u; ep++)
                eu_epoch = ep, eu_gen(t, e, pa[ep], &pl);
            tap(FM1_BTN_OCT_UP);                        /* OCT+: a new variation */
            for (ep = 0, same = 1; ep < 4u; ep++) {
                eu_epoch = ep, eu_gen(t, e, pb, &pl);
                same &= !memcmp(pa[ep], pb, 16u * sizeof pb[0]);
            }
            eu_epoch = 0;
        }
        tap(FM1_BTN_OCT_DOWN);                          /* OCT-: the one before, as it was */
        if (ok && !(!same && !memcmp(var1, t->step, sizeof var1) && song.octave == 0))
            ok = 0, snprintf(why, sizeof why, "OCT+ new %u, OCT- back %u, octave %d", !same,
                             !memcmp(var1, t->step, sizeof var1), song.octave);
        web_smk_knob(3, -1), run_ms(30), web_smk_knob(3, -1), run_ms(40);   /* LANE ALL, DENSITY to 0: the sequence back */
        web_smk_knob(0, -1), run_ms(30), web_smk_knob(0, -1), run_ms(30), web_smk_knob(0, -1), run_ms(30);
        web_smk_knob(0, -1), run_ms(60);
        if (ok && !(e->lane == 0u && !e->on && !memcmp(before, t->step, sizeof before) && (uint32_t)t->p[P_SLEN] == lenb))
            ok = 0, snprintf(why, sizeof why, "DENSITY 0: lane %u on %u same %u len %d/%u", e->lane, e->on,
                             !memcmp(before, t->step, sizeof before), t->p[P_SLEN], lenb);
        e->vary = 0;
        result("EUCLID on DRUM-X: DENSITY a kit (backbeat), a lane's HITS, MODES, VARY's turns exact, OCT+/- variations, "
               "DENSITY 0 the sequence back", ok, why);
        go_home();
    }
    {   /* (2026-11-25) a track's sequencer: QUILL (STEP) or WHEEL (EUCLID), one shown, SEQ turning it; each track its own;
         * the steps kept; QUILL's K5..K8 the step's FORCE ODDS ROLL and SPAN */
        uint32_t i, ok = 1, w0 = esq_wheel[1], w2 = esq_wheel[2], len0;
        step_t keep;
        char why[160] = "";
        if (song.playing)
            tap(16);
        go_home(), run_ms(60);
        while (song.sel != 1u)
            tap(SMK_BTN_KNOB_BANK);
        esq_wheel[1] = 0, esq_wheel[2] = 0;
        tap(15), run_ms(60); run_ms(700);                           /* (past the double tap: that locks SEQ's layer) */
        ok &= cur_page()->scope == SC_STEP && esper_ring_page();
        for (i = 0; i < NPAGES; i++)
            if (esq_main(i))
                ok &= page_visible(i) == (PAGES[i].scope == SC_STEP);
        if (!ok) snprintf(why, sizeof why, "QUILL: page %s", cur_page()->title);
        keep = TSEL->step[ui.cursor], len0 = (uint32_t)TSEL->p[P_SLEN];
        step_edit_lo(0, -5), step_edit_lo(1, -4), step_edit_lo(2, 2), step_edit_lo(3, -2);
        ok &= TSEL->step[ui.cursor].vel == (keep.vel ? keep.vel : 100u) - 10u && step_chance(&TSEL->step[ui.cursor]) == 80u &&
              step_ratchet(&TSEL->step[ui.cursor]) == 2u && (uint32_t)TSEL->p[P_SLEN] == len0 - 2u;
        if (!ok && !why[0]) snprintf(why, sizeof why, "K5..K8: vel %u odds %u roll %u span %d", TSEL->step[ui.cursor].vel,
                                     step_chance(&TSEL->step[ui.cursor]), step_ratchet(&TSEL->step[ui.cursor]), TSEL->p[P_SLEN]);
        TSEL->step[ui.cursor] = keep, TSEL->p[P_SLEN] = (int16_t)len0;
        tap(15), run_ms(60);                            /* SEQ again: WHEEL */
        ok &= cur_page()->graph == GR_EUC && esq_wheel[1] == 1u && esper_ring_page();
        if (!ok && !why[0]) snprintf(why, sizeof why, "WHEEL: page %s", cur_page()->title);
        tap(SMK_BTN_KNOB_BANK), run_ms(80);             /* T3, QUILL: its STEP page */
        ok &= song.sel == 2u && cur_page()->scope == SC_STEP;
        if (!ok && !why[0]) snprintf(why, sizeof why, "T3: page %s", cur_page()->title);
        while (song.sel != 1u)
            tap(SMK_BTN_KNOB_BANK);
        run_ms(80);                                     /* T2 again: still WHEEL */
        ok &= cur_page()->graph == GR_EUC;
        if (!ok && !why[0]) snprintf(why, sizeof why, "T2 again: page %s", cur_page()->title);
        esq_wheel[1] = (uint8_t)w0, esq_wheel[2] = (uint8_t)w2;
        go_home(), run_ms(60);
        result("SEQ: each track's sequencer QUILL (STEP) or WHEEL (EUCLID), SEQ turns it, the ring draws both; K5..K8 FORCE ODDS ROLL SPAN",
               ok, ok ? 0 : why);
    }
    {   /* (2026-11-25) BLADE on the WHEEL: the euclid is the hands: one stroke a step (its pattern does not strike again
         * over the held notes: GRAM's SWAY), each note a string of its own; the chords PROG's, a bar each; the riff in
         * the strokes' gaps */
        track_t *t = &trk[0];
        static step_t keep[NSTEP];
        int16_t p0[P_COUNT];
        uint32_t i, j, ok, picks = 0, notes = 0, chords = 0, inchord = 1, riffs = 0, bar = beat_samples() * 10u / 441u * 4u;
        uint8_t s0[BL_NSTR];
        eu_t e0;
        char why[160] = "";
        if (song.playing)
            tap(16);
        uint32_t eng0 = t->eng_req;
        memcpy(keep, t->step, sizeof keep), memcpy(p0, t->p, sizeof p0), e0 = eu[0];
        go_home(), run_ms(60);
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        set_engine_of(t, ENGI_DIGITAL), apply_preset_to(t, 0), run_ms(100);   /* BLADE's GRAM (STRUM: a pattern) */
        esq_wheel[0] = 1, eu_reset(&eu[0]);
        for (i = 0; i < NPAGES && PAGES[i].graph != GR_EUC; i++)
            ;
        ui.home = 0, ui.page = (uint8_t)i, page_entered(), run_ms(60);
        eu_knob(5, 51 - t->p[BL_XPROG]);                /* PROG GRIEF 1, SHAPE 6 STR */
        eu_knob(6, 6);
        eu[0].lane = 0, eu_knob(0, 5);                  /* STRUM 5 / 16, RIFF 5 / 16 */
        eu[0].lane = 2, eu_knob(0, 5), eu[0].lane = 0;
        t->p[P_E6] = 4;                                 /* (STRUM a speed: every step its whole stroke) */
        run_ms(60);
        for (i = 0; i < (uint32_t)t->p[P_SLEN]; i++) {
            const step_t *st = &t->step[i];
            uint32_t pc, qm;
            if (st->time != ST_NOTE || !st->n)
                continue;
            if (!(i && (t->step[i - 1u].flags & SF_SLIDE)))
                notes += st->n;
            if (st->n < 4u) {
                riffs += (eu_lm[0][i] & 4u) != 0u;
                continue;
            }
            chords++;
            pc = eu_gchord(t, &eu[0], eu_gch[0][i], &qm);
            for (j = 0; j < st->n; j++)
                inchord &= (qm >> ((st->note[j] + 12u - pc) % 12u)) & 1u;
        }
        seq_start(), run_ms(bar);
        for (j = 0; j < BL_NSTR; j++)
            s0[j] = bl_of(t)->shit[j];
        run_ms(bar * (uint32_t)t->p[P_SLEN] / 16u);
        for (j = 0; j < BL_NSTR; j++)
            picks += (uint8_t)(bl_of(t)->shit[j] - s0[j]);
        seq_stop(), run_ms(300);
        ok = bl_wheel[0] && t->p[P_SLEN] == 16 && chords >= 4u && inchord && riffs >= 3u && picks * 10u >= notes * 9u &&
             picks <= notes + 3u;
        snprintf(why, sizeof why, "wheel %u len %d: %u strings picked, %u notes written; %u chords (in PROG's %u), %u riff notes",
                 bl_wheel[0], t->p[P_SLEN], picks, notes, chords, inchord, riffs);
        esq_wheel[0] = 0, run_ms(30);
        if (eng0 != t->eng_req)
            set_engine_of(t, eng0), run_ms(60);
        memcpy(t->step, keep, sizeof keep), memcpy(t->p, p0, sizeof p0), eu[0] = e0;
        go_home(), run_ms(100);
        result("BLADE on the WHEEL: one stroke a step (no pattern over held notes), the home chord's pattern, the riff between",
               ok, ok ? 0 : why);
    }
    {   /* (2026-11-26) POLYMETER: a lane of 5 against a loop of 16 runs on across the passes (1 2 3 ..), not cut off at
         * each loop's end; the loop stays 16 steps; the next pass written over the steps played */
        track_t *t = &trk[3];
        eu_t *e;
        static step_t keep[NSTEP], pass[NSTEP];
        uint32_t i, ep, ok = 1, pl, got, want, len0;
        char why[160] = "";
        if (song.playing)
            tap(16);
        memcpy(keep, t->step, sizeof keep), len0 = (uint32_t)t->p[P_SLEN];
        song.sel = 3, esq_wheel[3] = 1;
        e = eu_of(t), eu_reset(e);
        e->on = 1, e->drum = 1, e->drv = (1u << EU_LBD) | (1u << EU_LRS);
        e->hits[EU_LBD] = 4, e->steps[EU_LBD] = 16;      /* the kick: 4 in 16, the loop */
        e->hits[EU_LRS] = 2, e->steps[EU_LRS] = 5;       /* the rim: 2 in 5, its own */
        for (ep = 0; ep < 5u && ok; ep++) {              /* (POLYMETER: E(2,5) runs on across the passes) */
            eu_epoch = ep, eu_gen(t, e, pass, &pl);
            for (i = 0; i < 16u && ok; i++) {
                got = (pass[i].hit >> EU_LRS) & 1u, want = (uint32_t)euclid((ep * 16u + i) % 5u, 2, 5, 0);
                if (pl != 16u || got != want || step_nudge(&pass[i]))
                    ok = 0, snprintf(why, sizeof why, "pass %u step %u: len %u, rim %u (its place %u wants %u), nudge %d", ep,
                                     i, pl, got, (ep * 16u + i) % 5u, want, (int)step_nudge(&pass[i]));
            }
        }
        eu_epoch = 0;
        eu_write(t);
        seq_start();                                     /* (playing: eu_roll writes the passes ahead) */
        run_ms(beat_samples() * 10u / 441u * 4u * 2u + 200u);
        if (ok && !(eu_ep[3] >= 1u && t->p[P_SLEN] == 16))
            ok = 0, snprintf(why, sizeof why, "playing: pass %u, len %d", eu_ep[3], t->p[P_SLEN]);
        seq_stop(), run_ms(200);
        esq_wheel[3] = 0, eu_reset(e), memcpy(t->step, keep, sizeof keep), t->p[P_SLEN] = (int16_t)len0;
        result("POLYMETER: a lane of 5 against a loop of 16 runs on across the passes, on the grid; the loop stays 16",
               ok, ok ? 0 : why);
    }
    {   /* EUCLID on a melodic track */
        static step_t mine[NSTEP];
        track_t *t = &trk[0];
        eu_t *e;
        uint32_t i, j, ok = 1, n = 0, inkey = 1, pitches = 0, chords = 0, strong = 0, ownok = 1;
        uint32_t seen[128] = {0};
        char why[200] = "", ttl[16], sub[16];
        song.sel = 0;
        esq_wheel[0] = 1;                               /* (the track on WHEEL: its EUCLID page shown) */
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "EUCLID"); i++)
            ;
        ui.home = 0;
        ui.page = (uint8_t)i;
        page_entered();
        run_ms(60);
        ok = page_visible(ui.page);
        int16_t vce0 = t->p[P_VOICE];
        t->p[P_VOICE] = V_MONO;                         /* (a MONO voice: the wheel a LINE) */
        e = eu_of(t);
        eu_reset(e);
        for (i = 0; i < NSTEP; i++)                     /* (an empty track: EUCLID's own notes) */
            memset(&t->step[i], 0, sizeof t->step[i]), t->step[i].time = ST_REST;
        t->p[P_SLEN] = 16, t->p[P_SCALE] = 0;
        for (i = 0; i < 5u; i++)
            web_smk_knob(0, 1), run_ms(30);             /* K1: HITS 5 */
        run_ms(30);
        for (i = 0; i < 16u; i++)
            if (t->step[i].time == ST_NOTE && t->step[i].n) {
                n++;
                for (j = 0; j < t->step[i].n; j++)
                    inkey &= (SCALE_MASK[e->scale] >> ((t->step[i].note[j] + 120u - e->root) % 12u)) & 1u;
                if (!seen[t->step[i].note[0]]++)
                    pitches++;
            }
        eu_title(ttl), eu_sub(sub);
        if (!(ok && e->on && n == 5u && inkey && pitches == 1u && t->p[P_SLEN] == 16))
            ok = 0, snprintf(why, sizeof why, "HITS 5: notes %u, in key %u, pitches %u (MOTION 0: one), len %d; on %u hits %u "
                             "steps %u own %u key %u vis %d page %s sel %u playing %u", n, inkey, pitches, t->p[P_SLEN], e->on,
                             e->hits[0], e->steps[0], e->own, e->key, page_visible(ui.page), cur_page()->title, song.sel,
                             song.playing);
        shot("17_euclid_melodic");
        e->mode[EU_MOTION] = 69, e->vary = 0;
        web_smk_knob(4, 1), run_ms(60);                 /* K5: MOTION 70 (written) */
        memset(seen, 0, sizeof seen), n = 0, pitches = 0;
        for (i = 0; i < 16u; i++)
            if (t->step[i].time == ST_NOTE && t->step[i].n) {
                n++;
                if (!seen[t->step[i].note[0]]++)
                    pitches++;
            }
        if (ok && !(n == 5u && pitches > 1u))
            ok = 0, snprintf(why, sizeof why, "MOTION 70: notes %u pitches %u", n, pitches);
        web_smk_knob(3, 1), run_ms(30);                 /* K4: LANE PITCH; K1: its HITS 3, K2: STEPS 4 (a loop of
                                                          * 4 notes over TUNE's 5: it lands anew each pass) */
        for (i = 0; i < 3u; i++) web_smk_knob(0, 1), run_ms(30);
        for (i = 0; i < 12u; i++) web_smk_knob(1, -1), run_ms(30);
        {
            static step_t ps[NSTEP];
            uint32_t ep, pl, sq[40], nq = 0, loop = 1, tin = 1, pit = 0, moved = 0;
            for (ep = 0; ep < 5u; ep++) {
                eu_epoch = ep, eu_gen(t, e, ps, &pl);
                for (i = 0; i < pl && nq < 40u; i++)
                    if (ps[i].time == ST_NOTE && ps[i].n) {
                        sq[nq++] = ps[i].note[0];
                        tin &= (SCALE_MASK[e->scale] >> ((ps[i].note[0] + 120u - e->root) % 12u)) & 1u;
                    }
            }
            eu_epoch = 0, eu_write(t);
            for (i = 0; i + 4u < nq; i++)
                loop &= sq[i] == sq[i + 4u];
            for (i = 1; i < 4u; i++)
                pit |= sq[i] != sq[0];
            for (i = 0; i < 5u; i++)
                moved |= sq[i] != sq[i + 5u];
            shot("17b_euclid_lanes");
            if (ok && !(e->lane == 1u && e->hits[1] == 3u && e->steps[1] == 4u && nq == 25u && loop && pit && moved && tin))
                ok = 0, snprintf(why, sizeof why, "PITCH 3/4: lane %u hits %u steps %u: notes %u, a loop of 4 %u, moving %u, "
                                 "anew each pass %u, in key %u", e->lane, e->hits[1], e->steps[1], nq, loop, pit, moved, tin);
        }
        web_smk_knob(3, 1), run_ms(30);                 /* K4: LANE PUNCH; HITS 3, STEPS 7 */
        for (i = 0; i < 3u; i++) web_smk_knob(0, 1), run_ms(30);
        for (i = 0; i < 9u; i++) web_smk_knob(1, -1), run_ms(30);
        {
            uint32_t loud = 0, soft = 0, nn = 0;
            for (i = 0; i < 16u; i++)
                if (t->step[i].time == ST_NOTE && t->step[i].n)
                    nn++, loud += t->step[i].vel == 124u, soft += t->step[i].vel == 78u;
            if (ok && !(e->hits[2] == 3u && e->steps[2] == 7u && nn == 5u && loud && soft && loud + soft == 5u))
                ok = 0, snprintf(why, sizeof why, "PUNCH 3/7: notes %u (TUNE's alone), loud %u, soft %u", nn, loud, soft);
        }
        for (i = 0; i < 4u; i++) web_smk_knob(0, -1), run_ms(30);   /* PUNCH's HITS 0, LANE PITCH, its HITS 0, LANE TUNE */
        web_smk_knob(3, -1), run_ms(30);
        for (i = 0; i < 4u; i++) web_smk_knob(0, -1), run_ms(30);
        web_smk_knob(3, -1), run_ms(30);
        for (i = 0; i < 8u; i++) web_smk_knob(0, -1), run_ms(30);   /* HITS 0: the sequence back */
        e->mode[EU_MOTION] = 0, e->vary = 0;
        memset(mine, 0, sizeof mine);                   /* a sequence of yours: G A# on 1 and 9 */
        for (i = 0; i < NSTEP; i++)
            mine[i].time = ST_REST;
        mine[0].time = mine[8].time = ST_NOTE, mine[0].n = mine[8].n = 1, mine[0].note[0] = 55, mine[8].note[0] = 58;
        mine[0].vel = mine[8].vel = 100;
        memcpy(t->step, mine, sizeof mine);
        t->p[P_SLEN] = 16;
        for (i = 0; i < 6u; i++) web_smk_knob(0, 1), run_ms(30);    /* HITS 6: YOUR NOTES */
        for (i = 0, n = 0; i < 16u; i++)
            if (t->step[i].time == ST_NOTE && t->step[i].n)
                n++, ownok &= t->step[i].note[0] == 55u || t->step[i].note[0] == 58u;
        eu_sub(sub);
        if (ok && !(n == 6u && ownok && e->key == EU_YOURS && str_eq(sub, "YOUR NOTES")))
            ok = 0, snprintf(why, sizeof why, "YOUR NOTES: notes %u, only yours %u, key %u '%s'", n, ownok, e->key, sub);
        for (i = 0; i < 8u; i++) web_smk_knob(0, -1), run_ms(30);
        if (ok && memcmp(mine, t->step, sizeof mine))
            ok = 0, snprintf(why, sizeof why, "HITS 0: your sequence not back");
        if (ok)
            snprintf(why, sizeof why, "the key %s (%s)", ttl, sub);
        t->p[P_VOICE] = vce0;
        result("EUCLID LINE (a MONO voice): HITS exactly the notes, in the key; DRIFT 0 one pitch; PITCH a loop of 4 notes over "
               "TUNE's 5 (anew each pass); PUNCH loud and soft, no notes added; your notes kept; HITS 0 the sequence back", ok, why);
        go_home();
    }
    {   /* (2026-11-27) PLAYER: a POLY voice's wheel, CHORD BASS ARP HOLD over PROG; the LINE's settings kept apart, the
         * kind turned while playing at the next touch */
        track_t *t = &trk[0];
        static step_t keep[NSTEP], ps[NSTEP];
        eu_t *e;
        const bl_prog_t *G;
        int16_t vce0 = t->p[P_VOICE], len0 = t->p[P_SLEN];
        uint32_t ok = 1, ep, i, j, pl, pc, qm, inch = 1, chords = 0, bass = 0, arps = 0, nchg = 0, sig;
        uint32_t pc0 = 99;
        char why[200] = "";
        if (song.playing)
            tap(16);
        memcpy(keep, t->step, sizeof keep);
        song.sel = 0, esq_wheel[0] = 1;
        t->p[P_VOICE] = V_MONO;
        e = eu_of(t), eu_reset(e), e = eu_of(t);
        e->hits[0] = 6, e->hits[1] = 2, e->steps[1] = 5;  /* (a LINE's settings, to come back) */
        t->p[P_VOICE] = V_POLY;
        e = eu_of(t);
        if (!(e->kind == EU_KPLAY && e->hits[0] == 0u && e->bank[EU_KLINE].hits[0] == 6u))
            ok = 0, snprintf(why, sizeof why, "to POLY: kind %u hits %u, LINE's kept %u", e->kind, e->hits[0],
                             e->bank[EU_KLINE].hits[0]);
        e->prog = 1, e->speed = 3;                       /* (HYMN 1, a bar a chord) */
        e->hits[0] = 4, e->hits[1] = 3, e->steps[1] = 7, e->hits[2] = 5, e->steps[2] = 6, e->order = 0;
        eu_write(t);
        G = eu_gprog(t);
        for (ep = 0; ep < 4u && ok && G; ep++) {
            eu_epoch = ep, eu_gen(t, e, ps, &pl);
            pc = eu_gchord(t, e, (ep * 16u / 16u) % G->n, &qm);
            if (pc != pc0)
                nchg += ep > 0u, pc0 = pc;
            for (i = 0; i < pl; i++) {
                if (ps[i].time != ST_NOTE || !ps[i].n)
                    continue;
                chords += eu_lm[0][i] & 1u, bass += (eu_lm[0][i] >> 1) & 1u, arps += (eu_lm[0][i] >> 2) & 1u;
                for (j = 0; j < ps[i].n; j++)
                    inch &= (qm >> ((ps[i].note[j] + 12u - pc) % 12u)) & 1u;
                if (((eu_lm[0][i] >> 1) & 1u) != (uint32_t)eu_pm(ep * 16u + i, 7, 3, 0))
                    ok = 0, snprintf(why, sizeof why, "pass %u step %u: BASS %u, its 3 / 7 wants %u", ep, i,
                                     (eu_lm[0][i] >> 1) & 1u, eu_pm(ep * 16u + i, 7, 3, 0));
            }
        }
        eu_epoch = 0, eu_write(t);
        if (ok && !(G && chords == 16u && bass && arps && inch && nchg >= 1u))
            ok = 0, snprintf(why, sizeof why, "PROG %u: chords %u (4 a pass), bass %u, arp %u, all in the chord %u, changes %u",
                             G != 0, chords, bass, arps, inch, nchg);
        sig = steps_sig(t);
        t->p[P_VOICE] = V_MONO, eu_hands();             /* (turned while it plays: told, the pattern stays) */
        if (ok && !(e->kind == EU_KPLAY && e->kmsg && steps_sig(t) == sig))
            ok = 0, snprintf(why, sizeof why, "MONO, untouched: kind %u told %u, pattern kept %u", e->kind, e->kmsg,
                             steps_sig(t) == sig);
        eu_knob(7, 1);                                   /* (a touch: the LINE, as it was) */
        if (ok && !(e->kind == EU_KLINE && e->hits[0] == 6u && e->hits[1] == 2u && e->bank[EU_KPLAY].hits[0] == 4u && e->on))
            ok = 0, snprintf(why, sizeof why, "touched: kind %u hits %u %u, PLAYER's kept %u, on %u", e->kind, e->hits[0],
                             e->hits[1], e->bank[EU_KPLAY].hits[0], e->on);
        esq_wheel[0] = 0, eu_reset(e), memcpy(t->step, keep, sizeof keep), t->p[P_SLEN] = len0, t->p[P_VOICE] = vce0;
        go_home(), run_ms(60);
        result("PLAYER (a POLY voice): CHORD 4 a pass in PROG's chord, BASS its own 3 / 7 running on, ARP in the chord; "
               "LINE's settings kept apart, the kind turned at the next touch", ok, ok ? 0 : why);
    }
    {   /* (2026-11-27) CRANK: a GURDY's wheel, the melody legato in the drone's key, BUZZ SWELL DRONE the wrist's (no
         * notes): the strokes counted as it plays, the push and the cut held; KEY turns the drone */
        track_t *t = &trk[1];
        static step_t keep[NSTEP];
        int16_t p0[P_COUNT];
        uint32_t eng0 = t->eng_req, ok = 1, i, nn = 0, rests = 0, inkey = 1, b0, sw = 0, cut = 0, q, bar;
        eu_t *e, e0 = eu[1];
        char why[200] = "";
        if (song.playing)
            tap(16);
        memcpy(keep, t->step, sizeof keep), memcpy(p0, t->p, sizeof p0);
        song.sel = 1;
        set_engine_of(t, ENGI_GURDY), apply_preset_to(t, 0), run_ms(100);   /* HURDY GURDY (DRN D) */
        esq_wheel[1] = 1, e = eu_of(t), eu_reset(e), e = eu_of(t);
        int16_t d0 = t->p[P_E0];
        e->hits[0] = 5, e->hits[1] = 3, e->steps[1] = 5;  /* TUNE 5 / 16, PITCH 3 / 5 */
        e->hits[2] = 3, e->steps[2] = 8;                 /* BUZZ 3 / 8 */
        e->hits[3] = 2, e->steps[3] = 7;                 /* SWELL 2 / 7 */
        e->hits[4] = 3, e->steps[4] = 8, e->rot[4] = 1;  /* DRONE 3 / 8 */
        eu_write(t), run_ms(60);
        for (i = 0; i < 16u; i++) {
            const step_t *st = &t->step[i];
            if (st->time == ST_NOTE && st->n) {
                nn++;
                inkey &= (SCALE_MASK[e->scale] >> ((st->note[0] + 120u - (uint32_t)t->p[P_E0]) % 12u)) & 1u;
            }
            rests += st->time == ST_REST;
        }
        if (!(e->kind == EU_KGURDY && e->root == (uint32_t)t->p[P_E0] && nn == 5u && !rests && inkey && gd_wheel[1] &&
              (eu_mk[1][0] & 0x1Cu) == ((eu_pm(0, 8, 3, 0) ? 4u : 0u) | (eu_pm(0, 7, 2, 0) ? 8u : 0u) |
                                        (eu_pm(0, 8, 3, 1) ? 16u : 0u))))
            ok = 0, snprintf(why, sizeof why, "kind %u root %u DRN %d notes %u rests %u in key %u wheel %u mark0 %02x",
                             e->kind, e->root, t->p[P_E0], nn, rests, inkey, gd_wheel[1], eu_mk[1][0]);
        b0 = gd_buzz[1];
        bar = beat_samples() * 10u / 441u * 4u;
        seq_start();
        for (q = 0; q < bar * 2u / 10u; q++)
            run_ms(10), sw += gd_swl[1] > 0, cut += gd_dc[1] > 30000;
        seq_stop(), run_ms(300);
        if (ok && !((uint8_t)(gd_buzz[1] - b0) >= 10u && sw && cut))
            ok = 0, snprintf(why, sizeof why, "2 bars: strokes %u (6 a bar), pushed %u, cut %u", (uint8_t)(gd_buzz[1] - b0),
                             sw, cut);
        eu_knob(6, 2);                                   /* KEY: the drone a tone up, the melody with it */
        if (ok && t->p[P_E0] != (int16_t)((d0 + 2) % 12))
            ok = 0, snprintf(why, sizeof why, "KEY +2: DRN %d (was %d)", t->p[P_E0], d0);
        if (ok && e->root != (uint32_t)t->p[P_E0])
            ok = 0, snprintf(why, sizeof why, "KEY: root %u, DRN %d", e->root, t->p[P_E0]);
        esq_wheel[1] = 0, eu_reset(e), run_ms(30);
        set_engine_of(t, eng0), run_ms(60);
        memcpy(t->step, keep, sizeof keep), memcpy(t->p, p0, sizeof p0), eu[1] = e0;
        go_home(), run_ms(60);
        run_ms(6000);                                    /* (the autosave of these edits here, idle: not in a
                                                          * later test's take) */
        result("CRANK (a GURDY): TUNE legato in the drone's key; BUZZ strokes, SWELL's push, DRONE's cut as it plays; KEY "
               "turns the drone", ok, ok ? 0 : why);
    }
    {   /* (2026-12-01) the WHEELs kept with a project (storage.c OBJ_XTRA0..): saved beside it, back on load (from the
         * flash too, the RAM copy gone: a power-off), after a rename and with the autosave; a project put in the slot
         * another way (the editor) finds none: every track on QUILL */
        track_t *t = &trk[0];
        eu_t *e;
        static eu_t want[NTRK];
        static step_t keep[NSTEP], bk0[NSTEP], wst[NSTEP];
        uint8_t ww[NTRK];
        uint32_t ok = 1, k, len0 = (uint32_t)t->p[P_SLEN], sig;
        char why[200] = "";
        if (song.playing)
            seq_stop(), run_ms(200);
        memcpy(keep, t->step, sizeof keep);
        song.sel = 0, esq_wheel[0] = 1, esq_wheel[2] = 1;
        e = eu_of(t), eu_reset(e), e = eu_of(t);
        e->hits[0] = 5, e->steps[0] = 16, e->vary = 40;
        eu_write(t), run_ms(60);
        memcpy(want, eu, sizeof want), memcpy(ww, esq_wheel, sizeof ww);
        memcpy(bk0, eu_bk[0], sizeof bk0), memcpy(wst, t->step, sizeof wst);
#define WH_SAME() (!memcmp(&want[0], &eu[0], EUW_ESZ) && !memcmp(&want[1], &eu[1], EUW_ESZ) && \
                   !memcmp(&want[2], &eu[2], EUW_ESZ) && !memcmp(&want[3], &eu[3], EUW_ESZ) && \
                   !memcmp(ww, esq_wheel, sizeof ww) && \
                   !memcmp(bk0, eu_bk[0], sizeof bk0) && !memcmp(wst, t->step, sizeof wst))
#define WH_GONE() (memset(eu, 0, sizeof eu), memset(esq_wheel, 0, sizeof esq_wheel), memset(eu_bk, 0, sizeof eu_bk))
        if (!e->on)
            ok = 0, snprintf(why, sizeof why, "the wheel did not take track 1");
        if (ok && project_save_as(3, "WHEELS"))
            ok = 0, snprintf(why, sizeof why, "save refused");
        WH_GONE(), memset(proj_slot[3].raw, 0, sizeof proj_slot[3].raw);   /* (a power-off: from the flash) */
        project_load(3), run_ms(60);
        if (ok && !WH_SAME())
            ok = 0, snprintf(why, sizeof why, "loaded: wheel %u%u%u%u, on %u, hits %u", esq_wheel[0],
                             esq_wheel[1], esq_wheel[2], esq_wheel[3], eu[0].on, eu[0].hits[0]);
        if (ok && project_rename(3, "WHEEL2"))
            ok = 0, snprintf(why, sizeof why, "rename refused");
        WH_GONE(), memset(proj_slot[3].raw, 0, sizeof proj_slot[3].raw);
        project_load(3), run_ms(60);
        if (ok && !WH_SAME())
            ok = 0, snprintf(why, sizeof why, "after the rename: wheel %u, on %u", esq_wheel[0], eu[0].on);
        if (ok && project_save_as(2, "OTHER"))           /* slot 2's wheels keyed to OTHER ... */
            ok = 0, snprintf(why, sizeof why, "save 2 refused");
        st_save(OBJ_PROJECT0 + 2u, &proj_slot[3], sizeof proj_slot[3]);   /* .. then WHEEL2 put there (the editor) */
        memcpy(&proj_slot[2], &proj_slot[3], sizeof proj_slot[2]);
        project_load(2), run_ms(60);
        for (k = 0; ok && k < NTRK; k++)
            if (esq_wheel[k] || eu[k].on)
                ok = 0, snprintf(why, sizeof why, "another project's wheels taken: track %u", k + 1u);
        project_load(3), run_ms(60);                     /* the autosave: written idle, back at power-on */
        sig = autosave_sig();
        as.seen = sig, as.wrote = 0, as.poll = 0, as.t = fm1_ms - AS_IDLE_MS - 1u;
        autosave_poll();
        if (ok && (as.err || as.saved != sig))
            ok = 0, snprintf(why, sizeof why, "the autosave was not written (err %u)", as.err);
        WH_GONE();
        if (ok && (!autosave_boot(1) || !WH_SAME()))
            ok = 0, snprintf(why, sizeof why, "autosave: wheel %u, on %u", esq_wheel[0], eu[0].on);
#undef WH_SAME
#undef WH_GONE
        esq_wheel[0] = esq_wheel[2] = 0, eu_reset(&eu[0]), eu_reset(&eu[2]);
        memcpy(t->step, keep, sizeof keep), t->p[P_SLEN] = (int16_t)len0;
        go_home(), run_ms(60);
        result("WHEELS kept with a project: saved beside it, back on load (from the flash too), after a rename, with the "
               "autosave; a project put there another way gets none", ok, ok ? 0 : why);
    }
    {   /* (2026-12-01) WHEEL's PIPE registrations: REG past the drawbars turns it to pipes (PERC CLICK ROTR read WIND
         * CHIFF TREM); the ranks speak in their own time; the chiff a breath at the start, gone after; WIND sags with
         * every pipe drawn; the drawbars as before (no wind, rotors) */
        track_t *t = &trk[0];
        static int16_t p0[P_COUNT];
        uint32_t eng0 = t->eng_req, pre0 = t->preset, ok = 1, i, vi;
        int32_t sag1, sag6;
        double e0 = 0, e1 = 0;
        char why[200] = "";
        const param_desc_t *d4, *d5, *d7;
        memcpy(p0, t->p, sizeof p0);
        song.sel = 0;
        set_engine_of(t, 7), run_ms(100);
        for (i = 0; i < ENG_WHEEL.npresets && strcmp(ENG_WHEEL.presets[i].name, "BASILICA"); i++)
            ;
        apply_preset_to(t, i), run_ms(200);
        d4 = ENG_WHEEL.desc(t, 4), d5 = ENG_WHEEL.desc(t, 5), d7 = ENG_WHEEL.desc(t, 7);
        if (!d4 || !d5 || !d7 || strcmp(d4->label, "WIND") || strcmp(d5->label, "CHIFF") || strcmp(d7->label, "TREM"))
            ok = 0, snprintf(why, sizeof why, "BASILICA (%u): the knobs not WIND CHIFF TREM", i);
        t->p[P_E4] = 6, t->p[P_E5] = 127, run_ms(30);
        trk_note_on(t, 60, 100);
        for (i = 0; i < 40u; i++) {                      /* the first ~30 ms: the chiff; then the pipe alone */
            web_render(32);
            for (uint32_t j = 0; j < 32u; j++)
                e0 += (double)out_l[j] * out_l[j];
        }
        for (vi = 0; vi < NVOICE && !t->v[vi].active; vi++)
            ;
        vi %= NVOICE;
        if (ok && !(drw_vc(t, vi)[0].sp[8] > drw_vc(t, vi)[0].sp[0]))
            ok = 0, snprintf(why, sizeof why, "the high rank not speaking before the low (%u, %u)", drw_vc(t, vi)[0].sp[8],
                             drw_vc(t, vi)[0].sp[0]);
        run_ms(400);
        sag1 = drw_t[0].wsag;
        {
            uint32_t c0 = (uint32_t)drw_vc(t, vi)[0].clk;
            if (ok && c0 > 200u)
                ok = 0, snprintf(why, sizeof why, "the chiff still going after 0.4 s (%u)", c0);
        }
        for (i = 0; i < 5u; i++)
            trk_note_on(t, 64 + i * 3u, 100);
        run_ms(500);
        sag6 = drw_t[0].wsag;
        for (i = 0; i < 40u; i++) {
            web_render(32);
            for (uint32_t j = 0; j < 32u; j++)
                e1 += (double)out_l[j] * out_l[j];
        }
        if (ok && !(sag1 == 0 && sag6 < -500))
            ok = 0, snprintf(why, sizeof why, "WIND 6: one pipe %d, six %d (the sag)", sag1, sag6);
        for (i = 0; i < 5u; i++)
            trk_note_off(t, 64 + i * 3u);
        trk_note_off(t, 60), run_ms(400);
        t->p[P_E0] = 15, t->p[P_E4] = 1, run_ms(60);     /* FULL: the drawbars, PERC 2ND */
        if (ok && (ENG_WHEEL.desc(t, 4) || drw_t[0].pipe || drw_t[0].wfm))
            ok = 0, snprintf(why, sizeof why, "back on the drawbars: still pipes");
        printf("info  PIPE: chiff energy at the start %.3g, a chord's 30 ms %.3g; wind sag one %d, six %d\n", e0, e1,
               sag1, sag6);
        set_engine_of(t, eng0), run_ms(60);
        apply_preset_to(t, pre0), memcpy(t->p, p0, sizeof p0), run_ms(60);
        result("WHEEL PIPE: REG past the drawbars is pipes (WIND CHIFF TREM); ranks speak in turn; the chiff a breath; "
               "WIND sags with the pipes drawn; the drawbars as before", ok, ok ? 0 : why);
    }
#if ESPER_CARNYX
    {   /* (2026-12-01) CARNYX (engine 8, GRAIN's place): every preset sounds, bounded; keyed notes in tune (E2 .. A5), a
         * fixed tube's natural harmonics too; a breath controller (aftertouch / CC2: a Casio DH-100) blows it live, louder
         * with more breath, silent at none while the key is held; three seconds without one: the keys' velocity again */
        track_t *t = &trk[0];
        static int16_t p0[P_COUNT];
        static float buf[6144];
        uint32_t eng0 = t->eng_req, pre0 = t->preset, ok = 1, k, i;
        char why[200] = "";
        double rmsv[3];
        memcpy(p0, t->p, sizeof p0);
        song.sel = 0;
        set_engine_of(t, 8), run_ms(200);
        if (ENGINES[8] != &ENG_CARNYX || eng_rank(8) >= NENG_SHOWN || eng_vis(eng_rank(8)) != 8u)
            ok = 0, snprintf(why, sizeof why, "engine 8 is %s", ENGINES[8]->name);
#define CX_REC(ms, rms, f0) do {                                               \
            uint32_t n_ = 0, j_, lag_, best_ = 0; double e_ = 0, bv_ = 0;      \
            run_ms((ms) - 140u);                                                \
            while (n_ < 6144u) { web_render(64); for (j_ = 0; j_ < 64u; j_++) buf[n_++] = out_l[j_]; } \
            for (j_ = 0; j_ < 2048u; j_++) e_ += (double)buf[j_] * buf[j_];     \
            (rms) = sqrt(e_ / 2048.0);                                          \
            for (lag_ = 30; lag_ < 4000u && e_ > 1e-9; lag_++) {                \
                double c_ = 0, q_ = 0;                                          \
                for (j_ = 0; j_ < 2048u; j_++) c_ += buf[j_] * buf[j_ + lag_], q_ += buf[j_ + lag_] * buf[j_ + lag_]; \
                c_ = q_ > 0 ? c_ / sqrt(q_ * e_) : 0;                           \
                if (c_ > bv_ + 0.02) bv_ = c_, best_ = lag_;                    \
                else if (bv_ > 0.8 && c_ < bv_ - 0.3) break;                    \
            }                                                                   \
            (f0) = best_ ? 44100.0 / best_ : 0;                                 \
        } while (0)
        for (k = 0; ok && k < ENG_CARNYX.npresets; k++) {   /* every preset sounds, bounded */
            double r, f;
            float pkv = 0;
            uint32_t nn;
            apply_preset_to(t, k), run_ms(100);
            nn = t->p[P_E0] ? 23u + (uint32_t)t->p[P_E0] + 19u : 50u;   /* (a fixed tube: its 3rd harmonic) */
            trk_note_on(t, nn, 110);
            CX_REC(600, r, f);
            for (i = 0; i < 6144u; i++) pkv = fabsf(buf[i]) > pkv ? fabsf(buf[i]) : pkv;
            trk_note_off(t, nn), run_ms(500);
            if (!(r > 0.003 && pkv < 0.95f))
                ok = 0, snprintf(why, sizeof why, "%s: rms %.4f peak %.2f", ENG_CARNYX.presets[k].name, r, pkv);
            (void)f;
        }
        apply_preset_to(t, 0), run_ms(100);                 /* keyed: in tune */
        for (k = 45; ok && k <= 81u; k += 12u) {
            double r, f, want = 440.0 * pow(2.0, ((double)k - 69.0) / 12.0), c;
            trk_note_on(t, k, 110);
            CX_REC(700, r, f);
            trk_note_off(t, k), run_ms(400);
            c = f > 0 ? 1200.0 * log2(f / want) : 9999;
            if (fabs(c) > 35.0)
                ok = 0, snprintf(why, sizeof why, "CARNYX note %u: %.1f Hz for %.1f (%+.0f cents)", k, f, want, c);
        }
        for (i = 0; i < ENG_CARNYX.npresets && strcmp(ENG_CARNYX.presets[i].name, "ALPHORN"); i++)
            ;
        apply_preset_to(t, i), run_ms(100);                 /* a fixed tube (F2): its 3rd .. 6th harmonics */
        for (k = 0; ok && k < 4u; k++) {
            static const uint8_t N[4] = {60, 65, 69, 72};
            double r, f, want = 440.0 * pow(2.0, ((double)N[k] - 69.0) / 12.0), c;
            trk_note_on(t, N[k], 110);
            CX_REC(700, r, f);
            trk_note_off(t, N[k]), run_ms(300);
            c = f > 0 ? 1200.0 * log2(f / want) : 9999;
            if (fabs(c) > 35.0)
                ok = 0, snprintf(why, sizeof why, "ALPHORN harmonic %u: %.1f Hz for %.1f (%+.0f cents)", N[k], f, want, c);
        }
        apply_preset_to(t, 0), run_ms(100);                 /* the breath controller */
        mod_midi(t, 0xD0u, 120, 0);
        trk_note_on(t, 57, 40);                             /* (a soft velocity: the breath is what counts) */
        for (k = 0; k < 3u; k++) {
            double f;
            static const uint8_t AT[3] = {120, 40, 0};
            mod_midi(t, 0xD0u, AT[k], 0);
            CX_REC(500, rmsv[k], f);
            (void)f;
        }
        trk_note_off(t, 57), run_ms(400);
        if (ok && !(rmsv[0] > rmsv[1] * 1.5 && rmsv[1] > rmsv[0] * 0.15 && rmsv[2] < rmsv[0] * 0.1))   /* (none: the reverb's tail) */
            ok = 0, snprintf(why, sizeof why, "breath 120 / 40 / 0: rms %.4f %.4f %.4f", rmsv[0], rmsv[1], rmsv[2]);
        run_ms(3200);                                       /* no breath for 3 s: the keys' velocity again */
        trk_note_on(t, 57, 110);
        {
            double r, f;
            CX_REC(500, r, f);
            (void)f;
            if (ok && r < 0.003)
                ok = 0, snprintf(why, sizeof why, "after the breath: the keys alone silent (rms %.4f)", r);
        }
        trk_note_off(t, 57), run_ms(400);
        printf("info  CARNYX breath 120 / 40 / 0: rms %.4f %.4f %.4f\n", rmsv[0], rmsv[1], rmsv[2]);
#undef CX_REC
        set_engine_of(t, eng0), run_ms(60);
        apply_preset_to(t, pre0), memcpy(t->p, p0, sizeof p0), run_ms(60);
        result("CARNYX: every preset sounds; keyed and a fixed tube in tune; a breath controller blows it (louder with "
               "more, none: silent); the keys alone after", ok, ok ? 0 : why);
    }
#endif
#if ESPER_CARNYX
    {   /* (2026-12-02) CALL, a CARNYX track's wheel: harmonics only (every note a harmonic of its step's chord: the root, its
         * fifth, its third, a minor chord's third stopped), BLAST's rhythm, LONG ties, RIP slides, ROLL tongued; KEY / PROG
         * as a PLAYER's (the chords change under it); the breath hook on while it plays */
        track_t *t = &trk[0];
        eu_t *e;
        static int16_t p0[P_COUNT];
        static step_t keep[NSTEP], pass[NSTEP];
        uint32_t eng0 = t->eng_req, pre0 = t->preset, ok = 1, i, pl, ep, nn = 0, longs = 0, rips = 0, rolls = 0, len0;
        uint32_t qm, pc, ab;
        char why[200] = "";
        memcpy(p0, t->p, sizeof p0), memcpy(keep, t->step, sizeof keep), len0 = (uint32_t)t->p[P_SLEN];
        if (song.playing)
            seq_stop(), run_ms(200);
        song.sel = 0;
        set_engine_of(t, 8), run_ms(200), apply_preset_to(t, 0), run_ms(100);
        esq_wheel[0] = 1;
        e = eu_of(t), eu_reset(e), e = eu_of(t);
        if (e->kind != EU_KCALL || strcmp(eu_kname(t), "WHEEL: CALL") || strcmp(eu_lane_names(t)[4], "ROLL"))
            ok = 0, snprintf(why, sizeof why, "the kind %u (%s)", e->kind, eu_kname(t));
        eu_ready(t), run_ms(60);
        e->hits[4] = 2, e->steps[4] = 11;                  /* (and ROLL) */
        e->prog = 1, e->speed = 3, e->root = 9;            /* (HYMN 1 in A: the chords change) */
        eu_write(t), run_ms(60);
        for (ep = 0; ok && ep < 4u; ep++) {
            eu_epoch = ep, eu_gen(t, e, pass, &pl);
            ab = ep * pl;
            for (i = 0; ok && i < pl; i++) {
                const bl_prog_t *G = eu_gprog(t);
                uint32_t ci = G ? ((ab + i) / eu_pcl(e)) % G->n : 0u, j, d;
                if (pass[i].time != ST_NOTE)
                    continue;
                nn++;
                pc = eu_gchord(t, e, ci, &qm);
                for (j = 0; ok && j < pass[i].n; j++) {
                    d = (pass[i].note[j] + 120u - pc) % 12u;
                    if (!((qm >> d) & 1u) || (d != 0u && d != 7u && d != 3u && d != 4u) || pass[i].note[j] < 36u)
                        ok = 0, snprintf(why, sizeof why, "pass %u step %u: note %u over the chord on %u (mask %03x): not a "
                                         "harmonic of it", ep, i, pass[i].note[j], pc, qm);
                }
                longs += (i + 1u < pl && pass[i + 1u].time == ST_TIE);
                rips += (pass[i].flags & SF_SLIDE) != 0u;
                rolls += (pass[i].flags & SF_RATCH) != 0u;
            }
        }
        eu_epoch = 0;
        if (ok && !(nn >= 12u && longs && rips && rolls))
            ok = 0, snprintf(why, sizeof why, "notes %u, held %u, rips %u, rolls %u", nn, longs, rips, rolls);
        seq_start(), run_ms(800);
        if (ok && !cx_wheel[0])
            ok = 0, snprintf(why, sizeof why, "playing: the breath hook off");
        seq_stop(), run_ms(200);
        esq_wheel[0] = 0, eu_reset(e), run_ms(30);
        set_engine_of(t, eng0), run_ms(60);
        apply_preset_to(t, pre0), memcpy(t->p, p0, sizeof p0), memcpy(t->step, keep, sizeof keep);
        t->p[P_SLEN] = (int16_t)len0, run_ms(60);
        printf("info  CALL: %u notes in four passes, %u held, %u rips, %u rolls\n", nn, longs, rips, rolls);
        result("CALL (a CARNYX wheel): harmonics only, each note a tone of its chord (a minor's third stopped); LONG RIP "
               "ROLL; the chords of PROG under it; the breath hook while it plays", ok, ok ? 0 : why);
    }
#endif
#if BOARD_SMK37
    {   /* (2026-12-03) VOICE SING: a syllable a note; the sequencer plays each note early by its syllable's lead, so the
         * vowel is there on the step (sequenced: loud within 30 ms of each step; the keys, pressed on the beat: later);
         * with no lyric given the TEXT's sentences are sung; a SPEAK track gets no lead */
        static const uint8_t LY[] = {XP_B, XP_EH, 0xFE, XP_R, XP_IY, 0xFE, XP_DH, XP_AH, 0xFE, XP_L, XP_AY, XP_T, 0xFE,
                                     XP_S, XP_T, XP_OW, XP_N, 0xFE, XP_S, XP_IH, XP_NG, 0xFF};
        static const uint8_t ML[6] = {64, 62, 60, 64, 65, 67};
        track_t *t = &trk[0];
        static int16_t p0[P_COUNT];
        static step_t keep[NSTEP];
        static float cap[44100 * 6];
        uint32_t eng0 = t->eng_req, pre0 = t->preset, ok = 1, take, i, n, len0 = (uint32_t)t->p[P_SLEN];
        int16_t bpm0 = song.g[G_BPM];
        double on[2] = {0, 0};
        char why[200] = "";
        memcpy(p0, t->p, sizeof p0), memcpy(keep, t->step, sizeof keep);
        if (song.playing)
            seq_stop(), run_ms(200);
        song.sel = 0, song.g[G_BPM] = 90;
        set_engine_of(t, 13), run_ms(200);
        for (take = 0; take < 3u; take++) {             /* 0 sequenced, 1 the keys, 2 the TEXT sung */
            apply_preset_to(t, 0), run_ms(60);
            t->p[P_E1] = ST_SING, t->p[P_E3] = 4, t->p[P_SDIV] = 1, t->p[P_SGATE] = 127;
            spk_lyric = take == 2u ? 0 : LY;
            spk_reset(spk_of(t), t->p), run_ms(60);
            memset(t->step, 0, sizeof t->step);
            for (i = 0; i < 6u; i++) {                   /* a note every 2 steps (an eighth each: 667 ms a note) */
                t->step[2u * i].note[0] = ML[i], t->step[2u * i].n = 1, t->step[2u * i].time = ST_NOTE;
                t->step[2u * i].vel = 100, t->step[2u * i + 1u].time = ST_TIE;
            }
            t->p[P_SLEN] = 12;
            n = 0;
            if (take != 1u)
                seq_start();
            for (i = 0; i < 6u; i++) {
                uint32_t k;
                if (take == 1u) {
                    trk_note_on(t, ML[i], 100);
                    if (i)
                        trk_note_off(t, ML[i - 1u]);
                }
                for (k = 0; k < 29400u / 64u; k++) {     /* (667 ms) */
                    uint32_t j;
                    web_render(64);
                    for (j = 0; j < 64u && n < NELEM(cap); j++)
                        cap[n++] = out_l[j];
                }
            }
            if (take != 1u)
                seq_stop();
            else
                trk_note_off(t, ML[5]);
            run_ms(400);
            for (i = 1; i < 6u; i++) {                   /* (the first can not start before the transport) */
                uint32_t b = i * 29400u / 64u * 64u, j;
                double e = 0, f = 0;
                for (j = 0; j < 1323u; j++) e += (double)cap[b + j] * cap[b + j];
                for (j = 8000; j < 10000u; j++) f += (double)cap[b + j] * cap[b + j];
                if (take < 2u)
                    on[take] += sqrt(e / 1323.0) / (sqrt(f / 2000.0) + 1e-9) / 5.0;
                if (take == 2u && f < 1e-6)
                    ok = 0, snprintf(why, sizeof why, "the TEXT sung: note %u silent", i + 1u);
            }
        }
        if (ok && !(on[0] > 0.7 && on[0] > on[1]))   /* (the keys: later; how much later by the consonants) */
            ok = 0, snprintf(why, sizeof why, "the vowel 30 ms into a step: sequenced %.2f, keys %.2f", on[0], on[1]);
        t->p[P_E1] = 0;                                  /* (SPEAK: no lead) */
        if (ok && spk_sing_lead(t))
            ok = 0, snprintf(why, sizeof why, "SPEAK asked for a lead");
        printf("info  SING: the vowel 30 ms into a step (x mid-note): sequenced %.2f, the keys %.2f\n", on[0], on[1]);
        spk_lyric = 0;
        set_engine_of(t, eng0), run_ms(60);
        apply_preset_to(t, pre0), memcpy(t->p, p0, sizeof p0), memcpy(t->step, keep, sizeof keep);
        t->p[P_SLEN] = (int16_t)len0, song.g[G_BPM] = bpm0, run_ms(60);
        result("VOICE SING: a syllable a note, the sequencer's notes early by their lead (the vowel on the step, the keys "
               "later), the TEXT sung with no lyric, SPEAK no lead", ok, ok ? 0 : why);
    }
#endif
    {   /* phase 3: MUTATE changes the pattern on the bar, ORBIT round its anchor; kept with a project */
        static project_t q, r;
        static project_store_t st;
        track_t *t = &trk[0];
        uint32_t i, sig0, changed = 0;
        song.sel = 0;
        for (i = 0; i < 16u; i++) {                /* a line to mutate */
            step_t *s = &t->step[i];
            memset(s, 0, sizeof *s);
            s->time = ST_NOTE, s->n = 1, s->vel = 100, s->note[0] = (uint8_t)(48 + (i * 5u) % 12u);
        }
        t->p[P_SLEN] = 16;
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "MUTATE"); i++)
            ;
        ui.home = 0;
        ui.page = (uint8_t)i;
        page_entered();
        for (i = 0; i < NTRK; i++)                 /* (the knob sweep before left it on: from off) */
            mu[i].snd = mu[i].pat = 0, mu[i].amt = MU_AMT_DEF, mu[i].mode = 0;
        web_smk_knob(1, 1);                        /* K2: PATTERN every bar */
        run_ms(40);
        web_smk_knob(2, 40);                       /* K3: AMOUNT up */
        run_ms(40);
        shot("18_mutate");
        sig0 = steps_sig(t);
        if (!song.playing)
            tap(16);
        for (i = 0; i < 8u && !changed; i++) {     /* a few bars */
            run_ms(2100);
            changed = steps_sig(t) != sig0;
        }
        tap(16);
        run_ms(100);
        result("MUTATE: PATTERN every bar changes the track's steps while playing", changed && mu[0].pat == 1u, 0);
        project_capture(&q);
        i = proj_pack(&st, &q) && proj_unpack(&r, st.raw, PROJ_STORE_SIZE) && r.mut[0][0] == q.mut[0][0] &&
            r.mut[0][1] == q.mut[0][1] && (q.mut[0][0] >> 3 & 7u) == 1u;
        result("MUTATE: its settings saved with the project and read back", i, 0);
        mu[0].pat = 0;
        go_home();
    }
    {   /* HOME's < / >: the presets' pop-up, the header the preset's name (no ENGINE message over it) */
        uint32_t i, e0;
        go_home();
        song.sel = 0;
        run_ms(200);
        e0 = trk[0].eng_req;
        for (i = 0; i < 20u && trk[0].eng_req == e0; i++) {   /* into the next engine's sounds */
            tap(SMK_BTN_RIGHT);
            run_ms(60);
        }
        ui.force = 1;
        run_ms(100);
        shot("20_preset_list");
        result("presets: < / > shows the pop-up list, no ENGINE message over the name",
               esper_list_on() && trk[0].eng_req != e0 && !(ui.msg_t && str_eq(ui.msg, "ENGINE ")), 0);
        run_ms(2000);
        result("presets: the pop-up goes after ~1.8 s", !esper_list_on(), 0);
    }
    {   /* the themes: MENU > COLOR lists ESPER's and switches the ring's colours */
        uint32_t i, ok = menu_n(MI_COLOR) == ESPER_NTHEME;
        uint16_t red0;
        palette_set(0);
        red0 = ec.red;
        for (i = 1; i < ESPER_NTHEME; i++) {
            char nm[32];
            menu_put(MI_COLOR, i);
            ok = ok && ec.red != red0 && settings.palette == i;
            ui.force = 1;
            run_ms(120);
            snprintf(nm, sizeof nm, "19_theme_%s", ESPER_THEMES[i].name);
            shot(nm);
        }
        menu_put(MI_COLOR, 0);
        result("themes: MENU > COLOR's 7 ESPER themes, each its own frame colour", ok && ec.red == red0 && ESPER_NTHEME == 7u, 0);
    }
    {   /* over the top: DRUM-X FOLD to 150 %, the delay's FDBK to 126 % (a runaway, soft-clipped in its loop) */
        char v[8];
        const char *u;
        uint32_t i, x127, x190, sel0 = song.sel;
        int16_t fb0 = song.g[G_DFDBK], mix0 = song.g[G_DMIX], dly0 = trk[3].p[P_DLY], fold0 = trk[3].p[P_E6];
        float hit, dead, wild, top;
        int ok;
        if (song.playing)
            tap(16);
        run_ms(1500);
        param_format(param_desc_of(ENGI_DRUM, P_E6), param_desc_of(ENGI_DRUM, P_E6)->max, v, &u);
        ok = str_eq(v, "150") && str_eq(u, "%");
        param_format(&GP[G_DFDBK], GP[G_DFDBK].max, v, &u);
        ok = ok && str_eq(v, "126");
        param_format(&GP[G_DFDBK], 127, v, &u);
        result("over the top: FOLD reaches 150 %, FDBK 126 % (127 is 100 %)", ok && str_eq(v, "100"), 0);
        trk[3].p[P_DLY] = 0;
        for (i = 0; i < 2u; i++) {                 /* the kick's sign changes over 80 ms: more folds, more of them */
            uint32_t k, n = 0, m;
            float last = 0;
            trk[3].p[P_E6] = i ? 190 : 127;
            run_ms(600);
            web_smk_pad(0, 110);
            for (k = 0; k < 3528u; k += m) {
                m = 3528u - k < 128u ? 3528u - k : 128u;
                web_render(m);
                for (uint32_t j = 0; j < m; j++) {
                    n += (out_l[j] < 0) != (last < 0) && (out_l[j] > 0.002f || out_l[j] < -0.002f);
                    if (out_l[j] > 0.002f || out_l[j] < -0.002f)
                        last = out_l[j];
                }
            }
            web_smk_pad(0, 0);
            *(i ? &x190 : &x127) = n;
        }
        {
            char why[48];
            snprintf(why, sizeof why, "sign changes %u at 100 %%, %u at 150 %%", x127, x190);
            result("over the top: FOLD past 100 % folds the kick further", x190 > x127 + x127 / 4u, why);
        }
        trk[3].p[P_E6] = fold0;
        song.g[G_DMIX] = 110;
        for (i = 0; i < 2u; i++) {                 /* a snare into the delay, then no more input: it dies, or runs away */
            song.g[G_DFDBK] = i ? 160 : 60;
            trk[3].p[P_DLY] = 0;
            run_ms(3000);                          /* (the last one's echoes gone, or saturated: FDBK 60 first) */
            trk[3].p[P_DLY] = 127;
            web_smk_pad(1, 110);
            hit = level_ms(150);
            web_smk_pad(1, 0);
            trk[3].p[P_DLY] = 0;
            run_ms(4000);
            top = level_ms(1000);
            if (i)
                wild = top;
            else
                dead = top;
            (void)hit;
        }
        {
            char why[64];
            snprintf(why, sizeof why, "after 4 s: %.4f at FDBK 60, %.4f at 160", dead, wild);
            result("over the top: FDBK past 100 % keeps ringing (a runaway), 60 % dies away",
                   dead < 0.01f && wild > 0.05f, why);
            result("over the top: the runaway stays bounded (the loop's soft clip, the master's limiter)",
                   wild == wild && wild <= 1.0f, why);
        }
        {   /* the runaway's colour, COLOR wide open (its brightest): zero crossings a second after it settles */
            int16_t col0 = song.g[G_DCOLOR];
            uint32_t k, m, j, c = 0;
            char why[64];
            float last = 0;
            song.g[G_DCOLOR] = 127;
            song.g[G_DFDBK] = 160;
            trk[3].p[P_DLY] = 127;
            web_smk_pad(1, 110);
            run_ms(100);
            web_smk_pad(1, 0);
            trk[3].p[P_DLY] = 0;
            run_ms(5000);
            for (k = 0; k < 44100u; k += m) {
                m = 44100u - k < 128u ? 44100u - k : 128u;
                web_render(m);
                for (j = 0; j < m; j++)
                    if (out_l[j] > 0.002f || out_l[j] < -0.002f) {
                        c += last != 0 && (out_l[j] < 0) != (last < 0);
                        last = out_l[j];
                    }
            }
            snprintf(why, sizeof why, "%u zero crossings a second (COLOR 127, FDBK 160)", c);
            result("over the top: the delay's runaway is dark (a dub swell, not a screech)", c < 1500u, why);
            song.g[G_DCOLOR] = col0;
        }
        song.g[G_DFDBK] = 60;
        run_ms(200);
        song.g[G_DFDBK] = fb0;
        song.g[G_DMIX] = mix0;
        trk[3].p[P_DLY] = dly0;
        song.sel = (uint8_t)sel0;
        memset(dly_buf, 0, sizeof dly_buf);       /* (the runaway's drone gone for what runs next) */
        fx.dly_lp = 0;
    }
    {   /* over the top, round 2: FM ENV, DRIVE 0..7, DIST, CRSH, TUBE / STRING self-oscillating */
        char v[8], why[96];
        const char *u;
        float a0, a1, c0, c1, r0, r1;
        int16_t fm0 = trk[3].p[P_E7], dst0 = trk[3].p[P_DIST], cr0 = song.g[G_CRSH], rt0 = song.g[G_RTYPE];
        int16_t rs0 = song.g[G_RSIZE], rv0 = trk[3].p[P_REV], dly0 = trk[3].p[P_DLY];
        uint8_t pk[128], drv0;
        uint32_t ok;
        if (song.playing)
            tap(16);
        trk[3].p[P_DLY] = trk[3].p[P_REV] = 0;
        run_ms(1500);
        ok = 1;
        param_format(param_desc_of(ENGI_DRUM, P_E7), param_desc_of(ENGI_DRUM, P_E7)->max, v, &u);
        ok = ok && str_eq(v, "150");
        param_format(&TP[P_DIST], TP[P_DIST].max, v, &u);
        ok = ok && str_eq(v, "150");
        param_format(&GP[G_CRSH], GP[G_CRSH].max, v, &u);
        ok = ok && str_eq(v, "150");
        param_format(&GP[G_RSIZE], GP[G_RSIZE].max, v, &u);
        ok = ok && str_eq(v, "126");
        result("over the top 2: FM, DIST, CRSH reach 150 %, SIZE 126 %", ok, 0);
        /* FM ENV: the kick's attack (first 15 ms) at 100 % and 150 % */
        trk[3].p[P_E7] = 127;
        ot_hit(0, 15, &c0, &r0);
        trk[3].p[P_E7] = 190;
        ot_hit(0, 15, &c1, &r1);
        snprintf(why, sizeof why, "attack sign changes %.0f at 100 %%, %.0f at 150 %%", c0, c1);
        result("over the top 2: FM ENV past 100 % strikes brighter", c1 > c0 * 1.2f, why);
        trk[3].p[P_E7] = fm0;
        /* DRIVE: DRUM B's DRIVE 1..7 on the kick (dk_sel), the level near the same, the wave squarer (RMS up) */
        dk_sel = DV_KICK;
        drv0 = (uint8_t)dk_fget(DK_PART, DKP_DRIVE);
        dk_fset(DK_PART, DKP_DRIVE, 1);
        ot_hit(0, 80, &c0, &r0);
        dk_fset(DK_PART, DKP_DRIVE, 7);
        ot_hit(0, 80, &c1, &r1);
        {
            int32_t mn, mx;
            dk_range(DK_PART, DKP_DRIVE, &mn, &mx);
            ok = dk_fget(DK_PART, DKP_DRIVE) == 7 && mx == 7 && (dk_lane[DV_KICK].mode & DX_DRIVE);
        }
        dk_pack(pk);
        dk_fset(DK_PART, DKP_DRIVE, 2);
        ok = ok && dk_unpack(pk, (uint32_t)dk_src) && dk_fget(DK_PART, DKP_DRIVE) == 7;
        dk_fset(DK_PART, DKP_DRIVE, 0);
        ok = ok && !(dk_lane[DV_KICK].mode & DX_DRIVE);
        snprintf(why, sizeof why, "RMS %.4f at DRIVE 1, %.4f at 7", r0, r1);
        result("over the top 2: DRIVE 0..7 a lane (kept in the kit, 0 off), 7 drives harder", ok && r1 > r0 * 1.15f, why);
        dk_fset(DK_PART, DKP_DRIVE, drv0);
        /* DIST past 100 %: the drum track's kick through it, bounded */
        trk[3].p[P_DIST] = 127;
        ot_hit(0, 80, &c0, &r0);
        a0 = ot_asym;
        trk[3].p[P_DIST] = 190;
        ot_hit(0, 80, &c1, &r1);
        a1 = ot_asym;
        snprintf(why, sizeof why, "peak imbalance x%.2f at 100 %%, x%.2f at 150 %%; RMS %.4f", a0, a1, r1);
        result("over the top 2: DIST past 100 % goes lopsided (the starved clip), stays bounded",
               a1 > a0 * 1.5f && r1 == r1 && r1 < 1.0f, why);
        trk[3].p[P_DIST] = dst0;
        /* CRSH past 100 %: fewer distinct levels in the output (4 bits at 150 %) */
        {
            float lv0 = 0, lv1 = 0;
            int16_t lvl0 = trk[3].p[P_LEVEL];
            static const int16_t K[3] = {100, 90, 80};   /* (2026-11-21: the kick at its level, then a little under the
                                                    * master's limiter, whose moving gain after the crusher makes levels
                                                    * of its own; the first where the crushed kick is still heard counts) */
            uint32_t q;
            for (q = 0; q < 3u; q++) {
                trk[3].p[P_LEVEL] = (int16_t)(lvl0 * K[q] / 100);
                song.g[G_CRSH] = 127;
                lv0 = ot_levels(0);
                song.g[G_CRSH] = 190;
                lv1 = ot_levels(0);
                if (lv1 > 8.f && lv1 < lv0 * 0.6f)
                    break;
            }
            trk[3].p[P_LEVEL] = lvl0;
            snprintf(why, sizeof why, "distinct levels in 80 ms: %.0f at 100 %%, %.0f at 150 %% (the kick at %d %%)", lv0, lv1,
                     q < 3u ? K[q] : K[2]);
            result("over the top 2: CRSH past 100 % crushes further (fewer levels, still heard)",
                   lv1 > 8.f && lv1 < lv0 * 0.6f, why);
        }
        song.g[G_CRSH] = cr0;
        /* TUBE / STRING: a hit into the loop, then no input: 127 dies (4 s ring), 160 sustains, bounded */
        for (uint32_t ty = 3u; ty <= 4u; ty++) {
            song.g[G_RTYPE] = (int16_t)ty;
            for (uint32_t i = 0; i < 2u; i++) {
                song.g[G_RSIZE] = i ? 160 : 127;
                trk[3].p[P_REV] = 0;
                rev_clear();
                fx.sp_lp = 0;
                run_ms(300);
                trk[3].p[P_REV] = 127;
                web_smk_pad(1, 110);
                run_ms(100);
                web_smk_pad(1, 0);
                trk[3].p[P_REV] = 0;
                run_ms(7000);
                *(i ? &a1 : &a0) = level_ms(500);
            }
            snprintf(why, sizeof why, "%s after 7 s: %.4f at SIZE 127, %.4f at 160", ty == 3u ? "TUBE" : "STRING", a0, a1);
            result(ty == 3u ? "over the top 2: TUBE past 100 % self-oscillates, bounded"
                            : "over the top 2: STRING past 100 % self-oscillates, bounded",
                   a0 < 0.01f && a1 > 0.03f && a1 == a1 && a1 <= 1.0f, why);
        }
        song.g[G_RSIZE] = rs0;
        rev_clear();
        fx.sp_lp = 0;
        song.g[G_RTYPE] = rt0;
        trk[3].p[P_REV] = rv0;
        trk[3].p[P_DLY] = dly0;
    }
    {   /* over the top 3: TAPE past 100 % (a faster wow, a warble, dropouts) */
        char v[8], why[112];
        const char *u;
        int16_t tape0 = song.g[G_TAPE], rt0 = song.g[G_RTYPE], rs0 = song.g[G_RSIZE];
        int16_t rv0 = trk[3].p[P_REV], dly0 = trk[3].p[P_DLY];
        if (song.playing)
            tap(16);
        trk[3].p[P_DLY] = trk[3].p[P_REV] = 0;
        run_ms(1500);
        param_format(&GP[G_TAPE], GP[G_TAPE].max, v, &u);
        result("over the top 3: TAPE to 150 %", str_eq(v, "150"), 0);
        /* TAPE: TUBE self-oscillating (a steady tone) through it, 2 s at 127 and at 190: the spread of the tone's
         * periods (the wow and flutter as pitch), and its 20 ms level's lowest over its median (a dropout) */
        song.g[G_RTYPE] = 3;
        song.g[G_RSIZE] = 160;
        song.g[G_RTUNE] = 64;
        trk[3].p[P_REV] = 127;
        web_smk_pad(1, 110);
        run_ms(100);
        web_smk_pad(1, 0);
        trk[3].p[P_REV] = 0;
        run_ms(4000);                              /* (the drone settled) */
        {   /* the pitch: each rising zero crossing interpolated, the frequency of every 50 ms; its spread over the
             * mean. TAPE 0 (the measurement's own), 127, 190 */
            float jit[3], dip[3], top = 0;
            for (uint32_t i = 0; i < 3u; i++) {
                static float win[200], fr[100];
                uint32_t k, j, m, nw = 0, nf = 0, nc = 0;
                float last = 0, e = 0, lo = 1e9f, med = 0, t0 = 0, t1 = 0, fm = 0, fv = 0;
                song.g[G_TAPE] = i == 0u ? 0 : i == 1u ? 127 : 190;
                run_ms(500);
                for (k = 0; k < 88200u; k += m) {
                    m = 88200u - k < 128u ? 88200u - k : 128u;
                    web_render(m);
                    for (j = 0; j < m; j++) {
                        float x = out_l[j];
                        uint32_t at = k + j;
                        top = (x < 0 ? -x : x) > top ? (x < 0 ? -x : x) : top;
                        e += x * x;
                        if (at % 882u == 881u) {
                            if (nw < 200u)
                                win[nw++] = sqrtf(e / 882.f);
                            e = 0;
                        }
                        if (last < 0 && x >= 0) {
                            float t = (float)at - x / (x - last);
                            if (!nc)
                                t0 = t;
                            t1 = t;
                            nc++;
                        }
                        if (at % 2205u == 2204u) {     /* 50 ms */
                            if (nc > 2u && nf < 100u)
                                fr[nf++] = (float)(nc - 1u) / (t1 - t0);
                            nc = 0;
                        }
                        last = x;
                    }
                }
                for (k = 0; k < nw; k++) {
                    lo = win[k] < lo ? win[k] : lo;
                    med += win[k];
                }
                med /= nw ? (float)nw : 1.f;
                for (k = 0; k < nf; k++)
                    fm += fr[k];
                fm /= nf ? (float)nf : 1.f;
                for (k = 0; k < nf; k++)
                    fv += (fr[k] - fm) * (fr[k] - fm);
                jit[i] = nf && fm > 0 ? sqrtf(fv / (float)nf) / fm : 0;
                dip[i] = med > 0 ? lo / med : 1;
            }
            snprintf(why, sizeof why, "pitch spread %.4f / %.4f / %.4f, lowest 20 ms %.2f / %.2f (TAPE 0 / 127 / 190)",
                     jit[0], jit[1], jit[2], dip[1], dip[2]);
            result("over the top 3: TAPE past 100 % warbles harder and drops out, bounded",
                   jit[2] > jit[1] * 1.5f && jit[1] > jit[0] && dip[2] < dip[1] * 0.8f && top == top && top <= 1.0f, why);
        }
        song.g[G_TAPE] = tape0;
        song.g[G_RSIZE] = rs0;
        rev_clear();
        fx.sp_lp = 0;
        song.g[G_RTYPE] = rt0;
        trk[3].p[P_REV] = rv0;
        trk[3].p[P_DLY] = dly0;
    }
    {   /* recording: REC on T1, the pads still record into the drum track */
        static step_t keep4[NSTEP], keep0[NSTEP];
        uint32_t i, lanes = 0, low = 0, other = 0, ok;
        char why[96];
        memcpy(keep4, trk[3].step, sizeof keep4);
        memcpy(keep0, trk[0].step, sizeof keep0);
        if (song.playing)
            tap(16);
        song.rec = 0;
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        for (i = 0; i < NSTEP; i++) {
            trk[3].step[i].time = ST_REST;
            trk[3].step[i].n = trk[3].step[i].hit = trk[3].step[i].acc = 0;
        }
        tap(17);                                   /* SEQ REC on T1: arms it, the transport starts */
        run_ms(300);
        web_smk_pad(0, 110);                       /* KICK (top row) */
        run_ms(80);
        web_smk_pad(0, 0);
        run_ms(250);
        web_smk_pad(9, 110);                       /* SNARE leaning to B (bottom row) */
        run_ms(80);
        web_smk_pad(9, 0);
        run_ms(200);
        ok = song.rec == (1u << NTRK) - 1u;         /* (REC is one switch: every track armed) */
        for (i = 0; i < NSTEP; i++) {
            lanes |= trk[3].step[i].hit;
            for (uint32_t k = 0; k < trk[3].step[i].n; k++)
                low |= trk[3].step[i].note[k] == DRUM_LANE_NOTE[1] - 12u;
        }
        snprintf(why, sizeof why, "T4's hits 0x%02x, the low snare %s", lanes, low ? "there" : "missing");
        result("recording: REC (one switch, every track armed) on T1: the pads record into the drum track",
               ok && (lanes & 1u) && low, why);
        tap(17);                                   /* disarm: all of them */
        ok = song.rec == 0u;
        if (song.playing)
            tap(16);
        run_ms(100);
        /* the drums selected (T4), REC: the keys still play the last melodic track and record into it */
        while (song.sel != 3u)
            tap(SMK_BTN_KNOB_BANK);
        {
            uint32_t kt = esper_play_t, got = 0;
            static step_t keepk[NSTEP];
            memcpy(keepk, trk[kt].step, sizeof keepk);
            for (i = 0; i < NSTEP; i++) {
                trk[kt].step[i].time = ST_REST;
                trk[kt].step[i].n = 0;
            }
            tap(17);
            run_ms(300);
            web_smk_key(SMK_KEY_F3 + 7u, 110);
            run_ms(120);
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(200);
            for (i = 0; i < NSTEP; i++)
                got |= trk[kt].step[i].time == ST_NOTE && trk[kt].step[i].n;
            ui.force = 1;
            run_ms(100);
            shot("21_keys_tag");
            snprintf(why, sizeof why, "keys' track T%u, %s", kt + 1u, got ? "recorded" : "nothing recorded");
            result("recording: the drums selected, the keys record into their own track (shown as KEYS Tn on HOME)",
                   ok && kt != 3u && got, why);
            tap(17);
            if (song.playing)
                tap(16);
            song.rec = 0;
            run_ms(100);
            memcpy(trk[kt].step, keepk, sizeof keepk);
        }
        memcpy(trk[3].step, keep4, sizeof keep4);
        memcpy(trk[0].step, keep0, sizeof keep0);
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
    }
    {   /* STACK: every hit strikes A and B as two voices; A/B (P_E5) their balance */
        static float ya[4410], yb[4410], ym[4410];
        float sab = 0, sm = 0, smm = 0, d = 0, e = 0, corr, sa = 0, sb = 0, saa = 0, sbb = 0, ca, cb;
        int16_t ab0 = trk[3].p[P_E5], rv0 = trk[3].p[P_REV], dl0 = trk[3].p[P_DLY];
        char v[8], why[112];
        const char *u;
        uint32_t i;
        clock_t t0;
        double c1, c2;
        int16_t rl0 = song.g[G_RLVL], dm0 = song.g[G_DMIX];
        if (song.playing)
            tap(16);
        trk[3].p[P_REV] = trk[3].p[P_DLY] = 0;
        song.g[G_RLVL] = song.g[G_DMIX] = 0;       /* (2026-11-21: the kits' parts send on their own: the returns off,
                                                    * so no tail of a hit before is in a take) */
        if (dk_src < 0)
            dk_take(drum_kit_ix(trk[3].p));
        /* (the kick made one whose B is A's tone a few steps up, B's sources A's, both full: a hit the same each time,
         * so the takes compare sample by sample; the kits' own kicks have a noise click on B, new every hit) */
        memcpy(dk_lane[DV_KICK].b, dk_lane[DV_KICK].a, sizeof dk_lane[DV_KICK].b);
        dk_lane[DV_KICK].b[DXP_PITCH] = (uint8_t)(dk_lane[DV_KICK].a[DXP_PITCH] + 5u);
        dk_modeb[DV_KICK] = (uint8_t)(dk_lane[DV_KICK].mode & DK_SRC_BITS);
        dk_saw[DV_KICK] = 0, dk_bal[DV_KICK] = 64;
        param_format(param_desc_of(ENGI_DRUM, P_E5), 127, v, &u);
        result("STACK: the knob is A/B, 0..127", str_eq(param_desc_of(ENGI_DRUM, P_E5)->label, "A/B") &&
               param_desc_of(ENGI_DRUM, P_E5)->min == 0 && str_eq(v, "100"), 0);
        trk[3].p[P_E5] = 0;
        ot_take(0, ya, 4410);                      /* the kick: A alone, B alone, both */
        trk[3].p[P_E5] = 127;
        ot_take(0, yb, 4410);
        trk[3].p[P_E5] = 64;
        ot_take(0, ym, 4410);
        {   /* (the three takes lined up at their onsets: a pad is read between blocks, so where the hit lands in a
             * take moves with the time the bench has run; compared from there, sample by sample) */
            uint32_t oa = 0, ob = 0, om = 0, nn;
            while (oa < 2000u && fabsf(ya[oa]) < 0.002f) oa++;
            while (ob < 2000u && fabsf(yb[ob]) < 0.002f) ob++;
            while (om < 2000u && fabsf(ym[om]) < 0.002f) om++;
            nn = 4410u - (oa > ob ? (oa > om ? oa : om) : (ob > om ? ob : om));
            for (i = 0; i < nn; i++) {             /* both = (A + B) x 2/3: their correlation */
                float xa = ya[oa + i], xb = yb[ob + i], xm = ym[om + i], x = (xa + xb) * (2.f / 3.f);
                sab += x * x;
                sm += xm * x;
                smm += xm * xm;
                d += (xa - xb) * (xa - xb);
                e += xa * xa;
                sa += xm * xa;
                sb += xm * xb;
                saa += xa * xa;
                sbb += xb * xb;
            }
        }
        corr = sm / (sqrtf(sab * smm) + 1e-12f);
        ca = sa / (sqrtf(saa * smm) + 1e-12f);    /* (against A alone, B alone: the noise differs each hit, so the */
        cb = sb / (sqrtf(sbb * smm) + 1e-12f);    /* sum's correlation is below 1; it must beat either layer's) */
        snprintf(why, sizeof why, "A vs B apart %.2f; 64 vs A+B %.3f (vs A %.3f, vs B %.3f), level %.2f",
                 sqrtf(d / (e + 1e-12f)), corr, ca, cb, sqrtf(smm / (sab + 1e-12f)));
        result("STACK: A/B 0 and 127 are A and B; at 64 both sound together, summed",
               d > e * 0.05f && corr > 0.85f && corr > ca + 0.03f && corr > cb + 0.03f && smm > sab * 0.8f &&
               smm < sab * 1.25f, why);
        /* the cost: all 8 lanes struck, 1 s rendered, A alone vs both */
        c1 = c2 = 1e30;                           /* (the best of three each: the PC's own load can't fail it) */
        for (i = 0; i < 6u; i++) {
            uint32_t l;
            double c;
            trk[3].p[P_E5] = i & 1u ? 64 : 0;
            run_ms(1500);
            t0 = clock();
            for (l = 0; l < 8u; l++)
                web_smk_pad(l, 100);
            run_ms(40);
            for (l = 0; l < 8u; l++)
                web_smk_pad(l, 0);
            run_ms(960);
            c = (double)(clock() - t0);
            if (i & 1u)
                c2 = c < c2 ? c : c2;
            else
                c1 = c < c1 ? c : c1;
        }
        snprintf(why, sizeof why, "1 s with 8 lanes ringing: both layers x%.2f the time of one (the whole emulator)",
                 c2 / (c1 > 0 ? c1 : 1));
        result("STACK: the cost of both layers stays under twice one", c2 < c1 * 2.0, why);
        {   /* the pads: A/B 0 (A alone), the top pad plays A as it is, the bottom one leans to B (here: both) */
            static float yt[4410], yd[4410];
            float sbt = 0, sbd = 0, stt = 0, sdd = 0, sbb = 0, ct, cd, pt = 0, pd = 0;
            trk[3].p[P_E5] = 127;
            ot_take(0, yb, 4410);                  /* B alone, for the comparison */
            trk[3].p[P_E5] = 0;
            ot_take(0, yt, 4410);
            ot_take(8, yd, 4410);
            for (i = 0; i < 4410u; i++) {
                sbt += yb[i] * yt[i];
                sbd += yb[i] * yd[i];
                stt += yt[i] * yt[i];
                sdd += yd[i] * yd[i];
                sbb += yb[i] * yb[i];
            }
            for (i = 0; i < 2205u; i++) {          /* the bottom pad: the pitch the same (its first 50 ms' period) */
                pt += yt[i] > 0 && yt[i + 1] <= 0;
                pd += yd[i] > 0 && yd[i + 1] <= 0;
            }
            /* (2026-11-21: the best match over a period of shifts, not sample by sample: the two takes' oscillators start
             * where the run left them, so a plain correlation measured their phase, and the result moved with any test
             * before it taking a few ms more or less) */
            {
                int32_t lag;
                (void)sbt, (void)sbd;
                ct = cd = -1.0f;
                for (lag = -220; lag <= 220; lag++) {
                    float at = 0, ad = 0;
                    for (i = 220u; i < 4190u; i++) {
                        at += yb[i] * yt[(int32_t)i + lag];
                        ad += yb[i] * yd[(int32_t)i + lag];
                    }
                    at /= sqrtf(sbb * stt) + 1e-12f, ad /= sqrtf(sbb * sdd) + 1e-12f;
                    ct = at > ct ? at : ct, cd = ad > cd ? ad : cd;
                }
            }
            snprintf(why, sizeof why, "like B: top %.3f, bottom %.3f; crossings in 50 ms top %.0f, bottom %.0f", ct, cd, pt, pd);
            result("pads: the bottom row leans to B (at its own pitch, not an octave down)",
                   cd > ct + 0.1f && pd > pt * 0.7f, why);
        }
        trk[3].p[P_E5] = ab0;
        trk[3].p[P_REV] = rv0;
        trk[3].p[P_DLY] = dl0;
        song.g[G_RLVL] = rl0, song.g[G_DMIX] = dm0;
        dk_take((uint32_t)dk_src);                 /* (the kick the kit's again) */
    }
    {   /* kit v2: B's own sources, SAW, a lane's A/B and BIT; packed and back; a kit v1 still reads */
        static float y0[4410], y1[4410];
        uint8_t pk[128], v1[128];
        dx_lane_t was[DV_NLANE];
        uint8_t wmb[DV_NLANE], wsw[DV_NLANE], wbal[DV_NLANE], wbit[DV_NLANE];
        int16_t ab0 = trk[3].p[P_E5], rv0 = trk[3].p[P_REV], dl0 = trk[3].p[P_DLY];
        int16_t rl0 = song.g[G_RLVL], dm0 = song.g[G_DMIX];
        uint32_t i, l, o, ok = 1, kit;
        float d, e;
        char why[112];
        if (song.playing)
            tap(16);
        trk[3].p[P_REV] = trk[3].p[P_DLY] = 0;
        song.g[G_RLVL] = song.g[G_DMIX] = 0;       /* (the parts' own sends: the returns off, no tail in a take) */
        trk[3].p[P_E5] = 64;
        apply_preset_to(&trk[3], 0);
        run_ms(100);
        kit = (uint32_t)dk_src;
        /* round trip, every field set off its default */
        for (l = 0; l < DV_NLANE; l++) {
            dk_modeb[l] = (uint8_t)(((l + 1u) & 3u) | (l % 3u) << 2 | ((l >> 1) & 3u) << 5);
            dk_saw[l] = (uint8_t)(l & 3u);
            dk_bal[l] = (uint8_t)(l * 17u);
            dk_bit[l] = (uint8_t)(l & 7u);
        }
        memcpy(was, dk_lane, sizeof was);
        memcpy(wmb, dk_modeb, sizeof wmb), memcpy(wsw, dk_saw, sizeof wsw);
        memcpy(wbal, dk_bal, sizeof wbal), memcpy(wbit, dk_bit, sizeof wbit);
        dk_pack(pk);
        for (i = 0; i < 128u; i++)
            ok = ok && pk[i] <= 127u;
        dk_take(kit);
        ok = ok && dk_unpack(pk, kit) && pk[2] == 2u && !memcmp(was, dk_lane, sizeof was) &&
             !memcmp(wmb, dk_modeb, sizeof wmb) && !memcmp(wsw, dk_saw, sizeof wsw) &&
             !memcmp(wbal, dk_bal, sizeof wbal) && !memcmp(wbit, dk_bit, sizeof wbit) && DK_PACKED <= 128u;
        result("kit v2: B's sources, SAW, A/B and BIT a lane, packed 7-bit and back the same", ok, 0);
        /* a kit v1 (as saved before), written by hand: it reads, B's sources as A's, A/B 64, no BIT */
        dk_take(kit);
        memset(v1, 0, sizeof v1);
        v1[0] = 'D', v1[1] = 'X', v1[2] = 1, v1[3] = (uint8_t)kit;
        for (l = 0, o = 4; l < DV_NLANE; l++) {
            v1[o++] = dk_lane[l].mode & 0x7Fu;
            v1[o++] = dk_drv[l] & 7u;
            for (i = 0; i < DXP_N; i++) v1[o++] = dk_lane[l].a[i];
            for (i = 0; i < DXP_N; i++) v1[o++] = dk_lane[l].b[i];
        }
        for (l = 0; l < DV_NLANE; l++, o += 2u)
            v1[o] = dk_lay[l] & 15u, v1[o + 1u] = dk_lay[l] >> 4;
        memcpy(was, dk_lane, sizeof was);
        for (l = 0; l < DV_NLANE; l++)
            dk_bal[l] = 3, dk_bit[l] = 5, dk_saw[l] = 3;
        ok = dk_unpack(v1, kit) && !memcmp(was, dk_lane, sizeof was);
        for (l = 0; l < DV_NLANE; l++)
            ok = ok && dk_bal[l] == 64u && !dk_bit[l] && !dk_saw[l] && dk_modeb[l] == (dk_lane[l].mode & DK_SRC_BITS);
        result("kit v2: a kit saved before (v1) reads as it sounded (B's sources as A's, A/B 64, no BIT)", ok, 0);
        /* B's own sources: the kick at B alone (dk_bal 127), B as A vs B a SAW */
        dk_take(kit);
        dk_bal[DV_KICK] = 127;
        ot_take(0, y0, 4410);
        dk_saw[DV_KICK] = 2;
        ot_take(0, y1, 4410);
        for (i = 0, d = e = 0; i < 4410u; i++)
            d += (y1[i] - y0[i]) * (y1[i] - y0[i]), e += y0[i] * y0[i];
        snprintf(why, sizeof why, "B a SAW vs B as A: apart %.2f", sqrtf(d / (e + 1e-12f)));
        result("kit v2: B's own source (a SAW) changes B alone", d > e * 0.05f, why);
        /* A unchanged by B's sources: the kick at A alone, B's SAW on or off */
        dk_bal[DV_KICK] = 0;
        dk_saw[DV_KICK] = 0;
        ot_take(0, y0, 4410);
        dk_saw[DV_KICK] = 2;
        dk_modeb[DV_KICK] = DXW_BELL;
        ot_take(0, y1, 4410);
        {   /* (2026-11-21: at the best of a few samples' shift: a hit lands a few samples sooner or later in a take, and
             * two takes of the very same hit compared sample by sample were 0.2 apart) */
            int32_t lag;
            float best = 1e30f;
            for (i = 64u, e = 0; i < 4346u; i++)
                e += y0[i] * y0[i];
            for (lag = -48; lag <= 48; lag++) {
                for (i = 64u, d = 0; i < 4346u; i++)
                    d += (y1[(int32_t)i + lag] - y0[i]) * (y1[(int32_t)i + lag] - y0[i]);
                best = d < best ? d : best;
            }
            d = best;
        }
        snprintf(why, sizeof why, "A alone, B's sources changed: apart %.3f (aligned)", sqrtf(d / (e + 1e-12f)));
        result("kit v2: A alone is untouched by B's sources", d < e * 0.05f, why);
        /* BIT 7: fewer levels */
        dk_take(kit);
        {
            float l0, l1;
            dk_bit[DV_SNARE] = 0;
            l0 = ot_levels(1);
            dk_bit[DV_SNARE] = 7;
            l1 = ot_levels(1);
            snprintf(why, sizeof why, "the snare's distinct levels in 80 ms: %.0f, BIT 7 %.0f", l0, l1);
            result("kit v2: BIT crushes a lane", l1 < l0 * 0.6f, why);
        }
        /* a lane's A/B: the kick at 0 vs 127 apart; the snare not moved by the kick's */
        dk_take(kit);
        dk_bal[DV_KICK] = 0;
        ot_take(1, y0, 4410);
        dk_bal[DV_KICK] = 127;
        ot_take(1, y1, 4410);
        for (i = 0, d = e = 0; i < 4410u; i++)     /* (the snare is mostly noise, new each hit: its level) */
            d += y1[i] * y1[i], e += y0[i] * y0[i];
        ok = d > e * 0.8f && d < e * 1.25f;
        ot_take(0, y0, 4410);
        dk_bal[DV_KICK] = 0;
        ot_take(0, y1, 4410);
        for (i = 0, d = e = 0; i < 4410u; i++)
            d += (y1[i] - y0[i]) * (y1[i] - y0[i]), e += y0[i] * y0[i];
        snprintf(why, sizeof why, "the kick at its A/B 0 vs 127 apart %.2f", sqrtf(d / (e + 1e-12f)));
        result("kit v2: each lane its own A/B (the kick's leaves the snare)", ok && d > e * 0.3f, why);
        dk_take(kit);
        trk[3].p[P_E5] = ab0;
        trk[3].p[P_REV] = rv0;
        trk[3].p[P_DLY] = dl0;
        song.g[G_RLVL] = rl0, song.g[G_DMIX] = dm0;
    }
    {   /* the lanes' PAN, REV, DLY (kept in T4's FM4 parameters) */
        track_t *t = &trk[3];
        int16_t keep[P_COUNT];
        uint32_t k, l, ok = 1, i, m, j;
        float el = 0, er = 0, e0, e1;
        char why[112];
        memcpy(keep, t->p, sizeof keep);
        if (song.playing)
            tap(16);
        for (k = 0; k < DK_MIX_NP; k++)
            ok = ok && TP[DK_MIX_P0 + k].def == (int16_t)DK_MIX_DEF(k) && TP[DK_MIX_P0 + k].max == 127;
        result("lane mix: the FM4 parameters' defaults and ranges as eng_drumx.c takes them", ok, 0);
        apply_preset_to(t, 1);                     /* FURNACE: the parts' own pans and sends (its snare REVERB 20) */
        run_ms(100);
        dk_mix_seen[0] = -1;
        dk_mix_sync(t, drum_kit_ix(t->p));
        for (l = 0, ok = 1; l < DV_NLANE; l++)
            ok = ok && dk_pan[l] == DX_KITS[1].pan[l] && dk_rev[l] == dk_snd_of(1, l, 3) && dk_dly[l] == dk_snd_of(1, l, 2);
        result("lane mix: a preset's track is the kit's own image (its pans, its sends)",
               ok && dk_rev[DV_SNARE] == DX_KITS[1].rev[DV_SNARE] && dk_rev[DV_SNARE] != 0u, 0);
        for (l = 0; l < DV_NLANE; l++) {
            dk_mix_put(t, 1, l, 0, (int32_t)l * 4 - 16);
            dk_mix_put(t, 1, l, 1, (int32_t)l * 9);
            dk_mix_put(t, 1, l, 2, 63 - (int32_t)l * 7);
        }
        for (k = 0, ok = 1; k < DK_MIX_NP; k++)
            ok = ok && t->p[DK_MIX_P0 + k] >= 0 && t->p[DK_MIX_P0 + k] <= 127;
        dk_mix_seen[0] = -1;
        memset(dk_pan, 0, sizeof dk_pan);
        dk_mix_sync(t, 1);
        for (l = 0; l < DV_NLANE; l++)
            ok = ok && dk_pan[l] == (int32_t)l * 4 - 16 && dk_rev[l] == l * 9u && dk_dly[l] == 63u - l * 7u;
        result("lane mix: PAN, REV, DLY a lane, into the 20 parameters (each 0..127) and back", ok, 0);
        /* the kick hard left, no sends: its energy left vs right */
        apply_preset_to(t, 0);
        t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
        run_ms(100);
        dk_mix_put(t, 0, DV_KICK, 0, -16);
        run_ms(600);
        web_smk_pad(0, 110);
        for (k = 0; k < 4410u; k += m) {
            m = 4410u - k < 128u ? 4410u - k : 128u;
            web_render(m);
            for (j = 0; j < m; j++)
                el += out_l[j] * out_l[j], er += out_r[j] * out_r[j];
        }
        web_smk_pad(0, 0);
        snprintf(why, sizeof why, "the kick at PAN -64: left %.3f, right %.3f", sqrtf(el), sqrtf(er));
        result("lane mix: a lane's PAN places it (hard left: the right side silent)", el > 0.01f && er < el * 0.02f, why);
        dk_mix_put(t, 0, DV_KICK, 0, 0);
        /* the snare's own REV, the track's REV 0: the reverb's tail after it (a long ROOM) */
        {
            int16_t rt0 = song.g[G_RTYPE], rs0 = song.g[G_RSIZE];
            song.g[G_RTYPE] = 2;
            song.g[G_RSIZE] = 127;
            for (i = 0; i < 2u; i++) {
                dk_mix_put(t, 0, DV_SNARE, 1, i ? 63 : 0);
                run_ms(3000);
                web_smk_pad(1, 110);
                run_ms(60);
                web_smk_pad(1, 0);
                run_ms(500);                       /* (the snare itself gone) */
                *(i ? &e1 : &e0) = level_ms(300);
            }
            snprintf(why, sizeof why, "the tail 0.5 s on, the track's REV 0: lane REV 0 %.4f, 63 %.4f", e0, e1);
            result("lane mix: a lane's own REV feeds the reverb (the track's send at 0)", e1 > e0 * 4.f && e1 > 0.003f, why);
            song.g[G_RTYPE] = rt0;
            song.g[G_RSIZE] = rs0;
        }
        memcpy(t->p, keep, sizeof keep);
        apply_preset_to(t, 0);
        memcpy(t->p, keep, sizeof keep);
        run_ms(200);
    }
    {   /* the FOLD insert (every track, after DIST): T1 holding a note */
        static float y0[4410], y1[4410];
        track_t *t = &trk[0];
        int16_t keep[P_COUNT];
        uint32_t i, pg, cx[4], ok;
        float d, e, top = 0;
        char why[128];
        memcpy(keep, t->p, sizeof keep);
        if (song.playing)
            tap(16);
        for (pg = 0; pg < NPAGES && !str_eq(PAGES[pg].title, "FOLD"); pg++)
            ;
        ok = pg < NPAGES && PAGES[pg].fam == FAM_FX && PAGES[pg].id[0] == P_ITYPE && PAGES[pg].id[1] == P_ED_FX &&
             esper_pair(pg) != ESPER_NONE && PAGES[esper_pair(pg)].id[3] == P_IMIX &&
             TP[P_ITYPE].def == 0 && TP[P_IMIX].def == 127 && TP[P_ITYPE].max == 190;
        result("FOLD insert: an FX ring (FOLD BIAS .. MIX), off by default (every project before plays as it did)", ok, 0);
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = t->p[P_DIST] = 0;
        t->p[P_ED_FX] = 0;
        t->p[P_IMIX] = 127;
        for (i = 0; i < 4u; i++) {                 /* FOLD 0, 64, 127, 190: sign changes in 100 ms of a held note */
            static const int16_t F[4] = {0, 64, 127, 190};
            uint32_t k, m, j, c = 0;
            float last = 0;
            t->p[P_ITYPE] = F[i];
            run_ms(400);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            run_ms(150);
            for (k = 0; k < 4410u; k += m) {
                m = 4410u - k < 128u ? 4410u - k : 128u;
                web_render(m);
                for (j = 0; j < m; j++) {
                    float x = out_l[j];
                    top = (x < 0 ? -x : x) > top ? (x < 0 ? -x : x) : top;
                    if (x > 0.002f || x < -0.002f) {
                        c += last != 0 && (x < 0) != (last < 0);
                        last = x;
                    }
                }
            }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
            cx[i] = c;
        }
        snprintf(why, sizeof why, "sign changes in 100 ms: FOLD 0 %u, 50 %% %u, 100 %% %u, 150 %% %u; peak %.2f",
                 cx[0], cx[1], cx[2], cx[3], top);
        result("FOLD insert: more folds as it turns (to 150 %), bounded", cx[2] > cx[0] * 2u && cx[3] > cx[2] &&
               top == top && top <= 1.0f, why);
        /* MIX 0: the dry sound (FOLD 190 makes no difference); BIAS moves the shape */
        {
            uint32_t k, m;
            t->p[P_ITYPE] = 0;
            run_ms(400);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            run_ms(150);
            for (k = 0; k < 4410u; k += m) { m = 4410u - k < 128u ? 4410u - k : 128u; web_render(m); memcpy(y0 + k, out_l, m * 4); }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
            t->p[P_ITYPE] = 190;
            t->p[P_IMIX] = 0;
            run_ms(400);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            run_ms(150);
            for (k = 0; k < 4410u; k += m) { m = 4410u - k < 128u ? 4410u - k : 128u; web_render(m); memcpy(y1 + k, out_l, m * 4); }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
            {                                      /* (two notes never start in phase: their sign changes and level) */
                uint32_t c0 = 0, c1 = 0;
                for (i = 1, d = e = 0; i < 4410u; i++) {
                    c0 += (y0[i] < 0) != (y0[i - 1] < 0);
                    c1 += (y1[i] < 0) != (y1[i - 1] < 0);
                    d += y1[i] * y1[i], e += y0[i] * y0[i];
                }
                ok = c1 <= c0 + c0 / 10u + 2u && c1 + c1 / 10u + 2u >= c0 && d < e * 1.2f && d > e * 0.8f;
                d = (float)c0, e = (float)c1;
            }
            t->p[P_IMIX] = 127;
            t->p[P_ITYPE] = 40;                    /* (BIAS shapes light folds: which side folds first) */
            t->p[P_ED_FX] = 0;
            run_ms(400);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            run_ms(150);
            for (k = 0; k < 4410u; k += m) { m = 4410u - k < 128u ? 4410u - k : 128u; web_render(m); memcpy(y0 + k, out_l, m * 4); }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
            t->p[P_ED_FX] = 50;
            run_ms(400);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            run_ms(150);
            for (k = 0; k < 4410u; k += m) { m = 4410u - k < 128u ? 4410u - k : 128u; web_render(m); memcpy(y1 + k, out_l, m * 4); }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
            {                                      /* BIAS, on the insert itself: a sine (5000, a track's usual
                                                    * level), FOLD 40, BIAS 0 vs 50, sample by sample */
                static int32_t s0[CTL], s1[CTL];
                float dd = 0, ee = 0;
                uint32_t blk;
                int32_t keepi = t->p[P_ITYPE], keepb = t->p[P_ED_FX];
                t->p[P_ITYPE] = 40;
                for (blk = 0; blk < 40u; blk++) {
                    for (i = 0; i < CTL; i++) {
                        s0[i] = s1[i] = (int32_t)(5000.0 * sin((double)(blk * CTL + i) * 0.031));
                    }
                    t->p[P_ED_FX] = 0;
                    fold_dc[0] = 0;
                    track_fold(t, s0, CTL);
                    t->p[P_ED_FX] = 50;
                    fold_dc[0] = 0;
                    track_fold(t, s1, CTL);
                    for (i = 0; i < CTL; i++)
                        dd += (float)(s1[i] - s0[i]) * (s1[i] - s0[i]), ee += (float)s0[i] * s0[i];
                }
                t->p[P_ITYPE] = (int16_t)keepi, t->p[P_ED_FX] = (int16_t)keepb;
                snprintf(why, sizeof why, "sign changes: dry %.0f, FOLD 150 %% MIX 0 %.0f; BIAS 50 vs 0 on a sine apart %.2f",
                         d, e, sqrtf(dd / (ee + 1e-6f)));
                result("FOLD insert: MIX 0 is the dry sound; BIAS changes the fold", ok && dd > ee * 0.05f, why);
            }
        }
        memcpy(t->p, keep, sizeof keep);
        run_ms(200);
    }
    {   /* ESPER, 2026-11-21: the effects a ring each, FOLD 2 / DELAY 2 / REVERB 2 heard, kept by a project */
        static const char *const R[4][2] = {{"FOLD", "FOLD 2"}, {"DELAY", "DELAY 2"}, {"REVERB", "REVERB 2"},
                                            {"CHORUS", "CHORUS 2"}};
        uint32_t r, pg, k, ok = 1;
        char why[160];
        for (r = 0; r < 4u; r++) {
            uint32_t p2;
            for (pg = 0; pg < NPAGES && !str_eq(PAGES[pg].title, R[r][0]); pg++)
                ;
            p2 = pg < NPAGES ? esper_pair(pg) : ESPER_NONE;
            ok = ok && pg < NPAGES && p2 != ESPER_NONE && !(p2 & ESPER_SECOND) && str_eq(PAGES[p2].title, R[r][1]);
            for (k = 0; ok && k < 4u; k++)
                ok = PAGES[pg].id[k] != 0xFF && PAGES[p2].id[k] != 0xFF;
        }
        for (pg = 0; pg < NPAGES && PAGES[pg].graph != GR_SLCR; pg++)
            ;
        ok = ok && pg < NPAGES && !page_visible(pg) && sl_mode(&trk[0]) == SL_OFF;
        result("FX rings: FOLD, DELAY, REVERB and CHORUS each a ring of 8 (a page and its partner); no SLICER", ok, 0);
        {   /* one layout (params.c): K1 the main knob, K7 the tone, K8 the output (MIX on the insert, LEVEL on a bus) */
            static const uint8_t K1[4] = {P_ITYPE, G_DTIME, G_RSIZE, G_CDEPTH}, K7[4] = {P_IB, G_DCOLOR, G_RDAMP, G_CTONE};
            static const uint8_t K8[4] = {P_IMIX, G_DMIX, G_RLVL, G_CLVL};
            ok = 1;
            for (r = 0; r < 4u; r++) {
                uint32_t p2;
                for (pg = 0; pg < NPAGES && !str_eq(PAGES[pg].title, R[r][0]); pg++)
                    ;
                p2 = esper_pair(pg);
                ok = ok && PAGES[pg].id[0] == K1[r] && PAGES[p2].id[2] == K7[r] && PAGES[p2].id[3] == K8[r];
                ok = ok && str_eq((r ? GP[K8[r]] : TP[K8[r]]).label, r ? "LEVEL" : "MIX");
            }
            result("FX rings: one layout (K1 the main knob, K7 the tone, K8 MIX on the insert / LEVEL on a bus)", ok, 0);
        }
        {   /* the FOLD ring on the insert itself (2026-11-21: SPACE, BODY, TUNE): a sine at a track's usual level,
             * FOLD 100, on T1 as it is and on T2 with one knob turned, from the same state; and the level it folds at */
            static int32_t s0[CTL], s1[CTL];
            int16_t keep[2][P_COUNT];
            float dv[5] = {0, 0, 0, 0, 0}, side[5] = {0, 0, 0, 0, 0}, ee = 0, lv[2] = {0, 0};
            int32_t lo = 999, hi = -1;
            uint32_t blk, i, v, c[2] = {0, 0};
            static const uint8_t ID[5] = {P_IC, P_IA, P_IA, P_IB, P_IC};
            static const int16_t VAL[5] = {100, -40, 40, 20, 0};   /* SPACE, BODY a tube, a string, TUNE (BODY on), mono */
            memcpy(keep[0], trk[0].p, sizeof keep[0]), memcpy(keep[1], trk[1].p, sizeof keep[1]);
            for (v = 0; v < 5u; v++) {
                track_t *t0 = &trk[0], *t1 = &trk[1];
                t0->p[P_ITYPE] = 100, t0->p[P_ED_FX] = 0, t0->p[P_IMIX] = 127, t0->p[P_IA] = v == 3u ? 40 : 0;
                t0->p[P_IB] = 64, t0->p[P_IC] = v == 4u ? 48 : 0, t0->p[P_FDEPTH] = 0;
                memcpy(t1->p, t0->p, sizeof t0->p);
                t1->p[ID[v]] = VAL[v];
                memset(fold_wg, 0, sizeof fold_wg), memset(fold_env, 0, sizeof fold_env), memset(fold_dc, 0, sizeof fold_dc);
                memset(fold_dcs, 0, sizeof fold_dcs), memset(fold_wz, 0, sizeof fold_wz);
                memset(fold_fs, 0, sizeof fold_fs), memset(fold_lz, 0, sizeof fold_lz), memset(fold_lzs, 0, sizeof fold_lzs);
                for (blk = 0; blk < 400u; blk++) {
                    for (i = 0; i < CTL; i++)
                        s0[i] = s1[i] = (int32_t)(5000.0 * sin((double)(blk * CTL + i) * 0.031));
                    track_fold(t0, s0, CTL);
                    track_fold(t1, s1, CTL);
                    for (i = 0; blk >= 360u && i < CTL; i++) {
                        dv[v] += (float)(s1[i] - s0[i]) * (s1[i] - s0[i]);
                        side[v] += fold_wide ? (float)fold_side[i] * fold_side[i] : 0;
                        if (!v) {
                            int32_t q = (int32_t)(5000.0 * sin((double)(blk * CTL + i) * 0.031));
                            ee += (float)q * q, lv[0] += (float)s0[i] * s0[i];
                            c[0] += i && (s0[i] < 0) != (s0[i - 1] < 0);
                        }
                    }
                }
            }
            for (v = 0; v < 2u; v++) {                  /* a quiet note folds as a loud one: FOLD 100 on a sine 6 x smaller */
                track_t *t0 = &trk[0];
                float l = 0;
                uint32_t cc = 0;
                int32_t a = v ? 800 : 5000, last = 0;
                t0->p[P_IC] = 0, t0->p[P_IA] = 0;
                memset(fold_env, 0, sizeof fold_env), memset(fold_dc, 0, sizeof fold_dc);
                for (blk = 0; blk < 400u; blk++) {
                    for (i = 0; i < CTL; i++)
                        s0[i] = (int32_t)(a * sin((double)(blk * CTL + i) * 0.031));
                    track_fold(t0, s0, CTL);
                    for (i = 0; blk >= 360u && i < CTL; i++) {
                        l += (float)s0[i] * s0[i];
                        cc += (s0[i] < 0) != (last < 0) && s0[i] != 0;
                        last = s0[i] ? s0[i] : last;
                    }
                }
                lv[v] = l / ((float)a * a), c[v] = cc;
            }
            trk[0].p[P_FDEPTH] = 127, trk[0].p[P_FRATE] = 110;   /* the motion: FOLD swept */
            for (blk = 0; blk < 2000u; blk++) {
                track_fold(&trk[0], s0, CTL);
                lo = fold_now[0] < lo ? fold_now[0] : lo, hi = fold_now[0] > hi ? fold_now[0] : hi;
            }
            memcpy(trk[0].p, keep[0], sizeof keep[0]), memcpy(trk[1].p, keep[1], sizeof keep[1]);
            snprintf(why, sizeof why, "apart: SPACE %.2f (side %.2f) TUBE %.2f STRING %.2f TUNE %.2f; mono side %.2f; "
                     "quiet/loud level %.2f folds %u/%u; DEPTH %d..%d",
                     sqrtf(dv[0] / ee), sqrtf(side[0] / ee), sqrtf(dv[1] / ee), sqrtf(dv[2] / ee), sqrtf(dv[3] / ee),
                     sqrtf(side[4] / ee), lv[1] / (lv[0] + 1e-9f), c[1], c[0], (int)lo, (int)hi);
            result("FOLD ring: SPACE folds each ear apart (0: mono), BODY rings a tube or a string, TUNE moves it; "
                   "a quiet note folds as a loud one; DEPTH sweeps it",
                   side[0] > ee * 0.01f && side[4] == 0.0f && dv[1] > ee * 0.01f && dv[2] > ee * 0.01f &&
                   dv[3] > ee * 0.01f && lv[1] > lv[0] * 0.7f && lv[1] < lv[0] * 1.4f && c[1] + 4u >= c[0] &&
                   c[1] <= c[0] + 4u && lo <= 72 && hi >= 128 && lo >= 60 && hi <= 140, why);
        }
        {   /* DELAY 2 and REVERB 2 on the buses: a burst into the delay or the reverb, the wet over 0.6 s, from silence,
             * each knob against its default; the defaults bit for bit as the buses were (no knob: rev_run straight) */
            static int32_t ci[CTL], di[CTL], ri[CTL], w[CTL];
            static float ref[3][830 * CTL], var[830 * CTL];
            #define NK 15u                          /* (the knobs tried, each against its bus's defaults) */
            static const uint8_t G[NK] = {G_DWOW, G_DTHIN, G_DGRIT, G_DDUCK, G_RPRE, G_RTHIN, G_RGATE, G_RLVL,
                                          G_CFDBK, G_CTYPE, G_CTYPE, G_CENV, G_CTHIN, G_CTONE, G_CLVL};
            static const int16_t V[NK] = {127, 127, 127, 127, 100, 127, 127, 0, 127, 1, 2, 127, 127, 10, 0};
            static const uint8_t BUS[NK] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2};
            float d[NK], e[3] = {0, 0, 0};
            int16_t gk[G_COUNT];
            uint32_t pass, blk, i, nb = 830u, same = 1;
            int32_t ns = 1;
            memcpy(gk, song.g, sizeof gk);
            song.g[G_DTIME] = 16, song.g[G_DFDBK] = 90, song.g[G_RTYPE] = 0, song.g[G_RSIZE] = 100;   /* (1/16) */
            song.g[G_CDEPTH] = 80, song.g[G_CRATE] = 60;
            for (pass = 0; pass < NK + 4u; pass++) {   /* 0..2: the defaults (delay, reverb, chorus); a knob each; plain */
                uint32_t kn = pass - 3u, bus = pass < 3u ? pass : pass < NK + 3u ? BUS[kn] : 1u;
                for (k = 0; k < NK; k++)
                    song.g[G[k]] = GP[G[k]].def;
                if (pass >= 3u && pass < NK + 3u)
                    song.g[G[kn]] = V[kn];
                memset(dly_buf, 0, sizeof dly_buf), memset(rv_pre, 0, sizeof rv_pre), memset(cho_buf, 0, sizeof cho_buf);
                cho_env = cho_thp = cho_lp = cho_last = 0, cho_ph2 = 0;
                rev_clear(), hall_clear();
                fx.dly_w = fx.cho_w = fx.cho_ph = 0, fx.dly_lp = 0, fx.rtype = 0;
                for (k = 0; k < 4u; k++) fx.comb_i[k] = 0;
                fx.ap_i[0] = fx.ap_i[1] = 0;
                dly_thp = dly_env = dly_off = 0, dly_wph = dly_fph = 0;
                memset(dly_ap, 0, sizeof dly_ap), dly_api[0] = dly_api[1] = 0, dly_cur = dly_wh = 0, dly_par = 0;
                rv_thp = rv_env = 0, rv_gate = 32767, rv_hold = 0, rv_pw = 0;
                ns = 1;
                for (blk = 0; blk < nb; blk++) {
                    for (i = 0; i < CTL; i++) {
                        int32_t x = blk < 60u ? (int32_t)((noise32(&ns) >> 20) & 4095u) * 4 - 8192 : 0;
                        ci[i] = bus == 2u ? x * 2 : 0, di[i] = bus == 0u ? x * 2 : 0, ri[i] = bus == 1u ? x * 2 : 0, w[i] = 0;
                    }
                    if (pass == NK + 3u) {              /* plain: the old buses' reverb */
                        for (i = 0; i < CTL; i++) w[i] = 0;
                        rev_run(0, ri, w, CTL);
                    } else
                        fx_buses(ci, di, ri, w, CTL);
                    for (i = 0; i < CTL; i++) {
                        float y = (float)w[i];
                        if (pass < 3u) ref[pass][blk * CTL + i] = y, e[pass] += y * y;
                        else var[blk * CTL + i] = y;
                        if (pass == NK + 3u) same = same && y == ref[1][blk * CTL + i];
                    }
                }
                if (pass >= 3u && pass < NK + 3u) {
                    float dd = 0;
                    for (i = 0; i < nb * CTL; i++)
                        dd += (var[i] - ref[bus][i]) * (var[i] - ref[bus][i]);
                    d[kn] = sqrtf(dd / (e[bus] + 1e-6f));
                }
            }
            memcpy(song.g, gk, sizeof gk);
            ok = same && e[0] > 0 && e[1] > 0 && e[2] > 0;
            for (k = 0; k < NK; k++)
                ok = ok && d[k] > 0.05f;
            snprintf(why, sizeof why, "apart: WOW %.2f THIN %.2f GRIT %.2f DUCK %.2f | PRE %.2f THIN %.2f GATE %.2f LEVEL0 %.2f%s",
                     d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], same ? "" : "; defaults NOT as before");
            result("DELAY 2 / REVERB 2: every knob heard; at their defaults the reverb as before", ok && d[7] > 0.95f, why);
            snprintf(why, sizeof why, "apart: FDBK %.2f FLANGE %.2f ENSMBL %.2f ENV %.2f THIN %.2f TONE %.2f LEVEL0 %.2f",
                     d[8], d[9], d[10], d[11], d[12], d[13], d[14]);
            result("CHORUS ring: every knob heard (FDBK TYPE ENV THIN TONE LEVEL)", ok && d[14] > 0.95f, why);
            #undef NK
        }
        {   /* a project keeps them: pack, unpack; and one without the mark gets FOLD 2's defaults */
            static project_t q, q2;
            static project_store_t st;
            int16_t gk[G_COUNT], pk[P_COUNT];
            memcpy(gk, song.g, sizeof gk), memcpy(pk, trk[1].p, sizeof pk);
            song.g[G_DWOW] = 11, song.g[G_DTHIN] = 22, song.g[G_DGRIT] = 33, song.g[G_DDUCK] = 44;
            song.g[G_RPRE] = 55, song.g[G_RTHIN] = 66, song.g[G_RGATE] = 77, song.g[G_RLVL] = 88;
            song.g[G_CFDBK] = 9, song.g[G_CTYPE] = 2, song.g[G_CENV] = 0, song.g[G_CTHIN] = 127, song.g[G_CTONE] = 1;
            song.g[G_CLVL] = 64;
            trk[1].p[P_FRATE] = 99, trk[1].p[P_FDEPTH] = 101, trk[1].p[P_IA] = -20, trk[1].p[P_IB] = 50, trk[1].p[P_IC] = 70;
            trk[1].p[P_E7] = 13;
            project_capture(&q);
            ok = proj_pack(&st, &q) && proj_unpack(&q2, st.raw, PROJ_STORE_SIZE);
            for (k = 0; ok && k < 14u; k++)
                ok = q2.g[G_DWOW + k] == q.g[G_DWOW + k] && q2.g[G_DWOW + k] == song.g[G_DWOW + k];
            ok = ok && !memcmp(q2.t[1].p, q.t[1].p, sizeof q.t[1].p) && q2.g[G_INFO] == 0 && q2.g[G_CLRSEQ] == 0 &&
                 q2.g[G_SAVE] == 0 && q2.g[G_NAME] == 0;
            {   /* a save from before with a button's 1 left in those words: read as nothing stored */
                static project_store_t s2;
                project_t q3;
                uint32_t sum;
                s2 = st;
                memset(s2.raw + 8u + 2u * G_LOAD, 0, 4), s2.raw[8u + 2u * G_SAVE] = 1;   /* (G_LOAD, G_SAVE: CHORUS's last four) */
                sum = proj_hash(s2.raw, PROJ_STORE_SIZE - 4u), memcpy(s2.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
                ok = ok && proj_unpack(&q3, s2.raw, PROJ_STORE_SIZE) && q3.g[G_CLVL] == GP[G_CLVL].def &&
                     q3.g[G_CTONE] == GP[G_CTONE].def && q3.g[G_CFDBK] == 9;
            }
            ok = ok && !memcmp(q2.fm6, q.fm6, sizeof q.fm6);
            st.raw[PROJ_FM6_OFF + FM6_PACKED] &= 0x7Fu;   /* track 2's mark gone (a save from before) */
            {
                uint32_t sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u);
                memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
            }
            ok = ok && proj_unpack(&q2, st.raw, PROJ_STORE_SIZE) && q2.t[1].p[P_IA] == TP[P_IA].def &&
                 q2.t[1].p[P_IB] == TP[P_IB].def && q2.t[1].p[P_IC] == TP[P_IC].def && q2.t[1].p[P_FDEPTH] == 0 &&
                 q2.t[1].p[P_E7] == 13 && q2.t[0].p[P_IA] == q.t[0].p[P_IA];
            memcpy(song.g, gk, sizeof gk), memcpy(trk[1].p, pk, sizeof pk);
            result("FX rings in a project: DELAY 2, REVERB 2, CHORUS and FOLD 2 saved and loaded; a save from before: the defaults", ok, 0);
        }
    }
    {   /* ESPER, DELAY (2026-11-21): TIME without steps, the note values exact and named, ~3 s at its longest; an
         * echo on time and wide; a project from before has its note value converted */
        static int32_t ci[CTL], di[CTL], ri[CTL], w[CTL];
        static project_t q, q2;
        static project_store_t st;
        int16_t gk[G_COUNT];
        uint32_t ok = 1, v, prev = 0, worst = 0, lng, blk, i, pk = 0, at = 0, dl;
        float side = 0, mid = 0, top = 0;
        char why[200], val[8];
        const char *unit;
        memcpy(gk, song.g, sizeof gk);
        song.g[G_BPM] = 120, song.g[G_RTYPE] = 0;
        fx.rtype = 0;
        song.g[G_DTIME] = 40, ok = ok && delay_samples() == beat_samples() / 2u;          /* 1/8 */
        song.g[G_DTIME] = 54, ok = ok && delay_samples() == beat_samples() * 3u / 4u;     /* 1/8 dotted */
        song.g[G_DTIME] = 50, ok = ok && delay_samples() + 2u >= beat_samples() * 2u / 3u && delay_samples() <= beat_samples() * 2u / 3u + 2u;   /* 8T (its third: to a sample) */
        for (v = 0; v <= 127u; v++) {                   /* smooth: no step more than ~6 % */
            uint32_t ds;
            song.g[G_DTIME] = (int16_t)v;
            ds = delay_samples();
            if (v && ds < prev)
                ok = 0;
            if (v && prev && (ds - prev) * 1000u / prev > worst)
                worst = (ds - prev) * 1000u / prev;
            prev = ds;
        }
        lng = prev;
        param_format(&GP[G_DTIME], 40, val, &unit);
        ok = ok && str_eq(val, "1/8");
        param_format(&GP[G_DTIME], 45, val, &unit);
        ok = ok && str_eq(unit, "ms");
        song.g[G_DTIME] = 64, song.g[G_DFDBK] = 0, song.g[G_DMIX] = 127, song.g[G_DWOW] = 0, song.g[G_DDUCK] = 0;
        song.g[G_DGRIT] = 0, song.g[G_DTHIN] = 0;
        dl = delay_samples();
        memset(dly_buf, 0, sizeof dly_buf), memset(dly_ap, 0, sizeof dly_ap);
        dly_api[0] = dly_api[1] = 0, dly_cur = dly_wh = 0, dly_par = 0, fx.dly_w = 0, fx.dly_lp = 0;
        for (blk = 0; blk * CTL < dl * 3u / 2u; blk++) {   /* a click into the delay alone: its echo */
            for (i = 0; i < CTL; i++)
                ci[i] = ri[i] = 0, di[i] = blk == 0u && i < 8u ? 30000 : 0, w[i] = 0;
            fx_buses(ci, di, ri, w, CTL);
            for (i = 0; i < CTL; i++) {
                float a = (float)(w[i] < 0 ? -w[i] : w[i]);
                if (a > top)
                    top = a, at = blk * CTL + i;
                mid += (float)w[i] * w[i], side += (float)dly_side[i] * dly_side[i];
            }
        }
        pk = at > dl ? at - dl : dl - at;
        if (!(ok && pk < 700u && side > mid * 0.2f && lng > 120000u && worst < 62u))
            printf("   (TIME: ok %u)\n", ok), ok = 0;
        q = (project_t){0};
        song.g[G_DTIME] = 45;
        project_capture(&q);
        {
            int r1 = proj_pack(&st, &q), r2 = r1 && proj_import_any(&q2, st.raw, PROJ_STORE_SIZE);
            if (!r1 || !r2 || q2.g[G_DTIME] != 45)
                printf("   (TIME round trip: pack %d load %d TIME %d)\n", r1, r2, (int)q2.g[G_DTIME]), ok = 0;
        }
        st.raw[PROJ_FM6_OFF + 15u] &= 0x7Fu;            /* a save from before: TIME a note value (1: 1/8) */
        st.raw[8u + 2u * G_DTIME] = 1, st.raw[9u + 2u * G_DTIME] = 0;
        {
            uint32_t sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u);
            memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
        }
        ok = ok && proj_import_any(&q2, st.raw, PROJ_STORE_SIZE) && q2.g[G_DTIME] == 40;
        memcpy(song.g, gk, sizeof gk);
        snprintf(why, sizeof why, "1/4 at 120: echo at %u (TIME %u); the right ear apart %.2f; longest %.2f s; worst step %u.%u %%; "
                 "a save from before 1/8 -> %d", at, dl, sqrtf(side / (mid + 1e-6f)), lng / 44100.0, worst / 10u, worst % 10u,
                 (int)q2.g[G_DTIME]);
        result("DELAY: TIME smooth (the note values exact, named), ~3 s; its echo on time and wide; a save from before converted",
               ok, why);
    }
    {   /* the scenes: each engine's, on HOME, a note held (shots 30_scene_*); DRUM-X on T4 with the pads */
        static const struct { uint8_t e; const char *nm; } SCN[] = {{12, "fm6"}, {14, "gurdy"}, {7, "organ"}, {5, "vox"},
                                                                   {11, "noise"}, {0, "analog"}, {2, "phase"},
                                                                   {6, "trio"}, {9, "phys"}};   /* (no SAMPLE, GRAIN) */
        uint32_t i, ok = 1, e0 = trk[0].eng_req;
        int16_t keep[P_COUNT];
        char nm[40];
        memcpy(keep, trk[0].p, sizeof keep);
        if (song.playing)
            tap(16);
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        for (i = 0; i < sizeof SCN / sizeof SCN[0]; i++) {
            select_engine(SCN[i].e);
            run_ms(300);
            web_smk_key(SMK_KEY_F3 + 7u, 110);
            run_ms(i == 0 ? 400 : 120);
            ui.force = 1;
            run_ms(90);
            ok = ok && sc.eng == SCN[i].e;
            snprintf(nm, sizeof nm, "30_scene_%s", SCN[i].nm);
            shot(nm);
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(200);
        }
        select_engine(e0);
        memcpy(trk[0].p, keep, sizeof keep);
        run_ms(100);
        while (song.sel != 3u)
            tap(SMK_BTN_KNOB_BANK);
        run_ms(200);
        web_smk_pad(1, 110);                       /* the snare, then the kick under it */
        run_ms(30);
        web_smk_pad(0, 110);
        run_ms(50);
        ui.force = 1;
        run_ms(90);
        ok = ok && sc.eng == ENGI_DRUM;
        shot("30_scene_drumx");
        web_smk_pad(1, 0), web_smk_pad(0, 0);
        run_ms(200);
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        result("scenes: each engine's scene on HOME (all that can be picked, DRUM-X)", ok, 0);
    }
    {   /* FLUTE and SAX retired (gen_samples.py --esper): their SET values play RECORDER, no data of their own */
        uint32_t i, ok = SMP_SET_ORIG[2] == 7u && SMP_SET_ORIG[3] == 7u && SMP_SETS[2].z0 == SMP_SETS[7].z0 &&
                             SMP_SETS[3].z0 == SMP_SETS[7].z0;
        int32_t pk[2] = {0, 0};
        uint32_t e0 = trk[0].eng_req;
        int16_t keep[P_COUNT];
        memcpy(keep, trk[0].p, sizeof keep);
        if (song.playing)
            tap(16);
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        select_engine(ENGI_SAMPLE);
        for (i = 0; i < 2u; i++) {                 /* an old sound on FLUTE (2), one on SAX (3) */
            trk[0].p[P_E0] = (int16_t)(2u + i);
            run_ms(300);
            web_smk_key(SMK_KEY_F3 + 7u, 110);
            pk[i] = peak_after(0, 200);
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(300);
        }
        select_engine(e0);
        memcpy(trk[0].p, keep, sizeof keep);
        run_ms(100);
        {
            char why[64];
            snprintf(why, sizeof why, "peaks: FLUTE %d, SAX %d", (int)pk[0], (int)pk[1]);
            result("samples: FLUTE and SAX retired, an old sound on them plays RECORDER", ok && pk[0] > 64 && pk[1] > 64, why);
        }
    }
    {   /* the engines: SOLMIZED in LOFI's place, SLICE not built; T3 powers on as TRIO */
        uint32_t i, e, seen = 0, ok;
        int32_t pk;
        if (song.playing)
            tap(16);
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        for (i = 0, e = trk[0].eng_req; i < 2u * NENG_SHOWN; i++)
            seen |= 1u << (e = eng_step(e, 1));
        ok = ((seen >> 3) & 1u) && ENGINES[3] == &ENG_SOLMI && ((seen >> 13) & 1u) && ENGINES[13] == &ENG_SPEAK && ((seen >> 6) & 1u) &&
             ((seen >> 5) & 1u) && !FELUCCA_SLICE && str_eq(ENGINES[5]->name, "CHOIR") && str_eq(ENGINES[13]->name, "VOICE");
        result("engines: SOLMIZED (3, LOFI's place), VOICE (13, speaking) and CHOIR (5, its vowels) offered", ok, 0);
        {   /* VOICE speaks: a key held, its words go by (a sentence's, in order), the output sounds; let go, it stops
             * at a word's end; the words are the lexicon's */
            track_t *t = &trk[0];
            spk_t *sp;
            uint32_t words = 0, k, m;
            uint16_t last = 0xFFFF;
            float top = 0;
            char why[96];
            set_engine_of(t, 13);
            apply_preset_to(t, 0);
            run_ms(200);
            sp = spk_of(t);
            web_smk_key(SMK_KEY_F3 + 7u, 100);
            for (k = 0; k < 44100u * 3u; k += m) {
                m = 64u;
                web_render(m);
                for (i = 0; i < m; i++)
                    top = fabsf(out_l[i]) > top ? fabsf(out_l[i]) : top;
                if (sp->run && sp->word != last && sp->word < LX_NW)
                    last = sp->word, words++;
            }
            web_smk_key(SMK_KEY_F3 + 7u, 0);
            run_ms(1500);
            snprintf(why, sizeof why, "%u words in 3 s, peak %.2f, stopped %u", words, top, !sp->run);
            result("VOICE speaks: words go by while a key is held (~2..5 a second), it sounds, let go it stops",
                   words >= 5u && words <= 18u && top > 0.05f && top < 1.0f && !sp->run, why);
        }
        {   /* SOLMIZED: each note its scale degree's syllable in every system; GUIDO mutates; TUNE; a chord; the ison */
            static const uint8_t SC8[8] = {60, 62, 64, 65, 67, 69, 71, 72};
            static const uint8_t WSYS[5] = {SM_FASOLA, SM_AIKIN, SM_CURWEN, SM_GRAUN, SM_BYZ};
            static const char *const WANT[5][8] = {
                {"FA", "SOL", "LA", "FA", "SOL", "LA", "MI", "FA"}, {"DO", "RE", "MI", "FA", "SOL", "LA", "TI", "DO"},
                {"DOH", "RAY", "ME", "FAH", "SOH", "LAH", "TE", "DOH"}, {"DA", "ME", "NI", "PO", "TU", "LA", "BE", "DA"},
                {"NI", "PA", "VOU", "GA", "DI", "KE", "ZO", "NI"}};
            static const uint8_t GSEQ[15] = {60, 62, 64, 65, 67, 69, 71, 72, 71, 69, 67, 65, 64, 62, 60};
            static const char *const GWANT[15] = {"UT", "RE", "MI", "FA", "SOL", "LA", "MI", "FA",
                                                  "MI", "RE", "UT", "FA", "LA", "SOL", "FA"};
            track_t *t = &trk[0];
            sm_t *sm;
            uint32_t j, k2, m2, okn = 1, okg = 1, okt, vows = 0, isy = 0;
            int32_t c, c2, c3;
            float fpk, lo[2] = {0, 0};
            char why[128] = "";
            set_engine_of(t, 3);
            apply_preset_to(t, 0);
            run_ms(200);
            sm = sm_of(t);
            t->p[P_ROOT] = 0, t->p[P_SCALE] = 1, t->p[P_E5] = SMD_MOVE, t->p[P_TEMP] = 0;
            for (j = 0; j < 5u; j++) {
                t->p[P_E4] = WSYS[j];
                for (i = 0; i < 8u; i++)
                    if (!str_eq(sm_syl(t, SC8[i])->name, WANT[j][i]))
                        okn = 0, snprintf(why, sizeof why, "%s: %u sang %s", N_SMSYS[WSYS[j]], SC8[i], sm_syl(t, SC8[i])->name);
            }
            t->p[P_E4] = SM_AIKIN, t->p[P_ROOT] = 9, t->p[P_SCALE] = 2;   /* A minor, MOVE: A is la, C do */
            okn &= str_eq(sm_syl(t, 57)->name, "LA") && str_eq(sm_syl(t, 60)->name, "DO");
            t->p[P_E5] = SMD_MVDO;                                       /* MV DO: A is do */
            okn &= str_eq(sm_syl(t, 57)->name, "DO");
            t->p[P_E5] = SMD_FIXED, t->p[P_ROOT] = 7, t->p[P_SCALE] = 1; /* FIXED: C is do in G */
            okn &= str_eq(sm_syl(t, 60)->name, "DO") && str_eq(sm_syl(t, 67)->name, "SOL");
            result("SOLMIZED: each note its degree's syllable (FASOLA AIKIN CURWEN GRAUN BYZANT; minor on la, MV DO, FIXED)",
                   okn, why);
            t->p[P_E4] = SM_GUIDO, t->p[P_ROOT] = 0;
            sm->hex = HX_NAT, sm->prev = 0;
            for (i = 0; i < 15u; i++)
                if (!str_eq(sm_syl(t, GSEQ[i])->name, GWANT[i]))
                    okg = 0, snprintf(why, sizeof why, "note %u (%u) sang %s, not %s", i, GSEQ[i], sm_syl(t, GSEQ[i])->name, GWANT[i]);
            sm->hex = HX_NAT;
            okg &= str_eq(sm_syl(t, 70)->name, "FA") && str_eq(sm_syl(t, 66)->name, "MI");   /* over la: fa; F#: mi */
            result("SOLMIZED: GUIDO mutates (C..c: ut re mi fa sol la, B mi in the hard one, c fa; down: mi re ut fa la sol fa)",
                   okg, why);
            t->p[P_E4] = SM_CURWEN, t->p[P_E5] = SMD_MOVE, t->p[P_E6] = SMT_JUST, t->p[P_ROOT] = 0;
            c = (int32_t)sm_tune(t, 64) - 65536;                         /* E: 5/4, 13.7 cents under ET */
            okt = sm_tune(t, 60) == 65536u && c < -500 && c > -540 && sm_tune(t, 67) > 65536u;
            t->p[P_TEMP] = 1;                                            /* TEMP PYTH: JUST stands in for it */
            c2 = (int32_t)sm_tune(t, 64) - 65536;
            t->p[P_E6] = SMT_EQUAL;                                      /* EQUAL: TEMP as it is */
            okt &= c2 < -790 && c2 > -830 && sm_tune(t, 64) == 65536u;
            t->p[P_TEMP] = 0, t->p[P_E6] = SMT_MORIA;
            c3 = (int32_t)sm_tune(t, 64) - 65536;                        /* vou: a third of a tone low */
            okt &= c3 < -1240 && c3 > -1280 && sm_tune(t, 62) == 65536u && sm_tune(t, 71) < 64400u;
            t->p[P_E6] = SMT_KIRN, t->p[P_ROOT] = 2;
            okt &= sm_tune(t, 62) == 65536u && sm_tune(t, 64) < 65536u;  /* (ROOT D in tune, E under it) */
            snprintf(why, sizeof why, "JUST E %d, over TEMP %d, MORIA vou %d", c, c2, c3);
            result("SOLMIZED: TUNE (JUST's third 14 cents low, MORIA's vou a third tone, ROOT in tune, in TEMP's place)", okt, why);
            apply_preset_to(t, 2);                                       /* SINGING SCHL: AIKIN, no ison */
            t->p[P_ROOT] = 0, t->p[P_SCALE] = 1;
            run_ms(200);
            trk_note_on(t, 60, 100), trk_note_on(t, 64, 100), trk_note_on(t, 67, 100);
            fpk = level_ms(600);
            for (i = 0; i < NVOICE; i++)
                if (t->v[i].active)
                    vows |= 1u << sm->v[i].vow;
            trk_note_off(t, 60), trk_note_off(t, 64), trk_note_off(t, 67);
            run_ms(1500);
            snprintf(why, sizeof why, "peak %.2f, vowels %x", fpk, vows);
            result("SOLMIZED sings: a chord sounds, each voice its own syllable (DO MI SOL: o i o)",
                   fpk > 0.05f && fpk < 1.0f && vows == ((1u << SV_O) | (1u << SV_I)), why);
            t->p[P_E4] = SM_FASOLA;                                     /* (the ison's singers: C fa, G sol) */
            for (j = 0; j < 2u; j++) {                                  /* the low band of one high note: ISON OFF, FULL */
                float y = 0;
                t->p[P_E7] = j ? SMI_FULL : SMI_OFF;
                trk_note_on(t, 72, 100);
                run_ms(300);
                if (j)
                    isy = sm->is[0].vow == SV_A && sm->is[1].vow == SV_O && sm->is[1].coda == XP_L && sm->is[0].cav > 20000;
                for (k2 = 0; k2 < 22050u; k2 += m2) {
                    m2 = 64u;
                    web_render(m2);
                    for (i = 0; i < m2; i++)
                        y += (out_l[i] - y) * 0.02f, lo[j] += y * y;
                }
                trk_note_off(t, 72);
                run_ms(1500);
            }
            snprintf(why, sizeof why, "low band %.4f off, %.4f FULL; after: %d; sings %u", lo[0], lo[1], sm->iamp, isy);
            result("SOLMIZED: ISON holds a drone under the note (the low band 3x), each drone its syllable (fa, sol), gone with the voices",
                   lo[1] > 3 * lo[0] && sm->iamp < 64 && isy, why);
            {   /* EUCLID DRONE: HITS one past STEPS writes one note tied to the end, held over the loop: struck once */
                int16_t vv0 = t->p[P_VOICE];
                t->p[P_VOICE] = V_MONO;                         /* (a LINE's DRONE: one note) */
                eu_t *e = eu_of(t);
                uint32_t non0, okd = 1, gated = 0;
                e->steps[0] = 16, e->hits[0] = 17, e->rot[0] = 0;
                eu_write(t);
                okd = t->p[P_SLEN] == 16 && t->step[0].time == ST_NOTE && t->step[0].n == 1u &&
                      t->step[15].time == ST_TIE && (t->step[15].flags & SF_SLIDE);
                for (i = 1; i < 16u; i++)
                    okd &= t->step[i].time == ST_TIE;
                non0 = esper_non[0];
                if (!song.playing)
                    tap(16);
                run_ms(4700);                                       /* (two loops and more at 120: 2 s each) */
                for (i = 0; i < NVOICE; i++)
                    gated |= t->v[i].active && t->v[i].gate;
                snprintf(why, sizeof why, "written %u, struck %u times, held %u", okd, esper_non[0] - non0, gated);
                okd &= esper_non[0] - non0 == 1u && gated;
                tap(16);
                run_ms(300);
                e->hits[0] = 0;
                eu_write(t);
                run_ms(200);
                t->p[P_VOICE] = vv0;
                result("EUCLID DRONE: HITS past STEPS holds one note over the whole pattern, the loop too (struck once)", okd, why);
            }
        }
        esper_power_on();
        run_ms(200);
        result("engines: T3 powers on as TRIO's SYNC LEAD (LOFI's PULSE LD before)", trk[2].eng_req == 6u && trk[2].preset == 2u, 0);
    }
    {   /* ESPER (2026-11-22): the idle dollhouse (esper_house.c): she lives her day, walks between the six rooms
         * (another floor: the camera follows), the view glides from the whole house in to 2x; it closes */
        uint32_t t0 = 5000000u, t, last = 0xFFu, moves = 0, seen = 0, ink = 0, i, j;
        int okv;
        sc_rng = 20261125u;                              /* (her walk, the same every run: the scenes before move it) */
        dh_open(DH_PAGE, t0);
        dh_frame(t0 + 500u);
        okv = dh.cam == 0;
        for (j = 0; j < DH_VH; j++)
            for (i = 0; i < DH_W / 2; i++)
                ink += dh_buf[j][i] != 0;
        dh_frame(t0 + 6000u);
        okv &= dh.cam > 0;
        for (t = t0 + 6000u; t < t0 + 1200000u; t += 80u) {
            dh_frame(t);
            if (dh.room != last)
                moves++, last = dh.room, seen |= 1u << dh.room;
        }
        result("DOLLHOUSE: opens on the castle top, then pans down to her floor; drawn", okv && ink > 600u, 0);
        result("DOLLHOUSE: 20 minutes: she moves about the house, every room visited", moves >= 10u && seen == (1u << DHR_N) - 1u, 0);
        dh_close();
        result("DOLLHOUSE: closes", dh.on == DH_OFF, 0);
    }
    {   /* ESPER (2026-11-22): ANALOG's LADDER (TYPE, P_FTYPE): its presets set it, the others put it back; steeper than
         * the SVF at the same CUT; bounded at full RES and DRV; its pages (FLT in EDIT 2's place, FILTER) on ANALOG only */
        track_t *t = &trk[0];
        const engine_t *en = ENGINES[0];
        uint32_t i, j, k, m2, okp, vis, ed1 = NPAGES, ed2 = NPAGES, flt = NPAGES, fil = NPAGES;
        float hf[2] = {0, 0}, pk = 0;
        char why[160];
        go_home();
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        set_engine_of(t, 0);
        for (k = 0; k < en->npresets && !str_eq(en->presets[k].name, "VELVET BASS"); k++)
            ;
        apply_preset_to(t, k);
        run_ms(100);
        okp = k < en->npresets && t->p[P_FTYPE] == 1;
        apply_preset_to(t, 0);
        run_ms(100);
        okp &= t->p[P_FTYPE] == 0;
        result("ANALOG LADDER: a ladder preset sets TYPE LADDER, another puts it back (SVF)", okp, 0);
        for (k = 0; k < 2u; k++) {                      /* a low saw through each, CUT low: the high band against all */
            float y0 = 0, d = 0, a = 0;
            apply_preset_to(t, 0);
            t->p[P_E4] = 40, t->p[P_E5] = 0, t->p[P_E6] = 0, t->p[P_E7] = 0, t->p[P_FTYPE] = (int16_t)k;
            t->p[P_ED_FLT] = 0, t->p[P_LD_FLT] = 0;
            run_ms(100);
            trk_note_on(t, 36, 100);
            run_ms(200);
            for (i = 0; i < 22050u; i += m2) {
                m2 = 64u;
                web_render(m2);
                for (j = 0; j < m2; j++)
                    d += (out_l[j] - y0) * (out_l[j] - y0), a += out_l[j] * out_l[j], y0 = out_l[j];
            }
            trk_note_off(t, 36);
            run_ms(800);
            hf[k] = d / (a + 1e-12f);
        }
        snprintf(why, sizeof why, "the high band: SVF %.5f, LADDER %.5f", hf[0], hf[1]);
        result("ANALOG LADDER: 24 dB an octave, its high band well under the SVF's at the same CUT", hf[1] < hf[0] * 0.6f && hf[1] > 0, why);
        t->p[P_E4] = 64, t->p[P_E5] = 127, t->p[P_E6] = 127, t->p[P_FTYPE] = 1;   /* full RES and DRV: it sings, held */
        trk_note_on(t, 36, 127), trk_note_on(t, 43, 127), trk_note_on(t, 48, 127);
        for (i = 0; i < 44100u; i += m2) {
            m2 = 64u;
            web_render(m2);
            for (j = 0; j < m2; j++)
                pk = fabsf(out_l[j]) > pk || out_l[j] != out_l[j] ? fabsf(out_l[j]) : pk;
        }
        trk_note_off(t, 36), trk_note_off(t, 43), trk_note_off(t, 48);
        run_ms(1500);
        snprintf(why, sizeof why, "peak %.3f", pk);
        result("ANALOG LADDER: full RES and DRV, a chord: it sounds and stays bounded", pk > 0.01f && pk < 1.0f, why);
        for (i = 0; i < NPAGES; i++) {
            if (str_eq(PAGES[i].title, "EDIT 1")) ed1 = i;
            if (str_eq(PAGES[i].title, "EDIT 2")) ed2 = i;
            if (str_eq(PAGES[i].title, "FLT")) flt = i;
            if (str_eq(PAGES[i].title, "FILTER")) fil = i;
        }
        vis = flt < NPAGES && fil < NPAGES && page_visible(flt) && page_visible(fil) && !page_visible(ed2) &&
              esper_pair(ed1) == flt && esper_skip_page(flt);
        apply_preset_to(t, 0);
        ui.home = 0, ui.page = (uint8_t)ed1;
        page_entered();
        run_ms(80);
        shot("40_analog_flt");
        ui.page = (uint8_t)fil;
        page_entered();
        run_ms(80);
        shot("41_analog_filter");
        go_home();
        set_engine_of(t, 5);                              /* CHOIR: EDIT 2 as ever, no FLT nor FILTER */
        run_ms(100);
        vis &= !page_visible(flt) && !page_visible(fil) && page_visible(ed2) && esper_pair(ed1) == ed2;
        set_engine_of(t, 0);
        run_ms(100);
        result("ANALOG LADDER: its FLT page (CUT RES DRV TYPE) EDIT 1's partner, its FILTER page; other engines as before", vis, 0);
    }
    {   /* ESPER (2026-11-22): BLADE (engine 1): it sounds on every preset, bounded; a held note with BLOOM holds on
         * (feeds back) where without it the string dies away; POWER plays three strings */
        track_t *T = &trk[0];
        uint32_t k, i, ok = 1, e0 = TSEL->eng_req;
        double lv[2][2];
        char why[96] = "";
        set_engine_of(T, ENGI_DIGITAL);
        run_ms(300);
        for (k = 0; k < ENG_BLADE.npresets && ok; k++) {
            float pk = 0;
            apply_preset_to(T, k);
            run_ms(100);
            trk_note_on(T, 52, 110);
            for (i = 0; i < 40u; i++) {
                web_render(64);
                for (uint32_t j = 0; j < 64u; j++)
                    pk = fabsf(out_l[j]) > pk ? fabsf(out_l[j]) : pk;
            }
            trk_note_off(T, 52);
            run_ms(400);
            if (!(pk > 0.01f && pk < 1.0f))
                ok = 0, snprintf(why, sizeof why, "%s: peak %.3f", ENG_BLADE.presets[k].name, pk);
        }
        result("BLADE: every preset sounds, bounded", ok, why[0] ? why : 0);
        for (k = 0; k < 2u; k++) {                 /* CLEAN NECK, its BLOOM off, then on (a fuzz sustains on its own) */
            apply_preset_to(T, 2);
            T->p[P_E3] = k ? 110 : 0;
            run_ms(100);
            trk_note_on(T, 40, 120);
            for (i = 0; i < 2u; i++) {
                double e = 0;
                uint32_t b, j;
                for (b = 0; b < (i ? 1500u : 60u); b++) {
                    web_render(64);
                    if (!i || b >= 1440u)
                        for (j = 0; j < 64u; j++)
                            e += out_l[j] * out_l[j];
                }
                lv[k][i] = 10 * log10(e / ((i ? 60u : 60u) * 64.0) + 1e-12);
            }
            trk_note_off(T, 40);
            run_ms(500);
        }
        snprintf(why, sizeof why, "no BLOOM %.1f -> %.1f dB, BLOOM %.1f -> %.1f dB", lv[0][0], lv[0][1], lv[1][0], lv[1][1]);
        result("BLADE: BLOOM holds a held note on (it feeds back); without it the string dies away",
               lv[1][1] > lv[1][0] - 6 && lv[0][1] < lv[0][0] - 10, why);
        {   /* (v5, 2026-11-24) one guitar: PWR 3 frets three strings (root, fifth, octave); 6 STR a chord on all six,
             * its bass the root (moved up a string or two where the shape is better: C x32010), the scale's triad on
             * one key */
            static const uint8_t MODE[3] = {BLS_POW3, BLS_C6, BLS_C5};
            static const uint8_t WANT[3] = {3, 6, 5};
            uint32_t ok = 1, m;
            char w2[96] = "";
            for (m = 0; m < 3u; m++) {
                const bl_t *B = bl_of(T);
                uint32_t n = 0, lo = 99, tones = 0, s;
                apply_preset_to(T, 1);
                T->p[P_E5] = MODE[m];
                T->p[P_E6] = 6;
                run_ms(100);
                trk_note_on(T, 48, 120);           /* C3 */
                run_ms(120);
                for (s = 0; s < BL_NSTR; s++)
                    if (B->s[s].on && !B->s[s].damp && B->s[s].own != BL_NONE) {
                        n++;
                        lo = B->s[s].note < lo ? B->s[s].note : lo;
                        tones |= 1u << (B->s[s].note % 12u);
                    }
                if ((m ? n + 2u < WANT[m] || n > WANT[m] : n != WANT[m]) || lo % 12u != 0u || (m && !(tones & (1u << 4))))
                    ok = 0, snprintf(w2, sizeof w2, "mode %u: %u strings, bass %u, tones %03x", MODE[m], n, lo, tones);
                trk_note_off(T, 48);
                run_ms(400);
            }
            result("BLADE: one guitar: PWR 3 three strings, 6 STR / 5 STR a chord (up to two fewer) on the root, its third in", ok, w2[0] ? w2 : 0);
        }
        {   /* (2026-11-24) CHORDS: PROG POP from one key held (the transport stopped: from the key), a bar a chord:
             * C G Am F, the bass on each root; PWR 3 moves its power chord with it; kept when a preset loads */
            static const uint8_t WANT[4] = {0, 7, 9, 5};
            uint32_t ok = 1, m, bar, kept;
            char w2[96] = "";
            for (m = 0; m < 2u; m++) {
                const bl_t *B = bl_of(T);
                apply_preset_to(T, 0);
                T->p[BL_XPROG] = 1, T->p[BL_XLEN] = 3;   /* (SPEED 1 BAR) */
                T->p[P_E5] = m ? BLS_POW3 : BLS_C6;
                run_ms(100);
                trk_note_on(T, 48, 110);
                for (bar = 0; bar < 4u; bar++) {
                    uint32_t s, lo = 99;
                    run_ms(bar ? 2000 : 300);
                    for (s = 0; s < BL_NSTR; s++)
                        if (B->s[s].own != BL_NONE && !B->s[s].damp)
                            lo = B->s[s].note < lo ? B->s[s].note : lo;
                    if (lo % 12u != WANT[bar])
                        ok = 0, snprintf(w2, sizeof w2, "%s bar %u: bass %u", m ? "PWR 3" : "6 STR", bar + 1u, lo);
                }
                trk_note_off(T, 48);
                run_ms(400);
            }
            apply_preset_to(T, 3);
            kept = T->p[BL_XPROG] == 1;
            T->p[BL_XPROG] = 0;
            result("BLADE: CHORDS: PROG walks C G Am F from one key, a bar each (6 STR, PWR 3); kept by a preset",
                   ok && kept, w2[0] ? w2 : kept ? 0 : "not kept");
        }
        {   /* (2026-11-25) let it ring: a chord on steps 1 and 9 only holds through the empty steps (seq.c seq_ring);
             * STRUM turned mid-bar plays on to the bar line */
            step_t *st = seq_steps(T), keep[16];
            uint32_t k, gaps = 0, gn = 0, bar0 = 0, bar1 = 0, mid, after, ok;
            int16_t slen = T->p[P_SLEN];
            char w2[96] = "";
            memcpy(keep, st, sizeof keep);
            apply_preset_to(T, 0), run_ms(200);
            for (k = 0; k < 16u; k++)
                st[k].n = 0, st[k].time = ST_REST, st[k].hit = 0;
            st[0].n = 1, st[0].note[0] = 50, st[0].time = ST_NOTE, st[0].vel = 100;
            st[8].n = 1, st[8].note[0] = 46, st[8].time = ST_NOTE, st[8].vel = 100;
            T->p[P_SLEN] = 16;
            seq_start();
            for (k = 0; k < 32u; k++) {
                const bl_t *B = bl_of(T);
                uint32_t s2, n = 0;
                run_ms(beat_samples() * 10u / 441u / 4u);
                for (s2 = 0; s2 < BL_NSTR; s2++)
                    n += B->sv[s2] > 6u;
                if (k % 8u >= 2u)
                    gaps += n, gn++;
            }
            run_ms(beat_samples() * 10u / 441u * 2u);   /* (mid-bar) */
            seq_bar_phase(&bar0, 0);
            T->p[P_E6] = BL_NSPR + 31;
            run_ms(20);
            mid = bl_strum(T);
            run_ms(beat_samples() * 10u / 441u * 2u + 50u);
            seq_bar_phase(&bar1, 0);
            after = bl_strum(T);
            seq_stop(), run_ms(300);
            ok = gaps * 10u / gn >= 30u && mid != BL_NSPR + 31u && after == BL_NSPR + 31u && bar1 == bar0 + 1u;
            snprintf(w2, sizeof w2, "%u.%u strings in the gaps; STRUM mid-bar %s, next bar %s", gaps / gn, gaps * 10u / gn % 10u,
                     N_BLSTRUM[mid], N_BLSTRUM[after]);
            result("BLADE: lets ring through the empty steps (seq_ring); STRUM turned mid-bar waits for the bar", ok,
                   ok ? 0 : w2);
            memcpy(st, keep, sizeof keep);
            T->p[P_SLEN] = slen;
        }
        set_engine_of(T, e0);
        run_ms(300);
    }
    {   /* ESPER (2026-11-22): VOICE: one goddess a SEED, in every text; SEED's topics (its name); PRAISE and SYCOPHANCY;
         * the Goetia's spirits gone */
        static spk_t sp;
        static int16_t pp[P_COUNT];
        static const uint8_t SEEDS[4] = {3, 20, 100, 113};
        static const uint8_t TXT[6] = {TX_STORY, TX_PRAYER, TX_INVOKE, TX_LITANY, TX_PRAISE, TX_SYCOPHANCY};
        uint16_t w[SPK_NW];
        uint32_t a, b, i, j, k, n, one = 1, ok2 = 1, gods = 0, ga = LX_CATOFS[LS_GOD], gb = LX_CATOFS[LS_GOD + 1u];
        char why[160] = "";
        for (a = 0; a < 4u; a++)
            for (b = 0; b < 6u; b++) {
                memset(&sp, 0, sizeof sp);
                pp[P_E0] = TXT[b], pp[P_E7] = SEEDS[a];
                spk_reset(&sp, pp);
                for (k = 0; k < 12u; k++) {
                    n = sp_words(&sp, w);
                    for (i = 0; i < n; i++)
                        for (j = ga; w[i] < LX_NW && j < gb; j++)
                            if (LX_CAT[j] == w[i]) {
                                gods++;
                                if (w[i] != LX_SGOD[SEEDS[a]])
                                    one = 0, snprintf(why, sizeof why, "seed %u text %u: %s, not %s", SEEDS[a], TXT[b],
                                                      LX_NAME[w[i]], LX_NAME[LX_SGOD[SEEDS[a]]]);
                            }
                }
            }
        ok2 = str_eq(LX_NAME[LX_SGOD[96]], "TIAMAT") && str_eq(LX_NAME[LX_SGOD[97]], "INANNA") &&
              str_eq(LX_SEEDN[96], "WYRM 1") && str_eq(LX_SEEDN[0], "ALL 1") && str_eq(LX_SEEDN[127], "GLORY 16");
        for (i = 0; i < LX_NW; i++)
            ok2 &= !str_eq(LX_NAME[i], "BAAL") && !str_eq(LX_NAME[i], "PAIMON") && !str_eq(LX_NAME[i], "ASMODEUS");
        memset(&sp, 0, sizeof sp);
        pp[P_E0] = TX_PRAISE, pp[P_E7] = 112;                       /* PRAISE, GLORY 1: "glory be to inanna .." */
        spk_reset(&sp, pp);
        n = sp_words(&sp, w);
        ok2 &= n > 4u && str_eq(LX_NAME[w[0]], "GLORY") && str_eq(LX_NAME[w[3]], "INANNA");
        if (one && !ok2)
            snprintf(why, sizeof why, "names / PRAISE's first sentence (%s %s)", n ? LX_NAME[w[0]] : "-", n > 3u ? LX_NAME[w[3]] : "-");
        if (one && ok2)
            snprintf(why, sizeof why, "%u goddess words, all the seed's", gods);
        result("VOICE: one goddess a SEED in every text; SEED's topics named (WYRM: Tiamat, Inanna); PRAISE; no spirits",
               one && ok2 && gods > 10u, why);
    }
    {   /* (2026-12-04) the shelved rework's families as TEXTs beside the goddess's: their own words never in the goddess
         * texts (nor TALE's); WIZARD LUST FILTH WIRES speak their own; CUTUP never a word twice running */
        static spk_t sp;
        static int16_t pp[P_COUNT];
        static const uint8_t SEEDS[4] = {3, 20, 100, 113};
        uint16_t w[SPK_NW];
        uint32_t a, x, i, k, n, leak = 0, own[LX_NTXT] = {0}, twice = 0, said = 0;
        char why[160] = "";
        for (x = 0; x < LX_NTXT; x++)
            for (a = 0; a < 4u; a++) {
                memset(&sp, 0, sizeof sp);
                pp[P_E0] = (int16_t)x, pp[P_E7] = SEEDS[a];
                spk_reset(&sp, pp);
                for (k = 0; k < 12u; k++) {
                    n = sp_words(&sp, w);
                    said += n;
                    for (i = 0; i < n; i++) {
                        uint32_t fam = w[i] < LX_NW && (LX_XONLY[w[i] >> 3] >> (w[i] & 7u) & 1u);
                        if (fam && (LX_TFLAG[x] & 24u) == 16u && !leak)
                            leak = 1, snprintf(why, sizeof why, "%s seed %u: %s", LX_TXT[x], SEEDS[a], LX_NAME[w[i]]);
                        own[x] += fam;
                        if (x == TX_CUTUP && i && w[i] < LX_NW && w[i] == w[i - 1u])
                            twice++;
                    }
                }
            }
        if (!leak)
            snprintf(why, sizeof why, "own words: WIZARD %u LUST %u FILTH %u WIRES %u; CUTUP twice %u", own[TX_WIZARD],
                     own[TX_LUST], own[TX_FILTH], own[TX_WIRES], twice);
        result("VOICE families: TALE WIZARD LUST FILTH WIRES CUTUP; their words kept out of the goddess texts and TALE",
               !leak && !twice && said > 500u && own[TX_WIZARD] > 20u && own[TX_LUST] > 20u && own[TX_FILTH] > 20u &&
               own[TX_WIRES] > 20u && LX_NTXT == 18u && str_eq(N_TEXT6[TX_CUTUP], "CUTUP"), why);
    }
    {   /* (2026-12-04) VOICE's LYRIC: lines written from the word bank (esper_lyric.c): PICK in a group (WIZARD PEOPLE),
         * END, WORD, EDIT, COPY, GRAB from an ad-lib line, RHYME; TEXT LYRIC says them in turn; kept and given back */
        static spk_t sp;
        static int16_t pp[P_COUNT];
        static uint8_t blob[LY_BLOB + 8];
        static uint16_t keep[LY_NL][LY_NW];
        uint16_t w[SPK_NW];
        uint32_t n, i, ok = 1, g, w0, w1, rh = 1, nb;
        char why[160] = "";
        memset(ly_w, 0, sizeof ly_w);
        ly_ln = ly_pos = 0, ly_fam = 1, ly_kind = 0, ly_rhy = 0;
        ly_build();
        memset(&sp, 0, sizeof sp);
        pp[P_E0] = TX_LYRIC, pp[P_E7] = 0;
        spk_reset(&sp, pp);
        n = sp_words(&sp, w);
        ok &= n == 1u && w[0] == 0xF002u;                   /* (nothing written: a pause) */
        if (!ok) snprintf(why, sizeof why, "empty: %u", n);
        ly_knob(2, 1), ly_knob(2, 1);                        /* WIZARD PEOPLE's second word */
        w0 = ly_word(0, 0);
        g = 1u * LG_NKIND + 0u;
        ok &= w0 < LX_NW && w0 == LX_GRP[LX_GRPOFS[g] + 1u];
        if (!ok && !why[0]) snprintf(why, sizeof why, "PICK %u", w0);
        ly_knob(3, 1);                                       /* END: , */
        ly_knob(1, 1), ly_pad(esper_pad_low(8u + 2u), esper_pad_lane(8u + 2u)), ly_pad(esper_pad_low(6), esper_pad_lane(6));           /* the next word: LUST DESCRIBE */
        ly_knob(2, 1);
        w1 = ly_word(0, 1);
        ok &= w1 < LX_NW && w1 == LX_GRP[LX_GRPOFS[2u * LG_NKIND + 6u]];
        if (!ok && !why[0]) snprintf(why, sizeof why, "PICK 2 %u", w1);
        if (ok && !why[0]) {
            memset(&sp, 0, sizeof sp), spk_reset(&sp, pp);
            n = sp_words(&sp, w);
            ok &= n == 4u && w[0] == w0 && w[1] == 0xF001u && w[2] == w1 && w[3] == 0xF002u;
            if (!ok) snprintf(why, sizeof why, "the line said: n %u", n);
        }
        ly_knob(0, 1), ly_knob(7, 1);                        /* COPY: line 2 = line 1 */
        ok &= ly_word(1, 0) == w0 && ly_word(1, 1) == w1;
        if (!ok && !why[0]) snprintf(why, sizeof why, "COPY");
        ly_pos = 0, ly_knob(6, 1);                           /* EDIT: a gap first */
        ok &= ly_word(1, 0) == LX_NW && ly_word(1, 1) == w0;
        if (!ok && !why[0]) snprintf(why, sizeof why, "EDIT in");
        ly_knob(6, -1);                                      /* .. out again */
        ok &= ly_word(1, 0) == w0;
        if (!ok && !why[0]) snprintf(why, sizeof why, "EDIT out");
        if (ok) {                                            /* TEXT LYRIC: line 1, line 2, line 1 again */
            memset(&sp, 0, sizeof sp), spk_reset(&sp, pp);
            sp_words(&sp, w), n = sp_words(&sp, w);
            ok &= n == 4u && w[0] == w0;
            n = sp_words(&sp, w);
            ok &= w[0] == w0 && sp.nsent == 1u;
            if (!ok) snprintf(why, sizeof why, "in turn");
        }
        memset(&sp, 0, sizeof sp);                           /* GRAB: an ad-lib line */
        pp[P_E0] = TX_WIZARD, pp[P_E7] = 3;
        spk_reset(&sp, pp);
        n = sp_words(&sp, w);
        ly_ln = 2, ly_knob(5, 1);
        for (i = 0, nb = 0; i < n; i++)
            if (w[i] < LX_NW)
                ok &= ly_word(2, nb++) == w[i];
        if (!ok && !why[0]) snprintf(why, sizeof why, "GRAB");
        ly_ln = 3, ly_fam = 5, ly_kind = 1, ly_rhy = 1, ly_build();   /* RHYME: GODDESS THINGS rhyming line 3's last */
        {
            uint32_t t = ly_target();
            for (i = 1; i < ly_ncand && ly_rhy_none < 2u; i++)
                rh &= ly_rhy_none ? LX_RHV[ly_cand[i]] == LX_RHV[t] : LX_RHY[ly_cand[i]] == LX_RHY[t];
            ly_fam = 1, ly_build();                          /* (WIZARD has POWER, HOUR: true rhymes) */
            for (i = 1; i < ly_ncand; i++)
                rh &= LX_RHY[ly_cand[i]] == LX_RHY[t];
            rh &= ly_rhy_none == 0u && ly_ncand > 2u;
            ok &= t < LX_NW && ly_ncand > 1u && rh;
            if (!ok && !why[0]) snprintf(why, sizeof why, "RHYME: %s, %u", t < LX_NW ? LX_NAME[t] : "-", ly_ncand);
        }
        memcpy(keep, ly_w, sizeof keep);                     /* kept with the project and back */
        nb = ly_blob(blob);
        memset(ly_w, 0, sizeof ly_w);
        ly_unblob(blob, (int)nb, 1);
        ok &= !memcmp(keep, ly_w, sizeof keep);
        ly_unblob(blob, (int)nb, 0);                         /* (another project's: none) */
        ok &= !ly_w[0][0];
        if (ok)
            snprintf(why, sizeof why, "%s, %s ... GRAB %u words; rhymes: %u", LX_NAME[w0], LX_NAME[w1], nb, ly_ncand - 1u);
        result("VOICE LYRIC: words picked from the bank by pad and knob, END, EDIT, COPY, GRAB, RHYME; said in turn; kept",
               ok, why);
        {   /* the page itself, as written: (SHOTS) 40_lyric */
            static const char *const L[3][8] = {{"THE", "CRIMSON", "WIZARD", "CLIMBED", "THE", "TOWER."},
                                                {"I", "HOLD", "THE", "BURNING", "STAFF,"}, {"AND", "THE", "COMETS", "FELL!"}};
            uint32_t pg, l, j, k;
            memset(ly_w, 0, sizeof ly_w);
            for (l = 0; l < 3u; l++)
                for (j = 0; j < 8u && L[l][j]; j++) {
                    char nm[16];
                    uint32_t e = 0, m;
                    str_cpy(nm, L[l][j], sizeof nm);
                    m = str_len(nm);
                    if (m && (nm[m - 1u] == '.' || nm[m - 1u] == ',' || nm[m - 1u] == '!'))
                        e = nm[m - 1u] == ',' ? 1u : nm[m - 1u] == '.' ? 2u : 3u, nm[m - 1u] = 0;
                    for (k = 0; k < LX_NW && !str_eq(LX_NAME[k], nm); k++)
                        ;
                    if (k < LX_NW)
                        ly_w[l][j] = (uint16_t)((k + 1u) | e << 12);
                    else
                        printf("info  LYRIC shot: no word %s", nm), printf("%c", 10);
                }
            for (pg = 0; pg < NPAGES && PAGES[pg].graph != GR_LYR; pg++)
                ;
            song.sel = 0;
            set_engine_of(&trk[0], 13), run_ms(300);
            ui.home = 0, ui.menu = 0, ui.page = (uint8_t)pg, ui.force = 1;
            ly_ln = 1, ly_pos = 3, ly_fam = 1, ly_kind = 6, ly_rhy = 0, ly_build();
            run_ms(120);
            shot("40_lyric");
            ly_rhy = 1, ly_ln = 1, ly_pos = 4, ly_kind = 1, ly_build(), ui.force = 1;
            run_ms(120);
            shot("41_lyric_rhyme");
            ok = esper_pad_mode == 3u && lyr_page();
            result("VOICE LYRIC page: open on a VOICE track (EDIT), its own screen, the pads its word groups", ok, 0);
        }
        memset(ly_w, 0, sizeof ly_w);
    }
    printf("\n%d failed, %d to do\n", fails, todos);
    return fails;
}
