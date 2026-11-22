/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 175
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    1998, 839, 4168, 861, 5756, 2775, 1732, 3286, 3799, 2898, 1127, 708,
    1486, 894, 2932, 3118, 3559, 1916, 817, 3492, 3015,
    /* - */
    /* PHASE */
    1273, 933, 663, 5643, 2805, 2316, 1316, 512, 2572, 900,
    /* SOLMIZED */
    4196, 1312, 4425, 3945, 3774, 1178, 1037, 4352, 1775, 1896,
    /* SAMPLE */
    1518, 1518, 5756, 5756, 1518, 1340, 1172, 5756, 1668,
    /* CHOIR */
    512, 1245, 2601, 1168, 512, 558, 1518, 546, 1212, 2012, 512, 931,
    1649, 1736, 512, 728, 525,
    /* TRIO */
    5756, 2098, 2024, 5568, 884, 1098, 1579, 702, 2408, 2097, 4418, 1697,
    /* WHEEL */
    2524, 2768, 2156, 3773, 1886, 3100, 1590, 2042, 3028, 2816, 1327,
    /* GRAIN */
    2495, 2737, 2186, 1726, 2131, 1855,
    /* PHYS */
    2155, 5756, 5756, 5285, 5756, 5756, 4683, 4401, 5756, 5756, 5756, 4273,
    2336, 5756, 5743, 1631, 5756,
    /* DRUM */
    2726, 2776, 2659, 2017, 1621, 3993, 2961, 2675, 3035, 2066, 2876, 1381,
    2453, 2242,
    /* NOISE */
    1673, 1577, 3124, 3010, 1814, 5756, 1551, 5756, 1784,
    /* FM6 */
    2047, 2412, 4917, 3572, 2806, 5756, 5190, 4888, 3362, 3036, 1936, 1579,
    3287, 2798, 5276, 2529, 2523, 4584, 1531,
    /* VOICE */
    1562, 549, 2118, 1566, 871, 512, 886, 1294, 868, 1374, 559, 1087,
    512,
    /* GURDY */
    2527, 1325, 2441, 2008, 2378, 2040, 1671,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 21, 21, 31, 41, 50, 67, 79, 90, 96, 113, 127, 136, 155, 168, 175};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2932, 4096, 1316, 3774, 1668, 728, 1697, 2816, 2131, 5756, 2675, 1814, 2798, 886, 2040};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
