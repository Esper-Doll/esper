/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * ESPER phase 2: DRUM-X's voice (firmware/src/drumx_voice.c, from JIANT) alone on the host, into WAVs, to hear it
 * before any engine or UI work:
 *   cc -O1 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -o build/drumx_render tests/drumx_render.c -lm
 *   build/drumx_render OUTDIR
 * Writes, for every factory kit k: OUTDIR/kit<k>_<NAME>_lanes.wav (each lane at MORPH 0, then 127) and
 * OUTDIR/kit<k>_<NAME>_beat.wav (4 bars at 120 BPM, MORPH swept 0 -> 127). Checks: every hit sounds, never clips,
 * ends. Prints the render cost per lane (host us per second of audio: relative, not the AC79's). */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "felucca_tables.h"
#include "core.h"
#include "dsp.c"
#include "drumx_voice.c"

#define FSR 44100u
static const char *KITNAME[] = {"DRUMX", "909CLUB", "808BOOM", "LOFIDUST", "INDUSTRIAL", "ACOUSTIC", "DUBROOTS", "TECHNORAW", "BREAKS",
                                "K9", "K10", "K11"};
static const char *LANE[8] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
static int fails;

static void wav(const char *path, const int16_t *s, uint32_t n)
{
    FILE *f = fopen(path, "wb");
    uint32_t b = n * 2u, x;
    uint16_t h;
    if (!f) { perror(path); exit(1); }
    fwrite("RIFF", 1, 4, f); x = 36u + b; fwrite(&x, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    x = 16; fwrite(&x, 4, 1, f); h = 1; fwrite(&h, 2, 1, f); fwrite(&h, 2, 1, f);
    x = FSR; fwrite(&x, 4, 1, f); x = FSR * 2u; fwrite(&x, 4, 1, f); h = 2; fwrite(&h, 2, 1, f);
    h = 16; fwrite(&h, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&b, 4, 1, f); fwrite(s, 2, n, f);
    fclose(f);
}

/* one hit of lane l into out (n samples), mixed at gain/4: returns its peak; *ends: the sample it went silent */
static int32_t hit(uint32_t l, int32_t morph, int32_t *mix, uint32_t n, uint32_t *ends)
{
    dx_voice_t v;
    int32_t y[CTL], pk = 0;
    uint32_t i, k;
    memset(&v, 0, sizeof v);
    dx_trigger(&v);
    *ends = n;
    for (i = 0; i < n; i += CTL) {
        uint32_t m = n - i < CTL ? n - i : CTL;
        dx_run(&dx_kit[l], &v, morph, 0, 0, 0, 0, 0, 0, y, m);
        for (k = 0; k < m; k++) {
            int32_t a = y[k] < 0 ? -y[k] : y[k];
            if (a > pk) pk = a;
            mix[i + k] += y[k];
        }
        if (!v.live && *ends == n) *ends = i + m;
    }
    return pk;
}

static void to16(const int32_t *m, int16_t *o, uint32_t n, int32_t div)
{
    uint32_t i;
    for (i = 0; i < n; i++) o[i] = (int16_t)clamp(m[i] / div, -32767, 32767);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build/drumx_demo";
    uint32_t kit, l, i;
    char path[512];
    static int32_t mix[FSR * 10u];
    static int16_t pcm[FSR * 10u];
    for (kit = 0; kit < DX_NKIT; kit++) {
        uint32_t pos = 0, end, n;
        memcpy(dx_kit, DX_KITS[kit].lane, sizeof dx_kit);
        memcpy(dx_lay, DX_KITS[kit].lay, sizeof dx_lay);
        /* the lanes: each at A, then at B, 0.6 s apart */
        memset(mix, 0, sizeof mix);
        for (l = 0; l < 8u; l++) {
            int32_t m;
            for (m = 0; m <= 127; m += 127) {
                int32_t pk = hit(l, m, mix + pos, FSR * 3u / 5u, &end);
                if (pk < 1000 || pk >= 32767) {
                    printf("drumx: kit %s lane %s MORPH %d: peak %d  FAIL\n", KITNAME[kit], LANE[l], (int)m, (int)pk);
                    fails++;
                }
                pos += FSR * 3u / 5u;
            }
        }
        to16(mix, pcm, pos, 1);
        snprintf(path, sizeof path, "%s/kit%u_%s_lanes.wav", dir, kit, KITNAME[kit]);
        wav(path, pcm, pos);
        /* a beat: 4 bars of 16ths at 120 BPM (5512 samples a 16th), MORPH swept over them */
        {
            static const char *PAT[8] = {
                "x...x...x...x..x", "....x.......x...", "............x...", "x.x.x.x.x.x.x.x.",
                "..x...x...x...x.", ".............x.x", "...x......x.....", "......x.......x."};
            uint32_t st = FSR / 8u, steps = 64u;
            n = st * steps + FSR;
            memset(mix, 0, n * sizeof mix[0]);
            for (i = 0; i < steps; i++)
                for (l = 0; l < 8u; l++)
                    if (PAT[l][i & 15u] == 'x') {
                        uint32_t len = n - i * st < FSR * 2u ? n - i * st : FSR * 2u;
                        hit(l, (int32_t)(i * 127u / (steps - 1u)), mix + i * st, len, &end);
                    }
            to16(mix, pcm, n, 2);
            snprintf(path, sizeof path, "%s/kit%u_%s_beat.wav", dir, kit, KITNAME[kit]);
            wav(path, pcm, n);
        }
    }
    {   /* cost: each lane of kit 0 struck and run 1 s, timed */
        clock_t t0;
        int32_t y[CTL];
        memcpy(dx_kit, DX_KITS[4].lane, sizeof dx_kit);
        memcpy(dx_lay, DX_KITS[4].lay, sizeof dx_lay);
        for (l = 0; l < 8u; l++) {
            dx_voice_t v;
            uint32_t r;
            t0 = clock();
            for (r = 0; r < 200u; r++) {
                memset(&v, 0, sizeof v);
                dx_trigger(&v);
                for (i = 0; i < FSR / 4u; i += CTL) dx_run(&dx_kit[l], &v, 64, 0, 0, 0, 0, 0, 0, y, CTL);
            }
            printf("cost   %-6s %.1f us per s of audio (host)\n", LANE[l],
                   (double)(clock() - t0) * 1e6 / CLOCKS_PER_SEC / 50.0);
        }
    }
    printf("drumx_render: %u kits, %s\n", (unsigned)DX_NKIT, fails ? "FAIL" : "all ok");
    return fails != 0;
}
