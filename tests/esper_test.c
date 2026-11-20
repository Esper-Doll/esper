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

static int fails, todos;
static const char *shots;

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

static void check_phase1(void)
{
    check_faders();
    check_nav();
    check_menu();
    check_knobs();
    check_track_cycle();
    todo("7 pads play the drum track everywhere but SEQ, where they set steps", "pads play the selected track");
    todo("8 pad LEDs show the role of each page", "the theme colour on the white keys");
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    shots = getenv("SHOTS");
    web_nor_erase();
    web_boot();
    run_ms(800);
    check_bench();
    check_baseline();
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
    printf("\n%d failed, %d to do\n", fails, todos);
    return fails;
}
