/* ESPER: each factory sound's level trim, Q12 (4096: as it plays), so every preset and kit is heard about as loud as
 * the others of its kind (written by tests/esper_loud.c table: BS.1770 loudness of a phrase of its kind, to its
 * kind's target). Index: ESPER_PTRIM[ESPER_PTRIM_OFS[engine] + preset]; a user preset's sound, or a preset past
 * an engine's row, takes ESPER_ETRIM[engine] (its presets' median). A new preset: run it again */
#define ESPER_PTRIM_ROWS 153
static const uint16_t ESPER_PTRIM_FILE[ESPER_PTRIM_ROWS ? ESPER_PTRIM_ROWS : 1] = {
    /* ANALOG */
    1979, 815, 4143, 889, 5756, 2930, 1746, 3326, 3873, 3010, 1157, 744,
    1415, 880, 2861, 3234, 3592, 1885, 940, 3499, 3009,
    /* - */
    /* PHASE */
    1276, 932, 657, 5701, 2811, 2450, 1575, 512, 3550, 921,
    /* LOFI */
    2070, 5575, 2005, 4033, 1818, 2241, 963, 2246,
    /* SAMPLE */
    1495, 1495, 5756, 5756, 1495, 1378, 1180, 5756, 1652,
    /* VOICE */
    512, 1330, 2609, 1126, 512, 512, 1795, 512, 1196, 1992,
    /* TRIO */
    5756, 2148, 2005, 5447, 879, 1065, 1541, 694, 2427, 2076, 4438, 1723,
    /* WHEEL */
    2508, 2754, 2186, 3776, 1876, 3310, 1583, 2135, 3078, 2911, 1287,
    /* GRAIN */
    2315, 2766, 2195, 1682, 2203, 1844,
    /* PHYS */
    1919, 5756, 5756, 5623, 5756, 5756, 4609, 4661, 5756, 5756, 5756, 4275,
    2285, 5756, 5756, 1782, 5572,
    /* DRUM */
    2736, 2781, 2997, 1920, 1932, 3988, 3135, 2668, 3156, 2059, 2887, 1367,
    2498, 2218,
    /* NOISE */
    1648, 1577, 3109, 3075, 1855, 5756, 1528, 5756, 1771,
    /* FM6 */
    2053, 2523, 4907, 3732, 2756, 5756, 5141, 5214, 3397, 3065, 1761, 1641,
    3372, 2712, 5248, 2642, 2283, 4438, 1579,
    /* - */
    /* GURDY */
    2459, 1160, 2446, 2100, 2389, 2153, 1600,
};
static const uint16_t ESPER_PTRIM_OFS_FILE[NENGINES + 1] = {0, 21, 21, 31, 39, 48, 58, 70, 81, 87, 104, 118, 127, 146, 146, 153};
static const uint16_t ESPER_ETRIM_FILE[NENGINES] = {2861, 4096, 1575, 2241, 1652, 1196, 1723, 2911, 2195, 5756, 2736, 1855, 2712, 4096, 2153};
#ifdef ESPER_TRIM_TOOL                  /* (tests/esper_loud.c: its own, to write) */
#define ESPER_PTRIM_N 512u
static uint16_t ESPER_PTRIM[ESPER_PTRIM_N], ESPER_PTRIM_OFS[NENGINES + 1], ESPER_ETRIM[NENGINES];
#else
#define ESPER_PTRIM ESPER_PTRIM_FILE
#define ESPER_PTRIM_OFS ESPER_PTRIM_OFS_FILE
#define ESPER_ETRIM ESPER_ETRIM_FILE
#endif
