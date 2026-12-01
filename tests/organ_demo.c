/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: WHEEL heard through the firmware (2026-12-01, the PIPE registrations): each preset plays a hymn (four chords,
 * held), a melody over it, and a chord built up a note at a time (PIPE: the wind sags), as WAVs:
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/organ_demo tests/organ_demo.c -lm && build/organ_demo outdir [first last] */
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"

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
static track_t *T;
static void on(uint32_t n, uint32_t v) { trk_note_on(T, n, v); }
static void off(uint32_t n) { trk_note_off(T, n); }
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

int main(int argc, char **argv)
{
    static const uint8_t CH[4][4] = {{45, 57, 60, 64}, {41, 57, 60, 65}, {48, 55, 60, 64}, {43, 55, 59, 62}};
    static const uint8_t MEL[8] = {76, 74, 72, 71, 72, 74, 76, 81};
    static const uint8_t BUILD[6] = {36, 48, 55, 60, 64, 67};
    const char *dir = argc > 1 ? argv[1] : ".";
    uint32_t first = argc > 2 ? (uint32_t)atoi(argv[2]) : 0u, last = argc > 3 ? (uint32_t)atoi(argv[3]) : 999u;
    char path[512];
    uint32_t k, i, j;

    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    T = &trk[0];
    set_engine_of(T, 7);
    run_ms(300);
    for (k = first; k < ENG_WHEEL.npresets && k <= last; k++) {
        apply_preset_to(T, k);

        run_ms(300);
        pk = 0;
        for (i = 0; i < 4u; i++) {                     /* the hymn */
            for (j = 0; j < 4u; j++)
                on(CH[i][j], 100);
            rec(1900);
            for (j = 0; j < 4u; j++)
                off(CH[i][j]);
            rec(100);
        }
        rec(800);
        on(45, 100), on(57, 100);                      /* a melody over a held fifth */
        for (i = 0; i < 8u; i++) {
            on(MEL[i], 100), rec(i == 7u ? 1500 : 420);
            off(MEL[i]), rec(30);
        }
        off(45), off(57), rec(900);
        for (i = 0; i < 6u; i++)                       /* a chord built a note at a time (PIPE: the wind sags) */
            on(BUILD[i], 100), rec(500);
        rec(1500);
        for (i = 0; i < 6u; i++)
            off(BUILD[i]);
        rec(2500);
        snprintf(path, sizeof path, "%s/organ-%02u-%s.wav", dir, k + 1, ENG_WHEEL.presets[k].name);
        for (char *c = path + strlen(dir); *c; c++)
            if (*c == ' ')
                *c = '-';
        printf("%-60s peak %.2f\n", path, pk);
        wsave(path);
    }
    return 0;
}
