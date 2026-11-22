/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 183
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    2020, 796, 4190, 864, 5756, 2623, 1831, 3280, 3834, 2989, 1167, 713,
    1496, 877, 2774, 3174, 3572, 1980, 892, 3499, 3013, 4707, 1953, 2050,
    629, 2618, 5756,
    /* - */
    /* PHASE */
    1288, 880, 696, 5756, 2753, 2303, 1353, 512, 2562, 884,
    /* SOLMIZED */
    4182, 1279, 4418, 3937, 3850, 1155, 1053, 4576, 1787, 1766,
    /* SAMPLE */
    1582, 1582, 5756, 5756, 1582, 1404, 1152, 5756, 1586,
    /* CHOIR */
    512, 1326, 2605, 1104, 552, 535, 1664, 526, 1162, 2014, 512, 922,
    1551, 1783, 512, 710, 512,
    /* TRIO */
    5756, 2105, 1977, 5587, 893, 1093, 1551, 743, 2433, 2116, 4487, 1710,
    /* WHEEL */
    2574, 2749, 2215, 3481, 1887, 3490, 1585, 2092, 2904, 2498, 1330,
    /* GRAIN */
    2443, 2759, 2159, 1631, 2102, 1864,
    /* PHYS */
    2062, 5756, 5756, 5608, 5756, 5756, 4649, 4199, 5756, 5756, 5756, 4482,
    2477, 5756, 5180, 1834, 5546,
    /* DRUM */
    2741, 2796, 2780, 2045, 1629, 3976, 2748, 2704, 3050, 2056, 2879, 1358,
    2548, 2304,
    /* NOISE */
    1653, 1585, 3118, 3011, 1880, 5756, 1538, 5756, 1791,
    /* FM6 */
    2179, 2440, 4871, 3631, 2686, 5756, 4848, 5262, 3355, 3040, 1857, 1564,
    3225, 2738, 5282, 2510, 2529, 4586, 1541,
    /* VOICE */
    1666, 548, 2155, 1265, 891, 529, 845, 1400, 843, 1487, 561, 1055,
    512, 512, 1141,
    /* GURDY */
    2369, 1150, 2439, 2094, 2316, 2141, 1699,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 27, 27, 37, 47, 56, 73, 85, 96, 102, 119, 133, 142, 161, 176, 183};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2618, 4096, 1353, 3850, 1586, 710, 1710, 2498, 2102, 5546, 2741, 1880, 2738, 891, 2141};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
