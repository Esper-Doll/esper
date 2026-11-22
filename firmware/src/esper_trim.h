/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 181
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    2008, 824, 4122, 874, 5756, 2887, 1673, 3361, 3890, 2936, 1162, 742,
    1451, 871, 2985, 3112, 3572, 1925, 861, 3484, 2986, 4779, 1977, 2032,
    622, 2940, 5756,
    /* - */
    /* PHASE */
    1221, 891, 660, 5716, 2845, 2486, 1244, 512, 2587, 833,
    /* SOLMIZED */
    4168, 1226, 4276, 4078, 3735, 1135, 1081, 4346, 1783, 1840,
    /* SAMPLE */
    1533, 1533, 5756, 5756, 1533, 1378, 1179, 5756, 1671,
    /* CHOIR */
    512, 1306, 2601, 1091, 524, 561, 1722, 512, 1094, 2019, 512, 929,
    1710, 1762, 512, 729, 537,
    /* TRIO */
    5756, 2065, 2001, 5539, 889, 1073, 1511, 723, 2426, 2103, 4386, 1701,
    /* WHEEL */
    2551, 2772, 2178, 3565, 1862, 3362, 1575, 2141, 2933, 2638, 1323,
    /* GRAIN */
    2470, 2760, 2167, 1647, 2221, 1825,
    /* PHYS */
    2107, 5756, 5756, 5660, 5756, 5756, 4661, 3942, 5756, 5756, 5756, 4447,
    2845, 5756, 5756, 1646, 5756,
    /* DRUM */
    2723, 2780, 3015, 1956, 1779, 3976, 3001, 2667, 2919, 2089, 2876, 1385,
    2589, 2239,
    /* NOISE */
    1662, 1581, 3121, 2953, 1825, 5756, 1532, 5756, 1797,
    /* FM6 */
    2158, 2498, 4931, 3798, 2681, 5756, 4928, 5060, 3356, 3046, 1775, 1576,
    3329, 2793, 5274, 2514, 2569, 4559, 1562,
    /* VOICE */
    1560, 556, 2122, 1524, 877, 512, 893, 1294, 879, 1377, 560, 1087,
    512,
    /* GURDY */
    2518, 1231, 2430, 2026, 2276, 2070, 1646,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 27, 27, 37, 47, 56, 73, 85, 96, 102, 119, 133, 142, 161, 174, 181};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2940, 4096, 1244, 3735, 1671, 729, 1701, 2638, 2167, 5756, 2723, 1825, 2793, 893, 2070};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
