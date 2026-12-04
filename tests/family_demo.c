/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER VOICE, the families (2026-12-04): TALE WIZARD LUST FILTH WIRES CUTUP (the shelved rework's words, beside the
 * goddess texts) sung, SING over the sing demo's tune, three passes each, and the words printed:
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal  *      -o build/family_demo tests/family_demo.c -lm && build/family_demo outdir [seed]
 * (after it, as sing_demo.c:) ESPER VOICE SING (2026-12-03): a syllable a note, through the firmware: a lyric sequenced (the sequencer plays each
 * note early by its syllable's lead: the vowel on the step), the TEXT's own sentences sung, the lyric played on the
 * keys (the onset just after the note), as WAVs (normalised):
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/sing_demo tests/sing_demo.c -lm && build/sing_demo outdir */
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
            float l = out_l[j], r = out_r[j];
            if (fabsf(l) > pk) pk = fabsf(l);
            if (wn + 2u > wcap)
                wav = realloc(wav, (wcap = wcap * 2u + 88200u) * 2u);
            wav[wn++] = (int16_t)(l > 1 ? 32767 : l < -1 ? -32767 : l * 32767);
            wav[wn++] = (int16_t)(r > 1 ? 32767 : r < -1 ? -32767 : r * 32767);
        }
    }
}
static void rec(int32_t ms) { if (ms > 0) rec_n((uint32_t)ms * 441u / 10u); }
static void put32(FILE *f, uint32_t x) { fputc(x & 255, f), fputc(x >> 8 & 255, f), fputc(x >> 16 & 255, f), fputc(x >> 24, f); }
static void wsave(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t i;
    float g = pk > 0 ? 0.7f / pk : 1.0f;
    for (i = 0; i < wn; i++) wav[i] = (int16_t)(wav[i] * g);
    fwrite("RIFF", 1, 4, f), put32(f, 36 + wn * 2), fwrite("WAVEfmt ", 1, 8, f), put32(f, 16);
    put32(f, 1 | 2u << 16), put32(f, 44100), put32(f, 44100 * 4), put32(f, 4 | 16u << 16);
    fwrite("data", 1, 4, f), put32(f, wn * 2), fwrite(wav, 2, wn, f), fclose(f);
    wn = 0;
}

#define S 0xFEu
/* "bur-y the light un-der the stone / sing to the moon, she walks a-lone" (ARPAbet) */
static const uint8_t LYR[] = {
    XP_B, XP_EH, S, XP_R, XP_IY, S, XP_DH, XP_AH, S, XP_L, XP_AY, XP_T, S, XP_AH, XP_N, S, XP_D, XP_ER, S,
    XP_DH, XP_AH, S, XP_S, XP_T, XP_OW, XP_N, S,
    XP_S, XP_IH, XP_NG, S, XP_T, XP_UW, S, XP_DH, XP_AH, S, XP_M, XP_UW, XP_N, S, XP_SH, XP_IY, S,
    XP_W, XP_AO, XP_K, XP_S, S, XP_AH, S, XP_L, XP_OW, XP_N, 0xFFu};
static const uint8_t MEL[16] = {64, 62, 60, 64, 65, 64, 62, 60, 64, 67, 69, 71, 69, 67, 64, 69};
static const uint8_t LEN8[16] = {2, 1, 1, 4, 1, 1, 2, 4, 2, 1, 1, 4, 2, 2, 1, 6};   /* eighths; a rest of 2 after 8 */
#define STEP_MS 333                                   /* (90 BPM, DIV 1/8) */

static track_t *T;
static uint32_t program(void)                         /* the melody as steps: a note, its ties; the rest; its length */
{
    uint32_t i, j, k = 0;
    memset(T->step, 0, sizeof T->step);
    for (i = 0; i < 16u; i++) {
        step_t *st = &T->step[k++];
        st->note[0] = MEL[i], st->n = 1, st->time = ST_NOTE, st->vel = 100;
        for (j = 1; j < LEN8[i]; j++)
            T->step[k++].time = ST_TIE;
        if (i == 7u)
            T->step[k++].time = ST_REST, T->step[k++].time = ST_REST;
    }
    while (k < 40u)
        T->step[k++].time = ST_REST;
    T->p[P_SLEN] = 40;
    return k;
}

static void words_of(const spk_t *s0, uint32_t nsent)   /* the sentences a fresh track sings, printed */
{
    static spk_t c;
    static uint16_t w[SPK_NW];
    uint32_t k, i, n;
    c = *s0;
    for (k = 0; k < nsent; k++) {
        n = sp_words(&c, w);
        printf("   ");
        for (i = 0; i < n; i++)
            if (w[i] >= 0xF000u)
                printf("%s", (w[i] & 7u) == 1u ? "," : (w[i] & 7u) == 3u ? "!" : (w[i] & 7u) == 4u ? " ..." : ".");
            else
                printf(" %s", LX_NAME[w[i]]);
        putchar(10);
    }
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    int seed = argc > 2 ? atoi(argv[2]) : 3;
    char path[512];
    uint32_t x;
    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    T = &trk[0];
    set_engine_of(T, 13), run_ms(300);
    song.g[G_BPM] = 90;
    {   /* (2026-12-04) a lyric written on the LYRIC page, from the bank, sung: LYRIC.wav */
        static const char *const L[4][8] = {{"THE", "CRIMSON", "WIZARD", "CLIMBED", "THE", "TOWER."},
                                            {"I", "HOLD", "THE", "BURNING", "STAFF,"}, {"AND", "THE", "COMETS", "FELL!"},
                                            {"SUMMON", "THE", "ARCANE", "FLOWER."}};
        uint32_t l, j, k;
        memset(ly_w, 0, sizeof ly_w);
        for (l = 0; l < 4u; l++)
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
            }
        apply_preset_to(T, 0), run_ms(100);
        T->p[P_E0] = TX_LYRIC;
        T->p[P_E1] = ST_SING, T->p[P_E3] = 4, T->p[P_E4] = 0, T->p[P_E5] = 10;
        T->p[P_SDIV] = 1, T->p[P_SGATE] = 127;
        spk_lyric = 0;
        spk_reset(spk_of(T), T->p);
        printf("LYRIC (written)"), putchar(10);
        words_of(spk_of(T), 4);
        run_ms(100);
        pk = 0;
        program();
        seq_start();
        rec(3 * 40 * STEP_MS + 200);
        seq_stop();
        rec(1500);
        snprintf(path, sizeof path, "%s/LYRIC.wav", dir);
        wsave(path);
    }
    for (x = TX_TALE; x <= TX_CUTUP; x++) {
        apply_preset_to(T, 0), run_ms(100);
        T->p[P_E0] = (int16_t)x, T->p[P_E7] = (int16_t)seed;
        T->p[P_E1] = ST_SING, T->p[P_E3] = 4, T->p[P_E4] = 0, T->p[P_E5] = 10;
        T->p[P_SDIV] = 1, T->p[P_SGATE] = 127;
        spk_lyric = 0;
        spk_reset(spk_of(T), T->p);
        printf("%s (seed %d)", LX_TXT[x], seed), putchar(10);
        words_of(spk_of(T), 5);
        run_ms(100);
        pk = 0;
        program();
        seq_start();
        rec(3 * 40 * STEP_MS + 200);
        seq_stop();
        rec(1500);
        snprintf(path, sizeof path, "%s/%s.wav", dir, LX_TXT[x]);
        wsave(path);
    }
    return 0;
}
