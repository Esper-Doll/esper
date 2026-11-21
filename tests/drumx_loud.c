/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * ESPER phase 2: DRUM-X's lanes, how loud each is heard (host), and the trims that even them out (eng_drumx_trim.h):
 *   cc -O1 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -o build/drumx_loud tests/drumx_loud.c -lm
 *   build/drumx_loud          the loudness of every lane of every kit, raw and trimmed; fails if a trimmed lane
 *                             strays more than 2 dB from its target
 *   build/drumx_loud table    the trims, as DX_TRIM's rows
 * Loudness: a hit through the engine's output stage (x1.25 into the soft knee, eng_drumx.c drum_render), K-weighted
 * (ITU-R BS.1770's two filters, at 44.1 kHz), the loudest 100 ms window's mean square, in dB; at MRPH 64 and 100
 * (the presets', DRUMX's among them), averaged. The targets: as a drum machine is mixed, the kick and the snare up front. */
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "felucca_tables.h"
#include "core.h"
#include "dsp.c"
#include "drumx_voice.c"
#include "eng_drumx_trim.h"

#define FSR 44100.0
static const char *LANE[8] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
static const char *KIT[] = {"CRYPT", "FURNC", "SEANC", "BONES", "RESON", "BOOM", "GLTCH", "MARCH", "LOCST", "DUST"};
/* the targets, dB from the reference */
static const double TARGET[8] = {0, -1, -2, -6, -5, -2, -4, -5};
#define REF_OFS (-5.0)                                  /* (the targets 5 dB under the reference: the quiet lanes up, the kicks down) */
/* ESPER (2026-11-21): the reference fixed at the old DRUM-X kick's -8.3 dB (the kits written anew are as loud as the
 * ones before them), and each part heard as eng_drumx.c drum_render plays it: STACK (A and B, each with its own sources,
 * SAW, at the part's A/B), its DRIVE, LAYER and BIT; at the top pads' A/B and the bottom pads' (leaning to B), averaged */
#define REF_DB (-8.3)
#define DK_SRC_BITS 0x6Fu

typedef struct { double b0, b1, b2, a1, a2, z1, z2; } bq_t;
static double bq(bq_t *f, double x)
{
    double y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}
/* BS.1770 K-weighting (the pre-filter and the RLB high-pass), designed at fs */
static void kweight(bq_t *s1, bq_t *s2)
{
    double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = tan(M_PI * f0 / FSR);
    double Vh = pow(10.0, G / 20.0), Vb = pow(Vh, 0.4996667741545416), a0 = 1.0 + K / Q + K * K;
    memset(s1, 0, sizeof *s1);
    memset(s2, 0, sizeof *s2);
    s1->b0 = (Vh + Vb * K / Q + K * K) / a0;
    s1->b1 = 2.0 * (K * K - Vh) / a0;
    s1->b2 = (Vh - Vb * K / Q + K * K) / a0;
    s1->a1 = 2.0 * (K * K - 1.0) / a0;
    s1->a2 = (1.0 - K / Q + K * K) / a0;
    f0 = 38.13547087602444;
    Q = 0.5003270373238773;
    K = tan(M_PI * f0 / FSR);
    a0 = 1.0 + K / Q + K * K;
    s2->b0 = 1.0;
    s2->b1 = -2.0;
    s2->b2 = 1.0;
    s2->a1 = 2.0 * (K * K - 1.0) / a0;
    s2->a2 = (1.0 - K / Q + K * K) / a0;
}

/* lane l of kit k at morph m, trimmed by tr (Q12): the loudest 100 ms, dB */
static double loud(uint32_t k, uint32_t l, int32_t m, int32_t tr)
{
    enum { N = 44100, W = 4410 };
    static double e[N + CTL];
    dx_voice_t v;
    int32_t y[CTL];
    bq_t s1, s2;
    uint32_t i, j;
    double best = 0, acc = 0;
    dx_voice_t vb;
    int32_t yb[CTL], ga, gb, nm, mr;
    const dx_kit_t *K = &DX_KITS[k];
    dx_lane_t la = K->lane[l], lb;
    memset(&v, 0, sizeof v);
    memset(&vb, 0, sizeof vb);
    kweight(&s1, &s2);
    dx_ln_cur = l;
    dx_lay[l] = K->lay[l];
    dx_drv[l] = K->drv[l] & 7u;
    la.mode = (uint8_t)((la.mode & 0x7Fu) | (K->drv[l] ? 0x80u : 0u));
    lb = la;
    lb.mode = (uint8_t)((lb.mode & ~DK_SRC_BITS) | (K->modeb[l] & DK_SRC_BITS));
    /* (m < 0: a top pad; else a bottom one, its alt stroke: eng_drumx.c DK_LEAN 112, DK_LEAN_TUNE 3, DK_LEAN_DECAY -10) */
    int32_t tu = m < 0 ? 0 : 3 * 16, dof = m < 0 ? 0 : -10;
    mr = m < 0 ? K->bal[l] : K->bal[l] + (128 - K->bal[l]) * 112 / 128;
    ga = mr <= 64 ? 4096 : (127 - mr) * 4096 / 63;      /* (eng_drumx.c drum_render's gains) */
    gb = mr >= 64 ? 4096 : mr * 4096 / 64;
    nm = (4096 << 12) / (4096 + (ga < gb ? ga : gb) / 2);
    ga = (ga * nm) >> 12, gb = (gb * nm) >> 12;
    dx_trigger(&v);
    dx_trigger(&vb);
    for (i = 0; i < N; i += CTL) {
        dx_saw_cur = (uint8_t)(K->saw[l] & 1u);
        if (ga) dx_run(&la, &v, 0, tu, dof, 0, 0, 0, 0, y, CTL); else memset(y, 0, sizeof y);
        dx_saw_cur = (uint8_t)((K->saw[l] >> 1) & 1u);
        if (gb) dx_run(&lb, &vb, 127, tu, dof, 0, 0, 0, 0, yb, CTL); else memset(yb, 0, sizeof yb);
        for (j = 0; j < CTL; j++) {
            y[j] = ((y[j] >> 2) * ga + (yb[j] >> 2) * gb) >> 10;
            if (K->bit[l]) {
                static const uint8_t SH[8] = {0, 4, 6, 8, 9, 10, 11, 12};
                uint32_t sh = SH[K->bit[l] & 7u];
                y[j] = y[j] < 0 ? -((-y[j]) >> sh << sh) : y[j] >> sh << sh;
            }
        }
        for (j = 0; j < CTL; j++) {
            int32_t s = (int32_t)((y[j] * (int64_t)tr) >> 12);
            double x = soft_knee(s + (s >> 2), 24000) / 32768.0;
            x = bq(&s2, bq(&s1, x));
            e[i + j] = x * x;
        }
    }
    for (i = 0; i < N; i++) {
        acc += e[i] - (i >= W ? e[i - W] : 0);
        if (acc > best)
            best = acc;
    }
    return 10.0 * log10(best / W + 1e-12);
}
static double loud2(uint32_t k, uint32_t l, int32_t tr) { return 0.5 * (loud(k, l, -1, tr) + loud(k, l, 1, tr)); }

int main(int argc, char **argv)
{
    uint32_t k, l;
    int fails = 0, table = argc > 1 && !strcmp(argv[1], "table");
    double ref = REF_DB;                               /* (the old DRUM-X kick, untrimmed) */
    if (table)
        printf("    /* drumx_loud table: K-weighted, as drum_render plays them, the reference at %.1f dB, the targets 5 dB under it */\n", ref);
    for (k = 0; k < DX_NKIT; k++) {
        if (table)
            printf("    {");
        else
            printf("%-6s", KIT[k]);
        for (l = 0; l < 8u; l++) {
            double raw = loud2(k, l, 4096), want = ref + REF_OFS + TARGET[l], now;
            if (table) {
                /* (iterated: the soft knee bends the loud ones) */
                int32_t t = 4096, it;
                for (it = 0; it < 6; it++) {
                    double got = loud2(k, l, t);
                    t = (int32_t)lround(t * pow(10.0, (want - got) / 20.0));
                    t = t < 512 ? 512 : t > 32767 ? 32767 : t;   /* (-18 .. +18 dB: y x t fits 32 bits) */
                }
                printf("%5d%s", (int)t, l < 7u ? "," : "");
                continue;
            }
            now = loud2(k, l, DX_TRIM[k][l]);
            printf("  %s %5.1f>%5.1f", LANE[l], raw - ref, now - ref);
            if (fabs(now - want) > 2.0) {
                printf("!");
                fails++;
            }
        }
        if (table)
            printf("},   /* %s */\n", KIT[k]);
        else
            printf("\n");
    }
    if (!table)
        printf("drumx_loud: %s\n", fails ? "FAIL" : "every lane within 2 dB of its target");
    return fails != 0;
}
