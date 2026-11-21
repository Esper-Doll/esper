/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: each DRUM-X lane's trim (Q12, 4096 = as the kit has it), kit by kit in DX_KITS's order: the lanes evened
 * out, the kick and the snare up front (tests/drumx_loud.c: "build/drumx_loud table" writes the rows, plain
 * "build/drumx_loud" checks them) */
static const uint16_t DX_TRIM[10][8] = {
    /* drumx_loud table: K-weighted, as drum_render plays them, the reference at -8.3 dB, the targets 5 dB under it */
    { 5670, 5353, 6036,11451, 3447, 4093, 6707, 1263},   /* CRYPT */
    { 2226, 1834, 6994, 5882, 2077, 1056, 7201,  851},   /* FURNC */
    { 4693, 6102,17747,10747, 2318, 1543, 1765,  775},   /* SEANC */
    { 6862,20823,32767,17899, 9080, 6190, 6178, 5876},   /* BONES */
    {15667,25647,19222,25924,16158,29837,16656,20482},   /* RESON */
    { 1568, 5642, 6520,10745, 2699, 1778, 6618, 3015},   /* BOOM */
    { 3684, 7715, 9601, 9835, 3150, 1791,32767, 4094},   /* GLTCH */
    { 7265,10389,13415,11052, 2510, 2300,10026, 1755},   /* MARCH */
    { 3075, 7305, 6609, 6434, 1724, 4178,14026, 3128},   /* LOCST */
    {12953,31871,30440,14941, 5484, 3987, 7665, 4068},   /* DUST */
};
