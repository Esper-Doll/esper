/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: each DRUM-X lane's trim (Q12, 4096 = as the kit has it), kit by kit in DX_KITS's order: the lanes evened
 * out, the kick and the snare up front (tests/drumx_loud.c: "build/drumx_loud table" writes the rows, plain
 * "build/drumx_loud" checks them) */
static const uint16_t DX_TRIM[9][8] = {
    /* drumx_loud table: K-weighted, the reference (the DRUM-X kick) at -8.3 dB, the targets 5 dB under it */
    { 2303, 7221, 6844,13513, 4576, 2039, 5036, 3688},   /* DRUMX */
    { 1723, 4626, 5335,15936, 4256, 1927, 5659, 3688},   /* 909 */
    { 1805,13379, 9387,10231, 2780, 1734, 4981, 2476},   /* 808 */
    { 3410,32767,17756,12694, 4231, 3200, 7354, 4906},   /* LOFI */
    { 1386, 6235, 3768,10543, 3710, 1202, 6846, 3930},   /* INDUS */
    { 3173, 9953,10847, 9000, 2413, 2055, 4421, 3432},   /* ACOUS */
    { 1931, 7654, 8495, 9511, 2521, 1856, 3792, 2992},   /* DUB */
    { 1448, 6157, 5084,16308, 4557, 1866, 6481, 3946},   /* TECHN */
    { 2465, 8980, 5084, 9146, 2852, 2092, 5454, 3688},   /* BREAK */
};
