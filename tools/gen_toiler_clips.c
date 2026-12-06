/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER companion: the Toiler's dollhouse, recorded from the firmware itself (firmware/src/esper_house.c, run natively
 * through the emulator build as the test bench does) for the phone. Each room x activity is played for CLIP_MS and its
 * floor (the 120-wide strip of the house around her room) kept as palette indices, so the phone colours it with any
 * ESPER theme as the keyboard does (esper_house.c dh_palette). Output (stdout), all little-endian:
 *   "TOIL" u8 1, u8 W, u8 H, u8 nclips, u16 step_ms; per clip: u8 room, u8 act, u16 frames, u32 data offset
 *   per clip data: frame 0 as W*H bytes, then per frame: records (u16 skip, u8 n, n bytes) ending with skip 0xFFFF
 *   cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/gen_toiler_clips tools/gen_toiler_clips.c -lm && build/gen_toiler_clips | gzip -9 > web/esper/art/toiler.bin.gz */
#include "../web/emu/felucca_web.c"
#define CLIP_MS 12000u
#define CW DH_W
#define CH 52
static uint8_t prev[CH][CW], cur[CH][CW];
static uint8_t out[1 << 24];
static uint32_t on;
static void put8(uint32_t v) { out[on++] = (uint8_t)v; }
static void put16(uint32_t v) { put8(v), put8(v >> 8); }
static void put32(uint32_t v) { put16(v), put16(v >> 16); }
static void grab(void)
{
    int32_t y, x;
    for (y = 0; y < CH; y++)
        for (x = 0; x < CW; x++)
            cur[y][x] = (dh_buf[y][x >> 1] >> ((x & 1) * 4)) & 15u;
}
int main(void)
{
    uint32_t r, a, n = 0, hdr, k, f;
    for (r = 0; r < DHR_N; r++)
        n += DH_NACT[r];
    memcpy(out, "TOIL", 4), on = 4;
    put8(1), put8(CW), put8(CH), put8(n), put16(DH_STEP);
    hdr = on, on += n * 8u;
    k = 0;
    for (r = 0; r < DHR_N; r++)
        for (a = 0; a < DH_NACT[r]; a++, k++) {
            uint32_t nf = CLIP_MS / DH_STEP, at = on, now = 1000u;
            int32_t top = dh_ry(r) - 2;
            memset(&dh, 0, sizeof dh);
            dh.on = DH_IDLE, dh.room = (uint8_t)r, dh.open = dh.tick = 0;
            dh_begin(now, a);
            dh.dur = 0x7FFFFFFFu;                    /* (no moving on: one activity a clip) */
            dh.cam = top * 256;
            for (f = 0; f < nf; f++, now += DH_STEP) {
                int32_t y, x;
                dh_step(now);
                dh_top = top;
                dh_draw(now);
                grab();
                if (!f) {
                    for (y = 0; y < CH; y++)
                        for (x = 0; x < CW; x++)
                            put8(cur[y][x]);
                } else {
                    uint32_t i = 0, last = 0, N = CW * CH;
                    const uint8_t *c = &cur[0][0], *p = &prev[0][0];
                    while (i < N) {
                        uint32_t j;
                        if (c[i] == p[i]) { i++; continue; }
                        j = i;
                        while (j < N && j - i < 255u && (c[j] != p[j] || (j + 1 < N && c[j + 1] != p[j + 1])))
                            j++;
                        while (i - last > 65534u)        /* (never: a frame is 6240 pixels) */
                            ;
                        put16(i - last), put8(j - i);
                        for (; i < j; i++)
                            put8(c[i]);
                        last = i;
                    }
                    put16(0xFFFFu);
                }
                memcpy(prev, cur, sizeof cur);
            }
            out[hdr + k * 8u] = (uint8_t)r, out[hdr + k * 8u + 1] = (uint8_t)a;
            out[hdr + k * 8u + 2] = (uint8_t)nf, out[hdr + k * 8u + 3] = (uint8_t)(nf >> 8);
            out[hdr + k * 8u + 4] = (uint8_t)at, out[hdr + k * 8u + 5] = (uint8_t)(at >> 8);
            out[hdr + k * 8u + 6] = (uint8_t)(at >> 16), out[hdr + k * 8u + 7] = (uint8_t)(at >> 24);
        }
    fwrite(out, 1, on, stdout);
    fprintf(stderr, "toiler: %u clips, %u bytes\n", n, on);
    return 0;
}
