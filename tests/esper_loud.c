/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: how loud each factory sound is heard, and the trims that bring every one to its kind's level (esper_trim.h):
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/esper_loud tests/esper_loud.c -lm
 *   build/esper_loud          every sound's loudness as it plays now (the trims in esper_trim.h)
 *   build/esper_loud table    measures them untrimmed, then writes the trims (stdout: esper_trim.h)
 * Each sound plays a phrase of its kind on track 1 (a kit: a two-bar groove on its pads) at the boot MASTER, from the
 * emulator's DAC output; the loudness is BS.1770's (K-weighted, 400 ms blocks, gated), in LUFS. The targets are the
 * mix's, as a band is: the drums and the bass in front, a lead on them, the pads and the textures under. The whole
 * set sits under the master limiter (fx.c LIM_T): a kit and a bass and a pad together hold it down only on peaks */
#define ESPER_TRIM_TOOL 1
#define ESPER_BENCH_MAIN esper_test_main
#include "esper_test.c"

static const double TARGET[CAT_N] = {-30, -28, -29, -32, -30, -30, -27, -33, -31};   /* - BASS LEAD PAD PLUCK KEYS DRUM FX OTHER */
#define TRIM_MIN 0.0625                                 /* -24 dB .. (the choirs' pads: -18 was not enough) */
#define TRIM_MAX 2.37                                   /* +7.5 dB (fx.c trk_lvl: LEVEL 127's at most) */

typedef struct { double b0, b1, b2, a1, a2, z1, z2; } bq_t;
static double bq(bq_t *f, double x)
{
    double y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}
static void kweight(bq_t *s1, bq_t *s2)
{
    double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = tan(M_PI * f0 / 44100.0);
    double Vh = pow(10.0, G / 20.0), Vb = pow(Vh, 0.4996667741545416), a0 = 1.0 + K / Q + K * K;
    memset(s1, 0, sizeof *s1), memset(s2, 0, sizeof *s2);
    s1->b0 = (Vh + Vb * K / Q + K * K) / a0, s1->b1 = 2.0 * (K * K - Vh) / a0, s1->b2 = (Vh - Vb * K / Q + K * K) / a0;
    s1->a1 = 2.0 * (K * K - 1.0) / a0, s1->a2 = (1.0 - K / Q + K * K) / a0;
    f0 = 38.13547087602444, Q = 0.5003270373238773, K = tan(M_PI * f0 / 44100.0), a0 = 1.0 + K / Q + K * K;
    s2->b0 = 1.0, s2->b1 = -2.0, s2->b2 = 1.0, s2->a1 = 2.0 * (K * K - 1.0) / a0, s2->a2 = (1.0 - K / Q + K * K) / a0;
}
#define LBLK 4410u                                      /* 100 ms: a 400 ms block is 4 of them */
#define LMAX 400u
static double lsub[LMAX];
static uint32_t nsub, lpos;
static double lacc;
static bq_t kl1, kl2, kr1, kr2;
static int32_t limmax;
static void lrend(uint32_t ms)
{
    uint32_t n = ms * 441u / 10u, k, m, j;
    for (k = 0; k < n; k += m) {
        m = n - k < 64u ? n - k : 64u;
        web_render(m);
        for (j = 0; j < m; j++) {
            double l = bq(&kl2, bq(&kl1, out_l[j])), r = bq(&kr2, bq(&kr1, out_r[j]));
            lacc += l * l + r * r;
            if (++lpos == LBLK) {
                if (nsub < LMAX)
                    lsub[nsub++] = lacc / LBLK;
                lacc = 0, lpos = 0;
            }
        }
        if (lim_env > limmax)
            limmax = lim_env;
    }
}
static void lreset(void)
{
    kweight(&kl1, &kl2), kweight(&kr1, &kr2);
    nsub = lpos = 0, lacc = 0, limmax = LIM_T;
}
static double lufs(void)                                /* BS.1770-4 integrated: -70 LUFS absolute, -10 relative gate */
{
    double bl[LMAX], s = 0, g;
    uint32_t i, nb = 0, c = 0;
    for (i = 0; i + 4u <= nsub; i++)
        bl[nb++] = (lsub[i] + lsub[i + 1] + lsub[i + 2] + lsub[i + 3]) / 4;
    for (i = 0; i < nb; i++)
        if (-0.691 + 10 * log10(bl[i] + 1e-20) > -70)
            s += bl[i], c++;
    if (!c)
        return -99;
    g = -0.691 + 10 * log10(s / c + 1e-20) - 10;
    s = 0, c = 0;
    for (i = 0; i < nb; i++)
        if (-0.691 + 10 * log10(bl[i] + 1e-20) > g)
            s += bl[i], c++;
    return c ? -0.691 + 10 * log10(s / c) : -99;
}
static void lkey(uint32_t n, uint32_t v) { web_smk_key(SMK_KEY_F3 + n, v); }
static const char *const GROOVE[8] = {"x.....x...x.....x.....x..x..x...", "....x.......x.......x.......x..x",
                                      "............x...............x...", "x.x.x.x.x.x...x.x.x.x.x.x.x.....",
                                      "............x.............x.....", "..............................xx",
                                      "...x.....x.....x...x.....x....x.", "x...............x...........x..."};
static void groove(void)                                /* two bars of 16ths at 120 */
{
    uint32_t s, ln, on;
    for (s = 0; s < 32u; s++) {
        for (ln = 0, on = 0; ln < 8u; ln++)
            if (GROOVE[ln][s] == 'x')
                web_smk_pad(ln, ln == 3u && (s & 2u) ? 80 : 108), on |= 1u << ln;
        lrend(25);
        for (ln = 0; ln < 8u; ln++)
            if ((on >> ln) & 1u)
                web_smk_pad(ln, 0);
        lrend(100);
    }
    lrend(600);
}
static void phrase(uint32_t cat)                        /* ~3 s, as the kind is played */
{
    static const uint8_t RIFF[8] = {0, 0, 12, 0, 3, 0, 10, 7}, ARP[8] = {0, 7, 12, 15, 12, 7, 3, 7};
    uint32_t i;
    if (cat == CAT_PAD || cat == CAT_FX) {
        lkey(0, 90), lkey(3, 90), lkey(7, 90);
        lrend(2400);
        lkey(0, 0), lkey(3, 0), lkey(7, 0);
        lrend(600);
    } else
        for (i = 0; i < 10u; i++) {
            uint32_t n = cat == CAT_BASS || cat == CAT_LEAD ? RIFF[i & 7] : ARP[i & 7];
            lkey(n, 100);
            lrend(cat == CAT_LEAD ? 240 : 180);
            lkey(n, 0);
            lrend(cat == CAT_LEAD ? 60 : 120);
        }
    lrend(300);
}
static double measure(uint32_t e, uint32_t k, uint32_t *cat)
{
    if (e == ENGI_DRUM) {                               /* (the kit: track 4's, its pads) */
        *cat = CAT_DRUM;
        apply_preset_to(&trk[3], k);
        run_ms(300);
        lreset();
        groove();
    } else {
        *cat = sound_cat(e, k);
        while (song.sel != 0u)
            tap(SMK_BTN_KNOB_BANK);
        select_engine(e);
        apply_preset_to(&trk[0], k);
        run_ms(300);
        lreset();
        phrase(*cat);
    }
    run_ms(1500);                                       /* (the tails out before the next) */
    return lufs();
}
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
int main(int argc, char **argv)
{
    static double got[NENGINES][256];
    static uint32_t gcat[NENGINES][256];
    int table = argc > 1 && !strcmp(argv[1], "table");
    uint32_t e, k, o = 0, pass;
    web_nor_erase();
    web_boot();
    run_ms(800);
    go_home();
    for (e = 0; e < NENGINES; e++) {                    /* the rows: one per preset, hidden ones too (stored numbers) */
        ESPER_PTRIM_OFS[e] = (uint16_t)o;
        for (k = 0; k < ENGINES[e]->npresets && o < ESPER_PTRIM_N; k++)
            ESPER_PTRIM[o++] = 4096;
        ESPER_ETRIM[e] = 4096;
    }
    ESPER_PTRIM_OFS[NENGINES] = (uint16_t)o;
    if (!table) {                                       /* as it plays now: the file's trims */
        memcpy(ESPER_PTRIM, ESPER_PTRIM_FILE, sizeof ESPER_PTRIM_FILE);
        memcpy(ESPER_PTRIM_OFS, ESPER_PTRIM_OFS_FILE, sizeof ESPER_PTRIM_OFS_FILE);
        memcpy(ESPER_ETRIM, ESPER_ETRIM_FILE, sizeof ESPER_ETRIM_FILE);
    }
    for (pass = 0; pass < (table ? 3u : 1u); pass++)    /* (a trim changes what DIST and the limiter do: measured again) */
        for (e = 0; e < NENGINES; e++) {
            const engine_t *en = ENGINES[e];
            if (!en->npresets || (e != ENGI_DRUM && !esper_eng_allowed(0, e)) || (e == ENGI_DIGITAL && !BOARD_SMK37))
                continue;
            if (e == ENGI_DRUM)
                while (song.sel != 3u)
                    tap(SMK_BTN_KNOB_BANK);
            else {
                while (song.sel != 0u)
                    tap(SMK_BTN_KNOB_BANK);
                select_engine(e);
            }
            run_ms(300);
            for (k = 0; k < en->npresets; k++) {
                uint32_t i = ESPER_PTRIM_OFS[e] + k;
                double l, t, g;
                if (e == ENGI_SAMPLE && preset_orig(en, k) != k)
                    continue;                           /* (an alias: its original's row; filled below) */
                l = measure(e, k, &gcat[e][k]);
                got[e][k] = l;
                if (!table) {
                    printf("%-7s %-13s %-5s %6.1f LUFS  (target %5.1f)  trim %+5.1f dB  limiter %4.1f dB%s\n", en->name,
                           en->presets[k].name, CAT_NAME[gcat[e][k]], l, TARGET[gcat[e][k]],
                           20 * log10(ESPER_PTRIM[i] / 4096.0), 20 * log10((double)limmax / LIM_T),
                           preset_hidden(en, k) ? "  (hidden)" : "");
                    continue;
                }
                t = TARGET[gcat[e][k]];
                g = ESPER_PTRIM[i] / 4096.0 * pow(10, (t - l) / 20);
                {                                       /* a peaky sound (a kit): no louder than the limiter lets it be
                                                         * alone, 1 dB of it at most (fx.c LIM_T) */
                    double cap = ESPER_PTRIM[i] / 4096.0 * LIM_T * 1.12 / limmax;
                    g = g > cap ? cap : g;
                }
                g = g < TRIM_MIN ? TRIM_MIN : g > TRIM_MAX ? TRIM_MAX : g;
                ESPER_PTRIM[i] = (uint16_t)lround(g * 4096);
                fprintf(stderr, "pass %u %-7s %-13s %6.1f -> trim %+5.1f dB\n", pass, en->name, en->presets[k].name, l,
                        20 * log10(g));
            }
            for (k = 0; k < en->npresets; k++)          /* the aliases: as their originals */
                ESPER_PTRIM[ESPER_PTRIM_OFS[e] + k] = ESPER_PTRIM[ESPER_PTRIM_OFS[e] + preset_orig(en, k)];
        }
    if (!table)
        return 0;
    for (e = 0; e < NENGINES; e++) {                    /* a user preset's sound: the engine's median */
        double v[256];
        uint32_t n = 0;
        for (k = 0; k < ENGINES[e]->npresets; k++)
            if (!preset_hidden(ENGINES[e], k))
                v[n++] = ESPER_PTRIM[ESPER_PTRIM_OFS[e] + k];
        qsort(v, n, sizeof v[0], cmpd);
        ESPER_ETRIM[e] = n ? (uint16_t)v[n / 2] : 4096;
    }
    printf("/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as\n"
           " * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its\n"
           " * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past\n"
           " * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */\n");
    printf("#define ESPER_PTRIM_ROWS %u\n", (unsigned)ESPER_PTRIM_OFS[NENGINES]);
    printf("static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {");
    for (e = 0; e < NENGINES; e++) {
        printf("\n    /* %s */", ENGINES[e]->name);
        for (k = ESPER_PTRIM_OFS[e]; k < ESPER_PTRIM_OFS[e + 1]; k++)
            printf("%s%u,", (k - ESPER_PTRIM_OFS[e]) % 12u ? " " : "\n    ", ESPER_PTRIM[k]);
    }
    printf("\n};\nstatic const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {");
    for (e = 0; e <= NENGINES; e++)
        printf("%u%s", ESPER_PTRIM_OFS[e], e < NENGINES ? ", " : "");
    printf("};\nstatic const uint16_t ESPER_ETRIM_FILE[NENGINES] = {");
    for (e = 0; e < NENGINES; e++)
        printf("%u%s", ESPER_ETRIM[e], e + 1 < NENGINES ? ", " : "");
    printf("};\n#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */\n"
           "#define ESPER_PTRIM_N 512u\n"
           "static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];\n"
           "#else\n#define ESPER_PTRIM ESPER_PTRIM_FILE\n#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE\n"
           "#define ESPER_ETRIM ESPER_ETRIM_FILE\n#endif\n");
    return 0;
}
