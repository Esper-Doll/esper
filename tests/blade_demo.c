/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: BLADE heard through the firmware (each preset: chugs and a strummed riff, a held note blooming, a lead line
 * with a slide), as WAVs; and its cost against SOLMIZED's on the host (four voices each):
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/blade_demo tests/blade_demo.c -lm && build/blade_demo outdir */
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"
#include <time.h>

static int16_t *wav;
static uint32_t wn, wcap;
static float pk;
static void rec_n(uint32_t n)
{
    uint32_t k, m, j;
    for (k = 0; k < n; k += m) {
        m = n - k < 64u ? n - k : 64u;
        web_render(m);
        for (j = 0; j < m; j++) {
            float l = out_l[j] * 1.4f, r = out_r[j] * 1.4f;
            if (fabsf(l) > pk) pk = fabsf(l);
            if (wn + 2u > wcap)
                wav = realloc(wav, (wcap = wcap * 2u + 88200u) * 2u);
            wav[wn++] = (int16_t)(l > 1 ? 32767 : l < -1 ? -32767 : l * 32767);
            wav[wn++] = (int16_t)(r > 1 ? 32767 : r < -1 ? -32767 : r * 32767);
        }
    }
}
static void rec(uint32_t ms) { rec_n(ms * 441u / 10u); }
static void put32(FILE *f, uint32_t x) { fputc(x & 255, f), fputc(x >> 8 & 255, f), fputc(x >> 16 & 255, f), fputc(x >> 24, f); }
static void wsave(const char *path)
{
    FILE *f = fopen(path, "wb");
    fwrite("RIFF", 1, 4, f), put32(f, 36 + wn * 2), fwrite("WAVEfmt ", 1, 8, f), put32(f, 16);
    put32(f, 1 | 2u << 16), put32(f, 44100), put32(f, 44100 * 4), put32(f, 4 | 16u << 16);
    fwrite("data", 1, 4, f), put32(f, wn * 2), fwrite(wav, 2, wn, f), fclose(f);
    wn = 0;
}
static track_t *T;
static uint32_t bl_pre(const char *name)       /* a BLADE preset by its name */
{
    uint32_t k;
    for (k = 0; k < ENG_BLADE.npresets; k++)
        if (!strcmp(ENG_BLADE.presets[k].name, name))
            return k;
    return 0;
}
static void frets(const char *what)              /* (v5) the strings as fretted now: x muted, else the fret */
{
    const bl_t *B = bl_of(T);
    uint32_t s;
    printf("  %-14s", what);
    for (s = 0; s < BL_NSTR; s++) {
        const bl_str_t *S = &B->s[s];
        if (S->own == BL_NONE)
            printf("  x");
        else
            printf(" %2d", (int)S->note - (int)BL_OPEN[s]);
    }
    printf("\n");
}
static void on(uint32_t n, uint32_t v) { trk_note_on(T, n, v); }
static void off(uint32_t n) { trk_note_off(T, n); }
static double cost(uint32_t eng)                 /* host seconds to render 2 s of a four-note chord */
{
    static const uint8_t C[4] = {40, 47, 52, 55};
    clock_t c0;
    uint32_t i;
    set_engine_of(T, eng);
    run_ms(300);
    apply_preset_to(T, 0);
    run_ms(100);
    for (i = 0; i < 4u; i++)
        on(C[i], 110);
    c0 = clock();
    rec(2000);
    for (i = 0; i < 4u; i++)
        off(C[i]);
    rec(300);
    wn = 0;
    return (double)(clock() - c0) / CLOCKS_PER_SEC;
}
int main(int argc, char **argv)
{
    static const uint8_t RIFF[16] = {40, 40, 40, 43, 40, 40, 45, 43, 40, 40, 40, 43, 40, 40, 38, 40};
    static const uint8_t LEAD[6] = {64, 67, 69, 72, 76, 74};
    static const uint16_t LLEN[6] = {300, 300, 1600, 300, 1800, 1200};
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    uint32_t k, i;
    double cb, cs;
    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    T = &trk[0];
    set_engine_of(T, ENGI_DIGITAL);
    run_ms(300);
    for (k = 0; k < ENG_BLADE.npresets; k++) {
        apply_preset_to(T, k);
        run_ms(300);
        pk = 0;
        for (i = 0; i < 16u; i++) {               /* chugs: hard on the beat, palm-muted between */
            uint32_t hard = i % 4u == 0u || i == 14u;
            on(RIFF[i], hard ? 120 : 45), rec(hard ? 200 : 110), off(RIFF[i]), rec(hard ? 50 : 140);
        }
        on(40, 125), rec(3500), off(40), rec(600);   /* held: it blooms */
        on(LEAD[0], 110);                         /* a lead line, legato: the next pressed, then the last let go */
        for (i = 0; i < 6u; i++) {
            rec(LLEN[i]);
            if (i + 1u < 6u)
                on(LEAD[i + 1], 110);
            off(LEAD[i]);
        }
        rec(1500);
        snprintf(path, sizeof path, "%s/blade-%02u-%s.wav", dir, k + 1, ENG_BLADE.presets[k].name);
        for (char *c = path + strlen(dir); *c; c++)
            if (*c == ' ')
                *c = '-';
        printf("%-60s peak %.2f\n", path, pk);
        wsave(path);
    }
    /* (2026-11-23) the new hand: STRUM's times on chords, a rhythm strum, hammer-ons and pull-offs, LEAD, sparks,
     * the thumb against a scraping pick */
    {
        static const uint8_t CH[4][3] = {{40, 47, 52}, {45, 52, 57}, {43, 50, 55}, {38, 45, 50}};
        static const uint8_t STR[4] = {1, 6, 12, 15};   /* 2, 12, 40, 80 ms */
        static const uint8_t TRILL[12] = {64, 66, 67, 66, 64, 66, 67, 69, 71, 69, 67, 64};
        uint32_t c, j;
#define SAVE(name) do { snprintf(path, sizeof path, "%s/new-%s.wav", dir, name); printf("%-60s peak %.2f pops %u\n", path, pk, (unsigned)bl_of(T)->sparks); bl_of(T)->sparks = 0; wsave(path); pk = 0; } while (0)
        apply_preset_to(T, bl_pre("DURENDAL")), run_ms(300), pk = 0;            /* DURENDAL: chords, each strum slower */
        for (c = 0; c < 4u; c++) {
            T->p[P_E6] = STR[c];
            for (j = 0; j < 3u; j++) on(CH[c][j], 115);
            rec(1600);
            for (j = 0; j < 3u; j++) off(CH[c][j]);
            rec(200);
        }
        rec(800); SAVE("strum-2-12-40-80ms");
        apply_preset_to(T, 0), run_ms(300), pk = 0;             /* CLEAN NECK, POWER strings, a slow strum, chords */
        T->p[P_E5] = BLS_POW3, T->p[P_E6] = 13;
        for (c = 0; c < 4u; c++) {
            for (j = 0; j < 3u; j++) on(CH[c][j] + 12u, 100);
            rec(1500);
            for (j = 0; j < 3u; j++) off(CH[c][j] + 12u);
            rec(100);
        }
        rec(800); SAVE("clean-chords-50ms");
        for (i = 0; i < 2u; i++) {                              /* the rhythm strum: R 1/8, R 1/16 */
            apply_preset_to(T, bl_pre(i ? "EXCALIBUR" : "DURENDAL")), run_ms(300), pk = 0;
            T->p[P_E6] = BL_NSPR + (i ? 3 : 1);
            for (c = 0; c < 4u; c++) {
                for (j = 0; j < 3u; j++) on(CH[c][j] + (i ? 12u : 0u), 110);
                rec(2000);
                for (j = 0; j < 3u; j++) off(CH[c][j] + (i ? 12u : 0u));
            }
            rec(1000); SAVE(i ? "rhythm-1-16-THRUM" : "rhythm-1-8-DURENDAL");
        }
        for (i = 0; i < 2u; i++) {                              /* legato: hammer-ons, pull-offs; TUBE then LEAD */
            apply_preset_to(T, bl_pre("CALIBURN")), run_ms(300), pk = 0;        /* CALIBURN, no GLIDE */
            T->p[P_GLIDE] = 0;
            T->p[P_E4] = i ? BLA_LEAD : BLA_TUBE;
            on(TRILL[0], 110);
            for (j = 0; j < 12u; j++) {
                rec(j == 11u ? 2500 : 160);
                if (j + 1u < 12u)
                    on(TRILL[j + 1u], 110);
                off(TRILL[j]);
            }
            rec(1000); SAVE(i ? "legato-LEAD" : "legato-TUBE");
        }
        apply_preset_to(T, 3), run_ms(300), pk = 0;             /* SHRIEK as LEAD: the line from above */
        T->p[P_E4] = BLA_LEAD;
        on(LEAD[0], 110);
        for (i = 0; i < 6u; i++) {
            rec(LLEN[i]);
            if (i + 1u < 6u)
                on(LEAD[i + 1], 110);
            off(LEAD[i]);
        }
        rec(1500); SAVE("lead-line-LEAD-amp");
        apply_preset_to(T, bl_pre("STORMBRINGER")), run_ms(300), pk = 0;             /* STORMBRINGER: sparks on a held chord */
        for (j = 0; j < 3u; j++) on(CH[0][j], 125);
        rec(5000);
        for (j = 0; j < 3u; j++) off(CH[0][j]);
        rec(800); SAVE("sparks-STORMBRINGER");
        for (i = 0; i < 2u; i++) {                              /* the thumb (PICK 5), then a pick scraping (PICK 120) */
            apply_preset_to(T, 0), run_ms(300);
            T->p[P_E0] = i ? 120 : 5;
            for (j = 0; j < 8u; j++)
                on(RIFF[j] + 12u, 110), rec(300), off(RIFF[j] + 12u), rec(50);
            rec(600);
        }
        SAVE("thumb-then-pick");
        {   /* (v5, 2026-11-24) one guitar: I V vi IV, one key a chord (the scale's triad), held a bar each, with each
             * of the hands; then chords of keys, a gallop, a funk */
            static const uint8_t PROG[4] = {48, 43, 45, 41};   /* C3 G2 A2 F2 */
            static const char *const PN[4] = {"C", "G", "Am", "F"};
            static const struct { const char *pre, *name; int strum; uint8_t mode; } H[] = {
                {"TROUBADOUR", "v5-prog-12ms-6str", 6, BLS_C6},
                {"TROUBADOUR", "v5-prog-0ms-fake", 0, BLS_C6},
                {"TROUBADOUR", "v5-prog-250ms-harp", BL_NSPR - 1, BLS_C6},
                {"TROUBADOUR", "v5-prog-FOLK", BL_NSPR + 4, BLS_C6},
                {"TROUBADOUR", "v5-prog-BOOM", BL_NSPR + 10, BLS_C6},
                {"LAMENT", "v5-prog-TRAVIS", BL_NSPR + 11, BLS_C5},
                {"LAMENT", "v5-prog-ARPEG", BL_NSPR + 12, BLS_C5},
                {"CLEAN NECK", "v5-prog-SKANK", BL_NSPR + 9, BLS_C4},
                {"DURENDAL", "v5-prog-ROCK-pwr3", BL_NSPR + 5, BLS_POW3},
                {"EXCALIBUR", "v5-prog-FOLK-5str-crunch", BL_NSPR + 4, BLS_C5},
            };
            for (k = 0; k < sizeof H / sizeof H[0]; k++) {
                apply_preset_to(T, bl_pre(H[k].pre)), run_ms(300), pk = 0;
                T->p[P_E6] = (int16_t)H[k].strum, T->p[P_E5] = H[k].mode;
                printf("%s\n", H[k].name);
                for (c = 0; c < 8u; c++) {
                    on(PROG[c % 4u], 112);
                    rec(30);
                    if (c < 4u)
                        frets(PN[c]);
                    rec(1970);
                    off(PROG[c % 4u]);
                }
                rec(1200); SAVE(H[k].name);
            }
            {   /* chords of keys: Em7 (E G B D), A7sus4, Cmaj7, D: 4 STR, 6 STR */
                static const uint8_t KC[4][4] = {{52, 55, 59, 62}, {57, 62, 64, 67}, {48, 52, 55, 59}, {50, 54, 57, 62}};
                for (i = 0; i < 2u; i++) {
                    apply_preset_to(T, bl_pre(i ? "TROUBADOUR" : "TYRFING")), run_ms(300), pk = 0;
                    printf("%s\n", i ? "v5-keys-6str-FOLK" : "v5-keys-TYRFING-FUNK");
                    for (c = 0; c < 8u; c++) {
                        for (j = 0; j < 4u; j++) on(KC[c % 4u][j], 110);
                        rec(30);
                        if (c < 4u)
                            frets(c == 0 ? "Em7" : c == 1 ? "A7sus4" : c == 2 ? "Cmaj7" : "D");
                        rec(1970);
                        for (j = 0; j < 4u; j++) off(KC[c % 4u][j]);
                    }
                    rec(1200); SAVE(i ? "v5-keys-6str-FOLK" : "v5-keys-TYRFING-FUNK");
                }
            }
            {   /* the transport running: FOLK on its bar; C held, G pressed off the beat (strummed at once), the
                 * pattern carrying on in its place; the strokes' times printed (ms, and the bar's 1/8 they fall on) */
                const bl_t *B = bl_of(T);
                uint32_t blk, ms0, last = 0, nst = 0;
                apply_preset_to(T, bl_pre("TROUBADOUR")), run_ms(300), pk = 0;
                T->p[P_E6] = BL_NSPR + 4;
                seq_start();
                printf("v5-transport-FOLK (bpm %u, 1/8 = %u samples)\n", (unsigned)song.g[G_BPM], (unsigned)(beat_samples() / 2u));
                ms0 = 0;
                for (blk = 0; blk < 8u * 44100u / 64u; blk++) {
                    uint32_t ms = blk * 64u * 1000u / 44100u, s2, hit = 0;
                    if (blk == 2u)
                        on(48, 110);
                    if (ms >= 4000u && ms - 64u * 1000u / 44100u < 4000u)
                        off(48), on(43, 110);
                    rec_n(64);
                    for (s2 = 0; s2 < BL_NSTR; s2++)
                        hit |= B->s[s2].on && !B->s[s2].delay && B->s[s2].exi > 0u && B->s[s2].exi <= 64u
                               && B->s[s2].kind == BLK_PICK;
                    if (hit && ms - last > 60u) {
                        int32_t ph = seq_bar_phase(0, 0);
                        if (nst++ < 24u)
                            printf("  stroke %5u ms  bar 1/8 %.2f\n", ms, ph < 0 ? -1.0 : ph / (double)(beat_samples() / 2u));
                        last = ms;
                    }
                }
                off(43);
                seq_stop();
                rec(1000); SAVE("v5-transport-FOLK");
                (void)ms0;
            }
            {   /* CHORDS: songs. One key held (the tonic), the transport running, the progression walking a bar a
                 * chord; each a preset, its pattern, a progression */
                static const struct { const char *pre, *name; uint8_t prog, key, bars; int strum; } SG[] = {
                    {"TROUBADOUR", "song-POP-TROUBADOUR-FOLK", 1, 48, 8, -1},
                    {"LAMENT", "song-CANON-LAMENT-TRAVIS", 10, 50, 8, -1},
                    {"TROUBADOUR", "song-BLUES-TROUBADOUR-BOOM", 4, 45, 12, BL_NSPR + 10},
                    {"EXCALIBUR", "song-ANDAL-EXCALIBUR-FOLK", 5, 45, 8, BL_NSPR + 4},
                    {"GRAM", "song-DOOM-GRAM-GALLOP", 6, 40, 8, -1},
                    {"DURENDAL", "song-GOTH-DURENDAL", 7, 50, 8, -1},
                    {"TYRFING", "song-JAZZ-TYRFING-FUNK", 9, 48, 8, -1},
                    {"STORMBRINGER", "song-PHRYG-STORMBRINGER-CHUG", 8, 40, 8, BL_NSPR + 7},
                };
                for (k = 0; k < sizeof SG / sizeof SG[0]; k++) {
                    uint32_t ms = SG[k].bars * 2000u;
                    apply_preset_to(T, bl_pre(SG[k].pre)), run_ms(300), pk = 0;
                    T->p[BL_XPROG] = SG[k].prog, T->p[BL_XLEN] = 0;
                    if (SG[k].strum >= 0)
                        T->p[P_E6] = (int16_t)SG[k].strum;
                    seq_start();
                    rec_n(64);
                    on(SG[k].key, 112);
                    printf("%s\n", SG[k].name);
                    for (c = 0; c < SG[k].bars; c++) {
                        rec(150);
                        if (c < 12u) {
                            char nm[8];
                            snprintf(nm, sizeof nm, "bar %u", c + 1u);
                            frets(nm);
                        }
                        rec(1850);
                    }
                    (void)ms;
                    off(SG[k].key);
                    seq_stop();
                    T->p[BL_XPROG] = 0;
                    rec(1500); SAVE(SG[k].name);
                }
            }
            apply_preset_to(T, bl_pre("GRAM")), run_ms(300), pk = 0;    /* the gallop: E, G, A, then C */
            {
                static const uint8_t GR[4] = {40, 43, 45, 48};
                for (c = 0; c < 4u; c++)
                    on(GR[c], 120), rec(2000), off(GR[c]);
                rec(1200); SAVE("v5-GRAM-gallop");
            }
        }
#undef SAVE
    }
    cb = cost(ENGI_DIGITAL);
    cs = cost(3);
    printf("cost, 4-note chord, 2 s: BLADE %.3f s, SOLMIZED %.3f s (BLADE / SOLMIZED %.2f)\n", cb, cs, cb / cs);
    return 0;
}
