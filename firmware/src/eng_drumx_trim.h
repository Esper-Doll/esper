/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: each DRUM-X lane's trim (Q12, 4096 = as the kit has it), kit by kit in DX_KITS's order: the lanes evened
 * out, the kick and the snare up front (tests/drumx_loud.c: "build/drumx_loud table" writes the rows, plain
 * "build/drumx_loud" checks them) */
static const uint16_t DX_TRIM[10][8] = {
    /* drumx_loud table: K-weighted, as drum_render plays them, the reference at -8.3 dB, the targets 5 dB under it */
    { 3186, 4699, 5988,11307, 3645, 3281, 6497, 2123},   /* CRYPT */
    { 1925, 1731, 6131, 5099, 1696, 1055, 2346, 1008},   /* FURNC */
    { 3390, 5474,16396,11222, 2839, 1581, 1668,  779},   /* SEANC */
    { 4835,12677,32767,19624, 9185, 5567, 5782, 7673},   /* BONES */
    { 7142,16261,18255,23261,13165,11218,11781,11951},   /* RESON */
    { 1639, 5346, 8228, 8435, 2381, 1785, 5984, 2308},   /* BOOM */
    { 3134, 7147, 8599, 9984, 3078, 1608, 9282, 4393},   /* GLTCH */
    { 3989, 7240,11766,10575, 2264, 2264, 9162, 1713},   /* MARCH */
    { 2499, 6562, 9735, 9576, 2331, 3833, 5448, 2646},   /* LOCST */
    { 4791,30677,32767,12374, 4459, 3730, 6780, 5206},   /* DUST */
};
