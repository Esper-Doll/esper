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
    /* FADER BANK A: fader 1 sets track 1's level once it moves */
    before = trk[0].p[P_LEVEL];
    web_smk_fader(0, 20);
    run_ms(60);
    web_smk_fader(0, 30);
    run_ms(60);
    result("faders: bank A fader 1 sets track 1 LEVEL", trk[0].p[P_LEVEL] == 30 && before != 30, 0);
    /* a family button opens its page; K5 (KNOB 1) edits its first parameter */
    tap(13);                                       /* PARA = EDIT */
    shot("01_edit");
    {
        int16_t snap[P_COUNT];
        memcpy(snap, TSEL->p, sizeof snap);
        web_smk_knob(4, 3);
        run_ms(60);
        result("knobs: K5 edits KNOB 1 of the page", memcmp(snap, TSEL->p, sizeof snap) != 0, cur_page()->title);
    }
    tap(3);                                        /* > : the next page of the family */
    printf("info  > on EDIT goes to %s\n", cur_page()->title);
    shot("02_edit_next");
    tap(12);                                       /* PATCH = HOME */
    run_ms(100);
    result("PATCH goes HOME", ui.home != 0u, 0);
}

/* ---------------------------------------------- phase 1 (to be built) --- */
static void check_phase1(void)
{
    todo("1 all 8 knobs change a parameter on every page", "K1 master, K2 SELECT, K3 ALGORITHM, K4 PRESETS");
    todo("2 no value jumps on page, track or fader bank change", "a fader jumps to its position on its first move");
    todo("3 arrows step presets on HOME, pages elsewhere, display says which", "> on HOME is HOME tapped");
    todo("4 PATCH always returns HOME", "PATCH on HOME cycles MIXER / CLOCK / KEYS");
    todo("5 KNOB BANK cycles the 4 tracks and wraps", "KNOB BANK opens the menu");
    todo("6 fader bank E is the boot default: MASTER, DIST (all tracks), REV, DLY", "4 banks, A at boot");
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
