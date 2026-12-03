/* SPDX-License-Identifier: GPL-3.0-only */
/* ESPER on the FM-1 (BOARD=esperfm1: ESPER=1 ESPER_BLADE=1 ESPER_SAMPLES=0): the four knobs' halves, the engines offered,
 * a SAMPLE / GRAIN sound from before still plays (their sine), and the screens as PPMs. Drawn and played by the firmware's
 * own code on tests/ui_render.c's host setup.
 *   cc -O1 -ffp-contract=off -w -DESPER=1 -DESPER_BLADE=1 -DESPER_SAMPLES=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -Itests -o build/host/esper_fm1_test tests/esper_fm1_test.c -lm && build/host/esper_fm1_test [OUTDIR]
 * (build/gen from BOARD=esperfm1: build.py --gen-only) */
#define UI_RENDER_NO_MAIN
#include "ui_render.c"

#if !ESPER || BOARD_SMK37 || !ESPER_BLADE || ESPER_SAMPLES
#error "build with -DESPER=1 -DESPER_BLADE=1 -DESPER_SAMPLES=0 (the FM-1's ESPER)"
#endif

static uint32_t fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL  %s  (line %d)\n", what, __LINE__); } } while (0)

static void ef_frame(void) { host_ticks += 16000u; fm1_ms += 16u; ui_input(); ui_draw(); }
static void ef_frames(uint32_t n) { while (n--) ef_frame(); }
static void ef_press(uint32_t label)
{
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    ef_frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    ef_frames(30);                                         /* (a hand's pace: two quick taps of a layer's button are its own) */
}
static void ef_turn(uint32_t role, int32_t s)
{
    host_enc[panel.enc[role]] += s * panel.dir[role];
    ef_frame();
    host_ticks += 200000u;
}
static uint32_t page_of(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    return i;
}
static void boot(void)
{
    ui_power_on();
    esper_power_on();
    song.playing = 0;
    ui.home = 1;
    ef_frames(4);
}
static int32_t peak_of(uint32_t blocks)
{
    static int32_t o[CTL * 2];
    int32_t pk = 0;
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        for (i = 0; i < CTL * 2u; i++)
            if ((o[i] < 0 ? -o[i] : o[i]) > pk) pk = o[i] < 0 ? -o[i] : o[i];
    }
    return pk;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build/esper_fm1_shots";
    char cmd[600];
    uint32_t n, has_blade = 0, has_smp = 0, has_carnyx = 0;
    int16_t v0;
    snprintf(cmd, sizeof cmd, "mkdir -p '%s/ppm'", dir);
    if (system(cmd)) return 1;
    rep = fopen("/dev/null", "w");

    /* the engines one can pick: BLADE yes, SAMPLE and GRAIN no; ENGINE_ORDER as long as NENG_SHOWN, each once */
    for (n = 0; n < NENG_SHOWN; n++) {
        uint32_t e = eng_vis(n), m;
        has_blade |= e == 1u;
        has_smp |= e == ENGI_SAMPLE || (e == 8u && ENGINES[8] != &ENG_CARNYX);   /* (8: CARNYX, 2026-12-01) */
        has_carnyx |= e == 8u && ENGINES[8] == &ENG_CARNYX;
        for (m = 0; m < n; m++) CHECK(eng_vis(m) != e, "an engine offered twice");
    }
    CHECK(has_blade, "BLADE is offered");
    CHECK(!has_smp, "SAMPLE and GRAIN are not offered");
    CHECK(has_carnyx, "CARNYX is offered (engine 8, GRAIN's place)");
    CHECK(sizeof ENGINE_ORDER / sizeof ENGINE_ORDER[0] == NENG_SHOWN, "ENGINE_ORDER has NENG_SHOWN engines");
    CHECK(SMP_NSETS == 9u && smp_set_missing(0) && smp_set_missing(7) && smp_set_missing(8), "the sets kept, every one empty");

    /* HOME: K1..K4 the page's four; HOME on HOME: the dollhouse (no halves: four knobs, a page each) */
    boot();
    write_ppm(dir, "ESPER", "home");
    {
        int16_t *vp;
        (void)home_param(0, &vp);
        v0 = *vp;
        ef_turn(EN_K1, 3);
        CHECK(*vp != v0, "HOME: K1 turns HOME's first knob");
    }
    write_ppm(dir, "ESPER", "home_turned");
    ef_frames(120);
    ef_press(B_HOME);
    CHECK(dh.on, "HOME on HOME: the dollhouse");
    ef_press(B_PLAY);                                     /* (any input closes it: the first is swallowed) */
    ef_frames(80);
    ef_press(B_PLAY);
    ef_frames(4);
    transport_req = 0; song.playing = 0;

    /* EDIT on ANALOG (T1): EDIT 1, then the page that was its partner (FLT), a page of its own */
    boot();
    song.sel = 0;
    set_engine_of(&trk[0], 0);                           /* (T1 is BLADE at power-on since 2026-11-25: ANALOG here) */
    ef_press(B_EDIT);
    CHECK(!ui.home && ui.page == page_of("EDIT 1"), "EDIT: EDIT 1");
    v0 = TSEL->p[P_E0];
    ef_turn(EN_K1, 1);
    CHECK(TSEL->p[P_E0] != v0, "EDIT 1: K1 its first knob");
    ef_frames(120);
    write_ppm(dir, "ESPER", "edit1");
    ef_press(B_EDIT);
    CHECK(ui.page != page_of("EDIT 1") && PAGES[ui.page].fam == FAM_EDIT, "EDIT again: the next EDIT page");
    {
        uint32_t seen = 0, k;
        for (k = 0; k < 8u && !seen; k++) {
            seen = ui.page == page_of("FLT");
            if (!seen) ef_press(B_EDIT);
        }
        CHECK(seen, "FLT (EDIT 1's partner on the SMK) is a page of its own");
        v0 = TSEL->p[P_E4];
        ef_turn(EN_K1, 4);
        CHECK(TSEL->p[P_E4] != v0, "FLT: K1 is CUT");
        ef_frames(120);
        write_ppm(dir, "ESPER", "edit_flt");
    }

    /* ENV, then ENV DEST: its own page */
    ef_press(B_ENV);
    CHECK(ui.page == page_of("ENV"), "ENV");
    ef_press(B_ENV);
    CHECK(ui.page == page_of("ENV DEST"), "ENV again: ENV DEST");

    /* PRESETS: ESPER's list of the sounds (the SMK's < / >), on HOME and on a page the Rose draws; the kits on T4 */
    boot();
    song.sel = 0;
    {
        uint32_t p0 = TSEL->preset;
        ef_turn(EN_PRESET, 1);
        CHECK(esper_list_on() && TSEL->preset != p0, "PRESETS on HOME: the next sound, the list shown");
        ef_frames(6);
        write_ppm(dir, "ESPER", "presets_list");
        ef_frames(150);
        CHECK(!esper_list_on(), "the list goes after ~1.8 s");
        ef_press(B_EDIT);
        p0 = TSEL->preset;
        ef_turn(EN_PRESET, -1);
        CHECK(esper_list_on() && TSEL->preset != p0 && !ui.home, "PRESETS on EDIT: the sound before, the list, the page kept");
        ef_frames(150);
        song.sel = 3;
        ef_press(B_HOME);
        p0 = TSEL->preset;
        ef_turn(EN_PRESET, 1);
        CHECK(TSEL->eng_req % NENGINES == ENGI_DRUM && TSEL->preset != p0 && esper_list_on(), "PRESETS on T4: the next kit");
        ef_frames(6);
        write_ppm(dir, "ESPER", "presets_kits");
        ef_frames(150);
    }

    /* EUCLID (the drum track): one row of four cards, EUCLID 2 a page of its own */
    boot();
    song.sel = 3;
    esq_wheel[3] = 1;                                    /* (EUCLID: a WHEEL track's, 2026-11-25) */
    song.playing = 1;
    go_page(GR_EUC);
    ef_frames(20);
    CHECK(cur_page()->graph == GR_EUC && esper_k[0].used && !esper_k[4].used, "EUCLID: its four knobs, no K5..K8");
    write_ppm(dir, "ESPER", "euclid");
    go_page(GR_EUC2);
    ef_frames(20);
    CHECK(cur_page()->graph == GR_EUC2 && esper_k[0].used, "EUCLID 2: a page of its own, its four");
    write_ppm(dir, "ESPER", "euclid2");
    song.playing = 0;

    /* the Rose on each engine's HOME (its scene), the drums on T4, the themes */
    {
        static const uint32_t SHOW[] = {0u, 1u, 2u, 3u, 5u, 6u, 7u, 9u, 11u, 12u, 13u, 14u};
        uint32_t k;
        for (k = 0; k < sizeof SHOW / sizeof SHOW[0]; k++) {
            char nm[24];
            boot();
            song.sel = 0;
            set_engine_of(TSEL, SHOW[k]);
            apply_preset_to(TSEL, 0);
            TSEL->engine = TSEL->eng_req;
            song.playing = 1;
            ef_frames(40);
            snprintf(nm, sizeof nm, "eng_%02u", SHOW[k]);
            write_ppm(dir, "ESPER", nm);
        }
        boot();
        song.sel = 3;
        song.playing = 1;
        ef_frames(40);
        write_ppm(dir, "ESPER", "drums_t4");
        for (k = 0; k < ESPER_NTHEME; k++) {
            char nm[24];
            boot();
            settings.palette = k; palette_set(k);
            song.playing = 1;
            ef_frames(30);
            snprintf(nm, sizeof nm, "theme_%s", ESPER_THEMES[k].name);
            write_ppm(dir, "ESPER", nm);
        }
        settings.palette = 0; palette_set(0);
    }

    /* (2026-11-25) the sequencer, as the SMK's: QUILL (STEP; STEP 2 the SMK's K5..K8) and WHEEL (EUCLID) on one screen,
     * its cards one row of four; SEQ on it turns the track from one to the other (a WHEEL on BLADE: a groove at once) */
    boot();
    song.sel = 0;
    ef_press(B_SEQ);
    ef_frames(60);
    CHECK(cur_page()->scope == SC_STEP && !esq_wheel[0] && esper_ring_page(), "SEQ: T1's sequencer, QUILL (STEP), on the ring");
    write_ppm(dir, "ESPER", "seq_quill");
    {                                                    /* (2026-11-26) SELECT: the SEQ pages, along and back */
        uint32_t p0 = ui.page, p1;
        ef_turn(EN_SELECT, 1);
        ef_frames(10);
        p1 = ui.page;
        CHECK(p1 != p0 && PAGES[p1].fam == FAM_SEQ && p1 == page_of("STEP 2"), "SELECT: the next SEQ page (STEP 2)");
        ef_turn(EN_SELECT, 1), ef_frames(10);
        CHECK(PAGES[ui.page].fam == FAM_SEQ && ui.page != p1, "SELECT: on through the SEQ pages");
        ef_turn(EN_SELECT, -1), ef_frames(10);
        ef_turn(EN_SELECT, -1), ef_frames(10);
        CHECK(ui.page == p0, "SELECT back: STEP again");
    }
    ui.page = (uint8_t)page_of("STEP 2"), page_entered(), ef_frames(20);
    {
        uint32_t v = TSEL->step[ui.cursor].vel ? TSEL->step[ui.cursor].vel : 100u;
        ef_turn(EN_K1, -3);
        ef_frames(20);
        CHECK(cur_page()->id[0] == 4u && esper_k[0].used && TSEL->step[ui.cursor].vel != v, "STEP 2: K1 the step's FORCE");
    }
    write_ppm(dir, "ESPER", "seq_quill_step2");
    ui.page = (uint8_t)page_of("STEP"), page_entered(), ef_frames(60);
    ef_press(B_SEQ);
    ef_frames(60);
    CHECK(cur_page()->graph == GR_EUC && esq_wheel[0] == 1u && eu[0].on, "SEQ again: WHEEL (EUCLID), BLADE grooving at once");
    CHECK(!esper_k[4].used, "WHEEL: its four cards, one row");
    song.playing = 1;
    ef_frames(60);
    write_ppm(dir, "ESPER", "seq_wheel_blade");
    song.playing = 0, esq_wheel[0] = 0;

    /* BLADE plays; a SAMPLE and a GRAIN sound from before play their sine, no crash */
    boot();
    {
        static const uint32_t E[3] = {1u, ENGI_SAMPLE, 8u};
        static const char *const W[3] = {"BLADE sounds", "a SAMPLE sound still sounds (sine)",
                                         "a GRAIN sound blows CARNYX (its place)"};
        uint32_t k;
        for (k = 0; k < 3u; k++) {
            track_t *t = &trk[0];
            song.sel = 0;
            set_engine_of(t, E[k]);
            apply_preset_to(t, 0);
            t->engine = t->eng_req;
            song.master_q12 = 4096;                            /* (MASTER: the host has no pot) */
            peak_of(40);
            trk_note_on(t, 60, 100);
            CHECK(peak_of(60) > 500, W[k]);   /* (2026-11-25: GRAIN's sine ~950 with the presets' effects capped) */
            trk_note_off(t, 60);
            peak_of(200);
        }
    }

    printf("esper_fm1_test: %u checks, %u failed; screens in %s/ppm\n", checks, fails, dir);
    return fails != 0;
}
