/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 208
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    2025, 812, 4170, 865, 5702, 2821, 1745, 3284, 3833, 2972, 1203, 696,
    1397, 950, 2892, 3137, 3564, 1969, 854, 3503, 3065, 4753, 1968, 2048,
    709, 2555, 5756, 1802, 2342, 4344, 2597,
    /* BLADE */
    2470, 1116, 1314, 2381, 980, 1006, 1467, 1033, 1539, 822, 1159, 2341,
    946,
    /* PHASE */
    1248, 895, 676, 5683, 2875, 2478, 1460, 448, 2566, 900, 2951, 664,
    /* SOLMIZED */
    4091, 1265, 4468, 4053, 3715, 1095, 1078, 4134, 1780, 1949,
    /* SAMPLE */
    1520, 1520, 5756, 5756, 1520, 1387, 1193, 5756, 1644,
    /* CHOIR */
    451, 1281, 2602, 1166, 423, 543, 1696, 533, 1120, 2017, 460, 932,
    1591, 1707, 571, 744, 502,
    /* TRIO */
    5756, 2098, 2031, 5589, 886, 1111, 1523, 742, 2427, 2165, 4411, 1756,
    3280, 3867,
    /* WHEEL */
    2558, 2747, 2164, 3588, 1887, 3467, 1642, 2116, 2826, 2699, 1335,
    /* GRAIN */
    2388, 2763, 2158, 1643, 2055, 1942, 4740, 5427,
    /* PHYS */
    2072, 5756, 5756, 4873, 5756, 5756, 4623, 4062, 5756, 5756, 5756, 4608,
    3009, 5756, 5756, 1823, 5089, 1032,
    /* DRUM */
    2735, 2777, 2870, 1981, 1707, 3987, 2677, 2750, 3131, 2048, 2879, 1362,
    2454, 2235,
    /* NOISE */
    1649, 1583, 3121, 3022, 1851, 4656, 1541, 4444, 1800, 3376,
    /* FM6 */
    2262, 2425, 4914, 3736, 2819, 5756, 5154, 5046, 3324, 3038, 1939, 1611,
    3099, 2785, 5112, 2522, 2735, 4557, 1605,
    /* VOICE */
    1663, 552, 2146, 1223, 887, 523, 871, 1404, 838, 1480, 568, 1068,
    511, 507, 1141,
    /* GURDY */
    2460, 1155, 2459, 2023, 2247, 2021, 1694,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 31, 44, 56, 66, 75, 92, 106, 117, 125, 143, 157, 167, 186, 201, 208};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2555, 1159, 1460, 3715, 1644, 744, 2165, 2699, 2158, 5089, 2735, 3376, 2785, 887, 2023};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
