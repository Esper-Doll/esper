/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER (SMK-37 Pro, 2026-11-22): BLADE, an electric guitar that wants to scream (engine 1: DIGITAL's place, which
 * ESPER never offered; its sounds are BLADE's here, nothing converts them to FM6). From the float prototype
 * (ESPER session\blade-demo\blade.c), in fixed point.
 *
 * v5 (2026-11-24): ONE GUITAR A PART. Six strings in standard tuning (E A D G B E) are the part's; the keys held are
 * the fretting hand, the strum the other one. A string sounds one note at a time, so the next chord takes the
 * strings it needs from the last, and the strings it doesn't need are muted, as a guitarist's hand lifts.
 *
 *   strings : a Karplus-Strong loop each (as long as its open note, and two semitones more: bends, a vibrato under
 *             it), 16-bit Q13: a one-pole loss, a stiffness all-pass (stretched partials), the pluck's twang (1-2 %
 *             sharp at the attack, settling), a noise burst a period long as the pick (PICK: its brightness). Each
 *             string a few cents off true, as a real neck's intonation is. Released, fingers mute it and the amp
 *             hears a soft chuck. Soft notes are palm-muted
 *   STRINGS : how the keys are fretted. SINGLE one string a key (a line: the string nearest the hand), UNISON two
 *             (the same note on two strings), PWR 2 / PWR 3 a power chord (root, fifth / and octave) a key, low on
 *             the neck; 4 STR, 5 STR, 6 STR: a chord across that many strings (the root on the bass string, the
 *             others the chord's tones in a hand's reach of four frets, open strings where they fit, a string with
 *             none of them muted). The chord is the keys held; one key alone is the triad of the track's scale on it
 *             (SCL: ROOT, SCALE). The keys' register picks the neck position: low keys open chords, high ones barres
 *             up the neck
 *   combs   : read off the string's own line: where the pick strikes (PICK: near the bridge as it sharpens) and
 *             where the pickup sits (TONE: neck .. bridge) take their harmonics away
 *   BLOOM   : a held note feeds back: its own saturated sound, through a resonator at its octave, back into the
 *             string, growing the longer it is held: it sustains, then howls up into the harmonic
 *   amp     : the pickup's resonance, the pre-emphasis (tighter lows as it is driven), the shaper: TUBE
 *             (asymmetric, two soft stages), FUZZ (hard, square, it sputters out), RECTIFY (an octave fuzz: full-wave
 *             after a soft preamp, the note kept under it; its bloom rounds off softer), the power section's sag,
 *             BITE (presence: with TONE)
 *             LEAD (2026-11-23: a mid hump into the drive, the lows thinned, even diodes then the tube: a lead's sing)
             (2026-11-25) HEX: evil but sharp: the lows cut tight before it, hard and a little lopsided, gated shut
             between notes, a square an octave down growling under it. GLASS: slick and clean: GAIN only leans on
             it, a soft knee that squeezes it even, it barely breaks. VELVET: slick, smooth: the highs rounded before
             it, symmetric and warm, a long sustain (not crunchy)
 *   STRUM   : the hand. 0 .. 80 ms from string to string, then 110 .. 250 ms: a slow harp roll; past them a strum
 *             PATTERN at the tempo while a chord is held (the transport's bar when it runs, else from the chord):
 *             each step a hand motion, written D down, U up (lower case lighter), x a dead "chk" (the hand on the
 *             strings), P palm-muted down (the low strings), k an up stroke choked at once (a skank), B / b the bass
 *             string / the next, 1 .. 6 one string by its place in the chord (fingerpicking), . the hand in the air.
 *             An up stroke catches the top three or four strings of a chord, a down stroke all of them. A chord
 *             struck off the pattern's beat is strummed at once. The sequencer: each step a stroke, even steps
 *             down, odd steps up
 *   sparks  : hot drops of static, now on their own: bursts of crackling pops while a hot amp is driven, more with
 *             GAIN past 40 % and a held note's bloom, and on a hard strike; bright, most of it past the cab
 *   the hand: PICK's low end a thumb (a rounder push, no click), past 40 % the pick scrapes the winding first; MONO
 *             legato with no GLIDE hammers on going up, pulls off coming down on the same string (a soft tap, no
 *             pick); out of the string's reach, the note is picked on another
 *   CAB     : always on: the speaker's low resonance, its box (small: boxy), the steep fall above ~5 kHz
 *   CHORDS  : (2026-11-24) the third page. PROG walks a chord progression from the key held (its tonic; 2026-11-25:
 *             127 of them in ten families, numbered: HYMN the bright major ones, BALLAD, TAVERN the blues and jigs,
 *             CRUSADE the epic mixolydian, LAMENT the sad minor, DIRGE the doom, SABBAT phrygian and diminished,
 *             SPELL the modes, CHAPEL the sevenths, REQUIEM harmonic minor and the circle), a chord every LEN
 *             (the transport's bars when it runs, else from the key): the chord shapes follow it, a SINGLE / PWR key
 *             moves with its root (a riff played over each chord). POS holds the hand at a neck position (AUTO: the
 *             keys' register); CAPO moves the open strings up. Kept when a preset loads, as SCL's CHORD is. In the
 *             FM operators' slots, unused here (ATK DEC REL of OP1, ATK of OP2: their defaults 0; params.c
 *             track_desc gives BLADE's names)
 * Glide (P_GLIDE) slides a mono line; legato slurs it (no new pluck); vibrato is the LFO's / the wheel's. */

#define BL_POLY 4                                /* keys held at once (the fretting hand's notes) */
#define BL_NSTR 6                                /* the guitar's strings: the part's */
#define BL_NONE 255u                             /* (a string no key frets) */
#define BL_BUFN 2006u                            /* the strings' lines, end to end (BL_SLEN's sum) */
static const uint8_t BL_OPEN0[BL_NSTR] = {40, 45, 50, 55, 59, 64};   /* E2 A2 D3 G3 B3 E4 */
/* TUNE (2026-11-25): each string from standard, two semitones down at most (the lines' floor, BL_SLEN) */
static const int8_t BL_TUNES[6][BL_NSTR] = {{0, 0, 0, 0, 0, 0},       /* NORM   E A D G B E */
                                            {-2, 0, 0, 0, 0, 0},      /* DROP D D A D G B E */
                                            {-2, 0, 0, 0, -2, -2},    /* DADGAD */
                                            {-2, -2, 0, 0, 0, -2},    /* OPEN G D G D G B D */
                                            {-2, 0, 0, -1, -2, -2},   /* OPEN D D A D F# A D */
                                            {-2, -2, -2, -2, -2, -2}};   /* DOOM   D G C F A D */
static uint8_t BL_OPEN[BL_NSTR] = {40, 45, 50, 55, 59, 64};   /* the open strings now, the track's TUNE (bl_tuning) */
/* each line: its open note's period and two semitones more (44100 / f x 1.1225, rounded up) */
static const uint16_t BL_SLEN[BL_NSTR] = {604, 452, 340, 255, 203, 152};
static const uint16_t BL_SOFS[BL_NSTR] = {0, 604, 1056, 1396, 1651, 1854};
#define BL_MAXFRET 19
enum { BLA_TUBE, BLA_FUZZ, BLA_RECT, BLA_LEAD, BLA_HEX, BLA_GLASS, BLA_VELVET, BLA_N_ };   /* (append-only: stored) */
enum { BLS_SINGLE, BLS_UNISON, BLS_POW2, BLS_POW3, BLS_C4, BLS_C5, BLS_C6, BLS_N_ };
enum { BLK_PICK, BLK_HAMMER, BLK_PULL };          /* how a string is set going: picked, hammered on, pulled off */
static const char *const N_BLAMP[] = {"TUBE", "FUZZ", "WRATH", "LEAD", "HEX", "GLASS", "SILK"};
static const char *const N_BLSTR[] = {"PLUCK", "TWIN", "PWR 2", "PWR 3", "4 STR", "5 STR", "6 STR"};
/* STRUM: the time from one string to the next; then the patterns */
#define BL_NSPR 20
static const uint8_t BL_STRUM_MS[BL_NSPR] = {0, 2, 4, 6, 8, 10, 12, 15, 18, 22, 26, 30, 40, 50, 65, 80,
                                             110, 150, 200, 250};
typedef struct {
    const char *name;
    uint8_t div, len, hum;                       /* steps a quarter note; the pattern's steps; humanised (the
                                                  * hand mutes some at random: 12 % of the downs, 45 % of the ups) */
    const char *s;
} bl_pat_t;
static const bl_pat_t BL_PAT[] = {   /* (2026-11-25: themed names; FOLK .. ARPEG renamed, more after HARP) */
    {"R1/4", 1, 2, 1, "DU"},
    {"R1/8", 2, 2, 1, "DU"},
    {"R1/8T", 3, 2, 1, "DU"},
    {"R1/16", 4, 2, 1, "DU"},
    {"FIRE", 2, 8, 0, "D.DU.UDU"},           /* the campfire's: down, down up, up down up */
    {"MARCH", 2, 8, 0, "DdDdDdDd"},              /* eighths, all down, the beat leaned on */
    {"STEED", 4, 16, 0, "P.PPP.PPP.PPP.PP"},    /* an eighth and two sixteenths, palm-muted */
    {"ANVIL", 4, 16, 0, "DPPPDPPPDPPPDPDP"},     /* the smith's hammer: a strike, palm-muted chugs */
    {"JEST", 4, 16, 0, "DxUxxUxUDxUxDUxU"},    /* sixteenths, the hand muting between */
    {"LURCH", 2, 8, 0, ".k.k.k.k"},            /* the off-beats, up and choked */
    {"TROT", 2, 8, 0, "B.D.b.Du"},               /* boom-chuck: the bass, the strum, the other bass */
    {"BARD", 2, 8, 0, "14251526"},               /* fingerpicked: the thumb on the beat, the fingers between */
    {"HARP", 2, 8, 0, "12345654"},               /* up the strings and back */
    {"EMBER", 2, 8, 0, "D..D..D."},              /* three, three, two: a fire's crackle */
    {"STORM", 4, 16, 0, "DUDUDUDUDUDUDUDU"},    /* sixteenths, down and up, never still */
    {"QUAKE", 4, 16, 0, "PPPPPPPPPPPPPPPP"},    /* palm-muted sixteenths, the low strings */
    {"SIEGE", 4, 16, 0, "D...P.P.D...PPPP"},     /* the ram at the gate: a breakdown */
    {"HORDE", 4, 16, 0, "P.P.D.P.P.P.D.PP"},   /* the march to war, muted, the backbeat struck */
    {"HUNT", 4, 16, 0, "D..D..D.D.D.DUDU"},      /* the horns, then the riders */
    {"ROAD", 2, 8, 0, "D.D.DUDU"},            /* the long road: steady, then a flourish */
    {"REVEL", 2, 8, 0, "D.UUD.UU"},              /* the feast: down, a double up */
    {"BONES", 2, 8, 0, "DxDxDxDx"},              /* a strike, a dead rattle */
    {"SHADE", 2, 8, 0, "..k...k."},             /* the two and four, choked: a shadow on the beat */
    {"ROAM", 2, 8, 0, "B.DUb.DU"},             /* the bass walks, the hand answers */
    {"SWAY", 3, 6, 0, "D.UD.U"},                 /* triplets: a shuffle, a sway */
    {"JIG", 3, 6, 0, "DUDDUD"},                  /* triplets, all of them: a jig */
    {"VIGIL", 2, 8, 0, "1.3.2.3."},              /* fingerpicked, slow, a candle's watch */
    {"LUTE", 2, 8, 0, "15342534"},               /* fingerpicked, the thumb and the high strings */
    {"COIL", 4, 16, 0, "1234565432123456"},    /* sixteenths up and down the strings */
    {"FALLS", 4, 8, 0, "65432165"},            /* sixteenths falling from the top */
    {"TOLL", 4, 16, 0, "D.......D......."},      /* a bell: twice a bar, let ring */
    {"KNELL", 4, 16, 0, "D..............."},     /* once a bar, let ring */
};
#define BL_NPAT (sizeof BL_PAT / sizeof BL_PAT[0])
#define BL_STRUM_N (BL_NSPR + BL_NPAT)
static const char *const N_BLSTRUM[BL_STRUM_N] = {"0ms", "2ms", "4ms", "6ms", "8ms", "10ms", "12ms", "15ms", "18ms",
    "22ms", "26ms", "30ms", "40ms", "50ms", "65ms", "80ms", "110ms", "150ms", "200ms", "250ms",
    "R1/4", "R1/8", "R1/8T", "R1/16", "FIRE", "MARCH", "STEED", "ANVIL", "JEST", "LURCH", "TROT",
    "BARD", "HARP", "EMBER", "STORM", "QUAKE", "SIEGE", "HORDE", "HUNT", "ROAD", "REVEL", "BONES", "SHADE",
    "ROAM", "SWAY", "JIG", "VIGIL", "LUTE", "COIL", "FALLS", "TOLL", "KNELL"};
/* CHORDS: the progressions, each chord its root above the tonic and its kind */
#define BL_XPROG P_FM1_ATK
#define BL_XLEN P_FM1_DEC
#define BL_XPOS P_FM1_REL
#define BL_XCAPO P_FM2_ATK
/* the HAND (2026-11-25): TUNE CAPO NECK BODY | CHIME PINCH PICKUP FEEL; kept by a preset, as CHORDS */
#define BL_XTUNE P_FM1_SUS
#define BL_XBODY P_FM2_DEC
#define BL_XCHIME P_FM2_SUS
#define BL_XPINCH P_FM2_REL
#define BL_XPICKUP P_FM3_ATK
#define BL_XFEEL P_FM3_DEC
static int32_t bl_hv(const track_t *t, uint32_t id, int32_t max, int32_t def)   /* a HAND value (out of its range: def) */
{
    int32_t v = t->p[id];
    return v < 0 || v > max ? def : v;
}
enum { BQ_MAJ, BQ_MIN, BQ_DOM7, BQ_MIN7, BQ_MAJ7, BQ_SUS4, BQ_DIM, BQ_SUS2 };
static const uint16_t BL_QMASK[8] = {0x091, 0x089, 0x491, 0x489, 0x891, 0x0A1, 0x049, 0x085};   /* (bit i: i semitones up) */
#define BC(r, q) (uint8_t)((r) << 3 | (q))
typedef struct {
    uint8_t n, c[12];
} bl_prog_t;
static const bl_prog_t BL_PROGS[] = {   /* (generated: blade-demo\progs.py; 2026-11-25: 127 in ten families,
                                           * each its chords' roots above the tonic and their kinds) */
    /* HYMN: bright, uplifting: the major hymns everyone sings */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(9, BQ_MIN), BC(5, BQ_MAJ)}},   /* I V vi IV */
    {4, {BC(9, BQ_MIN), BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_MAJ)}},   /* vi IV I V */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(9, BQ_MIN), BC(7, BQ_MAJ)}},   /* I IV vi V */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I V IV V */
    {4, {BC(0, BQ_MAJ), BC(4, BQ_MIN), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I iii IV V */
    {4, {BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(9, BQ_MIN)}},   /* IV I V vi */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I IV I V */
    {8, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(9, BQ_MIN), BC(4, BQ_MIN), BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I V vi iii IV I IV V */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(2, BQ_MIN), BC(7, BQ_MAJ)}},   /* I IV ii V */
    {4, {BC(0, BQ_MAJ), BC(2, BQ_MIN), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I ii IV V */
    {4, {BC(0, BQ_SUS2), BC(5, BQ_MAJ), BC(9, BQ_MIN), BC(7, BQ_MAJ)}},   /* Isus2 IV vi V */
    {4, {BC(0, BQ_MAJ), BC(9, BQ_MIN), BC(2, BQ_MIN), BC(7, BQ_MAJ)}},   /* I vi ii V */
    {4, {BC(5, BQ_MAJ), BC(7, BQ_MAJ), BC(9, BQ_MIN), BC(0, BQ_MAJ)}},   /* IV V vi I */
    /* BALLAD: tender, old: the slow dances and the love songs */
    {4, {BC(0, BQ_MAJ), BC(9, BQ_MIN), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I vi IV V */
    {4, {BC(0, BQ_MAJ), BC(9, BQ_MIN), BC(2, BQ_MIN), BC(7, BQ_MAJ)}},   /* I vi ii V */
    {4, {BC(0, BQ_MAJ), BC(4, BQ_MIN), BC(9, BQ_MIN), BC(5, BQ_MAJ)}},   /* I iii vi IV */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(7, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I IV V IV */
    {4, {BC(0, BQ_MAJ), BC(9, BQ_MIN), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I vi IV I */
    {4, {BC(0, BQ_MAJ), BC(2, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I II IV I */
    {4, {BC(0, BQ_MAJ), BC(4, BQ_MAJ), BC(5, BQ_MAJ), BC(5, BQ_MIN)}},   /* I III IV iv */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(5, BQ_MIN), BC(0, BQ_MAJ)}},   /* I IV iv I */
    {4, {BC(0, BQ_MAJ), BC(0, BQ_MAJ7), BC(0, BQ_DOM7), BC(5, BQ_MAJ)}},   /* I Imaj7 I7 IV */
    {4, {BC(0, BQ_MAJ), BC(4, BQ_MIN), BC(5, BQ_MAJ), BC(5, BQ_MIN)}},   /* I iii IV iv */
    {4, {BC(5, BQ_MAJ), BC(7, BQ_MAJ), BC(4, BQ_MIN), BC(9, BQ_MIN)}},   /* IV V iii vi */
    {4, {BC(0, BQ_MAJ), BC(9, BQ_MIN), BC(4, BQ_MIN), BC(5, BQ_MAJ)}},   /* I vi iii IV */
    /* TAVERN: drinking songs: the blues, the boogie, the jig */
    {12, {BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(0, BQ_DOM7), BC(7, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(7, BQ_DOM7)}},   /* I7 IV7 I7 I7 IV7 IV7 I7 I7 V7 IV7 I7 V7 */
    {12, {BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(0, BQ_DOM7), BC(7, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(0, BQ_DOM7)}},   /* I7 IV7 I7 I7 IV7 IV7 I7 I7 V7 IV7 I7 I7 */
    {4, {BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(0, BQ_DOM7), BC(7, BQ_DOM7)}},   /* I7 IV7 I7 V7 */
    {2, {BC(0, BQ_DOM7), BC(5, BQ_DOM7)}},   /* I7 IV7 */
    {4, {BC(0, BQ_DOM7), BC(0, BQ_DOM7), BC(5, BQ_DOM7), BC(5, BQ_DOM7)}},   /* I7 I7 IV7 IV7 */
    {4, {BC(0, BQ_DOM7), BC(9, BQ_DOM7), BC(2, BQ_DOM7), BC(7, BQ_DOM7)}},   /* I7 VI7 II7 V7 */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I IV V I */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I V I IV */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I V I V */
    {4, {BC(0, BQ_MIN7), BC(5, BQ_MIN7), BC(0, BQ_MIN7), BC(7, BQ_MIN7)}},   /* i7 iv7 i7 v7 */
    {12, {BC(0, BQ_MIN7), BC(5, BQ_MIN7), BC(0, BQ_MIN7), BC(0, BQ_MIN7), BC(5, BQ_MIN7), BC(5, BQ_MIN7), BC(0, BQ_MIN7), BC(0, BQ_MIN7), BC(8, BQ_DOM7), BC(7, BQ_DOM7), BC(0, BQ_MIN7), BC(7, BQ_DOM7)}},   /* i7 iv7 i7 i7 iv7 iv7 i7 i7 bVI7 V7 i7 V7 */
    {4, {BC(0, BQ_MAJ), BC(3, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I bIII IV I */
    /* CRUSADE: banners up: the epic, the heroic, the mixolydian */
    {4, {BC(0, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I bVII IV I */
    {3, {BC(0, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I bVII IV */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I IV bVII IV */
    {4, {BC(0, BQ_MAJ), BC(8, BQ_MAJ), BC(10, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I bVI bVII I */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I V bVII IV */
    {4, {BC(5, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MAJ), BC(0, BQ_MAJ)}},   /* IV V I I */
    {4, {BC(0, BQ_MAJ), BC(10, BQ_MAJ), BC(8, BQ_MAJ), BC(10, BQ_MAJ)}},   /* I bVII bVI bVII */
    {4, {BC(0, BQ_MAJ), BC(3, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I bIII bVII IV */
    {4, {BC(0, BQ_MAJ), BC(2, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I II IV I */
    {4, {BC(0, BQ_MAJ), BC(7, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ)}},   /* I V IV I */
    {4, {BC(8, BQ_MAJ), BC(10, BQ_MAJ), BC(0, BQ_MAJ), BC(0, BQ_MAJ)}},   /* bVI bVII I I */
    {4, {BC(0, BQ_MAJ), BC(8, BQ_MAJ), BC(5, BQ_MAJ), BC(7, BQ_MAJ)}},   /* I bVI IV V */
    {4, {BC(0, BQ_MAJ), BC(10, BQ_MAJ), BC(0, BQ_MAJ), BC(5, BQ_MAJ)}},   /* I bVII I IV */
    /* LAMENT: the minor, sorrowing: the slow sad ones */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(3, BQ_MAJ), BC(10, BQ_MAJ)}},   /* i bVI bIII bVII */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(8, BQ_MAJ), BC(10, BQ_MAJ)}},   /* i bVII bVI bVII */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(10, BQ_MAJ), BC(3, BQ_MAJ)}},   /* i iv bVII bIII */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(5, BQ_MIN), BC(7, BQ_MIN)}},   /* i bVI iv v */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(7, BQ_MIN), BC(0, BQ_MIN)}},   /* i iv v i */
    {4, {BC(0, BQ_MIN), BC(3, BQ_MAJ), BC(10, BQ_MAJ), BC(5, BQ_MIN)}},   /* i bIII bVII iv */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(10, BQ_MAJ), BC(0, BQ_MIN)}},   /* i bVI bVII i */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(8, BQ_MAJ), BC(10, BQ_MAJ)}},   /* i iv bVI bVII */
    {4, {BC(0, BQ_MIN), BC(3, BQ_MAJ), BC(5, BQ_MIN), BC(8, BQ_MAJ)}},   /* i bIII iv bVI */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(3, BQ_MAJ), BC(8, BQ_MAJ)}},   /* i bVII bIII bVI */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(0, BQ_MIN), BC(7, BQ_MIN)}},   /* i iv i v */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(3, BQ_MAJ), BC(7, BQ_MIN)}},   /* i bVI bIII v */
    {4, {BC(0, BQ_MIN), BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(10, BQ_MAJ)}},   /* i i bVII bVII */
    {4, {BC(9, BQ_MIN), BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_MAJ)}},   /* vi IV I V */
    /* DIRGE: the doom: slow, heavy, falling */
    {2, {BC(0, BQ_MIN), BC(8, BQ_MAJ)}},   /* i bVI */
    {2, {BC(0, BQ_MIN), BC(5, BQ_MIN)}},   /* i iv */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(5, BQ_MIN), BC(0, BQ_MIN)}},   /* i bVI iv i */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(0, BQ_MIN), BC(10, BQ_MAJ)}},   /* i bII i bVII */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(3, BQ_MAJ), BC(5, BQ_MIN)}},   /* i bVI bIII iv */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(10, BQ_MAJ), BC(8, BQ_MAJ)}},   /* i bVI bVII bVI */
    {4, {BC(0, BQ_MIN), BC(7, BQ_MIN), BC(8, BQ_MAJ), BC(5, BQ_MIN)}},   /* i v bVI iv */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(8, BQ_MAJ), BC(7, BQ_MIN)}},   /* i bVII bVI v */
    {4, {BC(0, BQ_MIN), BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(8, BQ_MAJ)}},   /* i i bVI bVI */
    {4, {BC(0, BQ_MIN), BC(2, BQ_DIM), BC(0, BQ_MIN), BC(8, BQ_MAJ)}},   /* i iio i bVI */
    {4, {BC(0, BQ_MIN), BC(3, BQ_MAJ), BC(1, BQ_MAJ), BC(0, BQ_MIN)}},   /* i bIII bII i */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(6, BQ_MAJ), BC(5, BQ_MIN)}},   /* i bVI bV iv */
    /* SABBAT: the witches' dance: phrygian, the tritone, the diminished */
    {2, {BC(0, BQ_MIN), BC(1, BQ_MAJ)}},   /* i bII */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(10, BQ_MAJ), BC(1, BQ_MAJ)}},   /* i bII bVII bII */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(3, BQ_MAJ), BC(1, BQ_MAJ)}},   /* i bII bIII bII */
    {4, {BC(0, BQ_MIN), BC(2, BQ_DIM), BC(1, BQ_MAJ), BC(0, BQ_MIN)}},   /* i iio bII i */
    {4, {BC(0, BQ_MIN), BC(6, BQ_MAJ), BC(0, BQ_MIN), BC(6, BQ_MAJ)}},   /* i bV i bV */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(8, BQ_MAJ), BC(1, BQ_MAJ)}},   /* i bVII bVI bII */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(5, BQ_MIN), BC(0, BQ_MIN)}},   /* i bII iv i */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(8, BQ_MAJ), BC(6, BQ_MAJ)}},   /* i bII bVI bV */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(6, BQ_MAJ), BC(5, BQ_MIN)}},   /* i bVI bV iv */
    {4, {BC(0, BQ_DIM), BC(1, BQ_DIM), BC(0, BQ_DIM), BC(1, BQ_DIM)}},   /* io bIIo io bIIo */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(0, BQ_MIN), BC(2, BQ_DIM)}},   /* i bII i iio */
    {4, {BC(0, BQ_MIN), BC(6, BQ_MAJ), BC(8, BQ_MAJ), BC(1, BQ_MAJ)}},   /* i bV bVI bII */
    {4, {BC(0, BQ_MIN), BC(7, BQ_MIN), BC(1, BQ_MAJ), BC(0, BQ_MIN)}},   /* i v bII i */
    /* SPELL: the old modes: dorian, lydian, the suspended */
    {2, {BC(0, BQ_MIN), BC(5, BQ_MAJ)}},   /* i IV */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MAJ), BC(0, BQ_MIN), BC(10, BQ_MAJ)}},   /* i IV i bVII */
    {4, {BC(0, BQ_MIN), BC(2, BQ_MIN), BC(3, BQ_MAJ), BC(5, BQ_MAJ)}},   /* i ii bIII IV */
    {2, {BC(0, BQ_MAJ), BC(2, BQ_MAJ)}},   /* I II */
    {4, {BC(0, BQ_MAJ), BC(2, BQ_MAJ), BC(0, BQ_MAJ), BC(10, BQ_MAJ)}},   /* I II I bVII */
    {4, {BC(0, BQ_SUS4), BC(0, BQ_MAJ), BC(0, BQ_SUS2), BC(0, BQ_MAJ)}},   /* Isus4 I Isus2 I */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MIN)}},   /* i bVII IV i */
    {2, {BC(0, BQ_MAJ), BC(10, BQ_MAJ)}},   /* I bVII */
    {2, {BC(0, BQ_SUS2), BC(2, BQ_SUS2)}},   /* Isus2 IIsus2 */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MAJ), BC(10, BQ_MAJ), BC(3, BQ_MAJ)}},   /* i IV bVII bIII */
    {4, {BC(0, BQ_MAJ), BC(2, BQ_MAJ), BC(4, BQ_MIN), BC(2, BQ_MAJ)}},   /* I II iii II */
    {4, {BC(0, BQ_SUS4), BC(0, BQ_MIN), BC(10, BQ_SUS2), BC(10, BQ_MAJ)}},   /* isus4 i bVIIsus2 bVII */
    /* CHAPEL: the choir loft: sevenths, the gospel, the ii V I */
    {4, {BC(2, BQ_MIN7), BC(7, BQ_DOM7), BC(0, BQ_MAJ7), BC(0, BQ_MAJ7)}},   /* ii7 V7 Imaj7 Imaj7 */
    {4, {BC(0, BQ_MAJ7), BC(9, BQ_MIN7), BC(2, BQ_MIN7), BC(7, BQ_DOM7)}},   /* Imaj7 vi7 ii7 V7 */
    {4, {BC(4, BQ_MIN7), BC(9, BQ_MIN7), BC(2, BQ_MIN7), BC(7, BQ_DOM7)}},   /* iii7 vi7 ii7 V7 */
    {2, {BC(0, BQ_MAJ7), BC(5, BQ_MAJ7)}},   /* Imaj7 IVmaj7 */
    {4, {BC(0, BQ_MAJ7), BC(2, BQ_MIN7), BC(4, BQ_MIN7), BC(5, BQ_MAJ7)}},   /* Imaj7 ii7 iii7 IVmaj7 */
    {4, {BC(5, BQ_MAJ7), BC(4, BQ_MIN7), BC(2, BQ_MIN7), BC(0, BQ_MAJ7)}},   /* IVmaj7 iii7 ii7 Imaj7 */
    {4, {BC(0, BQ_MIN7), BC(5, BQ_MIN7), BC(10, BQ_DOM7), BC(3, BQ_MAJ7)}},   /* i7 iv7 bVII7 bIIImaj7 */
    {4, {BC(0, BQ_MAJ7), BC(0, BQ_DOM7), BC(5, BQ_MAJ7), BC(5, BQ_MIN7)}},   /* Imaj7 I7 IVmaj7 iv7 */
    {4, {BC(2, BQ_MIN7), BC(7, BQ_DOM7), BC(4, BQ_MIN7), BC(9, BQ_MIN7)}},   /* ii7 V7 iii7 vi7 */
    {4, {BC(0, BQ_MAJ), BC(5, BQ_MAJ), BC(0, BQ_MAJ), BC(7, BQ_DOM7)}},   /* I IV I V7 */
    {4, {BC(5, BQ_MAJ7), BC(7, BQ_DOM7), BC(4, BQ_MIN7), BC(9, BQ_MIN7)}},   /* IVmaj7 V7 iii7 vi7 */
    {4, {BC(9, BQ_MIN7), BC(2, BQ_MIN7), BC(7, BQ_DOM7), BC(0, BQ_MAJ7)}},   /* vi7 ii7 V7 Imaj7 */
    /* REQUIEM: the old masters: harmonic minor, the Andalusian, the circle */
    {4, {BC(0, BQ_MIN), BC(10, BQ_MAJ), BC(8, BQ_MAJ), BC(7, BQ_MAJ)}},   /* i bVII bVI V */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(7, BQ_MAJ), BC(0, BQ_MIN)}},   /* i iv V i */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(5, BQ_MIN), BC(7, BQ_MAJ)}},   /* i bVI iv V */
    {4, {BC(0, BQ_MIN), BC(2, BQ_DIM), BC(7, BQ_MAJ), BC(0, BQ_MIN)}},   /* i iio V i */
    {4, {BC(0, BQ_MIN), BC(7, BQ_MAJ), BC(0, BQ_MIN), BC(7, BQ_MAJ)}},   /* i V i V */
    {8, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(10, BQ_MAJ), BC(3, BQ_MAJ), BC(8, BQ_MAJ), BC(2, BQ_DIM), BC(7, BQ_MAJ), BC(0, BQ_MIN)}},   /* i iv bVII bIII bVI iio V i */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(3, BQ_MAJ), BC(7, BQ_MAJ)}},   /* i bVI bIII V */
    {4, {BC(0, BQ_MIN), BC(5, BQ_MIN), BC(0, BQ_MIN), BC(7, BQ_MAJ)}},   /* i iv i V */
    {4, {BC(0, BQ_MIN), BC(1, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MIN)}},   /* i bII V i */
    {4, {BC(0, BQ_MIN), BC(11, BQ_DIM), BC(0, BQ_MIN), BC(7, BQ_MAJ)}},   /* i viio i V */
    {4, {BC(0, BQ_MIN), BC(8, BQ_MAJ), BC(7, BQ_MAJ), BC(0, BQ_MIN)}},   /* i bVI V i */
    {4, {BC(0, BQ_MIN), BC(3, BQ_MAJ), BC(8, BQ_MAJ), BC(7, BQ_MAJ)}},   /* i bIII bVI V */
    {4, {BC(0, BQ_MIN), BC(7, BQ_MIN), BC(5, BQ_MIN), BC(7, BQ_MAJ)}},   /* i v iv V */
    {4, {BC(5, BQ_MIN), BC(7, BQ_MAJ), BC(0, BQ_MIN), BC(8, BQ_MAJ)}},   /* iv V i bVI */
};
#define BL_NPROG (sizeof BL_PROGS / sizeof BL_PROGS[0])
/* PROG's value: its number in its family; its knob's label the family (bl_xdesc_of) */
static const char *const N_BLPROG[BL_NPROG + 1] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"};
static const uint8_t BL_FAM0[11] = {1, 14, 26, 38, 51, 65, 77, 90, 102, 114, 128};   /* (each family's first PROG) */
static const param_desc_t BL_PDESC[10] = {   /* (PROG's knob: its label the family) */
    {"HYMN", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"ODE", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"MEAD", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"QUEST", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"GRIEF", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"DIRGE", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"COVEN", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"SPELL", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"CHOIR", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"FUGUE", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
};
/* SPEED: a chord how long, in bars (2026-11-25: was LEN, 1 2 4 HALF; 5/4 and 7/4 drift against the bar) */
static const char *const N_BLLEN[11] = {"1/4", "1/2", "3/4", "1 BAR", "5/4", "3/2", "7/4", "2 BAR", "3 BAR", "4 BAR",
                                        "8 BAR"};
static const uint8_t BL_SPEED8[11] = {2, 4, 6, 8, 10, 12, 14, 16, 24, 32, 64};   /* (eighths of a bar) */
static const char *const N_BLPOS[6] = {"AUTO", "OPEN", "5TH", "7TH", "9TH", "12TH"};
static const param_desc_t BL_XDESC[4] = {
    {"PROG", F_ENUM, 0, (int16_t)BL_NPROG, 0, N_BLPROG, 0},
    {"SPEED", F_ENUM, 0, 10, 0, N_BLLEN, 0},
    {"NECK", F_ENUM, 0, 5, 0, N_BLPOS, 0},
    {"CAPO", F_INT, 0, 7, 0, 0, 0},
};
static const char *const N_BLTUNE[6] = {"NORM", "DROP D", "DADGAD", "OPEN G", "OPEN D", "DOOM"};
/* PICKUP (2026-11-25): where the pickup hears the string (a comb: the harmonics with a node there gone). AUTO: TONE
 * places it (as it was); NECK WAIST BACK; BOTH neck and bridge; QUACK the two out of phase; PIEZO at the saddle;
 * HALF the string's middle (no even harmonics: hollow); SPLIT each string its own (the low at the neck, the high at the
 * bridge); GHOST drifting along the string; THIRD a third of it (every third harmonic gone: reedy) */
static const char *const N_BLPICKUP[11] = {"AUTO", "NECK", "WAIST", "BACK", "BOTH", "QUACK", "PIEZO", "HALF", "SPLIT",
                                           "GHOST", "THIRD"};
static const char *const N_BLBODY[10] = {"SOLID", "OAK", "HIDE", "GOURD", "BONE", "IRON", "CRYPT", "VOID", "SKULL", "STONE"};
/* BODY (2026-11-25): what the guitar is made of, before the amp: two resonances (Hz, Q, level x 1000) and the dry
 * strings' share (x 1000); SOLID none. GOURD buzzes too (a jawari: its peaks sizzle) */
static const uint16_t BL_BODY[10][7] = {
    {0, 0, 0, 0, 0, 0, 1000},                    /* SOLID: the strings, as they were */
    {105, 3, 1000, 420, 3, 600, 550},            /* OAK: a warm box, a soft low boom */
    {320, 3, 700, 2400, 3, 1000, 300},           /* HIDE: a banjo's skin, twangy, quick */
    {190, 4, 800, 1150, 5, 1000, 300},           /* GOURD: a sitar's, nasal, buzzing */
    {820, 9, 1000, 2650, 10, 800, 200},          /* BONE: dry, a hollow knock, clicky */
    {515, 14, 900, 1355, 16, 800, 350},          /* IRON: a resonator's clang, its overtones not quite true */
    {85, 8, 1000, 170, 6, 1000, 250},            /* CRYPT: a vast dark boom, slow to bloom */
    {233, 16, 1000, 471, 16, 900, 250},          /* VOID: a ghost of the note swelling after it */
    {450, 5, 1000, 820, 6, 1000, 150},           /* SKULL: a hollow moan, "aw" */
    {160, 2, 900, 620, 2, 400, 250},             /* STONE: dense, dark, short */
};
static const param_desc_t BL_HDESC[6] = {
    {"TUNE", F_ENUM, 0, 5, 0, N_BLTUNE, 0},
    {"BODY", F_ENUM, 0, 9, 0, N_BLBODY, 0},
    {"CHIME", F_INT, 0, 10, 0, 0, 0},
    {"PINCH", F_INT, 0, 10, 0, 0, 0},
    {"COIL", F_ENUM, 0, 10, 0, N_BLPICKUP, 0},
    {"FEEL", F_INT, 0, 10, 0, 0, 0},
};
/* (params.c track_desc) BLADE's CHORDS and HAND pages: the descriptor of parameter id, 0 none of its */
static const param_desc_t *bl_xdesc(uint32_t id)
{
    return id == BL_XPROG ? &BL_XDESC[0] : id == BL_XLEN ? &BL_XDESC[1] : id == BL_XPOS ? &BL_XDESC[2] :
           id == BL_XCAPO ? &BL_XDESC[3] : id == BL_XTUNE ? &BL_HDESC[0] : id == BL_XBODY ? &BL_HDESC[1] :
           id == BL_XCHIME ? &BL_HDESC[2] : id == BL_XPINCH ? &BL_HDESC[3] : id == BL_XPICKUP ? &BL_HDESC[4] :
           id == BL_XFEEL ? &BL_HDESC[5] : 0;
}
/* .. on track t: PROG's knob named by the family its value is in ("LAMENT" 3), "PROG" at OFF */
static const param_desc_t *bl_xdesc_of(const track_t *t, uint32_t id)
{
    int32_t v = t->p[BL_XPROG];
    uint32_t f = 0;
    if (id != BL_XPROG || v < 1 || v > (int32_t)BL_NPROG)
        return bl_xdesc(id);
    while (f + 1u < sizeof BL_PDESC / sizeof BL_PDESC[0] && v >= BL_FAM0[f + 1u])
        f++;
    return &BL_PDESC[f];
}
#define BL_CHORD_WIN 1323                        /* keys within 30 ms of the first: one chord, one strum */
#define BL_PSMS 265                              /* a pattern's hand: 6 ms a string (its ups quicker) */
#define BL_FBMAX 19661                           /* BLOOM: its feedback at the most (Q15) */
#define BL_SCR 220                               /* the pick's scrape across the winding: 5 ms */
#define BL_ROOM 48                               /* the floor's reflection into the mic: 1.1 ms */

typedef struct {
    uint16_t w, exi, exn;                        /* the write point; the pluck: how far in, how long */
    int32_t delay;                               /* samples until it is plucked (a strum) */
    int32_t lp, ap, exlp, last;                  /* Q15 */
    int32_t twang;                               /* Q16: how sharp it is (the attack) */
    int32_t fb, fbt;                             /* BLOOM: the feedback now (Q15); held (Q15 seconds) */
    int32_t r1, r2;                              /* BLOOM's resonator */
    uint32_t inc;                                /* its pitch now: its key's, at its interval */
    int32_t choke;                               /* samples, once struck, until the hand chokes it (0: none) */
    int16_t det;                                 /* its detune (Q16 of the pitch): intonation, a unison's pair */
    int16_t exv;                                 /* the pluck's strength (Q15) */
    int16_t mute;                                /* palm-muted (Q15) */
    uint16_t gh;                                 /* a ghost strum: samples left of the hand muting it */
    int8_t iv;                                   /* semitones from its key's note */
    uint8_t note, own;                           /* the note fretted; the key (voice) fretting it, BL_NONE */
    uint8_t pend;                                /* (the scene) struck, its pick not heard yet */
    uint8_t on, damp, kind, held, lift, gid, quiet;   /* held: its key down; lift: fretted anew, muted until
                                                     * struck; gid: the chord it was struck in; quiet: blocks
                                                     * damped and silent */
} bl_str_t;
typedef struct {
    uint32_t inc;                                /* its pitch now (render's) */
    uint32_t age;                                /* samples since the key */
    int32_t vel;                                 /* Q15 */
    uint8_t note, gated, gid, handed;            /* handed: its strings handed to a hammered note */
} bl_voice_t;
typedef struct {                                 /* the amp and the cab: one for the part, as one guitar's strings
                                                  * all go into one amp (a chord's notes grind on each other in it) */
    int32_t sv[9][2];                            /* its state-variable filters (low, band) */
    int16_t room[BL_ROOM];                       /* the mic's floor: the cab heard again 1.1 ms later */
    int32_t hp, dc, dcx, env, sag, rdc, rlp, chuck;
    int32_t spk, sph;                            /* SPARKS: the pop now, its noise's low (for a high-pass) */
    int16_t bn, bgap;                            /* .. pops left in the burst, samples to the next */
    uint32_t rng, quiet;                         /* samples of silence in (past a while: it rests) */
    uint8_t ri;                                  /* (room's write point) */
    int32_t hlp, sub, vlp;                       /* HEX: its tight low cut, its octave down (+-); VELVET: its
                                                  * rounding */
    int8_t hx;                                   /* HEX: the octave's hysteresis (which side it was last) */
    int32_t gc, gq;                              /* GLASS: its compressor's level (fast in, slow out), its gain (Q15) */
} bl_amp_t;
typedef struct {
    int16_t buf[BL_BUFN];                        /* the strings' lines (Q13) */
    bl_str_t s[BL_NSTR];
    bl_voice_t v[BL_POLY];
    bl_amp_t A;
    int32_t scr, scrl, scrv;                     /* the pick's scrape: samples left (the last BL_SCR sound), its
                                                  * noise's low, its strength */
    uint32_t rng, pt;                            /* pt: samples into the pattern (the transport stopped) */
    int32_t cvel;                                /* the chord's strength (its hardest key) */
    int32_t vis;                                 /* (the scene) the bloom, Q15 */
    uint32_t sparks;                             /* (the scene) static drops spat, counted */
    uint32_t since;                              /* samples since the hand last struck (a key's chord: its way) */
    uint32_t qbar;                               /* (2026-11-25) the bar STRUM and PROG were last taken in */
    uint8_t sapp, papp;                          /* .. STRUM and PROG in effect, + 1 (0: not yet: as the knobs) */
    uint8_t sv[BL_NSTR], shit[BL_NSTR];          /* (the scene) each string's level now (0..255); its picks heard,
                                                  * counted (a ghost's not) */
    int32_t pslot;                               /* the pattern's step a key struck this block (pfresh) */
    uint8_t dir, gid, sgid, pos, pfresh;
    uint8_t wc;                                  /* (WHEEL: the stroke the style gave this step) */
    uint32_t pzph, pzinc;                        /* PINCH: its squeal's phase, pitch */
    uint32_t ghph;                               /* PICKUP GHOST: its drift's phase */
    int32_t ghf;                                 /* .. where it is now (Q15 of the string) */
    int32_t pzamp, cdc;                          /* PINCH's level; CHIME's octave, its DC */
    int32_t bod[4];                              /* BODY: its two resonances' states */         /* down / up; the chord now; the chord last struck; the hand's
                                                  * fret */
    uint32_t ppt;                                /* CHORDS: samples into the progression (the transport stopped) */
    uint16_t pmask;                              /* .. the chord now: its tones above its root; */
    uint8_t pidx;                                /* .. its place (0xFF: none) */
    int8_t proot;                                /* .. its root above the tonic */
} bl_t;
static uint32_t beat_samples(void);              /* fx.c: a quarter note */
static int32_t seq_bar_phase(uint32_t *bar, uint32_t *len);   /* seq.c: samples into the transport's bar (its
                                                                * number, its length), -1 stopped */
static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv);   /* chord.c */
ENG_MEM_FITS("BLADE", sizeof(bl_t));

static bl_t *bl_of(const track_t *t) { return (bl_t *)ENG_MEM(t - trk); }
static int32_t bl_rnd(uint32_t *r) { *r ^= *r << 13, *r ^= *r >> 17, *r ^= *r << 5; return (int32_t)(*r >> 16) - 32768; }
#define bl_rand(V) bl_rnd(&(V)->rng)              /* (the part's or the amp's) */
static int32_t bl_tanh(int32_t x) { return softclip(clamp(x, -(1 << 20), 1 << 20)); }   /* Q15 -> Q15 */
static int32_t bl_m(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }   /* Q15 x, 64-bit */

/* a Chamberlin state-variable filter: f = 2 pi fc / FS (Q15), q = 1 / Q (Q15); returns the low; band in *bp */
static int32_t bl_svf(int32_t *s, int32_t x, int32_t f, int32_t q, int32_t *bp)
{
    int32_t hi;
    s[0] += bl_m(f, s[1]);
    hi = x - s[0] - bl_m(q, s[1]);
    s[1] += bl_m(f, hi);
    s[1] = clamp(s[1], -3000000, 3000000);       /* (not -(1 << 22) or so: -4.19 M .. -3.15 M read as the chip ROM's
                                                  * addresses, 0xFFC00000 .., to the build's checks) */
    s[0] = clamp(s[0], -3000000, 3000000);
    if (bp)
        *bp = s[1];
    return s[0];
}
static uint32_t bl_isqrt(uint32_t v)             /* (GLASS's compressor) */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2)
        if (v >= r + b)
            v -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    return r;
}
static int32_t bl_f(int32_t hz) { return hz * 4669 / 1000; }   /* 2 pi hz / 44100, Q15 */

/* (2026-11-25) a track on SEQ > EUCLID (WHEEL, esper_gen.c eu_hands): the euclid is the hands. Each step it writes is
 * one stroke and its notes are the strings it frets (each key one string: SHAPE and PROG are the euclid's, written
 * into the notes); BLADE's own pattern does not strike again over a note held, its progression does not move by the
 * bar */
static uint8_t bl_wheel[NTRK];
static uint8_t bl_key[NTRK], bl_gsub[NTRK][12];         /* (WHEEL: its KEY's root; MUTATE's chords in PROG's places, 1 +) */
static int bl_hands(const track_t *t) { return bl_wheel[(uint32_t)(t - trk) % NTRK] != 0u; }
/* STRUM and PROG as they play: turned while the transport runs, they change on the next bar (a band changes
 * together: a pattern or a progression never cut off mid-bar); stopped, at once (bl_quant) */
static uint32_t bl_strum(const track_t *t)
{
    const bl_t *B = (const bl_t *)ENG_MEM(t - trk);
    return (uint32_t)clamp(B->sapp ? B->sapp - 1 : t->p[P_E6], 0, BL_STRUM_N - 1);
}
static uint32_t bl_mode(const track_t *t) { return bl_hands(t) && seq_strike ? BLS_SINGLE : (uint32_t)clamp(t->p[P_E5], 0, BLS_N_ - 1); }
static const bl_pat_t *bl_pat(const track_t *t)
{
    uint32_t s = bl_strum(t);
    if (bl_hands(t))
        return 0;                                /* (WHEEL: its steps are the strokes) */
    return s >= BL_NSPR ? &BL_PAT[s - BL_NSPR] : 0;
}
static int32_t bl_psms(const bl_pat_t *P);       /* (below) */
/* the time from one string to the next, samples */
static int32_t bl_sms(const track_t *t)
{
    uint32_t s = bl_strum(t);
    return s < BL_NSPR ? (int32_t)(BL_STRUM_MS[s] * 441u / 10u) : bl_psms(bl_pat(t));
}
static uint32_t bl_pslot(const bl_pat_t *P)      /* a pattern's step, samples */
{
    uint32_t s = beat_samples() / P->div;
    return s < 1500u ? 1500u : s;
}
/* (2026-11-25) a pattern's hand: string to string a 26th of its step (5 .. 13.6 ms: at 120 an eighth's down stroke
 * ~50 ms across six strings, a sixteenth's ~25), wide enough to hear which way it goes */
static int32_t bl_psms(const bl_pat_t *P) { return P ? clamp((int32_t)(bl_pslot(P) / 26u), 220, 600) : BL_PSMS; }
/* SPARKS: how ready the amp is to spit them, Q15: GAIN past 40 %, and a held note's bloom */
static int32_t bl_spark_level(const track_t *t, int32_t bloom)
{
    int32_t gain = t->p[P_E2] * 258, sg = gain > 13107 ? (gain - 13107) * 5 / 3 : 0;
    return clamp(bl_m(sg, sg) + bloom / 2, 0, 32767);
}
/* a burst of static: 3 .. 8 pops, the first after `after` samples */
static void bl_burst(bl_amp_t *A, int32_t after)
{
    A->bn = (int16_t)(3 + (bl_rand(A) + 32768) % 6);
    A->bgap = (int16_t)clamp(after, 1, 32767);
}
static int32_t bl_palm(int32_t vel) { return clamp(39321 - vel * 7 / 5, 0, 32767) * 7 / 10; }   /* soft: muted */

/* a string let go of: its key no longer frets it; damped (the finger lifted) */
static void bl_drop(bl_str_t *S)
{
    S->own = (uint8_t)BL_NONE;
    S->damp = 1;
}
/* string si fretted at `note` by key vi */
static void bl_fret(bl_t *B, uint32_t si, uint32_t vi, uint32_t note, int32_t det)
{
    bl_str_t *S = &B->s[si];
    if (S->on && S->note != note)
        S->lift = 1, S->damp = 1;                /* (fretted anew: muted until it is struck; its old note dies
                                                  * away at the pitch it had) */
    S->own = (uint8_t)vi;
    S->note = (uint8_t)note;
    S->iv = (int8_t)clamp((int32_t)note - (int32_t)B->v[vi].note, -127, 127);
    S->det = (int16_t)det;
}
static int32_t bl_intonation(bl_t *B) { return bl_rnd(&B->rng) * 90 >> 15; }   /* +-2.4 cents */
/* key k held: its gate (a key let go a moment ago is not rendered yet: its own flag still up) */
static int bl_held(const track_t *t, const bl_t *B, uint32_t k)
{
    return k < BL_POLY && B->v[k].gated && t->v[k].gate;
}
static int bl_taken(const track_t *t, const bl_t *B, uint32_t si, uint32_t vi)   /* another key's, held */
{
    const bl_str_t *S = &B->s[si];
    return S->own != BL_NONE && S->own != vi && bl_held(t, B, S->own) && !S->damp;
}

/* CHORDS */
static const bl_prog_t *bl_prog(const track_t *t)
{
    const bl_t *B = (const bl_t *)ENG_MEM(t - trk);
    int32_t k = clamp(B->papp ? B->papp - 1 : t->p[BL_XPROG], 0, (int32_t)BL_NPROG);
    return k ? &BL_PROGS[k - 1] : 0;
}
static int32_t bl_capo(const track_t *t) { return clamp(t->p[BL_XCAPO], 0, 7); }
static int32_t bl_posfret(const track_t *t)      /* POS: the neck position held, -1 AUTO */
{
    static const int8_t F[6] = {-1, 0, 5, 7, 9, 12};
    return F[clamp(t->p[BL_XPOS], 0, 5)];
}
/* the progression's place `off` samples into this block (-1: none); *left samples from there to its next chord */
static int32_t bl_pstep(const track_t *t, const bl_t *B, uint32_t off, uint32_t *left)
{
    const bl_prog_t *G = bl_prog(t);
    uint32_t bar = 0, blen = 0, len;
    uint64_t at;
    int32_t ph;
    if (!G)
        return -1;
    ph = seq_bar_phase(&bar, &blen);
    if (ph < 0)
        blen = 4u * beat_samples();
    len = blen * BL_SPEED8[clamp(t->p[BL_XLEN], 0, 10)] / 8u;
    len = len < 4410u ? 4410u : len;
    at = (ph >= 0 ? (uint64_t)bar * blen + (uint32_t)ph : B->ppt) + off;
    if (left)
        *left = len - (uint32_t)(at % len);
    return (int32_t)((at / len) % G->n);
}
static void bl_pset(const track_t *t, bl_t *B, int32_t k)   /* the chord at place k */
{
    const bl_prog_t *G = bl_prog(t);
    if (!G || k < 0) {
        B->pidx = 0xFF, B->proot = 0, B->pmask = 0;
        return;
    }
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK, c = bl_hands(t) && bl_gsub[ti][k % 12] ? bl_gsub[ti][k % 12] - 1u : G->c[k];
        B->pidx = (uint8_t)k;                    /* (WHEEL: MUTATE's chord in this place, if it put one) */
        B->proot = (int8_t)(c >> 3);
        B->pmask = BL_QMASK[c & 7u];
    }
}
/* WHEEL (2026-11-25, harmony by time): the wheel writes its pattern in the home chord (PROG's first, on KEY); here each
 * note becomes the chord now: a tone of the home chord the same tone of this one (root, third, fifth, seventh), a note
 * of the key between them moved with the root and kept in the key; the nearest octave, so the hand moves little */
static int32_t bl_wmap(const track_t *t, const bl_t *B, int32_t n)
{
    const bl_prog_t *G = bl_prog(t);
    uint32_t ti = (uint32_t)(t - trk) % NTRK, base, bq, iv, k, m, ht[4], nh = 0, ct[4], nc = 0, sc;
    int32_t sh, out;
    if (!G || B->pidx == 0xFF)
        return n;
    base = (bl_key[ti] + (G->c[0] >> 3)) % 12u, bq = BL_QMASK[G->c[0] & 7u];
    for (k = 0; k < 12u; k++) {
        if (((bq >> k) & 1u) && nh < 4u)
            ht[nh++] = k;
        if (((B->pmask >> k) & 1u) && nc < 4u)
            ct[nc++] = k;
    }
    if (!nc)
        return n;
    iv = (uint32_t)(n - (int32_t)base + 120) % 12u;
    sh = B->proot - (int32_t)(G->c[0] >> 3);
    for (m = 0; m < nh && ht[m] != iv; m++)
        ;
    if (m < nh)                                  /* a chord tone: this chord's */
        out = n - (int32_t)iv + sh + (int32_t)ct[m < nc ? m : nc - 1u];
    else {                                       /* a note of the key: with the root, in the key */
        sc = (bq >> 3) & 1u ? 0x5ADu : 0xAB5u;
        out = n + sh;
        if (!((sc >> ((uint32_t)(out - (int32_t)bl_key[ti] + 120) % 12u)) & 1u))
            out--;
    }
    while (out - n > 6)
        out -= 12;
    while (n - out > 6)
        out += 12;
    return out;
}

/* SINGLE / UNISON / PWR 2 / PWR 3: key vi's shape, on the strings nearest the hand */
static void bl_fret_key(const track_t *t, bl_t *B, uint32_t vi, uint32_t mode)
{
    static const int8_t SH[4][3] = {{0, 0, 0}, {0, 0, 0}, {0, 7, 0}, {0, 7, 12}};
    static const uint8_t SN[4] = {1, 2, 2, 3};
    bl_voice_t *V = &B->v[vi];
    int32_t nt = bl_hands(t) ? bl_wmap(t, B, V->note) : V->note + (B->pidx != 0xFF ? B->proot : 0), best = 0x7FFFFFFF;
    int32_t bs = -1, capo = bl_capo(t);
    int32_t hand = bl_posfret(t) >= 0 ? bl_posfret(t) : B->pos;
    uint32_t len = SN[mode], s, j, k, use = 0;
    while (nt < BL_OPEN[0])
        nt += 12;
    while (nt + SH[mode][len - 1u] > BL_OPEN[BL_NSTR - 1] + BL_MAXFRET)
        nt -= 12;
    while (mode >= BLS_POW2 && nt - 12 >= BL_OPEN[0])   /* (a power chord: low on the neck, the E and A strings) */
        nt -= 12;
    for (; bs < 0 && len; len = len > 1u ? 1u : 0u) {   /* (a shape that won't fit: the single note) */
        for (s = 0; s + len <= BL_NSTR; s++) {
            int32_t sc = 0, f0 = nt - BL_OPEN[s], ok = 1;
            for (j = 0; j < len; j++) {
                int32_t f = nt + SH[mode][j] - BL_OPEN[s + j];
                ok &= f >= capo && f <= BL_MAXFRET;
                sc += bl_taken(t, B, s + j, vi) ? 60 : 0;
            }
            if (!ok)
                continue;
            sc += 4 * (f0 > hand ? f0 - hand : hand - f0) + (f0 > 12 ? (f0 - 12) * 4 : 0)
                + (mode >= BLS_POW2 ? (int32_t)s * 3 : 0);
            if (sc < best)
                best = sc, bs = (int32_t)s;
        }
        if (bs >= 0)
            break;
    }
    if (bs < 0)
        return;
    for (j = 0; j < len; j++)
        use |= 1u << (bs + (int32_t)j);
    for (k = 0; k < BL_NSTR; k++)                /* its strings from before, not in the shape, and those of keys let
                                                  * go: let go */
        if (B->s[k].own != BL_NONE && !((use >> k) & 1u) && (B->s[k].own == vi || !bl_held(t, B, B->s[k].own)))
            bl_drop(&B->s[k]);
    for (j = 0; j < len; j++) {
        uint32_t si = (uint32_t)bs + j;
        bl_fret(B, si, vi, (uint32_t)(nt + SH[mode][j]),
                mode == BLS_UNISON && len == 2u ? (j ? 229 : -98) : bl_intonation(B));   /* (+6, -2.6 cents) */
    }
    B->pos = (uint8_t)(nt - BL_OPEN[bs]);
}

/* 4 / 5 / 6 STR: the chord of the keys held, voiced on the guitar as a hand could */
typedef struct {
    uint8_t open[BL_NSTR];                       /* the open strings (a capo's) */
    uint16_t mask;                               /* the chord's tones (pitch classes) */
    uint8_t root, b0;                            /* the bass's tone; the bass string */
    int8_t p, tgt, shift;                        /* the position tried (its lowest fret); the one wanted; the
                                                  * bass moved up that many strings */
    int8_t f[BL_NSTR], bf[BL_NSTR];              /* frets (-1 muted): tried, best */
    int32_t best;
} bl_vc_t;
static void bl_vdfs(bl_vc_t *c, uint32_t s, uint32_t cov, int32_t lo, int32_t hi, int32_t opens, int32_t mutes)
{
    int32_t f, cand[6], nc = 0, i;
    if (s == BL_NSTR) {
        int32_t fretted = 0, atlo = 0, above = 0, fingers, sc;
        for (i = c->b0; i < BL_NSTR; i++) {
            fretted += c->f[i] > 0;
            atlo += c->f[i] > 0 && c->f[i] == lo;
            above += c->f[i] > lo;
        }
        fingers = atlo >= 2 ? 1 + above : fretted; /* (a barre across the lowest fret: one finger) */
        sc = __builtin_popcount(cov & c->mask) * 64 - (c->p > c->tgt ? c->p - c->tgt : c->tgt - c->p) * 5
           - (hi >= lo && fretted ? (hi - lo) * 5 : 0) + opens * (c->p <= 4 ? 3 : -4) - mutes * 40 - (fingers > 4 ? 80 : 0) - c->shift * 12;
        if (sc > c->best) {
            c->best = sc;
            for (i = 0; i < BL_NSTR; i++)
                c->bf[i] = c->f[i];
        }
        return;
    }
    {
        uint32_t pc0 = c->open[s] % 12u, bass = s == c->b0;
        if (bass ? pc0 == c->root : (c->mask >> pc0) & 1u)
            cand[nc++] = 0;
        for (f = c->p > 1 ? c->p : 1; f <= c->p + 3 && c->open[s] + f <= BL_OPEN[s] + BL_MAXFRET; f++) {
            uint32_t pc = (pc0 + (uint32_t)f) % 12u;
            if (bass ? pc == c->root : (c->mask >> pc) & 1u)
                cand[nc++] = f;
        }
        if (!nc && !bass)
            cand[nc++] = -1;                     /* (none of its tones in reach: muted) */
    }
    for (i = 0; i < nc; i++) {
        f = cand[i];
        c->f[s] = (int8_t)f;
        bl_vdfs(c, s + 1u, f >= 0 ? cov | 1u << ((c->open[s] + (uint32_t)f) % 12u) : cov,
                f > 0 && f < lo ? f : lo, f > hi ? f : hi, opens + (f == 0), mutes + (f < 0));
    }
}
static void bl_fret_chord(const track_t *t, bl_t *B, uint32_t mode)
{
    bl_vc_t c;
    uint32_t k, n = 0, lv = 0, nstr = mode - BLS_C4 + 4u;
    int32_t low = 128;
    c.mask = 0;
    for (k = 0; k < BL_POLY; k++)
        if (bl_held(t, B, k)) {
            c.mask |= (uint16_t)(1u << (B->v[k].note % 12u));
            if (B->v[k].note < low)
                low = B->v[k].note, lv = k;
            n++;
        }
    if (!n)
        return;
    c.root = (uint8_t)(low % 12);
    if (B->pidx != 0xFF) {                       /* CHORDS: the progression's chord on the lowest key */
        uint32_t r = (uint32_t)(low + B->proot) % 12u;
        c.root = (uint8_t)r;
        c.mask = (uint16_t)(((B->pmask << r) | (B->pmask >> (12u - r))) & 0xFFFu);
    } else if (__builtin_popcount(c.mask) == 1) {   /* one key: the scale's triad on it */
        int32_t r = low, iv[4];
        uint32_t m = chord_tones(t, 1u /* CH_DIA3 */, &r, iv), i;
        for (i = 0; i < m; i++)
            c.mask |= (uint16_t)(1u << ((uint32_t)(r + iv[i] + 120) % 12u));
        c.root = (uint8_t)((r + 120) % 12);
        c.mask |= (uint16_t)(1u << c.root);
    }
    c.tgt = (int8_t)(bl_posfret(t) >= 0 ? bl_posfret(t) : clamp((low - 57) * 2 / 3, 0, 12));
    for (k = 0; k < BL_NSTR; k++)
        c.open[k] = (uint8_t)(BL_OPEN[k] + bl_capo(t));
    c.best = -0x7FFFFFFF;
    for (k = 0; k < BL_NSTR; k++)
        c.f[k] = c.bf[k] = -1;
    for (k = 0; k < 3u && BL_NSTR - nstr + k <= 2u; k++) {   /* the bass on its string, or one or two up (fewer
                                                          * strings, a better shape: C x32010, D xx0232) */
        uint32_t j;
        c.b0 = (uint8_t)(BL_NSTR - nstr + k);
        c.shift = (int8_t)k;
        for (j = 0; j < BL_NSTR; j++)            /* (the strings under the bass: muted) */
            c.f[j] = -1;
        for (c.p = 0; c.p <= 12; c.p++)
            bl_vdfs(&c, c.b0, 0, 99, 0, 0, 0);
    }
    for (k = 0; k < BL_NSTR; k++) {
        uint32_t j, note, o = lv;
        if (c.bf[k] < 0) {
            if (B->s[k].own != BL_NONE)
                bl_drop(&B->s[k]);
            continue;
        }
        note = c.open[k] + (uint32_t)c.bf[k];
        for (j = 0; j < BL_POLY; j++)            /* (fretted by the key of its tone, if one is held) */
            if (bl_held(t, B, j) && B->v[j].note % 12u == note % 12u)
                o = j;
        bl_fret(B, k, o, note, bl_intonation(B));
    }
}
static void bl_voicing(const track_t *t, bl_t *B, uint32_t vi)
{
    uint32_t mode = bl_mode(t);
    if (mode >= BLS_C4)
        bl_fret_chord(t, B, mode);
    else
        bl_fret_key(t, B, vi, mode);
}

/* string si picked `at` samples from now: `amp` the hand's strength (Q15); a ghost is muted by the other hand as it
 * strikes, a dead "chk"; `mute` the palm; `choke` samples once struck until the hand chokes it */
static void bl_hit(bl_t *B, uint32_t si, int32_t at, int32_t amp, int ghost, int32_t mute, int32_t choke)
{
    bl_str_t *S = &B->s[si];
    at = clamp(at, 0, 60000);
    if (!S->on) {                                /* (silent: a clean line) */
        memset(B->buf + BL_SOFS[si], 0, BL_SLEN[si] * sizeof B->buf[0]);
        S->w = 0, S->lp = S->ap = S->exlp = S->last = 0, S->fb = S->fbt = 0, S->r1 = S->r2 = 0;
        S->on = 1, S->lift = 0;
    }
    S->kind = BLK_PICK;
    S->exi = 0, S->exn = 0;                      /* (its length set at its first sample, from the pitch) */
    S->damp = 0, S->quiet = 0;
    S->exv = (int16_t)clamp(amp, 0, 32767);
    S->delay = at;
    S->gh = (uint16_t)(ghost ? at + 1760 : 0);   /* (40 ms of the hand on it) */
    S->twang = 786 * (16384 + amp / 2) / 16384;  /* ~1-2 % sharp at the attack */
    S->fbt = ghost ? 0 : S->fbt / 2;             /* BLOOM: struck again it starts over (half way; muted, from none) */
    S->mute = (int16_t)mute;
    S->choke = choke;
    S->gid = 0;
    S->pend = !ghost;
}

/* a stroke of the hand (STRUM's letters: D U d u x X P k B b 1..6) across the strings held, from `base` samples on, a
 * string every `sms`; `only`: just that key's strings (BL_NONE: all); `join`: a chord still being struck, the strings
 * struck already left ringing, the rest in their places */
static void bl_stroke(const track_t *t, bl_t *B, int c, int32_t base, int32_t sms, int32_t vel, uint32_t only, int join)
{
    uint8_t ord[BL_NSTR];
    uint32_t m = 0, i, lo = 0, hi, down = 1, chord = bl_mode(t) >= BLS_C4;
    int32_t amp = vel, mute = bl_palm(vel), ghost = 0, choke = 0;
    for (i = 0; i < BL_NSTR; i++) {
        const bl_str_t *S = &B->s[i];
        if (S->own != BL_NONE && bl_held(t, B, S->own) && (only == BL_NONE || S->own == only))
            ord[m++] = (uint8_t)i;
    }
    if (!m)
        return;
    hi = m;
    switch (c) {
    case 'U': case 'u': case 'X': case 'k':
        down = 0;
        if (chord && m > 3u)                     /* an up stroke: the top strings */
            lo = m - (m > 5u ? 4u : 3u);
        amp = bl_m(vel, c == 'u' ? 16384 : 24576);
        ghost = c == 'X';
        choke = c == 'k' ? 2400 : 0;
        sms = sms * 3 / 4;
        break;
    case 'd':
        amp = bl_m(vel, 19661);
        break;
    case 'x':
        ghost = 1;
        break;
    case 'P':                                    /* palm-muted: the low strings */
        mute = 26000, amp = bl_m(vel, 27853);
        hi = chord && m > 3u ? 3u : m;
        break;
    case 'B':
        hi = 1;
        break;
    case 'b':
        lo = m > 1u ? 1u : 0u, hi = lo + 1u, amp = bl_m(vel, 29491);
        break;
    default:
        if (c >= '1' && c <= '6') {
            lo = (uint32_t)(c - '1') < m ? (uint32_t)(c - '1') : m - 1u;
            hi = lo + 1u;
            amp = bl_m(vel, lo ? 24576 : 29491); /* (the fingers lighter than the thumb) */
        }
        break;
    }
    for (i = lo; i < hi; i++) {
        uint32_t k = down ? i - lo : hi - 1u - i, si = ord[i];
        int32_t at = base + (int32_t)k * sms;
        bl_str_t *S = &B->s[si];
        if (join && S->gid == B->gid && !S->lift)
            continue;
        if (k && sms > 8)                        /* (a hand is never even) */
            at += bl_rnd(&B->rng) * (sms / 4) >> 15;
        bl_hit(B, si, at, k ? bl_m(amp, 32767 - (int32_t)k * 2600) : amp, ghost, mute, choke);   /* (the pick digs in
                                                  * where it starts: a down stroke leans on the bass, an up on the top) */
        S->gid = B->gid;
    }
    B->sgid = B->gid;
    B->since = 0;
    B->scr = (base > 0 ? base : 0) + BL_SCR, B->scrv = amp;   /* the pick's scrape, as the first string is struck */
    if (ghost)
        B->A.chuck = B->A.chuck > 3277 ? B->A.chuck : 3277;
    if (!B->A.bn && (uint32_t)t->p[P_E4] % BLA_N_ != BLA_GLASS && (bl_rand(B) + 32768) < bl_spark_level(t, 0) / 2)   /* a hard
                                                  * strike on a hot amp: it spits (GLASS, clean: never) */
        bl_burst(&B->A, (base > 0 ? base : 0) + 40 + (bl_rand(B) + 32768) % 400);
}

/* hammered on / pulled off: key vi's strings (fretting `from`), d semitones on, if they reach; 1 done */
static int bl_tap(bl_t *B, uint32_t from, uint32_t vi, int32_t d, int32_t vel)
{
    uint32_t k, n = 0;
    for (k = 0; k < BL_NSTR; k++) {
        const bl_str_t *S = &B->s[k];
        if (S->own == from && !S->damp) {
            int32_t f = (int32_t)S->note + d - BL_OPEN[k];
            if (f < 0 || f > BL_MAXFRET + 3)
                return 0;
            n++;
        }
    }
    if (!n)
        return 0;
    for (k = 0; k < BL_NSTR; k++) {
        bl_str_t *S = &B->s[k];
        if (S->own == from && !S->damp) {
            S->own = (uint8_t)vi;
            S->note = (uint8_t)((int32_t)S->note + d);
            S->iv = (int8_t)((int32_t)S->note - (int32_t)B->v[vi].note);
            S->kind = d > 0 ? BLK_HAMMER : BLK_PULL;
            S->exi = 0, S->exn = 0, S->delay = 0, S->gh = 0, S->damp = 0, S->lift = 0, S->choke = 0;
            S->exv = (int16_t)bl_m(vel, d > 0 ? 13107 : 18022);
            S->twang = 262;
        }
    }
    return 1;
}

static void bl_tuning(const track_t *t, bl_t *B)  /* the track's TUNE (each note on, each block) */
{
    uint32_t s, k = (uint32_t)bl_hv(t, BL_XTUNE, 5, 0);
    for (s = 0; s < BL_NSTR; s++)
        BL_OPEN[s] = (uint8_t)(BL_OPEN0[s] + BL_TUNES[k][s]);
}
static void bl_note_on(track_t *t, voice_t *v)
{
    bl_t *B = bl_of(t);
    bl_tuning(t, B);
    const bl_pat_t *P = bl_pat(t);
    uint32_t vi = (uint32_t)(v - t->v), k, fresh = 1, elapsed = 0, chord = bl_mode(t) >= BLS_C4;
    bl_voice_t *V;
    int32_t vel = v->vel * 258;
    if (vi >= BL_POLY)
        return;
    if (!B->rng)
        B->rng = rng() | 1u;
    V = &B->v[vi];
    for (k = 0; k < BL_POLY; k++) {              /* a chord being struck: this key joins it */
        const bl_voice_t *W = &B->v[k];
        if (W != V && bl_held(t, B, k) && W->gid == B->gid && W->age < BL_CHORD_WIN) {
            fresh = 0;
            elapsed = W->age > elapsed ? W->age : elapsed;
        }
    }
    if (t->slide_glide && seq_strike && !chord)  /* the sequencer slides a tone or less (POLY: a new voice): hammered
                                                  * on / pulled off the note sounding, its string carried on */
        for (k = 0; k < BL_POLY; k++) {
            bl_voice_t *W = &B->v[k];
            int32_t d = (int32_t)v->note - (int32_t)W->note;
            if (W != V && bl_held(t, B, k) && d && d >= -2 && d <= 2) {
                V->note = v->note, V->vel = vel, V->gated = 1, V->age = 0, V->gid = W->gid, V->inc = W->inc;
                V->handed = 0;
                if (bl_tap(B, k, vi, d, vel)) {
                    W->handed = 1;
                    return;
                }
            }
        }
    if (fresh) {
        B->gid++;
        B->dir = seq_strike ? ((seq_strike - 1u) & 1u) == 0u   /* the sequencer: the hand's way at that step; */
               : B->since < 15435u ? !B->dir : 1u;  /* keys: struck again within 350 ms the hand comes back up, else down */
        B->pt = 0;
        B->cvel = 0;
        for (k = 0; k < BL_POLY; k++)            /* (no other key held: the progression from its start) */
            if (&B->v[k] != V && bl_held(t, B, k))
                break;
        if (k == BL_POLY)
            B->ppt = 0;
    }
    bl_pset(t, B, bl_pstep(t, B, 0, 0));
    if (seq_strike && !B->dir)                   /* (an up stroke: lighter) */
        vel = bl_m(vel, 24576);
    V->vel = vel;
    V->note = v->note;
    V->gated = 1;
    V->handed = 0;
    V->age = 0;
    V->gid = B->gid;
    B->cvel = vel > B->cvel ? vel : B->cvel;
    bl_voicing(t, B, vi);
    if (!fresh) {                                /* joins the strum under way (a pattern: if it struck) */
        if (bl_hands(t) && B->wc >= '1' && B->wc <= '6')
            return;                              /* (WHEEL, fingerpicked: the one string the style picked) */
        if (!P || B->sgid == B->gid)
            bl_stroke(t, B, bl_hands(t) && B->wc ? B->wc : B->dir ? 'D' : 'U', -(int32_t)elapsed, bl_sms(t), vel,
                      BL_NONE, 1);
        return;
    }
    if (bl_hands(t) && seq_strike) {           /* WHEEL: the step's one stroke, as STRUM's style plays that step
                                                  * (a pattern: its stroke there, its rests the hand's way; a speed:
                                                  * down / up), a few ms loose and a little louder or softer */
        uint32_t sn = bl_strum(t), sl, j = 0;
        int32_t fe = bl_hv(t, BL_XFEEL, 10, 5), ph = seq_bar_phase(0, 0), c = B->dir ? 'D' : 'U';
        int32_t off = fe ? (bl_rand(B) + 32768) % (53 * fe + 1) : 0;   /* (FEEL: 5, up to 6 ms late; 10, 12) */
        if (sn >= BL_NSPR) {
            const bl_pat_t *W = &BL_PAT[sn - BL_NSPR];
            sl = bl_pslot(W);
            if (ph >= 0)
                j = ((uint32_t)ph + sl / 2u) / sl;
            if (W->s[j % W->len] != '.')
                c = W->s[j % W->len];
        }
        vel = bl_m(vel, 32768 - 655 * fe + (bl_rand(B) + 32768) % (1311 * fe + 1));   /* (FEEL 5: 90 .. 110 %) */
        B->wc = (uint8_t)c;
        bl_stroke(t, B, c, off, sn >= BL_NSPR ? bl_psms(&BL_PAT[sn - BL_NSPR]) : bl_sms(t), vel,
                  (c >= '1' && c <= '6') || c == 'B' || c == 'b' ? BL_NONE : vi, 0);
        return;
    }
    if (P) {                                     /* a pattern: on its beat it strikes; off it, at once */
        int32_t ph = seq_bar_phase(0, 0), c = 'D';
        uint32_t slot = bl_pslot(P), j = 0, r = 0;
        if (ph >= 0) {
            j = (uint32_t)ph / slot, r = (uint32_t)ph % slot;
            if (slot - r < 441u && P->s[(j + 1u) % P->len] != '.')
                return;                          /* (the hand on its way: the pattern's next step strikes it) */
            if (r < 441u)
                c = P->s[j % P->len];
        } else {
            c = P->s[0];
        }
        B->pslot = (int32_t)j, B->pfresh = 1;
        bl_stroke(t, B, c == '.' ? 'D' : c, 0, bl_psms(P), vel, BL_NONE, 0);
        return;
    }
    bl_stroke(t, B, B->dir ? 'D' : 'U', 0, bl_sms(t), vel, chord ? BL_NONE : vi, 0);
}

/* CHORDS, this block: where the progression's next chord starts in it, the hand moves to it (and, with no pattern
 * to strike it, strums it there) */
static void bl_changes(const track_t *t, bl_t *B, uint32_t n)
{
    uint32_t k, held = 0, left = 0;
    int32_t at;
    if (!bl_prog(t)) {
        if (B->pidx != 0xFF)
            bl_pset(t, B, -1);
        return;
    }
    for (k = 0; k < BL_POLY; k++)
        held |= (uint32_t)bl_held(t, B, k);
    at = bl_pstep(t, B, 0, &left);
    if (held && (at != (int32_t)B->pidx || left < n)) {
        int32_t off = at != (int32_t)B->pidx ? 0 : (int32_t)left;
        int32_t nx = at != (int32_t)B->pidx ? at : bl_pstep(t, B, left, 0);
        uint32_t mode = bl_mode(t);
        bl_pset(t, B, nx);
        if (mode >= BLS_C4) {
            bl_fret_chord(t, B, mode);
        } else {
            for (k = 0; k < BL_POLY; k++)
                if (bl_held(t, B, k))
                    bl_fret_key(t, B, k, mode);
        }
        B->gid++;
        if (!bl_pat(t) && !bl_hands(t))          /* (a pattern, a WHEEL: its next stroke strikes the new chord) */
            bl_stroke(t, B, 'D', off, bl_sms(t), B->cvel, BL_NONE, 0);
    }
    B->ppt += n;
}

/* the pattern's hand, this block: a stroke where a step starts in it */
static void bl_pattern(const track_t *t, bl_t *B, uint32_t n)
{
    const bl_pat_t *P = bl_pat(t);
    uint32_t k, held = 0, slot, a, j;
    int32_t ph;
    int c;
    if (!P) {
        B->pfresh = 0;
        return;
    }
    for (k = 0; k < BL_POLY; k++)
        held |= (uint32_t)bl_held(t, B, k);
    ph = seq_bar_phase(0, 0);
    a = ph >= 0 ? (uint32_t)ph : B->pt;
    B->pt += n;
    if (!held) {
        B->pfresh = 0;
        return;
    }
    slot = bl_pslot(P);
    j = (a + slot - 1u) / slot;
    if (j * slot < a + n && !(B->pfresh && (int32_t)j == B->pslot)) {
        c = P->s[j % P->len];
        if (P->hum && c != '.') {                /* (the hand mutes some, at random) */
            int32_t r = bl_rand(B) + 32768;
            c = c == 'D' ? (r < 7864 ? 'x' : 'D') : (r < 29491 ? 'X' : 'U');
        }
        if (c != '.')
            bl_stroke(t, B, c, (int32_t)(j * slot - a), bl_psms(P), B->cvel, BL_NONE, 0);
    }
    B->pfresh = 0;
}

/* one string, n samples, into y (Q15) */
static void bl_string(bl_t *B, uint32_t si, const track_t *t, int32_t *y, uint32_t n, int rect)
{
    bl_str_t *S = &B->s[si];
    int16_t *buf = B->buf + BL_SOFS[si];
    int32_t len = BL_SLEN[si];
    int32_t pick = t->p[P_E0] * 258, bloom = t->p[P_E3] * 258;
    uint32_t q, r, L16, i, dpk, dpu, dpu2, pc, fin, fmin;
    int32_t loss, cut, bright, lim, fres_a, fres_b, fres_c, th, imp, mut;
    fres_t R;
    /* its period (Q16), the twang taking it sharp; its detune */
    fin = (uint32_t)(((uint64_t)S->inc * (uint32_t)(65536 + S->det)) >> 16);
    fin = (uint32_t)(((uint64_t)fin * (uint32_t)(65536 + S->twang)) >> 16);
    fmin = 0xFFFFFFFFu / (uint32_t)(len - 2) + 1u;
    fin = fin < fmin ? fmin : fin;               /* (the line's floor: two semitones under the open string) */
    q = 0xFFFFFFFFu / fin, r = 0xFFFFFFFFu - q * fin;
    L16 = (q << 16) + clamp((int32_t)(r / ((fin >> 16) + 1u)), 0, 65535) - 98304;   /* (less the loop's own 1.5) */
    if (L16 > (uint32_t)(len - 2) << 16)
        L16 = (uint32_t)(len - 2) << 16;
    /* the low end of PICK: a thumb, no pick: a longer, rounder push and no click (th, Q15) */
    th = pick < 9830 ? (9830 - pick) * 10 / 3 : 0;
    if (!S->exn) {
        int32_t per = (int32_t)(L16 >> 16) + 1;
        per = S->kind == BLK_HAMMER ? per / 3 : S->kind == BLK_PULL ? per / 2 : per + bl_m(per, th) / 2;
        S->exn = (uint16_t)clamp(per, 8, len);
    }
    S->twang = (int32_t)(((int64_t)S->twang * 64702) >> 16);   /* settles in ~50 ms */
    if (S->gh)                                   /* a ghost strum: the hand on the strings */
        S->gh = S->gh > n ? (uint16_t)(S->gh - n) : 0u;
    mut = S->damp || S->gh > 0 || (S->lift && S->delay > 0);
    loss = mut ? 29491 : 32748 - (S->mute * 197 >> 15);        /* 0.9 / 0.9994 (palm mute: more) */
    cut = mut ? 4915 : 23593 + (pick * 8519 >> 15);            /* 0.15 / 0.72 + 0.26 PICK */
    cut = cut - (int32_t)((int64_t)cut * S->mute * 19661 >> 30);
    bright = 8192 + (int32_t)((int64_t)pick * (19661 + (S->exv * 13107 >> 15)) >> 15) * 3 / 4;
    bright -= bl_m(bright, th) / 2;
    imp = 65536 - th * 2;                        /* the pick's click */
    if (S->kind == BLK_HAMMER)                   /* a finger hammered on: a dull thud, no click */
        bright = 2600, imp = 0;
    else if (S->kind == BLK_PULL)                /* pulled off: the finger snaps the string a little */
        bright = 7000, imp = 40000;
    lim = rect;
    dpk = (L16 >> 16) * (uint32_t)(5243 + ((32767 - pick) * 7209 >> 15)) >> 15;   /* the pick's place: 0.16 .. 0.38 */
    dpu = (L16 >> 16) * (uint32_t)(8192 - (t->p[P_E1] * 5570 >> 7)) >> 15;          /* the pickup: 0.25 .. 0.08 */
    {                                            /* PICKUP: where (and the second one, BOTH QUACK) */
        static const uint16_t PF[11] = {0, 8192, 4915, 2621, 8192, 8192, 655, 16384, 0, 0, 10923};
        uint32_t per = L16 >> 16;
        pc = (uint32_t)bl_hv(t, BL_XPICKUP, 10, 0);
        if (pc == 8u)
            dpu = per * (8192u - si * 1100u) >> 15;
        else if (pc == 9u)
            dpu = per * (uint32_t)B->ghf >> 15;
        else if (pc)
            dpu = per * PF[pc] >> 15;
        dpu2 = per * 2621u >> 15;
        dpu = dpu < 1u ? 1u : dpu;
    }
    /* BLOOM: grows while held (RECTIFY's softer), its resonator at the octave */
    if (bloom && S->held && !S->damp && !S->delay && !S->gh) {   /* (only once struck: a slow strum's last string
                                                   * waits, and must not arrive howling; a hand on it stops it) */
        int32_t b2 = bl_m(bloom, bloom), rate = 3277 + b2 * 3 / 2, fv, to;   /* (2026-11-23: tamer: slower, lower) */
        S->fbt += 24 * (int32_t)n / 32;
        fv = (int32_t)(((int64_t)S->fbt * rate) >> 15) - 8192;
        to = bl_m(clamp(fv, 0, rect ? BL_FBMAX * 2 / 3 : BL_FBMAX), bloom);
        S->fb = to >= S->fb ? to : S->fb * 31 / 32;  /* (it grows as it did; struck again, it eases off, no cut) */
    } else {
        S->fb = S->fb * 31 / 32;
    }
    {
        uint32_t f16 = (uint32_t)(((uint64_t)fin * 1411200u) >> 32);   /* its octave, Hz * 16 */
        f16 = f16 > 8000u * 16u ? 8000u * 16u : f16;
        fres_coef(&R, f16, f16 / 8u);
        fres_a = R.a, fres_b = R.b, fres_c = R.c;
    }
    for (i = 0; i < n; i++) {
        int32_t rp, i0, fr, a, b, x, o;
        if (S->delay > 0 && !--S->delay)          /* (not struck yet: what it rang with rings on) */
            S->lift = 0;
        rp = (int32_t)(S->w << 16) - (int32_t)L16;
        while (rp < 0)
            rp += len << 16;
        i0 = rp >> 16, fr = (rp & 0xFFFF) >> 4;
        a = buf[i0] << 2, b = buf[i0 + 1 < len ? i0 + 1 : 0] << 2;
        x = a + (((b - a) * fr) >> 12);
        S->lp += bl_m(cut, x - S->lp);
        x = bl_m(S->lp, loss);
        o = (-x >> 2) + S->ap;                    /* stiffness: an all-pass, g -0.25 */
        S->ap = x + (o >> 2);
        x = o;
        if (!S->delay && S->exi < S->exn) {       /* the pick: a noisy burst a period long, its brightness */
            int32_t nz = bl_rand(B) * (S->exi < S->exn / 3u ? 2 : 1) / 2 + (S->exi == 0 ? imp : 0);
            S->exlp += bl_m(bright, nz - S->exlp);
            x += bl_m(S->exlp, S->exv);
            S->exi++;
        }
        if (S->fb) {                              /* BLOOM: its own howl, at the octave, fed back */
            int32_t h = bl_m(bl_tanh(S->last * 3), S->fb) << 10, ry;   /* (the resonator at 2^10 finer: its input
                                                          * is under one LSB a sample, the rounding ate the howl) */
            ry = (int32_t)(((int64_t)fres_a * h + (int64_t)fres_b * S->r1 + (int64_t)fres_c * S->r2) >> 30);
            ry = clamp(ry, -(1 << 28), 1 << 28);
            S->r2 = S->r1, S->r1 = ry;
            x += ry >> 11;
        }
        if (lim)                                  /* the string can only swing so far */
            x = x - (int32_t)((int64_t)x * (x < 0 ? -x : x) >> 17) / 2;   /* (RECTIFY: softer) */
        else
            x = bl_tanh(bl_m(x, 19661)) * 5 / 3;
        x = clamp(x, -131000, 131000);
        buf[S->w] = (int16_t)(x >> 2);
        S->last = x;
        {                                         /* the combs: the pick's place and the pickup's, off the line */
            int32_t w0 = (int32_t)S->w;
            int32_t ik = w0 - (int32_t)dpk, iu = w0 - (int32_t)dpu, iku = w0 - (int32_t)(dpk + dpu);
            ik += ik < 0 ? len : 0, iu += iu < 0 ? len : 0, iku += iku < 0 ? len : 0;
            int32_t wu = pc ? 31 : 22, wk = pc ? 26 : 19;   /* (PICKUP chosen: its comb nearly whole) */
            o = x - ((buf[ik] << 2) * 27 >> 5) - ((buf[iu] << 2) * wu >> 5) + ((buf[iku] << 2) * wk >> 5);
            if (pc == 4u || pc == 5u) {          /* (BOTH, QUACK: the bridge pickup too; summed, or against) */
                int32_t iv = w0 - (int32_t)dpu2, ikv = w0 - (int32_t)(dpk + dpu2), o2;
                iv += iv < 0 ? len : 0, ikv += ikv < 0 ? len : 0;
                o2 = x - ((buf[ik] << 2) * 27 >> 5) - ((buf[iv] << 2) * wu >> 5) + ((buf[ikv] << 2) * wk >> 5);
                o = pc == 4u ? (o + o2) >> 1 : (o - o2) * 3 >> 1;
            }
        }
        S->w = (uint16_t)(S->w + 1 < len ? S->w + 1 : 0);
        y[i] = o;
    }
}

/* a key: its pitch for the strings it frets; let go, the fingers lift (a soft chuck); MONO legato hammers on */
static void bl_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    bl_t *B = bl_of(t);
    uint32_t vi = (uint32_t)(v - t->v), k, chord = bl_mode(t) >= BLS_C4;
    bl_voice_t *V;
    (void)out;
    if (vi >= BL_POLY)
        return;
    V = &B->v[vi];
    V->inc = m->inc;
    V->age = V->age < 0x7FFFFFFFu - n ? V->age + n : V->age;
    if (V->gated && !v->gate) {                   /* released: fingers on its strings, a soft chuck */
        V->gated = 0;
        for (k = 0; k < BL_NSTR; k++)
            if (B->s[k].own == vi)
                B->s[k].damp = 1;
        if (!V->handed)
            B->A.chuck = B->A.chuck > 4915 ? B->A.chuck : 4915;
    } else if (!V->gated && v->gate) {            /* gated again with no note_on (MONO: a key on its releasing
                                                   * voice): picked again, BLOOM from the start */
        V->gated = 1, V->handed = 0;
        V->note = v->note;
        B->gid++;
        bl_voicing(t, B, vi);
        for (k = 0; k < BL_NSTR; k++)
            if (B->s[k].own == vi)
                B->s[k].fbt = 0;
        B->dir ^= 1u;
        bl_stroke(t, B, B->dir ? 'D' : 'U', 0, bl_sms(t), V->vel, vi, 0);
    } else if (V->gated && v->note != V->note) {  /* legato (MONO): the next note fretted with no pick: */
        int32_t d = (int32_t)v->note - (int32_t)V->note, ad = d < 0 ? -d : d;   /* hammered on going up, pulled
                                                                                 * off coming down */
        int tap = t->slide_glide ? ad <= 2 : !p[P_GLIDE];   /* (with GLIDE it slides; the sequencer's slide of a
                                                         * tone or less is a hammer: the pitch there at once) */
        int moved = 0;
        if (!chord && (tap ? ad <= 5 : 1)) {      /* (a stretch of five frets at most) */
            uint32_t ok = 1;
            for (k = 0; k < BL_NSTR; k++)
                if (B->s[k].own == vi && !B->s[k].damp
                    && ((int32_t)B->s[k].note + d < BL_OPEN[k] - (tap ? 0 : 2)
                        || (int32_t)B->s[k].note + d > BL_OPEN[k] + BL_MAXFRET + 3))
                    ok = 0;
            if (ok) {
                V->note = v->note;
                if (tap)
                    moved = bl_tap(B, vi, vi, d, V->vel);
                else
                    for (k = 0; k < BL_NSTR; k++)
                        if (B->s[k].own == vi && !B->s[k].damp)
                            B->s[k].note = (uint8_t)((int32_t)B->s[k].note + d), moved = 1;
            }
        }
        if (moved && tap && t->slide_glide)
            v->pitch_cur = v->pitch16, v->gstep = 0;
        if (!moved) {                             /* out of reach (or a chord): fretted anew, picked */
            V->note = v->note;
            B->gid++;
            bl_voicing(t, B, vi);
            bl_stroke(t, B, 'D', 0, bl_sms(t), V->vel, chord ? BL_NONE : vi, 0);
        }
    }
}

/* the guitar, this block: the strings' pitches from the keys fretting them, the pattern's hand, the strings into
 * out (before the amp) */
/* each block, first: STRUM and PROG taken from their knobs, on a bar line while the transport runs (bl_strum) */
static void bl_quant(const track_t *t, bl_t *B)
{
    uint32_t bar = 0;
    int32_t ph = seq_bar_phase(&bar, 0);
    if (ph < 0 || !B->sapp || bar != B->qbar) {
        B->sapp = (uint8_t)(clamp(t->p[P_E6], 0, BL_STRUM_N - 1) + 1);
        B->papp = (uint8_t)(clamp(t->p[BL_XPROG], 0, (int32_t)BL_NPROG) + 1);
        B->qbar = bar;
    }
}
static void bl_strings(track_t *t, bl_t *B, int32_t *out, uint32_t n)
{
    int32_t y[CTL], s[CTL];
    int32_t pick = t->p[P_E0] * 258, scra, bloomvis = 0;
    uint32_t k, i, rect = (uint32_t)t->p[P_E4] % BLA_N_ == BLA_RECT, any = 0;
    int32_t hs[CTL], pz, ch, bd;
    bl_tuning(t, B);
    pz = bl_hv(t, BL_XPINCH, 10, 0), ch = bl_hv(t, BL_XCHIME, 10, 0);
    bd = bl_hv(t, BL_XBODY, 9, 0);
    {                                            /* (PICKUP GHOST: the drift, 6 s along the string and back) */
        uint32_t ps;
        int32_t tri;
        B->ghph = (B->ghph + n) % 264600u, ps = B->ghph;
        tri = (int32_t)(ps * 65534u / 264600u);
        tri = tri < 32767 ? tri : 65534 - tri;
        B->ghf = 1638 + bl_m(tri, 9175);
    }
    for (k = 0; k < BL_NSTR; k++) {
        bl_str_t *S = &B->s[k];
        if (S->own != BL_NONE && !S->damp) {      /* (a damped string keeps the pitch it had: its key may be
                                                   * someone else's now) */
            const bl_voice_t *V = &B->v[S->own];
            uint32_t inc = V->inc ? V->inc : pitch_inc(clamp((int32_t)V->note * 16, 0, 2047));
            S->inc = S->iv ? (uint32_t)(((uint64_t)inc * fmt_ratio(S->iv * 16)) >> 16) : inc;
            S->held = V->gated;
        } else {
            S->held = 0;
        }
        if (!S->inc)
            S->inc = pitch_inc(clamp((int32_t)S->note * 16, 0, 2047));
    }
    B->since = B->since < 0x7FFFFFFFu - n ? B->since + n : B->since;
    bl_quant(t, B);
    bl_changes(t, B, n);
    bl_pattern(t, B, n);
    for (i = 0; i < n; i++)
        s[i] = hs[i] = 0;
    for (k = 0; k < BL_NSTR; k++) {
        bl_str_t *S = &B->s[k];
        int32_t pk = 0;
        B->sv[k] = 0;
        if (!S->on)
            continue;
        if (S->pend && S->delay < (int32_t)n) {   /* (the scene: its pick heard this block) */
            S->pend = 0, B->shit[k]++;
            if (pz && (uint32_t)(bl_rand(B) + 32768) % 10u < (uint32_t)pz)   /* PINCH: a harmonic squeals */
                B->pzinc = S->inc * (bl_rand(B) & 1 ? 3u : 4u), B->pzamp = 5000;
        }
        if (S->choke && !S->delay && !(S->choke = S->choke > (int32_t)n ? S->choke - (int32_t)n : 0))
            S->damp = 1;                          /* (choked: the hand on it) */
        bl_string(B, k, t, y, n, (int)rect);
        for (i = 0; i < n; i++) {
            s[i] += y[i] >> 1;
            if (k >= 3u)
                hs[i] += y[i] >> 1;                  /* (CHIME: the three high strings) */
            pk = y[i] > pk ? y[i] : -y[i] > pk ? -y[i] : pk;
        }
        bloomvis = S->fb > bloomvis ? S->fb : bloomvis;
        B->sv[k] = (uint8_t)(pk >> 5 > 255 ? 255 : pk >> 5);
        if (S->damp && !S->delay && pk < 24) {    /* (damped and silent: off, till it is struck) */
            if (++S->quiet > 4u)
                S->on = 0;
        } else {
            S->quiet = 0;
        }
        any = 1;
    }
    B->vis = bloomvis > B->vis ? bloomvis : B->vis - (B->vis >> 8);   /* (the scene's: the loudest bloom, easing off) */
    if (!any && B->scr <= 0)
        return;
    scra = pick > 13107 ? bl_m((pick - 13107) * 5 / 3, B->scrv) / 6 : 0;   /* the scrape: PICK past 40 % */
    for (i = 0; i < n; i++) {
        int32_t x = s[i];
        if (ch) {                                /* CHIME: the high strings an octave up (rectified), a 12-string */
            int32_t a = hs[i] < 0 ? -hs[i] : hs[i];
            B->cdc += (a - B->cdc) >> 8;
            x += (a - B->cdc) * ch >> 4;
        }
        if (B->pzamp > 16) {                     /* PINCH: the squeal, fading */
            int32_t v = (int32_t)(B->pzph >> 16) - 32768;
            B->pzph += B->pzinc;
            x += bl_m((v < 0 ? -v : v) * 2 - 32768, B->pzamp);
            B->pzamp -= B->pzamp >> 12;
        }
        if (bd) {                                /* BODY: the strings through what the guitar is made of */
            const uint16_t *M = BL_BODY[bd];
            int32_t b1, b2, q1 = 32768 / M[1], q2 = 32768 / M[4];
            (void)bl_svf(&B->bod[0], x, bl_f(M[0]), q1, &b1);
            (void)bl_svf(&B->bod[2], x, bl_f(M[3]), q2, &b2);
            x = x * M[6] / 1000 + (bl_m(b1, q1) * M[2] + bl_m(b2, q2) * M[5]) * 3 / 1000;   /* (x 3: the body's own
                                                  * voice, not an EQ's bump) */
            if (bd == 3) {                       /* (GOURD: the jawari, its peaks buzzing) */
                int32_t th = 2400, ex = x > th ? x - th : x < -th ? x + th : 0;
                x += bl_m(ex, 22000) - (ex >> 2);
            }
        }
        if (B->scr > 0) {                                        /* the pick scraping the strings' winding */
            B->scr--;
            if (scra && B->scr < BL_SCR) {
                int32_t nz = bl_rand(B);
                B->scrl += (nz - B->scrl) >> 2;
                x += bl_m(bl_m(nz - B->scrl, scra), B->scr * 149);   /* (fading: 149 = 32767 / BL_SCR) */
            }
        }
        out[i] += mulq15(mulq15(x, 26000), VOICE_FS);           /* (at a voice's level: bl_post's amp next) */
    }
}

static int eng_mem_is(const track_t *t, uint32_t e);   /* engines.c */

/* the part's amp and cab, after its voices (voice.c track_render): the guitar's strings into one amp. `side`:
 * SPREAD's left voices (one amp: one place, they join the rest). Rests once a while has been silent */
static void bl_post(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    const int16_t *p = t->p;
    bl_t *B;
    bl_amp_t *A;
    uint32_t i, amp = (uint32_t)p[P_E4] % BLA_N_, any = 0;
    int32_t gain = p[P_E2] * 258, tone = p[P_E1] * 258, cab = p[P_E7] * 258;
    int32_t g, fpre, fpk, fpres, kpres, fhp, flow, fbox, kbox, flp1, flp2, mk, flead, si, xf;
    int32_t fbite, kbite, qlp1, fnot, kroom;
    if (!eng_mem_is(t, ENGI_DIGITAL))
        return;
    B = bl_of(t), A = &B->A;
    if (n > CTL)
        n = CTL;
    bl_strings(t, B, out, n);                                    /* (the guitar: its strings into the part) */
    for (i = 0; i < n; i++) {
        if (side)
            out[i] += side[i], side[i] = 0;
        any |= (uint32_t)out[i];
    }
    A->quiet = any ? 0u : A->quiet < 0x7FFFFFFFu - n ? A->quiet + n : A->quiet;
    if (A->quiet > 22050u && !A->bn && !A->spk && A->chuck <= 30)
        return;                                                  /* (half a second of nothing: the cab has rung out) */
    g = 1 + (int32_t)((int64_t)60 * bl_m(gain, gain) >> 15);
    fpre = bl_f(120 + (500 * gain >> 15));                       /* (a one-pole high-pass: its coefficient) */
    fpk = bl_f(3000);
    fpres = bl_f(2800), kpres = 8192 + (bl_m(tone, 32767) * 3 / 4);   /* BITE: with TONE */
    fhp = bl_f(70 + (60 * (32767 - cab) >> 15));
    flow = bl_f(90 + (140 * (32767 - cab) >> 15));
    /* CAB, small open-back combo .. closed 4x12: boxy at 900 Hz .. the mud scooped at 380; the cone breaking up (its
     * bite) 1.9 kHz +2 dB .. 2.6 kHz +5 dB; the roll-off from ~4 kHz, its edge resonant on a big cab; a cone's notch
     * 6.2 .. 5.2 kHz (the jagged top that eats the fizz); the floor in the mic, 1.1 ms on, 0.2 .. 0.3 */
    fbox = bl_f(380 + (520 * (32767 - cab) >> 15)), kbox = -10000 + bl_m(32767 - cab, 26000);
    fbite = bl_f(1900 + (700 * cab >> 15)), kbite = 6500 + bl_m(cab, 11850);
    flp1 = bl_f(3900 + (1100 * cab >> 15)), qlp1 = 36409 - bl_m(cab, 14000);
    flp2 = bl_f(4900 + (1100 * cab >> 15));
    fnot = bl_f(6200 - (1000 * cab >> 15));
    kroom = 6554 + bl_m(cab, 3277);
    mk = 32767 + (gain < 16384 ? (16384 - gain) * 9 / 2 : 0);   /* x1 .. x3.25 below half GAIN */
    flead = bl_f(720);
    si = amp == BLA_GLASS ? 0 : bl_spark_level(t, B->vis);      /* (GLASS: a clean amp spits no static) */
    xf = t->xf_on && t->xf ? (int32_t)(t->xf - 1u) * 8192 : 32767;   /* (an engine switch's fade: XF_BLOCKS 4) */
    if (!A->rng)
        A->rng = rng() | 1u;
    for (i = 0; i < n; i++) {
        int32_t x = out[i], bp, ax, o, c = 0;
        bl_svf(A->sv[0], x, fpk, 21845, &bp);                    /* the pickup's resonance */
        x += bp * 3 / 5;
        A->hp += bl_m(fpre, x - A->hp);                          /* the pre-emphasis */
        x -= A->hp;
        if (amp == BLA_LEAD) {                                   /* LEAD: a mid hump into the drive, the lows
                                                                  * thinned (a screamer before a tube amp) */
            int32_t mb;
            bl_svf(A->sv[6], x, flead, 39000, &mb);
            x = x / 3 + mb * 2;
        }
        if (amp == BLA_HEX) {                                    /* HEX: the lows cut tight before the drive */
            A->hlp += bl_m(bl_f(260), x - A->hlp);
            x -= A->hlp - A->hlp / 4;
        } else if (amp == BLA_GLASS) {                           /* GLASS: GAIN only leans on it */
            g = 1 + g / 10;
        } else if (amp == BLA_VELVET) {                          /* VELVET: the highs rounded first */
            A->vlp += bl_m(bl_f(2200), x - A->vlp);
            x = A->vlp;
        }
        x *= g;
        x = x - (int32_t)((int64_t)x * A->sag * 9830 >> 30);     /* (the power section sags) */
        ax = x < 0 ? -x : x;
        A->env += (ax - A->env) >> 10;
        A->sag += ((clamp(A->env / 5, 0, 32767)) - A->sag) >> 12;
        switch (amp) {
        case BLA_TUBE:                                           /* asymmetric, two soft stages */
            o = bl_tanh(x + 8192) - 8028;
            o = bl_tanh(o * 8 / 5 + 3277) - 3266;
            break;
        case BLA_FUZZ:                                           /* hard, square; it sputters out */
            o = clamp(x * 2, -32767, 32767);
            o = o - bl_m(bl_m(o, o), o) / 5;
            if (A->env < 655)
                o = o * A->env / 655;
            break;
        case BLA_LEAD:                                           /* the screamer's diodes, even; then the tube */
            o = bl_tanh(x * 3 / 2);
            o = bl_tanh(o * 8 / 5 + 3277) - 3266;
            break;
        case BLA_HEX: {                                          /* hard, lopsided, gated; an octave down under it */
            int32_t h = bl_tanh(x * 3), lv = clamp(A->env / 6, 0, 26000);
            o = bl_tanh(h * 2 + 4096) - 4050;
            if (!A->sub)
                A->sub = 1;
            if (h > 3000 && A->hx <= 0)                          /* (each rising crossing flips it: half the pitch) */
                A->hx = 1, A->sub = -A->sub;
            else if (h < -3000)
                A->hx = -1;
            o = o * 3 / 4 + bl_m(A->sub * 9000, lv);
            if (A->env < 2600)                                   /* (the gate: shut between notes, at once) */
                o = A->env < 1300 ? 0 : o * (A->env - 1300) / 1300;
            break;
        }
        case BLA_GLASS: {                                        /* a soft knee, even, it barely breaks; then a 2:1
                                                                  * compressor (instant in, ~45 ms out), made up: the
                                                                  * picking evened, no pick's peak through */
            int32_t ao;
            o = bl_tanh(bl_m(x, 21845));
            o = o + bl_m(o, 32767 - (o < 0 ? -o : o)) / 3;       /* (the quiet parts lifted) */
            ao = o < 0 ? -o : o;
            A->gc = ao > A->gc ? ao : A->gc - (A->gc >> 11);
            if (!(i & 15u) || ao >= A->gc) {                     /* (its gain: (10000 / level)^3/4, x0.25 .. x4: 4:1) */
                int32_t q1 = (int32_t)bl_isqrt((10000u << 16) / (uint32_t)(A->gc > 250 ? A->gc : 250)) * 128;
                A->gq = clamp((int32_t)(((int64_t)q1 * (int32_t)bl_isqrt((uint32_t)q1 << 15)) >> 15), 8192, 131072);
            }
            o = (int32_t)((int64_t)o * A->gq >> 15);
            o = bl_tanh(o * 2) * 3;                              /* (its peaks rounded; as loud as the driven ones) */
            break;
        }
        case BLA_VELVET:                                         /* symmetric, warm, two soft stages */
            o = bl_tanh(x * 3 / 4);
            o = bl_tanh(o * 5 / 4);
            break;
        default: {                                               /* RECTIFY: an octave fuzz */
            int32_t pre = bl_tanh(bl_m(x, 29491)), r = pre < 0 ? -pre : pre;
            A->rdc += (r - A->rdc) >> 11;
            o = bl_m(bl_tanh(bl_m(pre, 39322)), 18022) + bl_m(bl_tanh(bl_m(r - A->rdc, 52429)), 19661);
            A->rlp += bl_m(14746, o - A->rlp);
            o = A->rlp;
            break;
        }
        }
        A->dc += (o - A->dc) >> 9;                               /* (DC out) */
        o -= A->dc;
        /* SPARKS: a hot amp spits bursts of static, more as GAIN and the bloom rise (~20 bursts a second at the
         * most, while it is driven); each a few crackling pops, bright: most of it past the cab */
        if (si && !A->bn && ax > 16384) {
            bl_rand(A);
            if ((A->rng & 0xFFFFFFu) < ((uint32_t)si * 300u >> 10))
                bl_burst(A, 1);
        }
        if (A->bn && --A->bgap <= 0) {                           /* a pop */
            A->spk = 20000 + (bl_rand(A) + 32768) * 12000 / 65536;
            A->bgap = (int16_t)(60 + (bl_rand(A) + 32768) * 540 / 65536);
            A->bn--;
            B->sparks++;
        }
        if (A->spk) {                                            /* .. crackling out in ~1 ms */
            int32_t nz = bl_rand(A);
            A->sph += (nz - A->sph) >> 2;
            c = bl_m(nz - A->sph, A->spk);
            A->spk = A->spk * 31 / 32;
            if (A->spk < 200)
                A->spk = 0;
            o += c * 3 / 10;
        }
        bl_svf(A->sv[1], o, fpres, 36409, &bp);                  /* BITE: presence */
        o += bl_m(bp, kpres);
        A->dcx += bl_m(fhp, o - A->dcx);                         /* the cab: its low cut, */
        o -= A->dcx;
        bl_svf(A->sv[2], o, flow, 27307, &bp);                   /* .. the speaker's low resonance, */
        o += bl_m(bp, 25000);
        bl_svf(A->sv[3], o, fbox, 32767, &bp);                   /* .. its box (or a big one's scoop), */
        o += bl_m(bp, kbox);
        bl_svf(A->sv[7], o, fbite, 23400, &bp);                  /* .. the cone's bite, */
        o += bl_m(bp, kbite);
        o = bl_svf(A->sv[4], o, flp1, qlp1, 0);                  /* .. the cliff from ~4 kHz, */
        o = bl_svf(A->sv[5], o, flp2, 46811, 0);
        bl_svf(A->sv[8], o, fnot, 9830, &bp);                    /* .. a notch in it (-10 dB), */
        o -= bl_m(bp, 6881);
        {                                                        /* .. and the floor, in the mic */
            int32_t r = A->room[A->ri] * 2;
            A->room[A->ri] = (int16_t)clamp(o >> 1, -32767, 32767);
            A->ri = (uint8_t)(A->ri + 1u < BL_ROOM ? A->ri + 1u : 0u);
            o += bl_m(r, kroom);
        }
        o += c * 3;                                              /* (the sparks' bright part, past the cab: over the fizz) */
        if (A->chuck > 30) {                                     /* fingers muting: a soft chuck */
            o += bl_m(bl_rand(A), A->chuck) / 5;
            A->chuck = A->chuck * 250 / 256;
        }
        o = bl_m(o, mk);                                         /* (a clean channel's master: low GAIN made up) */
        o = soft_knee(o, 28000);
        out[i] = xf < 32767 ? bl_m(o, xf) : o;
    }
}


static const preset_t BLADE_PRESETS[] = {
    /* name, {PICK, TONE, GAIN, BLOOM, AMP, STRINGS, STRUM (N_BLSTRUM's), CAB}, {A D S R}, fenv, mono.
     * (v5, 2026-11-24: twelve, clean to heavy; SHRIEK, THRUM, DEMON BLADE, SLAKE, RUST gone, MINSTREL is LAMENT) */
    /* (2026-11-25) mournful and clean: six strings swaying in triplets, the pick soft, the neck pickup dark, a
     * touch of bloom to hold the chord, a long hall: track 1's sound at power-on (was the TROUBADOUR) */
    {"GRAM", {45, 35, 10, 18, BLA_TUBE, BLS_C6, BL_NSPR + 24, 66}, {0, 100, 127, 80}, 0, 0, FX(0, 30, 30, 95), PAT(3)},
    /* fingerpicked by candlelight, the thumb soft on the bass: five strings, a little hall */
    {"LAMENT", {30, 30, 8, 0, BLA_TUBE, BLS_C5, BL_NSPR + 11, 64}, {0, 100, 127, 50}, 0, 0, FX(0, 15, 20, 60), PAT(3)},
    /* clean, the neck pickup, one string a key: riffs and arpeggios */
    {"CLEAN NECK", {57, 19, 10, 0, BLA_TUBE, BLS_SINGLE, 8, 76}, {0, 100, 127, 40}, 0, 0, FX(0, 20, 15, 50), PAT(3)},
    /* power chords, palm-muted when soft */
    {"TUBE CHUG", {102, 102, 70, 0, BLA_TUBE, BLS_POW3, 3, 114}, {0, 100, 127, 20}, 0, 0, FX(0, 0, 0, 25), PAT(2)},
    /* the dwarves' cursed blade, that must kill each time it is drawn: four strings, a funk's muted sixteenths */
    {"TYRFING", {95, 90, 30, 0, BLA_TUBE, BLS_C4, BL_NSPR + 8, 90}, {0, 100, 127, 20}, 0, 0, FX(0, 20, 0, 35), PAT(4)},
    /* regal, shining: a bright TUBE crunch, five strings let ring, a little bloom, washed in chorus and the hall */
    {"EXCALIBUR", {83, 95, 38, 45, BLA_TUBE, BLS_C5, 11, 110}, {0, 100, 127, 60}, 0, 0, FX(0, 35, 30, 80), PAT(4)},
    /* the leads */
    {"FUZZ HOWL", {89, 76, 102, 102, BLA_FUZZ, BLS_SINGLE, 6, 102}, {0, 100, 127, 50}, 0, 1, FX(0, 0, 25, 40), PAT(4), XP(P_GLIDE, 25, P_LRATE, 60, P_LD_PIT, 4, P_LFADE, 80)},
    /* the sword in the stone, Excalibur's older name: a pure singing line, a gentle bloom, slow vibrato */
    {"CALIBURN", {70, 64, 64, 76, BLA_TUBE, BLS_SINGLE, 6, 102}, {0, 100, 127, 60}, 0, 1, FX(0, 15, 35, 65), PAT(4), XP(P_GLIDE, 20, P_LRATE, 58, P_LD_PIT, 3, P_LFADE, 85)},
    /* the heavy blades */
    /* Roland's, that would not break on the rock at Roncevaux: TUBE power chords that bloom and hold on, a big hall */
    {"DURENDAL", {100, 83, 89, 102, BLA_TUBE, BLS_POW3, 8, 127}, {0, 100, 127, 80}, 0, 0, FX(0, 10, 20, 90), PAT(4)},
    /* Elric's black soul-drinker: FUZZ power chords, a dark neck tone, all the bloom and static it can hold */
    {"STORMBRINGER", {115, 38, 120, 120, BLA_FUZZ, BLS_POW3, 5, 127}, {0, 100, 127, 70}, 0, 0, FX(10, 0, 15, 60), PAT(8), XP(P_GLIDE, 15)},
    /* Fergus's lightning blade, that sheared the tops off hills: RECTIFY power chords, all the gain, the static */
    {"CALADBOLG", {120, 115, 127, 64, BLA_RECT, BLS_POW3, 2, 120}, {0, 100, 127, 45}, 0, 0, FX(15, 0, 0, 35), PAT(2)},
    /* Sigurd's Gram as Wagner named it, broken and forged again: palm-muted fifths at a gallop, a closed cab */
    {"NOTHUNG", {110, 100, 102, 30, BLA_TUBE, BLS_POW2, BL_NSPR + 6, 122}, {0, 100, 127, 20}, 0, 0, FX(0, 0, 0, 30), PAT(2)},
    /* (2026-11-25) the cursed katana that thirsts for blood: HEX, tight and gated, the octave under it, sharp */
    {"MURAMASA", {115, 110, 110, 40, BLA_HEX, BLS_POW3, 3, 118}, {0, 100, 127, 15}, 0, 0, FX(0, 0, 10, 40), PAT(2)},
    /* the grass-cutter, the mirror's sword: GLASS, clean and slick, four strings, a little chorus */
    {"KUSANAGI", {64, 80, 45, 0, BLA_GLASS, BLS_C4, 6, 90}, {0, 100, 127, 45}, 0, 0, FX(0, 40, 20, 55), PAT(3)},
    /* Charlemagne's, that changed its colour thirty times a day: VELVET, a smooth singing line */
    {"JOYEUSE", {57, 50, 76, 70, BLA_VELVET, BLS_SINGLE, 6, 104}, {0, 100, 127, 60}, 0, 1, FX(0, 15, 35, 70), PAT(4), XP(P_GLIDE, 20, P_LRATE, 55, P_LD_PIT, 3, P_LFADE, 85)},
};

static const engine_t ENG_BLADE = {
    .name = "BLADE",
    .knobs = (const uint8_t[8]){5, 6, 0, 3, 1, 7, 2, 4},   /* (ESPER: K1..K8's order, core.h) */
    .ring = 1,                                   /* (the fretting hand holds the chord to the next: seq.c seq_ring) */
    .page_title = {"BLADE", "AMP"},
    .edit = {
        {"PICK", F_PCT, 0, 127, 80, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"GAIN", F_PCT, 0, 127, 50, 0, 0},
        {"BLOOM", F_PCT, 0, 127, 0, 0, 0},
        {"AMP", F_ENUM, 0, BLA_N_ - 1, 0, N_BLAMP, 0},
        {"SHAPE", F_ENUM, 0, BLS_N_ - 1, 0, N_BLSTR, 0},   /* (STRINGS: the chord's shape) */
        {"STRUM", F_ENUM, 0, BL_STRUM_N - 1, 6, N_BLSTRUM, 0},
        {"CAB", F_PCT, 0, 127, 100, 0, 0},
    },
    .presets = BLADE_PRESETS,
    .npresets = NELEM(BLADE_PRESETS),
    .note_on = bl_note_on,
    .render = bl_render,
    .post = bl_post,
    .knob = {P_E2, P_E3, P_E1, P_E6},
    .poly = BL_POLY,
    .mem = sizeof(bl_t),
};
