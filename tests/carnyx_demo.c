/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: CARNYX heard through the firmware (2026-12-01): each preset's call (a phrase of its own), the pitch heard
 * against the note asked, as WAVs; and the engine's cost against BLADE's on the host:
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/carnyx_demo tests/carnyx_demo.c -lm && build/carnyx_demo outdir */
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"
#include <time.h>

static int16_t *wav;
static uint32_t wn, wcap;
static float pk, last[8192];
static uint32_t lastn;
static void rec_n(uint32_t n)
{
    uint32_t k, m, j;
    for (k = 0; k < n; k += m) {
        m = n - k < 64u ? n - k : 64u;
        web_render(m);
        for (j = 0; j < m; j++) {
            float l = out_l[j] * 1.4f, r = out_r[j] * 1.4f;
            if (fabsf(l) > pk) pk = fabsf(l);
            last[lastn++ & 8191u] = l;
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
static float heard(float *rms)                           /* the pitch of the last 8192 samples (autocorrelation) */
{
    static double r[2100];
    uint32_t lag, i;
    double bv = 0, e0 = 0;
    for (i = 0; i < 2048u; i++) e0 += last[i] * last[i];
    *rms = (float)sqrt(e0 / 2048);
    if (e0 < 1e-9) return 0;
    for (lag = 20; lag < 2000u; lag++) {
        double c = 0, e = 0;
        for (i = 0; i < 2048u; i++)
            c += last[i] * last[i + lag], e += last[i + lag] * last[i + lag];
        r[lag] = e > 0 ? c / sqrt(e * e0) : 0;
        if (r[lag] > bv) bv = r[lag];
    }
    for (lag = 21; lag < 1999u; lag++)
        if (r[lag] >= 0.9 * bv && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1])
            return 44100.0f / (float)lag;
    return 0;
}
static track_t *T;
static int scan;
static void note(uint32_t n, uint32_t ms, uint32_t gap, int show)
{
    float rms, f, want = 440.0f * powf(2.0f, ((float)n - 69.0f) / 12.0f);
    trk_note_on(T, n, 110);
    if (ms > 200u)
        rec(ms - 190u), lastn = 0, rec(190);
    else
        rec(ms);
    f = heard(&rms);
    if (show && scan)
        printf("%u:%+.0f:%.3f ", n, f > 0 ? 1200.0 * log2(f / want) : -9999.0, rms);
    else if (show)
        printf("    note %3u %7.1f Hz: heard %7.1f Hz (%+5.0f cents) rms %.3f\n", n, want, f,
               f > 0 ? 1200.0 * log2(f / want) : 0.0, rms);
    trk_note_off(T, n);
    rec(gap);
}
static uint32_t pre(const char *name)
{
    uint32_t k;
    for (k = 0; k < ENG_CARNYX.npresets && strcmp(ENG_CARNYX.presets[k].name, name); k++)
        ;
    return k;
}
static double cost(uint32_t eng, uint32_t preset, uint32_t nn)   /* host seconds for 4 s with nn notes held */
{
    clock_t c0;
    uint32_t i;
    set_engine_of(T, eng), run_ms(100), apply_preset_to(T, preset), run_ms(100);
    for (i = 0; i < nn; i++)
        trk_note_on(T, 48 + i * 7u, 110);
    c0 = clock();
    rec(4000);
    for (i = 0; i < nn; i++)
        trk_note_off(T, 48 + i * 7u);
    rec(500), wn = 0;
    return (double)(clock() - c0) / CLOCKS_PER_SEC;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    uint32_t k, i;
    double c0, c1, c2;
    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    T = &trk[0];
    set_engine_of(T, 8), run_ms(300);
    printf("engine 8: %s, %u presets\n", ENGINES[8]->name, ENG_CARNYX.npresets);
    if (argc > 2 && !strcmp(argv[2], "call")) {         /* (2026-12-02) the CALL wheel, through the sequencer */
        static const struct { const char *pre; int8_t range; uint8_t prog, root; const char *file; } C[3] = {
            {"CARNYX", 0, 0, 7, "call-1-carnyx-one-chord"},
            {"TWIN HORNS", 1, 1, 9, "call-2-twin-horns-hymn"},
            {"GJALLARHORN", -2, 0, 2, "call-3-gjallarhorn-deep"},
        };
        for (k = 0; k < 3u; k++) {
            eu_t *e;
            apply_preset_to(T, pre(C[k].pre)), run_ms(200);
            esq_wheel[0] = 1;
            e = eu_of(T), eu_reset(e), e = eu_of(T);
            eu_ready(T);
            e->rrange = C[k].range, e->prog = C[k].prog, e->root = C[k].root, e->vary = 40;
            e->hits[4] = 1, e->steps[4] = 13;
            eu_write(T), run_ms(100);
            pk = 0;
            seq_start();
            rec(16000);
            seq_stop();
            rec(1500);
            snprintf(path, sizeof path, "%s/%s.wav", dir, C[k].file);
            printf("  %s: peak %.2f -> %s\n", C[k].pre, pk, C[k].file);
            wsave(path);
            esq_wheel[0] = 0, eu_reset(e), run_ms(100);
        }
        return 0;
    }
    if (argc > 2 && !strcmp(argv[2], "scan")) {         /* the pitch heard across the keys, CARNYX and GROWL BASS */
        static const char *const P[2] = {"CARNYX", "GROWL BASS"};
        for (k = 0; k < 2u; k++) {
            apply_preset_to(T, pre(P[k])), run_ms(200);
            printf("  %s: ", P[k]);
            scan = 1;
            for (i = 24; i <= 90u; i += 3u)
                note(i, 800, 150, 1);
            printf("\n");
        }
        return 0;
    }
    for (k = 0; k < ENG_CARNYX.npresets; k++) {
        const char *nm = ENG_CARNYX.presets[k].name;
        apply_preset_to(T, k), run_ms(300);
        pk = 0;
        printf("  %s\n", nm);
        if (k == pre("ALPHORN") || k == pre("LUR")) {   /* a fixed tube: its natural harmonics */
            uint32_t t0 = 23u + (uint32_t)T->p[P_E0];
            static const uint8_t H[8] = {2, 3, 4, 5, 6, 4, 3, 2};
            for (i = 0; i < 8u; i++)
                note(t0 + (uint32_t)lroundf(12.0f * log2f((float)H[i])), i == 7u ? 1500 : 500, 60, 1);
        } else if (k == pre("SHOFAR")) {
            note(62, 1200, 40, 1);
            for (i = 0; i < 3u; i++) note(62, 280, 60, 0);
            for (i = 0; i < 9u; i++) note(i & 1u ? 69 : 62, 90, 40, 0);
            note(62, 2200, 400, 1);
        } else if (k == pre("DIDGERIDOO")) {
            trk_note_on(T, 38, 110);
            for (i = 0; i < 24u; i++)
                T->p[P_E3] = (int16_t)(i & 4u ? 110 - (int32_t)(i % 4u) * 25 : 15 + (int32_t)(i % 4u) * 25), rec(220);
            lastn = 0, rec(190);
            {
                float rms, f = heard(&rms);
                printf("    drone D2 73.4 Hz: heard %.1f Hz rms %.3f\n", f, rms);
            }
            trk_note_off(T, 38), rec(800);
        } else if (k == pre("TWIN HORNS")) {
            static const uint8_t CH[4][2] = {{50, 57}, {48, 55}, {46, 53}, {45, 52}};
            for (i = 0; i < 4u; i++)
                trk_note_on(T, CH[i][0], 105), trk_note_on(T, CH[i][1], 105), rec(1100), trk_note_off(T, CH[i][0]),
                    trk_note_off(T, CH[i][1]), rec(150);
        } else if (k == pre("GROWL BASS")) {
            static const uint8_t B[8] = {33, 33, 36, 33, 31, 33, 28, 31};
            for (i = 0; i < 16u; i++) note(B[i % 8u], i % 2u ? 180 : 330, 60, i < 8u);
        } else {                                        /* a call: low, the fifth, a fall */
            note(43, 900, 120, 1), note(43, 300, 80, 0), note(50, 1400, 200, 1), note(46, 600, 1000, 1);
        }
        rec(600);
        snprintf(path, sizeof path, "%s/carnyx-%u-%s.wav", dir, k + 1, nm);
        for (char *c = path + strlen(dir); *c; c++)
            if (*c == ' ')
                *c = '-';
        printf("    peak %.2f -> %s\n", pk, path);
        wsave(path);
    }
    /* the range: a keyed note every fifth, E1 .. D6 (CARNYX preset) */
    apply_preset_to(T, 0), run_ms(200);
    printf("  range (CARNYX):\n");
    for (i = 28; i <= 86u; i += 7u)
        note(i, 700, 150, 1);
    wn = 0;
    c0 = cost(8, 0, 2), c1 = cost(1, 0, 2), c2 = cost(7, 0, 2);
    printf("host cost of 4 s, two notes: CARNYX %.3f s, BLADE %.3f s, WHEEL %.3f s\n", c0, c1, c2);
    return 0;
}
