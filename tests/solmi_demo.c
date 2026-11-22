/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: SOLMIZED's draft, heard (each preset: a scale up and down, a four-part cadence, a little tune), as WAVs:
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/solmi_demo tests/solmi_demo.c -lm && build/solmi_demo outdir */
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"

static int16_t *wav;
static uint32_t wn, wcap;
static void rec(uint32_t ms)
{
    uint32_t n = ms * 441u / 10u, k, m, j;
    for (k = 0; k < n; k += m) {
        m = n - k < 64u ? n - k : 64u;
        web_render(m);
        for (j = 0; j < m; j++) {
            float l = out_l[j] * 1.4f, r = out_r[j] * 1.4f;
            if (wn + 2u > wcap)
                wav = realloc(wav, (wcap = wcap * 2u + 88200u) * 2u);
            wav[wn++] = (int16_t)(l > 1 ? 32767 : l < -1 ? -32767 : l * 32767);
            wav[wn++] = (int16_t)(r > 1 ? 32767 : r < -1 ? -32767 : r * 32767);
        }
    }
}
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
static void on(uint32_t n) { trk_note_on(T, n, 100); }
static void off(uint32_t n) { trk_note_off(T, n); }
static void chord(const uint8_t *c, uint32_t ms)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        on(c[i]);
    rec(ms);
    for (i = 0; i < 4u; i++)
        off(c[i]);
    rec(90);
}
int main(int argc, char **argv)
{
    static const uint8_t SCALE[8] = {60, 62, 64, 65, 67, 69, 71, 72};
    static const uint8_t CAD[5][4] = {{48, 55, 64, 72}, {53, 57, 65, 72}, {48, 55, 64, 72}, {43, 55, 62, 71},
                                      {48, 55, 64, 72}};          /* I IV I V I (bass, tenor, alto, treble) */
    static const uint8_t TUNE[12] = {67, 72, 72, 74, 76, 74, 72, 69, 67, 69, 72, 72};
    static const uint16_t TLEN[12] = {300, 450, 300, 300, 600, 300, 300, 300, 450, 300, 600, 900};
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    uint32_t k, i;
    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    T = &trk[0];
    set_engine_of(T, 3);
    run_ms(300);
    for (k = 0; k < ENG_SOLMI.npresets; k++) {
        apply_preset_to(T, k);
        T->p[P_ROOT] = 0, T->p[P_SCALE] = 1;    /* (C major) */
        run_ms(400);
        for (i = 0; i < 8u; i++)
            on(SCALE[i]), rec(330), off(SCALE[i]), rec(50);
        for (i = 7; i-- > 0;)
            on(SCALE[i]), rec(330), off(SCALE[i]), rec(50);
        rec(500);
        for (i = 0; i < 5u; i++)
            chord(CAD[i], i == 4u ? 1600 : 850);
        rec(600);
        for (i = 0; i < 12u; i++)
            on(TUNE[i]), rec(TLEN[i] - 60), off(TUNE[i]), rec(60);
        rec(1800);
        snprintf(path, sizeof path, "%s/solmized-%u-%s.wav", dir, k + 1, ENG_SOLMI.presets[k].name);
        for (char *c = path + strlen(dir); *c; c++)
            if (*c == ' ')
                *c = '-';
        wsave(path);
        printf("%s\n", path);
    }
    return 0;
}
