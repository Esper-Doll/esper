/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 172
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    2014, 770, 4125, 882, 5756, 2840, 1781, 3368, 3903, 2967, 1201, 719,
    1358, 863, 3014, 3140, 3597, 1992, 872, 3496, 2976,
    /* - */
    /* PHASE */
    1252, 848, 672, 5660, 2707, 2324, 1265, 512, 2569, 922,
    /* LOFI */
    2032, 5577, 2010, 4025, 1814, 2183, 1025, 2155,
    /* SAMPLE */
    1490, 1490, 5756, 5756, 1490, 1380, 1140, 5756, 1687,
    /* CHOIR */
    512, 1375, 2601, 1147, 574, 555, 1723, 512, 1289, 2017, 512, 923,
    1651, 1755, 512, 735, 552,
    /* TRIO */
    5756, 2123, 2000, 5594, 894, 1071, 1608, 745, 2412, 2070, 4476, 1696,
    /* WHEEL */
    2540, 2761, 2156, 3827, 1881, 3221, 1544, 2042, 2922, 2581, 1313,
    /* GRAIN */
    2247, 2722, 2178, 1786, 2052, 1822,
    /* PHYS */
    1942, 5756, 5756, 5756, 5756, 5756, 4670, 4036, 5756, 5756, 5756, 4255,
    2337, 5756, 5756, 1757, 5671,
    /* DRUM */
    2718, 2766, 2761, 2077, 1656, 3983, 3090, 2718, 2996, 2007, 2861, 1386,
    2460, 2240,
    /* NOISE */
    1661, 1579, 3124, 2958, 1823, 5756, 1543, 5756, 1796,
    /* FM6 */
    1852, 2493, 4844, 3512, 2837, 5756, 5277, 5182, 3456, 3061, 1763, 1566,
    3304, 2765, 5273, 2521, 2544, 4603, 1542,
    /* VOICE */
    1541, 512, 2162, 1546, 887, 512, 910, 1447, 856, 1221, 562, 1048,
    /* GURDY */
    2525, 1163, 2434, 2018, 2345, 2029, 1720,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 21, 21, 31, 39, 48, 65, 77, 88, 94, 111, 125, 134, 153, 165, 172};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2976, 4096, 1265, 2155, 1687, 735, 1696, 2581, 2052, 5756, 2718, 1823, 2765, 1048, 2029};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
