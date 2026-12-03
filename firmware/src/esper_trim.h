/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 216
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    1978, 809, 4117, 845, 5756, 2920, 1854, 3313, 3881, 2928, 1135, 711,
    1479, 999, 2982, 3183, 3564, 1895, 851, 3496, 2967, 4768, 1922, 2051,
    705, 3049, 5756, 2108, 2391, 4350, 2365,
    /* BLADE */
    684, 1523, 1842, 499, 554, 441, 511, 566, 496, 957, 999, 629,
    495, 515, 758,
    /* PHASE */
    1295, 896, 639, 5734, 2751, 2224, 1356, 412, 2571, 948, 3073, 591,
    /* SOLMIZED */
    4090, 1295, 4242, 3904, 3826, 1178, 1045, 4585, 1797, 1855,
    /* SAMPLE */
    1783, 1783, 1523, 1523, 1783, 843, 1673, 1523, 1607,
    /* CHOIR */
    475, 1265, 2603, 1162, 583, 562, 1588, 543, 1233, 2016, 485, 925,
    1624, 1765, 495, 748, 510,
    /* TRIO */
    5756, 2069, 2032, 5574, 884, 1089, 1547, 693, 2423, 2095, 4380, 1703,
    3231, 3863,
    /* WHEEL */
    2527, 2767, 2082, 3645, 1876, 3204, 1575, 2179, 2938, 2484, 1324, 2032,
    1319, 2897, 2483, 2033, 2001,
    /* CARNYX */
    2123, 1429, 2229, 2087, 2519, 2639, 955, 1636,
    /* PHYS */
    1981, 5756, 5756, 5324, 5756, 5756, 4691, 3874, 5756, 5756, 5756, 4785,
    1902, 5756, 5756, 1782, 4797, 955,
    /* DRUM */
    2704, 2756, 2786, 2050, 1675, 3979, 3095, 2708, 2978, 2000, 2843, 1386,
    2462, 2245,
    /* NOISE */
    1655, 1579, 3122, 2968, 1877, 4633, 1534, 4446, 1792, 3341,
    /* FM6 */
    2061, 2493, 4905, 3557, 2687, 5756, 5181, 4793, 3457, 3117, 1576, 1534,
    3259, 2851, 5217, 2452, 2606, 4626, 1457,
    /* VOICE */
    1669, 577, 2124, 1192, 889, 536, 860, 1400, 808, 1464, 555, 1085,
    502, 501, 1126,
    /* GURDY */
    2364, 1292, 2410, 2068, 2390, 2144, 1674,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 31, 46, 58, 68, 77, 94, 108, 125, 133, 151, 165, 175, 194, 209, 216};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2391, 566, 1356, 3826, 1607, 748, 2095, 2484, 2105, 4797, 2708, 3341, 2851, 889, 2144};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
