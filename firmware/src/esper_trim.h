/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 195
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    1989, 827, 4118, 857, 5756, 2885, 1826, 3313, 3746, 2893, 1148, 719,
    1399, 983, 2948, 3182, 3564, 1954, 870, 3495, 2967, 4769, 1936, 2030,
    711, 2829, 5756, 2074, 2405, 4420, 2556,
    /* - */
    /* PHASE */
    1216, 873, 649, 5709, 2743, 2527, 1350, 438, 2566, 872, 3036, 571,
    /* SOLMIZED */
    4163, 1236, 4395, 3913, 3910, 1185, 1054, 4496, 1746, 1897,
    /* SAMPLE */
    1545, 1545, 5756, 5756, 1545, 1359, 1183, 5756, 1633,
    /* CHOIR */
    464, 1248, 2603, 1174, 561, 556, 1580, 546, 1220, 2016, 501, 931,
    1588, 1784, 480, 729, 522,
    /* TRIO */
    5756, 2069, 2003, 5530, 880, 1114, 1532, 726, 2432, 2119, 4381, 1702,
    3231, 3858,
    /* WHEEL */
    2531, 2788, 2072, 3613, 1887, 3140, 1523, 2113, 2974, 2468, 1325,
    /* GRAIN */
    2456, 2710, 2063, 1732, 2160, 1988, 5203, 5207,
    /* PHYS */
    1983, 5756, 5756, 5756, 5756, 5756, 4689, 3611, 5756, 5756, 5756, 4153,
    2316, 5756, 5756, 1770, 5133, 956,
    /* DRUM */
    2703, 2757, 2777, 2050, 1669, 3979, 3090, 2715, 2982, 2004, 2843, 1386,
    2460, 2248,
    /* NOISE */
    1649, 1580, 3125, 2965, 1867, 4630, 1541, 4447, 1794, 3341,
    /* FM6 */
    2163, 2498, 4892, 3664, 2688, 5756, 5290, 5061, 3463, 3117, 1599, 1573,
    3086, 2822, 5221, 2459, 2816, 4626, 1568,
    /* VOICE */
    1672, 574, 2127, 1186, 888, 531, 863, 1403, 835, 1461, 559, 1071,
    505, 496, 1115,
    /* GURDY */
    2375, 1289, 2407, 2072, 2343, 2134, 1670,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 31, 31, 43, 53, 62, 79, 93, 104, 112, 130, 144, 154, 173, 188, 195};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2556, 4096, 1350, 3910, 1633, 729, 2119, 2468, 2160, 5133, 2715, 3341, 2822, 888, 2134};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
