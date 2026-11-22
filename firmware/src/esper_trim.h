/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 165
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    2028, 817, 4196, 896, 5756, 2816, 1679, 3280, 3822, 2880, 1174, 700,
    1389, 930, 2945, 3151, 3537, 1935, 884, 3474, 2997,
    /* - */
    /* PHASE */
    1233, 938, 675, 5703, 2774, 2286, 1523, 512, 2566, 924,
    /* LOFI */
    2107, 5603, 2014, 3999, 1808, 2145, 954, 2035,
    /* SAMPLE */
    1438, 1438, 5756, 5756, 1438, 1370, 1162, 5756, 1682,
    /* CHOIR */
    512, 1298, 2612, 1201, 512, 512, 1809, 586, 1135, 2009,
    /* TRIO */
    5756, 2072, 2018, 5703, 884, 1146, 1599, 724, 2474, 2131, 4374, 1789,
    /* WHEEL */
    2566, 2743, 2156, 3731, 1876, 3251, 1519, 2100, 3166, 2693, 1338,
    /* GRAIN */
    2352, 2731, 2176, 1698, 2162, 1875,
    /* PHYS */
    2116, 5756, 5756, 5756, 5756, 5756, 4682, 3383, 5756, 5756, 5756, 4632,
    2151, 5756, 5756, 1754, 5326,
    /* DRUM */
    2728, 2741, 3012, 1951, 1754, 3994, 3035, 2801, 3223, 2086, 2888, 1390,
    2446, 2289,
    /* NOISE */
    1656, 1573, 3117, 3021, 1809, 5756, 1525, 5756, 1786,
    /* FM6 */
    1803, 2425, 4940, 3642, 2797, 5756, 5295, 5418, 3283, 3084, 2067, 1598,
    3239, 2928, 5156, 2482, 2487, 4558, 1497,
    /* VOICE */
    1590, 527, 2134, 1735, 896, 550, 1003, 1617, 830, 1270, 608, 1133,
    /* GURDY */
    2444, 1272, 2442, 2027, 2314, 2158, 1668,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 21, 21, 31, 39, 48, 58, 70, 81, 87, 104, 118, 127, 146, 158, 165};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2945, 4096, 1523, 2035, 1682, 1135, 1789, 2693, 2162, 5756, 2741, 1809, 2928, 1133, 2158};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
