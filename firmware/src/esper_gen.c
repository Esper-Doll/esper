/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * ESPER (SMK-37 Pro): the generative pages, after JIANT FM (https://github.com/juanjiant-bit/JIANT, GPL-3.0-only):
 *
 * SEQ > MUTATE (JIANT 0.6.43's MUTATE, project.c there; its pattern and sound changes as written, mut_pattern /
 *   mut_sound / mut_value): each track's SOUND and PATTERN change by themselves every OFF / 1 .. 32 bars, on the bar (in
 *   the bar before's last sixteenth, so it lands on the one), by AMOUNT. ORBIT: from the anchor, the track as it was when
 *   MUTATE came on, PLAY started or MODE was turned to ORBIT, so it varies for minutes and stays itself; DRIFT: from what
 *   it is now, on and on. SOUND: the engine's eight values (not DRUM's KIT, not FM6's SLOT), ENV > FLT, DEC, REL and the
 *   DLY and REV sends (never LEVEL, PAN). PATTERN: notes up / down the scale, accents, a note added off the beat or one
 *   taken (never on a beat); DRUM: hits on and off, never the kick. Kept with the project (project.c PROJ_MUT_OFF).
 *
 * SEQ > EUCLID, EUCLID 2 (every track's, 2026-11-21): JIANT V10.6 .. V10.31's EUCLID and MODES (see EUCLID below).
 *
 * Main loop only (gen_poll: main.c, the web build's loop); the batch written with the audio IRQ off (the ISR sees all or
 * none of it). Included by ui_graph.c (after ui_drumx.c) */

/* ------------------------------------------------------------------------------------------- MUTATE --- */
static const uint8_t MU_BARS[7] = {0, 1, 2, 4, 8, 16, 32};
static const char *const MU_EVERY_N[7] = {"OFF", "1", "2", "4", "8", "16", "32"};
#define MU_AMT_DEF 40u
static struct { uint8_t snd, pat, amt, mode; } mu[NTRK] = {   /* snd / pat: MU_BARS's index; amt 0..127; mode 0 ORBIT
                                                          * 1 DRIFT */
    {0, 0, MU_AMT_DEF, 0}, {0, 0, MU_AMT_DEF, 0}, {0, 0, MU_AMT_DEF, 0}, {0, 0, MU_AMT_DEF, 0}};
_Static_assert(NTRK == 4, "a MUTATE default per track");
static struct {
    int16_t p[P_COUNT];
    step_t step[NSTEP];
    uint8_t eng;
} mu_anc[NTRK] __attribute__((section(".pool")));        /* ORBIT's anchor, each track's */
static uint8_t mu_anc_ok[NTRK];
static uint32_t mu_bar;                                  /* bars since PLAY */
static uint8_t mu_was_playing, mu_done;                  /* this bar's change made */

static void mu_defaults(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        mu[k].snd = mu[k].pat = 0, mu[k].amt = MU_AMT_DEF, mu[k].mode = 0;
}
static void eu_anchor(uint32_t k);
static void mu_anchor(uint32_t k)                        /* the track as it is now: ORBIT's centre */
{
    const track_t *t = &trk[k % NTRK];
    memcpy(mu_anc[k].p, t->p, sizeof t->p);
    memcpy(mu_anc[k].step, t->step, sizeof t->step);
    mu_anc[k].eng = t->eng_req;
    mu_anc_ok[k] = 1;
    eu_anchor(k);
}
static int32_t mu_rr(int32_t lo, int32_t hi) { return hi <= lo ? lo : lo + (int32_t)(rng() % (uint32_t)(hi - lo + 1)); }

/* note n moved d degrees along the track's scale (ROOT, SCALE; a chromatic scale: semitones) */
static int32_t scale_steps(const track_t *t, int32_t n, int32_t d)
{
    uint32_t mask = scale_mask(t), g;
    int32_t dir = d < 0 ? -1 : 1;
    if (!mask)
        return n + d;
    while (d) {
        for (g = 0; g < 12u; g++) {
            n += dir;
            if ((mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u)
                break;
        }
        d -= dir;
    }
    return n;
}

static void mu_value(track_t *t, uint32_t id, const int16_t *base, uint32_t amt)   /* (JIANT mut_value) */
{
    const param_desc_t *d = track_desc(t, id);
    int32_t v = base[id];
    if (d->max <= d->min)
        return;
    if (d->fmt == F_ENUM)
        v = rng() % 254u < amt ? mu_rr(d->min, d->max) : v;
    else {
        int32_t span = (d->max - d->min) * (int32_t)amt / 256;
        v += mu_rr(-span, span);
    }
    t->p[id] = (int16_t)clamp(v, d->min, d->max);
}
static void mu_sound(track_t *t, const int16_t *base, uint32_t amt)   /* (JIANT mut_sound) */
{
    static const uint8_t COMMON[5] = {P_ED_FLT, P_DEC, P_REL, P_DLY, P_REV};
    uint32_t i, e = t->eng_req % NENGINES;
    for (i = 0; i < 8u; i++)
        if (!(e == ENGI_FM6 && i == 7u) && !(e == ENGI_DRUM && i == 0u) && !(e == ENGI_DIGITAL && i >= 4u && i <= 6u))
            /* (FM6's SLOT, DRUM's KIT, BLADE's AMP SHAPE STRUM: they stay; BLADE's style: a WHEEL's MUTATE) */
            mu_value(t, P_E0 + i, base, amt);
    for (i = 0; i < NELEM(COMMON); i++)
        mu_value(t, COMMON[i], base, amt);
}
static void mu_pattern(track_t *t, const step_t *a, uint32_t amt)   /* (JIANT mut_pattern) */
{
    uint32_t i, len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, l;
    int kit = drum_track(t);
    int32_t last = -1;
    for (i = 0, l = 0; i < len && i < NSTEP; i++)       /* an empty pattern stays empty: nothing out of silence */
        l += step_on(a ? &a[i] : &t->step[i]);
    if (!l)
        return;
    for (i = 0; i < len && i < NSTEP; i++) {
        step_t s = a ? a[i] : t->step[i];
        if (kit) {                                      /* hits on and off, the kick never */
            for (l = 1; l < NLANE; l++)
                if (rng() % 640u < amt) {
                    s.hit ^= (uint8_t)(1u << l);
                    s.acc &= s.hit;
                }
            if (s.hit && s.time != ST_NOTE) {
                s.time = ST_NOTE;
                if (!s.vel)
                    s.vel = 100;
            }
            if (!s.hit && !s.n) s.time = ST_REST;
        } else if (s.time == ST_NOTE && s.n) {
            uint32_t j;
            if (i % 4u && rng() % 1024u < amt) {        /* one taken (never on a beat) */
                s.n = 0; s.time = ST_REST;
            } else {
                if (rng() % 256u < amt) {               /* up / down the scale */
                    int32_t d = mu_rr(-2, 2);
                    if (!d) d = 1;
                    for (j = 0; j < s.n && j < 4u; j++)
                        s.note[j] = (uint8_t)clamp(scale_steps(t, s.note[j], d), 0, 127);
                }
                if (rng() % 512u < amt) s.flags ^= SF_ACCENT;
                last = s.note[0];
            }
        } else if (s.time == ST_REST && (i & 1u) && last >= 0 && rng() % 1024u < amt) {   /* one added, off the beat */
            memset(&s, 0, sizeof s);
            s.n = 1; s.time = ST_NOTE; s.vel = 90;
            s.note[0] = (uint8_t)clamp(scale_steps(t, last, mu_rr(-1, 1)), 0, 127);
        }
        t->step[i] = s;
    }
}
/* the change of track k due on the bar about to start (nb: its number since PLAY) */
static uint8_t eu_mpend[NTRK];                           /* (a WHEEL to mutate, after the IRQ is back on) */
static void eu_anchor(uint32_t k);
static void eu_mutate(uint32_t k);
static int eu_wheel_on(uint32_t k);
static void mu_track(uint32_t k, uint32_t nb)
{
    track_t *t = &trk[k];
    uint32_t es = MU_BARS[mu[k].snd % 7u], ep = MU_BARS[mu[k].pat % 7u], amt = mu[k].amt;
    int orbit = !mu[k].mode && mu_anc_ok[k] && mu_anc[k].eng == t->eng_req;   /* (another engine since: its own now) */
    if (es && !(nb % es))
        mu_sound(t, orbit ? mu_anc[k].p : t->p, amt);
    if (ep && !(nb % ep)) {
        if (eu_wheel_on(k))
            eu_mpend[k] = 1;                             /* (ESPER: a WHEEL: its settings change, it writes; below) */
        else
            mu_pattern(t, orbit ? mu_anc[k].step : 0, amt);
    }
}
static void eu_hands(void);
static void eu_roll(void);
static void mu_poll(void)
{
    uint32_t k, any = 0;
    eu_hands();                                          /* (BLADE: a WHEEL's hands) */
    eu_roll();                                           /* (POLYMETER: each wheel's next pass) */
    for (k = 0; k < NTRK; k++)
        any |= (uint32_t)(mu[k].snd || mu[k].pat);
    if (!song.playing) {
        mu_was_playing = 0;
        return;
    }
    if (!mu_was_playing) {                               /* PLAY: bar 0, ORBIT's anchors taken again */
        mu_was_playing = 1;
        mu_bar = 0;
        mu_done = 0;
        for (k = 0; k < NTRK; k++)
            if (mu[k].snd || mu[k].pat)
                mu_anchor(k);
    }
    if (beat_n == 0u && mu_done) {                       /* the bar began: the next one counts */
        mu_bar++;
        mu_done = 0;
    }
    if (!any || mu_done || beat_n != 3u || beat_pos < beat_samples() * 3u / 4u)
        return;
    mu_done = 1;                                         /* the bar's last sixteenth: the next bar's change */
    fm1_irq_off();
    for (k = 0; k < NTRK; k++)
        if (mu[k].snd || mu[k].pat)
            mu_track(k, mu_bar + 1u);
    fm1_irq_on();
    for (k = 0; k < NTRK; k++)
        if (eu_mpend[k])
            eu_mpend[k] = 0, eu_mutate(k);
    ui.force = 1;
}

/* the MUTATE page: SOUND PATTRN AMOUNT MODE of the selected track */
static const char *const MU_LABEL[4] = {"SOUND", "PATRN", "AMNT", "MODE"};
static void mu_card(uint32_t c, const char **lb, char *s, int32_t *ratio)
{
    uint32_t k = song.sel % NTRK;
    *lb = MU_LABEL[c & 3u];
    switch (c & 3u) {
    case 0: str_cpy(s, MU_EVERY_N[mu[k].snd % 7u], 12); *ratio = mu[k].snd * 1000 / 6; break;
    case 1: str_cpy(s, MU_EVERY_N[mu[k].pat % 7u], 12); *ratio = mu[k].pat * 1000 / 6; break;
    case 2: fmt_int(s, mu[k].amt * 100 / 127); str_cpy(s + str_len(s), "%", 2); *ratio = mu[k].amt * 1000 / 127; break;
    default: str_cpy(s, mu[k].mode ? "DRIFT" : "ORBIT", 12); *ratio = mu[k].mode ? 1000 : 0; break;
    }
}
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (below) */
static void mu_knob(uint32_t slot, int32_t steps)
{
    uint32_t k = song.sel % NTRK, was = mu[k].snd || mu[k].pat;
    if (!steps)
        return;
    switch (slot & 3u) {
    case 0: mu[k].snd = (uint8_t)clamp((int32_t)mu[k].snd + (steps > 0 ? 1 : -1), 0, 6); break;
    case 1: mu[k].pat = (uint8_t)clamp((int32_t)mu[k].pat + (steps > 0 ? 1 : -1), 0, 6); break;
    case 2: mu[k].amt = (uint8_t)clamp((int32_t)mu[k].amt + accel(EN_K1 + 2u, steps, 127), 0, 127); break;
    default:
        mu[k].mode = steps > 0;
        if (!mu[k].mode)
            mu_anchor(k);                                /* (ORBIT again: round the track as it is now) */
        break;
    }
    if (!was && (mu[k].snd || mu[k].pat))                /* MUTATE on: the anchor, the track as it is */
        mu_anchor(k);
    ui.force = 1;
}

/* ------------------------------------------------------------------------------------------- EUCLID --- */
/* ESPER (2026-11-21): EUCLID and MODES as JIANT has them (V10.6 .. V10.31, its manual's section 6: "EUCLID and MODES"),
 * on every track, the ring's 8 knobs (EUCLID K1..K4, EUCLID 2 = MODES K5..K8):
 *   DRUM-X  DENSITY / HITS  STEPS  ROTATE  LANE    |  ACCENT  GHOST  RATCHET  VARY
 *   melodic HITS            STEPS  ROTATE  LANE    |  MOTION  OCTAVE  SLIDE   VARY
 * LANE ALL (the default): DENSITY 1..8 writes a whole kit (a kick, the snare on the backbeat, closed hats; as it rises
 * clap, open hat, tom, rim, bell), each lane's HITS STEPS ROTATE set by it; ROTATE turns the kick and the percussion
 * (the snare and the hats stay). A lane: its own HITS STEPS ROTATE; the pattern is the longest lane's STEPS (the
 * shorter cycle inside it: 2026-11-23, it was their least common length), the lanes EUCLID does not write repeat as they were. MODES 0..100 add to it: ACCENT a second euclid of accents,
 * GHOST soft snare hits between, RATCHET some hat hits x2 / x4. Melodic: HITS is exactly the notes that sound; the notes
 * in the track's SCL when it is set, else the key the other tracks fit (FROM Tn), else a NEW KEY; the track's own notes
 * when it had a sequence (YOUR NOTES); MOTION how far the melody moves (0 a pedal note), HARMONY chords on the strong
 * beats, OCTAVE octave jumps, SLIDE slides. Melodic LANE (ESPER, 2026-11-22): MELODY, 3RD, 5TH, 7TH, each its own HITS
 * STEPS ROTATE (the pattern MELODY's STEPS, the lanes cycling inside it); a chord lane sounds its third, fifth, seventh of the scale
 * over the melody's note then, in its own rhythm (poly: harmony in polyrhythm); DRONE on a chord lane: with every note
 * of the melody (HARMONY's chords gone: the lanes are them). HITS one past STEPS: DRONE, one note (HARMONY: a chord) held the whole
 * pattern, tied over the loop (seq.c: never struck again). VARY: 1..50 moves some hits one to three steps (more in the second half;
 * melodic: notes held over the gap), each value its own; 51..100 four turns A A' A'' B, further apart the higher (B's end
 * rolls on DRUM-X). OCT+ a new variation, OCT- the one before. Reversible: the sequence EUCLID took (each track's)
 * comes back when HITS / DENSITY go to 0; a hand edit since EUCLID wrote is taken again. Each write an UNDO point (SAVE
 * held), a new one after 2 s. The settings live in RAM, the pattern is the project's. Every choice is a hash of the
 * variation, what it is about and the step: turning one knob moves only what it is about */

/* an euclidean rhythm: k hits spread over n steps, turned by rot (JIANT song_dice.c euclid, as written) */
/* POLYMETER (2026-11-26): a WHEEL writes one pass of its loop at a time (the main lane's STEPS), each pass anew, ahead
 * of the playhead (eu_roll): eu_epoch the pass being written, eu_off where every lane is at its start, so a lane of 5
 * against a loop of 16 runs on 1 2 3 .. across the passes and meets the loop again after 80 steps, as a euclidean
 * sequencer's rings do; VARY's turns A A' A'' B are passes in turn, not a loop four times as long */
static uint32_t eu_epoch, eu_off;
static void eu_mv(void *d, const void *src, uint32_t n)   /* a pass slid to the front (the firmware has no memmove:
                                                          * forward, so safe as d is below src) */
{
    uint8_t *a = (uint8_t *)d;
    const uint8_t *b = (const uint8_t *)src;
    while (n--)
        *a++ = *b++;
}
/* (POLYMETER) the pass playing on each WHEEL track, the next one made ahead */
static uint32_t eu_ep[NTRK];
static uint8_t eu_prep[NTRK], eu_cp[NTRK], eu_play[NTRK];
static uint16_t eu_lidx[NTRK];
static step_t eu_nx[NTRK][NSTEP] __attribute__((section(".pool")));
static int euclid(uint32_t i, uint32_t k, uint32_t n, uint32_t rot)
{
    if (!n || !k) return 0;
    i = (i + rot) % n;
    return (i * k) % n < k;
}
/* POLYMETER (2026-11-27, the user's choice after trying POLYRHYTHM): every ring steps with the one clock, each its own
 * length, so a lane of 5 against a loop of 16 runs on 1 2 3 .. across the passes and meets the loop again after 80
 * steps, as a euclidean module's rings do. The wheel writes a pass at a time (eu_roll); abs is a step counted from the
 * first pass, so a lane stands at abs % its STEPS. HITS past STEPS: every step */
static int eu_pm(uint32_t abs, uint32_t n, uint32_t k, uint32_t rot) { return n && k && (k > n || euclid(abs % n, k, n, rot)); }
static uint32_t eu_cnt(uint32_t abs, uint32_t n, uint32_t k, uint32_t rot)   /* the lane's hits before abs */
{
    uint32_t c, j;
    if (!n || !k)
        return 0;
    if (k > n)
        return abs;
    c = abs / n * k;
    for (j = 0; j < abs % n; j++)
        c += (uint32_t)euclid(j, k, n, rot);
    return c;
}
enum { EU_LBD, EU_LSD, EU_LCP, EU_LCH, EU_LOH, EU_LTM, EU_LRS, EU_LCB };   /* the lanes (ui_drumx.c DXP_LANE) */
enum { EU_ACC, EU_GHOST, EU_RATCH };                     /* MODES, DRUM-X; melodic: MOTION HARMONY OCTAVE SLIDE */
enum { EU_MOTION, EU_HARM, EU_OCT, EU_SLIDE };
enum { EU_SCL, EU_FROM = 1, EU_NEWKEY = 1 + NTRK, EU_YOURS };   /* where a melodic track's key came from (FROM: + track) */
#define EU_NSEED 8u
/* ESPER (2026-11-27) the melodic wheel's three kinds, by the track: BLADE the guitarist's hands; a POLY voice a PLAYER
 * (CHORD BASS ARP HOLD, the harmony from KEY PROG SPEED); any other voice (MONO LEGATO UNISON) a LINE (TUNE PITCH
 * PUNCH LEAP SLIDE). Each kind's settings kept apart (eu_bank_t): a voice turned to another kind and back loses
 * nothing; the pattern playing stays until the wheel is touched */
enum { EU_KLINE, EU_KPLAY, EU_KBLADE, EU_KGURDY, EU_KCALL };   /* (CALL: a CARNYX track, 2026-12-02) */
#define EU_NKIND 5u
#define EU_NLL 5u                                        /* LINE's lanes (PLAYER, BLADE: EU_NML) */
typedef struct {
    uint8_t hits[EU_NLL], steps[EU_NLL], rot[EU_NLL], mode[4], vary, lane, prog, speed, order, used;
    int8_t rrange;
    uint8_t gsub[12];
} eu_bank_t;
typedef struct {
    uint8_t on;                                          /* EUCLID writes the track (0: its own sequence plays) */
    uint8_t drum;                                        /* taken as a DRUM-X track */
    uint8_t lane;                                        /* DRUM-X: 0 ALL, 1 + the lane */
    uint8_t dens;                                        /* DRUM-X ALL: 0..8 */
    uint8_t hits[NLANE], steps[NLANE], rot[NLANE];       /* DRUM-X: each lane's; melodic: [0] */
    uint8_t mode[4], vary;                               /* MODES, VARY: 0..100 */
    uint8_t drv;                                         /* DRUM-X: the lanes EUCLID writes */
    uint8_t own, own_lanes;                              /* the sequence taken was the user's (and its lanes) */
    uint8_t key, root, scale, centre;                    /* melodic: the key's source, its ROOT and SCALE, the register */
    uint8_t nh, hp;                                      /* the variations made, the one playing */
    uint8_t kfix;                                        /* the key set by hand (BLADE's KEY): kept */
    uint8_t sq0, sqs;                                    /* (POLYRHYTHM: the track's QUANTIZE before the wheel; saved) */
    int8_t rrange;                                       /* BLADE: the riff's RANGE (-2 DEEP .. 0 MID .. 3 WIDE) */
    uint8_t gsub[12];                                    /* BLADE: MUTATE's chords in PROG's places (1 + the chord; 0: PROG's) */
    uint16_t seed[EU_NSEED];
    int16_t len0;                                        /* the taken sequence's LEN */
    uint32_t wsig;                                       /* steps_sig of what EUCLID wrote last */
    uint8_t kind, kmsg;                                  /* EU_KLINE .. (the voice turned since: told) */
    uint8_t prog, speed, order;                          /* PLAYER: PROG (0 OFF), SPEED (N_BLLEN), ARP's ORDER */
    eu_bank_t bank[EU_NKIND];                            /* each kind's settings, while another plays */
} eu_t;
static eu_t eu[NTRK];
static void eu_unquant(track_t *t)                      /* the track's QUANTIZE as it was before its wheel */
{
    eu_t *e = &eu[trk_index(t) % NTRK];
    if (e->sqs)
        t->p[P_SQNT] = e->sq0, e->sqs = 0;
}
static step_t eu_bk[NTRK][NSTEP] __attribute__((section(".pool")));   /* each track's sequence, as EUCLID took it */
static uint32_t eu_ms;                                   /* the last write (a new UNDO point after 2 s) */
static uint32_t eu_h(uint32_t s, uint32_t a, uint32_t b)
{
    uint32_t h = s * 0x9E3779B1u ^ a * 0x85EBCA6Bu ^ b * 0xC2B2AE35u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return h;
}
static int eu_hc(uint32_t s, uint32_t a, uint32_t b, uint32_t pct) { return eu_h(s, a, b) % 100u < pct; }
static uint32_t eu_seed(const eu_t *e) { return e->seed[e->hp % EU_NSEED] + 1u; }
static void eu_reset(eu_t *e)
{
    uint32_t l;
    memset(e, 0, sizeof *e);
    for (l = 0; l < NLANE; l++)
        e->steps[l] = 16;
}
static int eu_page(void)
{
    return !ui.home && !ui.menu && !page_over && (cur_page()->graph == GR_EUC || cur_page()->graph == GR_EUC2);
}
static int eu_rekind(const track_t *t, eu_t *e);
static eu_t *eu_of(const track_t *t)                    /* the track's settings (another kind of track since: anew) */
{
    eu_t *e = &eu[trk_index(t) % NTRK];
    if (!e->steps[0] || (e->on && e->drum != (uint8_t)drum_track(t)))
        eu_reset(e);
    if (!e->on && !drum_track(t))                        /* (not playing: the kind the voice is now) */
        eu_rekind(t, e);
    return e;
}
static uint32_t eu_gcd(uint32_t a, uint32_t b) { while (b) { uint32_t r = a % b; a = b; b = r; } return a; }

/* ---- the key (melodic) */
static int32_t eu_deg(int32_t n, int32_t d, uint32_t root, uint32_t mask)   /* n moved d degrees along the scale */
{
    int32_t dir = d < 0 ? -1 : 1;
    uint32_t g;
    while (d) {
        for (g = 0; g < 12u; g++) {
            n += dir;
            if ((mask >> (uint32_t)((n - (int32_t)root + 120) % 12)) & 1u)
                break;
        }
        d -= dir;
    }
    return n;
}
static void eu_fit(const uint32_t *pc, uint32_t *root, uint32_t *scale)   /* the key pitch classes fit best (MIN / MAJ) */
{
    uint32_t r, s, best = 0, i;
    static const uint8_t TRY[2] = {2, 1};               /* (SCALE_MASK: MIN, MAJ; a tie: minor) */
    *root = 0, *scale = 2;
    for (s = 0; s < 2u; s++)
        for (r = 0; r < 12u; r++) {
            uint32_t sc = 0;
            for (i = 0; i < 12u; i++)
                if ((SCALE_MASK[TRY[s]] >> ((i + 12u - r) % 12u)) & 1u)
                    sc += pc[i] * 4u + (i == r ? pc[i] : 0u);   /* (the root's own notes count a little more) */
            if (sc > best)
                best = sc, *root = r, *scale = TRY[s];
        }
}
static void eu_key(const track_t *t, eu_t *e)           /* at the take: where the notes will come from */
{
    uint32_t pc[12] = {0}, k, i, j, n = 0, most = 0, from = 0, sum = 0, root, scale;
    if (e->kfix)                                         /* (BLADE's KEY turned: that one) */
        return;
    if (e->own) {                                        /* its own notes: their register, their key */
        for (i = 0; i < NSTEP; i++)
            for (j = 0; j < eu_bk[trk_index(t)][i].n && eu_bk[trk_index(t)][i].time == ST_NOTE; j++)
                pc[eu_bk[trk_index(t)][i].note[j] % 12u]++, sum += eu_bk[trk_index(t)][i].note[j], n++;
        e->centre = (uint8_t)(n ? sum / n : 60u);
    } else
        e->centre = 60;
    if (t->p[P_SCALE] > 0) {                             /* the track's SCL */
        e->key = e->own ? EU_YOURS : EU_SCL, e->root = (uint8_t)t->p[P_ROOT], e->scale = (uint8_t)t->p[P_SCALE];
        return;
    }
    if (e->own) {
        eu_fit(pc, &root, &scale);
        e->key = EU_YOURS, e->root = (uint8_t)root, e->scale = (uint8_t)scale;
        return;
    }
    for (k = 0; k < NTRK; k++) {                         /* the other tracks' notes */
        const track_t *o = &trk[k];
        uint32_t c = 0;
        if (o == t || drum_track(o))
            continue;
        for (i = 0; i < (uint32_t)clamp(o->p[P_SLEN], 1, NSTEP); i++)
            for (j = 0; j < o->step[i].n && o->step[i].time == ST_NOTE; j++)
                pc[o->step[i].note[j] % 12u]++, c++;
        if (c > most)
            most = c, from = k;
    }
    if (most >= 4u) {
        eu_fit(pc, &root, &scale);
        e->key = (uint8_t)(EU_FROM + from), e->root = (uint8_t)root, e->scale = (uint8_t)scale;
        return;
    }
    {                                                    /* a new key: dark ones (MIN DOR HARM) */
        static const uint8_t NEW[3] = {2, 3, 7};
        uint32_t h = eu_h(eu_seed(e), 'K', 0);
        e->key = EU_NEWKEY, e->root = (uint8_t)(h % 12u), e->scale = NEW[(h >> 8) % 3u];
    }
}

/* ---- the drum kit's densities: each lane's hits of 16 (ALL), from DENSITY 1 .. 8 (BD SD CP CH OH TM RS CB) */
static const uint8_t EU_DENS[8][NLANE] = {
    {2, 0, 0, 4, 0, 0, 0, 0}, {3, 2, 0, 4, 0, 0, 0, 0}, {4, 2, 0, 8, 0, 0, 0, 0}, {4, 2, 0, 8, 1, 0, 2, 0},
    {5, 2, 1, 8, 2, 0, 3, 0}, {5, 2, 2, 12, 2, 2, 3, 0}, {6, 3, 2, 12, 2, 3, 5, 2}, {7, 4, 3, 16, 3, 4, 7, 3}};
static uint32_t eu_rot_of(uint32_t l, uint32_t n, uint32_t rot)   /* ALL: each lane's turn (the snare, the hats stay) */
{
    switch (l) {
    case EU_LSD: case EU_LCP: return (n - n / 4u) % n;   /* (2 hits: the backbeat, steps 5 and 13 of 16) */
    case EU_LCH: return 0;
    case EU_LOH: return (n - 2u) % n;                    /* (the offbeat) */
    case EU_LTM: return (rot + 3u) % n;
    case EU_LRS: return (rot + 5u) % n;
    case EU_LCB: return (rot + 2u) % n;
    default: return rot % n;
    }
}
static void eu_density(eu_t *e, uint32_t n, uint32_t rot)   /* ALL: DENSITY, STEPS, ROTATE -> every lane */
{
    uint32_t l;
    e->drv = 0;
    for (l = 0; l < NLANE; l++) {
        uint32_t h = e->dens ? (EU_DENS[e->dens - 1u][l] * n + 8u) / 16u : 0u;
        if (e->dens && EU_DENS[e->dens - 1u][l] && !h)
            h = 1;
        if (e->own && !((e->own_lanes >> l) & 1u))       /* (a sequence of yours: only the lanes it had) */
            h = 0;
        e->hits[l] = (uint8_t)(h > n ? n : h), e->steps[l] = (uint8_t)n, e->rot[l] = (uint8_t)eu_rot_of(l, n, rot);
        if (e->hits[l])
            e->drv |= (uint8_t)(1u << l);
    }
}

/* ---- the writing */
static uint32_t eu_turns(uint32_t vary, uint32_t base) { uint32_t m = NSTEP / (base ? base : 1u); return vary > 50u ? (m >= 4u ? 4u : m ? m : 1u) : 1u; }
static uint32_t eu_amt(uint32_t vary, uint32_t turn, uint32_t turns)   /* how much a turn is moved, 0..100 */
{
    if (turns == 1u)
        return vary * 2u > 100u ? 100u : vary * 2u;      /* 1..50: one turn, to all of it */
    {
        uint32_t v = (vary - 50u) * 2u;                  /* 51..100: A close, A' A'' by VARY, B the most */
        return turn == 0u ? v / 6u : turn + 1u == turns ? (v + 40u > 100u ? 100u : v + 40u) : v;
    }
}
/* one lane's (or the melody's) hits over its pattern of len, varied: on[] marks them; HITS stays exact */
static void eu_rhythm(uint8_t *on, uint32_t len, uint32_t t, uint32_t n, uint32_t k, uint32_t rot, uint32_t vary,
                      uint32_t s, uint32_t lane, uint32_t keep0, uint32_t ab)   /* (t turns of len / t each; ab: step 0's
                                                                                 * place, POLYMETER) */
{
    uint32_t i, tl = len / (t ? t : 1u);
    for (i = 0; i < len; i++)
        on[i] = (uint8_t)eu_pm(ab + i, n, k, rot);
    if (!vary)
        return;
    for (i = 0; i < len; i++) {
        uint32_t turn = i / tl, a = eu_amt(vary, turn, t), li = i % tl, p, d, j;
        if (!on[i] || (keep0 && li == 0u))
            continue;
        p = a * (li >= tl / 2u ? 45u : 25u) / 100u;      /* (more in the second half: it answers the first) */
        if (!eu_hc(s, 'V' + lane * 7u, i, p))
            continue;
        d = 1u + eu_h(s, 'D' + lane, i) % 3u;            /* one to three steps, towards the offbeat */
        if (!((li + d) & 1u) && d < 3u)
            d++;
        j = i + d;
        if (j / tl != turn || on[j])
            continue;
        on[j] = 1, on[i] = 0;
    }
}
static void eu_drums(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    uint32_t l, i, base = 1, len, s = eu_seed(e), turns, ab;
    const step_t *bk = eu_bk[trk_index(t)];
    uint32_t l0 = (uint32_t)clamp(e->len0, 1, NSTEP);
    static uint8_t on[NSTEP];
    for (l = 0; l < NLANE; l++)                          /* the longest lane's STEPS (2026-11-23: not their least
                                                          * common length, which jumped to 48, 64): the shorter cycle in it */
        if (((e->drv >> l) & 1u) && e->steps[l] > base)
            base = e->steps[l];
    if (base < 2u)
        base = 16;
    turns = eu_turns(e->vary, base);
    len = base * turns > NSTEP ? NSTEP : base * turns;
    ab = (eu_epoch / turns) * len;                       /* (POLYMETER: the turns' first step, from the first pass) */
    for (i = 0; i < len; i++) {                          /* the lanes EUCLID does not write: as they were, repeated */
        o[i] = bk[i % l0];
        o[i].hit &= (uint8_t)~e->drv, o[i].acc &= (uint8_t)~e->drv;
        o[i].flags &= (uint8_t)~SF_RATCH;
        if (o[i].vel < 64u && !o[i].hit)
            o[i].vel = 100;
    }
    for (l = 0; l < NLANE; l++) {
        uint32_t idx = 0, h = e->hits[l], n = e->steps[l], ka = (h * e->mode[EU_ACC] + 50u) / 100u;
        if (!((e->drv >> l) & 1u))
            continue;
        eu_rhythm(on, len, turns, n, h, e->rot[l], e->vary, s, l, l == EU_LBD || l == EU_LSD, ab);
        for (i = 0; i < len; i++)
            if (on[i]) {
                o[i].hit |= (uint8_t)(1u << l);
                if (ka && euclid(idx % (h ? h : 1u), ka, h, 0))
                    o[i].acc |= (uint8_t)(1u << l);
                idx++;
            }
    }
    if (((e->drv >> EU_LCH) & 1u) && ((e->drv >> EU_LOH) & 1u))   /* the open hat chokes the closed one */
        for (i = 0; i < len; i++)
            if ((o[i].hit >> EU_LOH) & 1u)
                o[i].hit &= (uint8_t)~(1u << EU_LCH), o[i].acc &= (uint8_t)~(1u << EU_LCH);
    if (turns == 4u)                                     /* B's end: rolls on the snare and the hats */
        for (i = len - 4u; i < len; i++) {
            if (((e->drv >> EU_LSD) & 1u) && i >= len - 3u && eu_hc(s, 'B', i, 40u + e->vary / 2u))
                o[i].hit |= 1u << EU_LSD;
            if (((e->drv >> EU_LCH) & 1u) && !((o[i].hit >> EU_LOH) & 1u))
                o[i].hit |= 1u << EU_LCH;
        }
    for (i = 0; i < len; i++) {                          /* GHOST: soft snare hits between, where nothing plays */
        if (!e->mode[EU_GHOST] || o[i].hit || !(i & 1u))
            continue;
        if (eu_hc(s, 'G', i, e->mode[EU_GHOST] * 6u / 10u) && ((e->drv >> EU_LSD) & 1u || e->lane == EU_LSD + 1u)) {
            o[i].hit = 1u << EU_LSD, o[i].vel = 42;
        }
    }
    for (i = 0; i < len; i++) {                          /* RATCHET: some hat hits (a hat alone on its step) x2 / x4 */
        uint32_t hats = (1u << EU_LCH) | (1u << EU_LOH), r;
        if (!e->mode[EU_RATCH] || !(o[i].hit & hats) || (o[i].hit & ~hats))
            continue;
        if (!eu_hc(s, 'R', i, e->mode[EU_RATCH] * 4u / 10u))
            continue;
        r = e->mode[EU_RATCH] > 60u && eu_hc(s, 'Q', i, 40u) ? 4u : 2u;
        step_set_ratchet(&o[i], r);
    }
    for (i = 0; i < len; i++) {                          /* the steps' kind */
        if (o[i].hit) {
            if (o[i].time != ST_NOTE)
                o[i].time = ST_NOTE, o[i].n = 0;
            if (!o[i].vel)
                o[i].vel = 100;
        } else if (!o[i].n)
            o[i].time = ST_REST, o[i].flags &= (uint8_t)~SF_RATCH;
    }
    if (turns > 1u) {                                    /* (POLYMETER: this pass's turn, the loop's own length) */
        eu_mv(o, o + (eu_epoch % turns) * base, base * sizeof o[0]);
        len = base;
    }
    *plen = len;
}
/* melodic: the steps' lanes (bit 0 the melody, 1 .. 3 the chord tones), for the ring (esper_ring.c) */
#define EU_NML 4u                                        /* MELODY 3RD 5TH 7TH */
/* ESPER (2026-11-25, the rework of 2026-11-23's): on a BLADE track the wheel is a guitarist's hands. Four lanes, each
 * its own euclid: STRUM the strumming hand (HITS / STEPS / TURN, VARY's turns as the melody's; HITS past STEPS: one
 * stroke held, a DRONE), CHORD the changes (each hit the next chord of PROG, struck; no hits: a chord a bar), RIFF a
 * single note picked between the strokes (a hit under a stroke picked in the gap after it; the chord's tone,
 * then a step or two of the key, onto the new chord's nearest tone when it changes; one a tone or less from the
 * last hammered on), MUTE the low root palm-muted (a power chord on PWR and wider). The strokes go down on the beat's
 * steps and up between, accented on the beat (seq.c seq_strike; BLADE lighter up). The notes are the fretting hand's:
 * the chord voiced by SHAPE (PLUCK its root, TWIN root and octave, PWR 2 / 3, 4 .. 6 STR the root low, its fifth, the
 * third and the seventh above), its root on the low strings (E2 .. D#3); KEY the tonic (BLADE's KEY: turned, kept).
 * While it drives the track BLADE frets each note on a string of its own and strikes once a step (eng_blade.c
 * bl_wheel): no pattern striking over a held note, no progression of its own */
static int eu_guitar(const track_t *t)
{
#if (defined(ESPER_BLADE) && ESPER_BLADE) || (!defined(ESPER_BLADE) && BOARD_SMK37)   /* (BLADE built: the FM-1 branch
                                                                                     * flags it, the SMK's is the board) */
    return ENGINES[eng_idx(t->eng_req)] == &ENG_BLADE;
#else
    (void)t;
    return 0;
#endif
}
static uint8_t eu_lm[NTRK][NSTEP] __attribute__((section(".pool")));   /* (the lanes of the pass made last) */
static uint8_t eu_mk[NTRK][NSTEP] __attribute__((section(".pool")));   /* .. of the pass playing (the ring, gd_step) */
static uint8_t eu_mkn[NTRK][NSTEP] __attribute__((section(".pool")));  /* .. of the next, made ahead */
static void eu_addn(step_t *s, uint32_t note)            /* a note into a step (not twice, four at most) */
{
    uint32_t j;
    for (j = 0; j < s->n && s->note[j] != note; j++)
        ;
    if (j == s->n && s->n < 4u)
        s->note[s->n++] = (uint8_t)note;
}
/* LINE (2026-11-27, a MONO / LEGATO / UNISON voice): five rings, each its own euclid and length. TUNE when a note
 * plays (HITS past STEPS: DRONE, one note held over the loop); PITCH a loop of its STEPS notes that moves on a note at
 * each note played (not each step: 5 notes over 7 hits land anew each time round), its HITS the places the line moves
 * along the scale (DRIFT how far; between them the note again; no HITS: the motif walks at every note); PUNCH the
 * notes on its hits loud, the rest softer; LEAP an octave; SLIDE into the next. A note is only TUNE's: the others
 * change it, never add one. RANGE the register, GATE the track's note length */
static void eu_line(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    uint32_t n = e->steps[0], h = e->hits[0] > n ? n : e->hits[0], s = eu_seed(e), turns = eu_turns(e->vary, n);
    uint32_t len, i, j, np = 0, hi = 0, mask = SCALE_MASK[e->scale % (sizeof SCALE_MASK / sizeof SCALE_MASK[0])];
    uint32_t ti = trk_index(t) % NTRK, drone = e->hits[0] > n, ab, nid0, m = e->mode[EU_MOTION];
    uint32_t pn = e->steps[1] ? e->steps[1] : 16u, pk = e->hits[1];
    const step_t *bk = eu_bk[ti];
    static uint8_t on[NSTEP], lmk[NSTEP], mv[NSTEP];
    static step_t pool[NSTEP];
    static int8_t motif[NSTEP], deg[NSTEP];
    int32_t base, d = 0, reg = (int32_t)e->centre + 12 * clamp(e->rrange, -2, 2);
    if (drone)
        turns = 1;
    len = n * turns;
    if (len > NSTEP)
        len = NSTEP;
    if (pn > NSTEP)
        pn = NSTEP;
    ab = (eu_epoch / turns) * turns * n;                 /* (POLYMETER: the turns' first step, from the first pass) */
    nid0 = (eu_epoch / turns) * turns * h;               /* (.. the notes played before it: HITS a turn, exactly) */
    base = eu_deg(reg + 1, -1, e->root, mask);           /* the register's scale note */
    while (((base - e->root + 120) % 12) != 0 && base > reg - 12)   /* .. its root (degree 0, the pedal) */
        base = eu_deg(base, -1, e->root, mask);
    if (e->own)                                          /* YOUR NOTES: the sequence's notes in order */
        for (i = 0; i < NSTEP; i++)
            if (bk[i].time == ST_NOTE && bk[i].n)
                pool[np++] = bk[i];
    memset(o, 0, len * sizeof o[0]);
    memset(lmk, 0, sizeof lmk);
    for (i = 0; i < len; i++)
        o[i].time = ST_REST;
    if (drone) {                                         /* DRONE: the note at the first step, tied to the last, which
                                                          * slides into it: held over the loop (seq.c) */
        step_t *st = &o[0];
        for (i = 1; i < len; i++)
            o[i].time = ST_TIE;
        o[len - 1u].flags |= SF_SLIDE;
        if (np) {                                        /* (YOUR NOTES: the first) */
            *st = pool[0];
            st->flags &= (uint8_t)~(SF_SLIDE | SF_RATCH), st->hit = st->acc = 0, st->probability = 0;
        } else
            st->n = 1, st->note[0] = (uint8_t)clamp(base, 12, 115);
        st->time = ST_NOTE;
        if (!st->vel)
            st->vel = 100;
        lmk[0] = 1;
    } else if (h) {
        for (j = 0, d = 0; j < pn; j++) {                /* PITCH's loop: a walk of the scale at its hits */
            if (pk && eu_pm(j, pn, pk, e->rot[1])) {
                int32_t st = 1 + (int32_t)(eu_h(s, 'S', j) % (1u + m / 20u)), dir = eu_h(s, 'U', j) & 1u ? 1 : -1;
                if (d > 5) dir = -1;
                if (d < -5) dir = 1;
                d += dir * st;
                mv[j] = (uint8_t)((j ? mv[j - 1u] : 0u) + 1u);
            } else
                mv[j] = j ? mv[j - 1u] : 0u;
            deg[j] = (int8_t)d;
        }
        for (j = 0, d = 0; j < NSTEP && !pk; j++) {      /* (no PITCH: the motif, a walk at every note) */
            if (m && eu_hc(s, 'M', j, 30u + m * 7u / 10u)) {
                int32_t st = 1 + (int32_t)(eu_h(s, 'S', j) % (1u + m / 20u)), dir = eu_h(s, 'U', j) & 1u ? 1 : -1;
                if (d > 5) dir = -1;
                if (d < -5) dir = 1;
                d += dir * st;
            } else if (!m)
                d = 0;
            motif[j] = (int8_t)d;
        }
        eu_rhythm(on, len, turns, n, h, e->rot[0], e->vary, s, 0, 0, ab);
        for (i = 0; i < len; i++) {
            uint32_t turn = i / n, a = eu_amt(e->vary, turn, turns), k, abs = ab + i, p;
            step_t *st = &o[i];
            int32_t dg, note;
            if (!on[i])
                continue;
            k = hi % h, p = (nid0 + hi) % pn, hi++;
            st->time = ST_NOTE, st->vel = 100;
            lmk[i] = 1;
            if (np) {                                    /* YOUR NOTES (PITCH: moving on at its hits; DRIFT without:
                                                          * in another order) */
                uint32_t q = pk ? mv[p] : hi - 1u;
                if (!pk && m && eu_hc(s, 'O', q, m))
                    q = eu_h(s, 'P', q);
                *st = pool[q % np];
                st->time = ST_NOTE, st->flags &= (uint8_t)~(SF_SLIDE | SF_RATCH), st->hit = st->acc = 0, st->probability = 0;
                if (!st->vel)
                    st->vel = 100;
            } else {
                dg = pk ? deg[p] : motif[k];
                if (!pk && turn && eu_hc(s, 'A' + turn, k, a))   /* the later turns answer: some notes new */
                    dg += (int32_t)(eu_h(s, 'N' + turn, k) % 5u) - 2;
                note = eu_deg(base, dg, e->root, mask);
                st->n = 1, st->note[0] = (uint8_t)clamp(note, 12, 115);
            }
            if (e->hits[2]) {                            /* PUNCH: loud on its hits, the rest softer */
                if (eu_pm(abs, e->steps[2], e->hits[2], e->rot[2]))
                    st->vel = 124, st->flags |= SF_ACCENT, lmk[i] |= 4u;
                else
                    st->vel = 78;
            }
            if (e->hits[3] && eu_pm(abs, e->steps[3], e->hits[3], e->rot[3])) {   /* LEAP: an octave */
                int32_t up = st->note[0] < reg ? 12 : -12;
                for (j = 0; j < st->n; j++)
                    st->note[j] = (uint8_t)clamp(st->note[j] + up, 12, 115);
                lmk[i] |= 8u;
            }
            if (e->hits[4] && eu_pm(abs, e->steps[4], e->hits[4], e->rot[4]))   /* SLIDE: into the next */
                st->flags |= SF_SLIDE, lmk[i] |= 16u;
            if (e->vary && eu_hc(s, 'T', i, e->vary / 2u))   /* VARY: held over the gap after it */
                for (j = i + 1u; j < len && j < i + 4u && !on[j]; j++)
                    o[j].time = ST_TIE;
        }
    }
    if (!drone && turns > 1u && len == n * turns) {      /* (POLYMETER: this pass's turn, the loop's own length) */
        eu_mv(o, o + (eu_epoch % turns) * n, n * sizeof o[0]);
        eu_mv(lmk, lmk + (eu_epoch % turns) * n, n);
        len = n;
    }
    memcpy(eu_lm[ti], lmk, sizeof lmk);
    *plen = len;
}
/* ---- BLADE's hands */
static uint8_t eu_gch[NTRK][NSTEP] __attribute__((section(".pool")));   /* the chord at each step (its place in PROG) */
#define EU_NSCALE (sizeof SCALE_MASK / sizeof SCALE_MASK[0])
static const bl_prog_t *eu_gprog(const track_t *t)   /* BLADE's PROG (its parameter), a PLAYER's (the wheel's) */
{
    const eu_t *e = &eu[trk_index(t) % NTRK];
    int32_t k = eu_guitar(t) ? t->p[BL_XPROG] : (e->kind == EU_KPLAY || e->kind == EU_KCALL) && !e->drum ? e->prog : 0;
    return k >= 1 && k <= (int32_t)BL_NPROG ? &BL_PROGS[k - 1] : 0;
}
static int eu_minor(const eu_t *e) { return !((SCALE_MASK[e->scale % EU_NSCALE] >> 4) & 1u); }
static int eu_gminor(const track_t *t, const eu_t *e)   /* BLADE: a minor key? (a PROG's: its first chord's) */
{
    const bl_prog_t *G = eu_gprog(t);
    uint32_t q = G ? G->c[0] & 7u : 0u;
    return G ? q == BQ_MIN || q == BQ_MIN7 || q == BQ_DIM : eu_minor(e);
}
static uint32_t eu_gchord(const track_t *t, const eu_t *e, uint32_t ci, uint32_t *qm)   /* chord ci: its root's pitch
                                                                                           * class, its tones (mask) */
{
    const bl_prog_t *G = eu_gprog(t);
    uint32_t c;
    if (!G) {                                            /* (PROG OFF: the key's own chord) */
        *qm = BL_QMASK[eu_gminor(t, e) ? BQ_MIN : BQ_MAJ];
        return e->root % 12u;
    }
    c = e->gsub[ci % G->n] ? e->gsub[ci % G->n] - 1u : G->c[ci % G->n];
    *qm = BL_QMASK[c & 7u];
    return (e->root + (c >> 3)) % 12u;
}
static int32_t eu_glow(uint32_t pc) { return 40 + (int32_t)((pc + 8u) % 12u); }   /* the root on the low strings */
/* the chord as SHAPE voices it. 4 .. 6 STR led (2026-11-25): the tones over the root each where it is nearest the
 * chord before's (*mid: their middle, 0 none), so a change moves the hand a little, as a guitarist's would */
static uint32_t eu_gvoice(uint32_t pc, uint32_t qm, uint32_t shape, uint8_t *nt, int32_t *mid)
{
    uint32_t iv[4] = {0, 4, 7, 10}, ni = 0, k, n = 0, i3, i5;
    int32_t r = eu_glow(pc);
    for (k = 0; k < 12u && ni < 4u; k++)
        if ((qm >> k) & 1u)
            iv[ni++] = k;
    i3 = ni > 1u ? iv[1] : 4u, i5 = ni > 2u ? iv[2] : 7u;
    switch (shape) {
    case BLS_SINGLE: nt[n++] = (uint8_t)(r + 12); break;
    case BLS_UNISON: nt[n++] = (uint8_t)r, nt[n++] = (uint8_t)(r + 12); break;
    case BLS_POW2: nt[n++] = (uint8_t)r, nt[n++] = (uint8_t)(r + (int32_t)i5); break;
    case BLS_POW3: nt[n++] = (uint8_t)r, nt[n++] = (uint8_t)(r + (int32_t)i5), nt[n++] = (uint8_t)(r + 12); break;
    case BLS_C4:
        nt[n++] = (uint8_t)r, nt[n++] = (uint8_t)(r + (int32_t)i5), nt[n++] = (uint8_t)(r + 12);
        nt[n++] = (uint8_t)(r + 12 + (int32_t)i3);
        break;
    default:                                             /* (5 / 6 STR: the seventh too, if it has one) */
        nt[n++] = (uint8_t)r, nt[n++] = (uint8_t)(r + (int32_t)i5), nt[n++] = (uint8_t)(r + 12 + (int32_t)i3);
        nt[n++] = (uint8_t)(r + 12 + (int32_t)(ni > 3u ? iv[3] : i5));
        break;
    }
    if (shape >= BLS_C4 && n > 1u) {                     /* (led: the upper tones nearest the last chord's middle) */
        int32_t aim = *mid ? *mid : r + 16, sum = 0, x;
        uint32_t a, b;
        for (a = 1; a < n; a++) {
            x = nt[a];
            while (x - aim > 6 && x - 12 > r + 2)
                x -= 12;
            while (aim - x > 6 && x + 12 <= r + 30)
                x += 12;
            nt[a] = (uint8_t)x;
        }
        for (a = 1; a < n; a++)                          /* (low to high) */
            for (b = a + 1u; b < n; b++)
                if (nt[b] < nt[a]) { uint8_t q = nt[a]; nt[a] = nt[b]; nt[b] = q; }
        for (a = 1; a < n; a++) {                        /* (three semitones apart at least: a string each) */
            if (nt[a] < nt[a - 1u] + 3)
                nt[a] = (uint8_t)(nt[a] + 12);
            for (b = a + 1u; b < n; b++)
                if (nt[b] < nt[a]) { uint8_t q = nt[a]; nt[a] = nt[b]; nt[b] = q; }
        }
        for (a = 1; a < n; a++)
            sum += nt[a];
        *mid = sum / (int32_t)(n - 1u);
    }
    return n;
}
static uint32_t eu_gab;                                  /* (BLADE: the pass's first step, from the first pass) */
static int eu_glane(const eu_t *e, uint32_t l, uint32_t i)   /* lane l's hit at step i (HITS past STEPS: every step) */
{
    uint32_t nl = e->steps[l] ? e->steps[l] : 16u, hl = e->hits[l];
    return hl && eu_pm(eu_gab + i, nl, hl, e->rot[l]);
}
/* (2026-11-25, harmony by time) the pattern in the home chord (PROG's first on KEY): BLADE moves it through PROG at
 * SPEED as it plays (eng_blade.c bl_wmap), so any SPEED, any progression's length, KEY and MUTATE's chords live */
static void eu_blade(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    uint32_t ti = trk_index(t) % NTRK, n = e->steps[0] ? e->steps[0] : 16u, h = e->hits[0], drone = h > n;
    uint32_t turns = drone ? 1u : eu_turns(e->vary, n), l0 = n * turns, sd = eu_seed(e), i, j, pc, qm, nb = 0;
    uint32_t shape = (uint32_t)clamp(t->p[P_E5], 0, BLS_N_ - 1), mask = SCALE_MASK[eu_gminor(t, e) ? 2u : 1u];
    uint32_t prv = 0, crf = 0, cmu = 0, nn;
    static uint8_t on[NSTEP], lmk[NSTEP];
    static const int8_t RLO[6] = {40, 47, 55, 62, 69, 48}, RHI[6] = {55, 62, 72, 77, 86, 84};   /* DEEP LOW MID HIGH SKY WIDE */
    int32_t rlo = RLO[clamp(e->rrange + 2, 0, 5)], rhi = RHI[clamp(e->rrange + 2, 0, 5)], riff = -1, vmid = 0, r;
    uint8_t nt[4];
    if (l0 > NSTEP)
        l0 = NSTEP;
    eu_gab = (eu_epoch / turns) * l0;                    /* (POLYMETER: the turns' first step, from the first pass) */
    if (eu_gprog(t))                                     /* (the key's mode: the progression's) */
        e->scale = (uint8_t)(eu_gminor(t, e) ? 2u : 1u);
    pc = eu_gchord(t, e, 0, &qm);
    r = eu_glow(pc);
    nn = eu_gvoice(pc, qm, shape, nt, &vmid);
    memset(o, 0, l0 * sizeof o[0]);
    memset(lmk, 0, sizeof lmk);
    memset(on, 0, sizeof on);
    memset(eu_gch[ti], 0, sizeof eu_gch[ti]);
    if (h && !drone)
        eu_rhythm(on, l0, turns, n, h, e->rot[0], e->vary, sd, 0, 0, eu_gab);
    for (i = 0; i < l0; i++) {
        step_t *st = &o[i];
        uint32_t str = drone ? i == 0u : on[i], bs = (uint32_t)eu_glane(e, 1, i), rf = (uint32_t)eu_glane(e, 2, i);
        uint32_t mu = (uint32_t)eu_glane(e, 3, i), turn = i / n, ki, rf0 = rf, mu0 = mu;
        st->time = drone ? (i ? ST_TIE : ST_NOTE) : ST_REST;
        if (str) {                                       /* (under a stroke: the hand picks it in the gap after) */
            crf |= rf, cmu |= mu;
            rf = mu = bs = 0;
        } else {
            rf |= crf, mu |= cmu;
            crf = cmu = 0;
        }
        if (str) {                                       /* a stroke: the chord */
            st->time = ST_NOTE, st->n = (uint8_t)nn;
            for (j = 0; j < nn; j++)
                st->note[j] = nt[j];
            st->vel = (uint8_t)(i % 4u == 0u ? 122u : i % 2u == 0u ? 104u : 96u);
            lmk[i] |= 1u;
            prv = 1;
            continue;
        }
        if (bs) {                                        /* BASS: the low root, the fifth every other one */
            st->time = ST_NOTE, st->n = 1, st->note[0] = (uint8_t)(nb++ & 1u ? r + 7 : r), st->vel = 112;
            lmk[i] |= 2u;
            prv = 3;
            continue;
        }
        if (mu) {                                        /* MUTE: the low root, palm-muted (a power chord on PWR +) */
            st->time = ST_NOTE, st->n = 1, st->note[0] = (uint8_t)r, st->vel = 42;
            if (shape >= BLS_POW2)
                st->n = 2, st->note[1] = (uint8_t)(r + 7);
            lmk[i] |= 8u;
            prv = 3;
            continue;
        }
        if (rf) {                                        /* RIFF: a note picked, walking the key in RANGE */
            int32_t x = riff, d, k;
            ki = i % n;
            if (turn && eu_hc(sd, 'W' + turn, ki, eu_amt(e->vary, turn, turns)))
                ki = i;
            if (x < 0) {                                 /* (the first: the chord's tone nearest the range's middle) */
                int32_t c0 = (rlo + rhi) / 2 - 3, dd;
                for (dd = 0, x = c0; dd < 7; dd++) {
                    if ((qm >> (uint32_t)((c0 + dd - (int32_t)pc + 120) % 12)) & 1u) { x = c0 + dd; break; }
                    if ((qm >> (uint32_t)((c0 - dd - (int32_t)pc + 120) % 12)) & 1u) { x = c0 - dd; break; }
                }
            } else {
                d = eu_h(sd, 'R', ki) & 1u ? 1 : -1;
                k = 1 + (int32_t)(eu_h(sd, 'Q', ki) % 2u);
                if (x > rhi - 2) d = -1;
                if (x < rlo + 2) d = 1;
                x = eu_deg(x, d * k, e->root, mask);
            }
            x = clamp(x, rlo, rhi);
            st->time = ST_NOTE, st->n = 1, st->note[0] = (uint8_t)x, st->vel = 92;
            if (prv == 2u && riff >= 0 && x - riff <= 2 && riff - x <= 2 && x != riff && eu_hc(sd, 'H', ki, 60u))
                o[i - 1u].flags |= SF_SLIDE;             /* (a tone or less from the last: hammered on) */
            lmk[i] |= 4u;
            riff = x, prv = 2;
            continue;
        }
        prv = 0;
    }
    if (turns > 1u && l0 == n * turns) {                 /* (POLYMETER: this pass's turn, the loop's own length) */
        eu_mv(o, o + (eu_epoch % turns) * n, n * sizeof o[0]);
        eu_mv(lmk, lmk + (eu_epoch % turns) * n, n);
        l0 = n;
    }
    memcpy(eu_lm[ti], lmk, sizeof lmk);
    *plen = l0;
}
/* PLAYER (2026-11-27, a POLY voice): a keyboard player's two hands, the harmony from KEY PROG SPEED (as BLADE's, the
 * chords in time: a chord's place is the step from the first pass over SPEED, so the progression runs on across the
 * passes, any loop's length). CHORD strikes the chord (voiced round middle C, each change led to the nearest: a hand
 * that hardly moves; HITS past STEPS: held, struck again at each change, a pad); BASS the root low (the fifth every
 * other one); ARP one tone of the chord at each hit (ORDER the way it walks; not over a CHORD); HOLD lets the notes
 * struck on its hits ring on to the next. (16 steps a bar) */
static const char *const EU_ORDER_N[9] = {"UP", "DOWN", "ROCK", "DICE", "CLOSE", "OPEN", "THUMB", "CLIMB", "FALL"};
static uint32_t eu_ptones(uint32_t pc, uint32_t qm, uint8_t *nt, int32_t *mid)
{
    uint32_t n = 0, k, a, b;
    int32_t aim = *mid ? *mid : 64, x, sum = 0;
    for (k = 0; k < 12u && n < 4u; k++)
        if ((qm >> k) & 1u) {
            x = (int32_t)((pc + k) % 12u) + 48;
            while (x + 6 < aim)
                x += 12;
            while (x - 6 > aim)
                x -= 12;
            nt[n++] = (uint8_t)clamp(x, 48, 84);
        }
    for (a = 0; a < n; a++)                              /* (low to high, none twice) */
        for (b = a + 1u; b < n; b++)
            if (nt[b] < nt[a]) { uint8_t q = nt[a]; nt[a] = nt[b]; nt[b] = q; }
    for (a = 1; a < n; a++)
        if (nt[a] <= nt[a - 1u])
            nt[a] = (uint8_t)(nt[a - 1u] + 12u - (uint32_t)(nt[a - 1u] - nt[a]) % 12u);
    for (a = 0; a < n; a++)
        sum += nt[a];
    *mid = n ? clamp(sum / (int32_t)n, 58, 70) : 64;     /* (the hand stays near the middle) */
    return n;
}
static uint32_t eu_arp(uint32_t order, uint32_t a, const uint8_t *nt, uint32_t n, uint32_t s)   /* ARP's a-th tone */
{
    uint8_t T[8];
    uint32_t m = n, i, x, p;
    if (!n)
        return 60;
    for (i = 0; i < n; i++)
        T[i] = nt[i];
    if (order >= 7u)                                     /* (CLIMB, FALL: two octaves) */
        for (i = 0, m = 2u * n; i < n; i++)
            T[n + i] = (uint8_t)(nt[i] + 12u);
    switch (order) {
    case 0: return T[a % m];                             /* UP */
    case 1: return T[m - 1u - a % m];                    /* DOWN */
    case 2: p = m > 1u ? 2u * m - 2u : 1u, x = a % p; return T[x < m ? x : p - x];   /* ROCK: up and back */
    case 3: return T[eu_h(s, 'Z', a) % m];               /* DICE */
    case 4: x = a % m; return T[x & 1u ? m - 1u - x / 2u : x / 2u];   /* CLOSE: the outside in */
    case 5: x = m - 1u - a % m; return T[x & 1u ? m - 1u - x / 2u : x / 2u];   /* OPEN: the inside out */
    case 6: return a & 1u && m > 1u ? T[1u + (a / 2u) % (m - 1u)] : T[0];   /* THUMB: the root between */
    case 7: return T[a % m];                             /* CLIMB */
    default: return T[m - 1u - a % m];                   /* FALL */
    }
}
static uint32_t eu_pcl(const eu_t *e) { return 2u * BL_SPEED8[e->speed % 11u]; }   /* a chord's steps (16 a bar) */
static void eu_player(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    uint32_t ti = trk_index(t) % NTRK, n = e->steps[0] ? e->steps[0] : 16u, h = e->hits[0], drone = h > n;
    uint32_t turns = drone ? 1u : eu_turns(e->vary, n), len = n * turns, sd = eu_seed(e), i, j, ab, pci = 0xFFFFu;
    uint32_t cl = eu_pcl(e), nt = 0, pc = 0, qm = 0, hold = 0;
    const bl_prog_t *G = eu_gprog(t);
    static uint8_t on[NSTEP], lmk[NSTEP];
    uint8_t vt[4];
    int32_t mid = 0, r = 36;
    if (len > NSTEP)
        len = NSTEP;
    ab = (eu_epoch / turns) * turns * n;                 /* (POLYMETER: the turns' first step, from the first pass) */
    if (G)                                               /* (the key's mode: the progression's) */
        e->scale = (uint8_t)(eu_gminor(t, e) ? 2u : 1u);
    memset(o, 0, len * sizeof o[0]);
    memset(lmk, 0, sizeof lmk);
    memset(on, 0, sizeof on);
    if (h && !drone)
        eu_rhythm(on, len, turns, n, h, e->rot[0], e->vary, sd, 0, 0, ab);
    for (i = 0; i < len; i++) {
        step_t *st = &o[i];
        uint32_t abs = ab + i, ci = G ? (abs / cl) % G->n : 0u, nw = 0, ch, bs, ar;
        if (ci != pci) {                                 /* a chord: voiced near the last */
            pc = eu_gchord(t, e, ci, &qm);
            nt = eu_ptones(pc, qm, vt, &mid);
            r = 36 + (int32_t)(pc % 12u);
            nw = pci != 0xFFFFu, pci = ci;
        }
        ch = drone ? i == 0u || nw : on[i];
        bs = e->hits[1] && eu_pm(abs, e->steps[1], e->hits[1], e->rot[1]);
        ar = !ch && e->hits[2] && eu_pm(abs, e->steps[2], e->hits[2], e->rot[2]);
        st->time = ST_REST;
        if (bs) {                                        /* BASS: the root, the fifth every other one */
            eu_addn(st, (uint32_t)(eu_cnt(abs, e->steps[1], e->hits[1], e->rot[1]) & 1u ? r + 7 : r));
            lmk[i] |= 2u;
        }
        if (ch) {                                        /* CHORD (with the bass: its fifth left out, four at most) */
            for (j = 0; j < nt; j++)
                if (!(bs && nt > 3u && (vt[j] + 12u - pc) % 12u == 7u))
                    eu_addn(st, vt[j]);
            lmk[i] |= 1u;
        }
        if (ar) {                                        /* ARP: the chord's next tone */
            eu_addn(st, eu_arp(e->order, eu_cnt(abs, e->steps[2], e->hits[2], e->rot[2]), vt, nt, sd));
            lmk[i] |= 4u;
        }
        if (st->n) {
            st->time = ST_NOTE;
            st->vel = (uint8_t)(ch ? (abs % 4u == 0u ? 112u : 100u) : bs ? 108u : 92u);
            hold = drone || (e->hits[3] && eu_pm(abs, e->steps[3], e->hits[3], e->rot[3]));
            if (hold && e->hits[3])
                lmk[i] |= 8u;
        } else if (hold && i)                            /* HOLD: on to the next */
            st->time = ST_TIE;
    }
    if (drone && len && (!G || ((ab + len) / cl) % G->n == ((ab + len - 1u) / cl) % G->n))
        o[len - 1u].flags |= SF_SLIDE;                   /* (the pad's chord on over the loop: not struck again) */
    if (turns > 1u && len == n * turns) {                /* (POLYMETER: this pass's turn, the loop's own length) */
        eu_mv(o, o + (eu_epoch % turns) * n, n * sizeof o[0]);
        eu_mv(lmk, lmk + (eu_epoch % turns) * n, n);
        len = n;
    }
    memcpy(eu_lm[ti], lmk, sizeof lmk);
    *plen = len;
}
/* CRANK (2026-11-27, a GURDY track): a hurdy-gurdy player's two hands. TUNE and PITCH a LINE's (the melody on the keys,
 * bowed legato: each note on to the next), its key the drone's (DRN is the tonic, as a gurdy is tuned to its drone;
 * KEY turns them together); BUZZ the wrist's strokes on the crank (the trompette's bursts), SWELL the crank pushed
 * (the bow's pressure up, the tone and the rosin with it, a lighter bow between), DRONE the drones lifted for the step.
 * The three are the wrist's, never a note (eng_gurdy.c gd_step: lanes 2 3 4 = marks 4 8 16) */
static void eu_gurdy(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    uint8_t h2 = e->hits[2], h3 = e->hits[3], h4 = e->hits[4], *lmk;
    uint32_t i, len, ab, any = 0;
    e->root = (uint8_t)clamp(t->p[P_E0], 0, 11);         /* (the key's tonic: the drone's) */
    e->hits[2] = e->hits[3] = e->hits[4] = 0;
    eu_line(t, e, o, plen);
    e->hits[2] = h2, e->hits[3] = h3, e->hits[4] = h4;
    len = *plen, ab = eu_epoch * len, lmk = eu_lm[trk_index(t) % NTRK];
    for (i = 0; i < len; i++) {
        uint32_t j, mask = SCALE_MASK[e->scale % (sizeof SCALE_MASK / sizeof SCALE_MASK[0])];
        any |= o[i].time == ST_NOTE;
        for (j = 0; o[i].time == ST_NOTE && j < o[i].n; j++) {   /* (YOUR NOTES too: into the drone's key) */
            int32_t x = o[i].note[j], d;
            for (d = 0; d < 6; d++) {
                if ((mask >> (uint32_t)((x - d - (int32_t)e->root + 120) % 12)) & 1u) { x -= d; break; }
                if ((mask >> (uint32_t)((x + d - (int32_t)e->root + 120) % 12)) & 1u) { x += d; break; }
            }
            o[i].note[j] = (uint8_t)clamp(x, 12, 115);
        }
    }
    for (i = 0; i < len; i++) {
        if (any && o[i].time == ST_REST)                 /* (bowed: on to the next note, over the loop too) */
            o[i].time = ST_TIE;
        if (h2 && eu_pm(ab + i, e->steps[2], h2, e->rot[2]))
            lmk[i] |= 4u;
        if (h3 && eu_pm(ab + i, e->steps[3], h3, e->rot[3]))
            lmk[i] |= 8u;
        if (h4 && eu_pm(ab + i, e->steps[4], h4, e->rot[4]))
            lmk[i] |= 16u;
    }
}
/* CALL (2026-12-02, a CARNYX track): a horn player's calls, from the natural harmonics only (the user's choice): every
 * note a harmonic of the chord's root (2 3 4 5 6 8 10 12 16: the root, its fifth, its third; over a minor chord the
 * third a semitone down, as a horn player stops the bell), so a call always sits in its chord and sounds like a call.
 * BLAST: where the notes start (the wheel's rhythm, VARY's turns). CLIMB, counted in notes: whether the call moves to
 * the next harmonic up (past the range's top it falls back to its foot) or blows the same one again. LONG: the note
 * held to the next, swelled. RIP: a rip up into the note (a slide; an accent of breath). ROLL: the note tongued two or
 * three times (the shofar's broken blasts, a bugle's). RANGE (CLIMB's 8th card): the harmonics it keeps to. A POLY
 * voice (TWIN HORNS): a held note answered a harmonic up. KEY PROG SPEED as a PLAYER's. Marks 1 2 4 8 16 (the lanes;
 * gd_step: the breath, eng_carnyx.c cx_sw / cx_acc) */
static const uint8_t EU_HSEM[9] = {12, 19, 24, 28, 31, 36, 40, 43, 48};   /* harmonics 2 3 4 5 6 8 10 12 16 */
static uint32_t eu_hnote(uint32_t pc, uint32_t qm, int32_t x)   /* harmonic x over the chord's root (a minor third) */
{
    uint32_t s = EU_HSEM[clamp(x, 0, 8)];
    if (s % 12u == 4u && !((qm >> 4) & 1u) && ((qm >> 3) & 1u))
        s--;                                             /* (stopped: the minor third) */
    return (uint32_t)clamp((int32_t)(24u + pc % 12u + s), 24, 96);
}
static void eu_call(track_t *t, eu_t *e, step_t *o, uint32_t *plen)
{
    static const int8_t RLO[6] = {0, 0, 1, 2, 4, 0}, RHI[6] = {3, 4, 5, 6, 8, 8};   /* DEEP LOW MID HIGH SKY WIDE */
    uint32_t ti = trk_index(t) % NTRK, n = e->steps[0] ? e->steps[0] : 16u, h = e->hits[0], drone = h > n;
    uint32_t turns = drone ? 1u : eu_turns(e->vary, n), len = n * turns, sd = eu_seed(e), i, ab, cl = eu_pcl(e);
    uint32_t rg = (uint32_t)clamp(e->rrange + 2, 0, 5), c = 0, rest = 1, held = 0, qm = 0, pc;
    int32_t x = RLO[rg];
    const bl_prog_t *G = eu_gprog(t);
    static uint8_t on[NSTEP], lmk[NSTEP];
    if (len > NSTEP)
        len = NSTEP;
    ab = (eu_epoch / turns) * turns * n;
    if (G)
        e->scale = (uint8_t)(eu_gminor(t, e) ? 2u : 1u);
    memset(o, 0, len * sizeof o[0]);
    memset(lmk, 0, sizeof lmk);
    memset(on, 0, sizeof on);
    if (h && !drone)
        eu_rhythm(on, len, turns, n, h, e->rot[0], e->vary, sd, 0, 0, ab);
    for (i = 0; i < len; i++) {
        step_t *st = &o[i];
        uint32_t abs = ab + i, ci = G ? (abs / cl) % G->n : 0u, b = drone ? i == 0u : on[i];
        pc = eu_gchord(t, e, ci, &qm);
        st->time = ST_REST;
        if (!b) {
            if (held && i)
                st->time = ST_TIE;                       /* LONG: on to the next note */
            else
                rest = 1;
            continue;
        }
        if (e->hits[1] && eu_pm(c, e->steps[1], e->hits[1], e->rot[1])) {   /* CLIMB: the next harmonic up */
            x = x + 1 > RHI[rg] ? RLO[rg] + (int32_t)(eu_h(sd, 'C', abs) % 2u) : x + 1;
            lmk[i] |= 2u;
        } else if (rest && x > RLO[rg] + 1 && eu_hc(sd, 'F', abs, 50))
            x = RLO[rg] + (int32_t)(eu_h(sd, 'G', abs) % 2u);   /* (a new call: often from its foot again) */
        eu_addn(st, eu_hnote(pc, qm, x));
        st->time = ST_NOTE;
        st->vel = (uint8_t)(rest ? 118u : 100u);         /* (a call's first note: tongued hard) */
        lmk[i] |= 1u;
        held = e->hits[2] && eu_pm(abs, e->steps[2], e->hits[2], e->rot[2]);
        if (held) {
            lmk[i] |= 4u;
            if (t->p[P_VOICE] == V_POLY && x < 8)        /* (two horns: the held note answered a harmonic up) */
                eu_addn(st, eu_hnote(pc, qm, x + 1));
        }
        if (e->hits[3] && eu_pm(abs, e->steps[3], e->hits[3], e->rot[3]))
            st->flags |= SF_SLIDE, lmk[i] |= 8u;         /* RIP */
        if (e->hits[4] && eu_pm(abs, e->steps[4], e->hits[4], e->rot[4]))
            st->flags |= (uint8_t)((1u + eu_h(sd, 'R', abs) % 2u) << SF_RATCH_SH), lmk[i] |= 16u;   /* ROLL: x2, x3 */
        c++, rest = 0;
    }
    if (turns > 1u && len == n * turns) {                /* (POLYMETER: this pass's turn, the loop's own length) */
        eu_mv(o, o + (eu_epoch % turns) * n, n * sizeof o[0]);
        eu_mv(lmk, lmk + (eu_epoch % turns) * n, n);
        len = n;
    }
    memcpy(eu_lm[ti], lmk, sizeof lmk);
    *plen = len;
}
static void gd_step(track_t *t, uint32_t idx, uint32_t period)   /* (seq.c seq_play: a step, before its note) */
{
    uint32_t k = trk_index(t) % NTRK, m;
#if ESPER_CARNYX
    if (cx_wheel[k]) {                                   /* CALL: LONG swells the breath, RIP accents it */
        m = eu_mk[k][idx % NSTEP];
        if (m & 4u)
            cx_swn[k] = cx_sw[k] = (int32_t)(period * 4u);
        else if (m & 1u)
            cx_sw[k] = 0;
        if (m & 8u)
            cx_acc[k] = 9830;
        return;
    }
#endif
    if (!gd_wheel[k])
        return;
    m = eu_mk[k][idx % NSTEP];
    gd_bnow[k] = (uint8_t)((m >> 2) & 1u);
    if (gd_bnow[k])
        gd_buzz[k]++;
    if (m & 8u)                                          /* SWELL: pushed a step and a half */
        gd_swl[k] = (int32_t)(period * 3u / 2u);
    if (m & 16u)                                         /* DRONE: lifted all but the step.s end */
        gd_cut[k] = (int32_t)(period * 7u / 8u);
}
static uint32_t eu_kind(const track_t *t)
{
    return eu_guitar(t) ? EU_KBLADE : t->eng_req % NENGINES == ENGI_GURDY ? EU_KGURDY :
           ESPER_CARNYX && t->eng_req % NENGINES == 8u ? EU_KCALL : t->p[P_VOICE] == V_POLY ? EU_KPLAY : EU_KLINE;
}
static uint32_t eu_nl(const track_t *t)
{
    uint32_t k = eu[trk_index(t) % NTRK].kind;
    return k == EU_KLINE || k == EU_KGURDY || k == EU_KCALL ? EU_NLL : EU_NML;
}
static const char *eu_kname(const track_t *t)            /* (SEQ's message) */
{
    static const char *const K[EU_NKIND] = {"WHEEL: LINE", "WHEEL: PLAYER", "WHEEL: HANDS", "WHEEL: CRANK", "WHEEL: CALL"};
    return drum_track(t) ? "WHEEL: EUCLID" : K[eu_kind(t) % EU_NKIND];
}
static void eu_groove(track_t *t, eu_t *e)               /* a kind's groove, to start from */
{
    uint32_t l;
    for (l = 0; l < EU_NLL; l++)
        e->hits[l] = 0, e->steps[l] = 16, e->rot[l] = 0;
    e->lane = 0;
    if (e->kind == EU_KBLADE) {                          /* (STRUM 5 / 16, the progression or HYMN 1) */
        if (!t->p[BL_XPROG])
            t->p[BL_XPROG] = 1;
        e->hits[0] = 5;
    } else if (e->kind == EU_KPLAY) {                    /* (CHORD 5 / 16, BASS 3 / 7, HYMN 1 a bar a chord) */
        e->hits[0] = 5, e->hits[1] = 3, e->steps[1] = 7;
        if (!e->prog)
            e->prog = 1, e->speed = 3;
    } else if (e->kind == EU_KCALL) {                    /* (BLAST 5 / 16, CLIMB 3 / 5, LONG 2 / 7, RIP 1 / 9; the key's
                                                          * chord: a call sits on one) */
        e->hits[0] = 5, e->hits[1] = 3, e->steps[1] = 5, e->hits[2] = 2, e->steps[2] = 7, e->hits[3] = 1, e->steps[3] = 9;
        e->rrange = 0, e->speed = 3;
    } else if (e->kind == EU_KGURDY) {                   /* (TUNE 5 / 16, PITCH 3 / 5, BUZZ 3 / 8, SWELL 2 / 7) */
        e->hits[0] = 5, e->hits[1] = 3, e->steps[1] = 5, e->hits[2] = 3, e->steps[2] = 8, e->hits[3] = 2, e->steps[3] = 7;
        if (!e->mode[EU_MOTION])
            e->mode[EU_MOTION] = 30;
    } else {                                             /* (TUNE 7 / 16, PITCH 3 / 5, PUNCH 3 / 7) */
        e->hits[0] = 7, e->hits[1] = 3, e->steps[1] = 5, e->hits[2] = 3, e->steps[2] = 7;
        if (!e->mode[EU_MOTION])
            e->mode[EU_MOTION] = 40;
    }
}
static int eu_rekind(const track_t *t, eu_t *e)         /* the voice turned to another kind: its settings in, these kept */
{
    uint32_t k = eu_kind(t), l;
    eu_bank_t *b = &e->bank[e->kind % EU_NKIND];
    if (k == e->kind)
        return 0;
    for (l = 0; l < EU_NLL; l++)
        b->hits[l] = e->hits[l], b->steps[l] = e->steps[l], b->rot[l] = e->rot[l];
    memcpy(b->mode, e->mode, sizeof b->mode), memcpy(b->gsub, e->gsub, sizeof b->gsub);
    b->vary = e->vary, b->lane = e->lane, b->prog = e->prog, b->speed = e->speed, b->order = e->order;
    b->rrange = e->rrange, b->used = 1;
    b = &e->bank[k % EU_NKIND];
    e->kind = (uint8_t)k, e->kmsg = 0;
    if (b->used) {
        for (l = 0; l < EU_NLL; l++)
            e->hits[l] = b->hits[l], e->steps[l] = b->steps[l], e->rot[l] = b->rot[l];
        memcpy(e->mode, b->mode, sizeof e->mode), memcpy(e->gsub, b->gsub, sizeof e->gsub);
        e->vary = b->vary, e->lane = b->lane, e->prog = b->prog, e->speed = b->speed, e->order = b->order;
        e->rrange = b->rrange;
    } else {
        for (l = 0; l < EU_NLL; l++)
            e->hits[l] = 0, e->steps[l] = 16, e->rot[l] = 0;
        memset(e->mode, 0, sizeof e->mode), memset(e->gsub, 0, sizeof e->gsub);
        e->vary = 0, e->lane = 0, e->prog = 0, e->speed = 3, e->order = 0, e->rrange = 0;
        if (e->on)                                       /* (playing: the new kind's groove, not silence) */
            eu_groove((track_t *)t, e);
    }
    return 1;
}
/* SEQ tapped to WHEEL on a track it does not drive yet: a groove at once (BLADE: STRUM 5 / 16, the progression or
 * HYMN 1 at a bar a chord; a PLAYER, a LINE: their own, or what was set) */
static void eu_write(track_t *t);
static void eu_ready(track_t *t)
{
    eu_t *e = eu_of(t);
    uint32_t l, any = 0;
    if (drum_track(t) || e->on)
        return;
    for (l = 0; l < EU_NLL; l++)
        any |= e->hits[l];
    if (e->kind == EU_KBLADE || !any)
        eu_groove(t, e);
    eu_write(t);
}
/* a BLADE track on its WHEEL: a key in the keys' lowest octave sets its KEY, on the next bar (seq.c; it does not
 * sound) */
static uint8_t eu_kpend[NTRK];                           /* (1 + the root waiting for the bar) */
static uint32_t eu_kbar[NTRK];
static int esper_wheel_key(uint32_t tr, uint32_t note)
{
    char b[12];
    tr %= NTRK;
    if (!bl_wheel[tr])
        return 0;
    eu_kpend[tr] = (uint8_t)(1u + note % 12u);
    if (seq_bar_phase(&eu_kbar[tr], 0) < 0)
        eu_kbar[tr] = 0xFFFFFFFFu;
    str_cpy(b, "KEY ", 6);
    str_cpy(b + 4, N_NOTE[note % 12u], 4);
    ui_message(b);
    return 1;
}
static void eu_write(track_t *t);
static void eu_gen(track_t *t, eu_t *e, step_t *o, uint32_t *len);
static void eu_cpy(track_t *t, uint32_t k, uint32_t a, uint32_t b)   /* the next pass's steps a .. b - 1, played already */
{
    if (b <= a)
        return;
    fm1_irq_off();
    memcpy(&t->step[a], &eu_nx[k][a], (b - a) * sizeof t->step[0]);
    memcpy(&eu_mk[k][a], &eu_mkn[k][a], b - a);
    fm1_irq_on();
    eu[k].wsig = steps_sig(t);                           /* (the wheel's own writing: not a hand edit) */
}
/* POLYMETER, every pass: a WHEEL track playing gets its next pass made in the second half of this one, and written over
 * the steps already played (the step playing and those to come untouched); at the loop's end the rest. Stopped: the
 * first pass again */
static void eu_roll(void)
{
    uint32_t k, len, idx, ln;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        eu_t *e = &eu[k];
        if (!esq_wheel[k] || !e->on) {
            eu_play[k] = 0;
            continue;
        }
        if (!song.playing) {
            if (eu_play[k]) {                            /* (stopped: from the first pass) */
                eu_play[k] = 0, eu_ep[k] = 0;
                eu_write(t);
            }
            continue;
        }
        len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), idx = t->seq_idx % len;
        if (!eu_play[k])
            eu_play[k] = 1, eu_lidx[k] = (uint16_t)idx, eu_prep[k] = 0;
        if (idx < eu_lidx[k]) {                          /* the loop came round: the next pass is playing */
            if (eu_prep[k])
                eu_cpy(t, k, eu_cp[k], len);
            eu_ep[k]++, eu_prep[k] = 0;
        }
        eu_lidx[k] = (uint16_t)idx;
        if (!eu_prep[k] && idx >= len / 2u) {            /* the next pass, made ahead */
            eu_epoch = eu_ep[k] + 1u;
            eu_gen(t, e, eu_nx[k], &ln);
            memcpy(eu_mkn[k], eu_lm[k], sizeof eu_mkn[k]);
            eu_epoch = eu_ep[k];
            if (ln == len)
                eu_prep[k] = 1, eu_cp[k] = 0;
            else
                eu_prep[k] = 2;                          /* (another length: left as it is) */
        }
        if (eu_prep[k] == 1u && idx > eu_cp[k]) {
            eu_cpy(t, k, eu_cp[k], idx);
            eu_cp[k] = (uint8_t)idx;
        }
    }
}
/* every pass (mu_poll): the BLADE tracks a WHEEL drives (eng_blade.c bl_wheel) */
static void eu_hands(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
    {
        bl_wheel[k] = (uint8_t)(esq_wheel[k] && eu[k].on && eu_guitar(&trk[k]));
        if (esq_wheel[k] && eu[k].on && !eu[k].drum && !eu[k].kmsg && eu_kind(&trk[k]) != eu[k].kind) {
            static const char *const M[EU_NKIND] = {"NEXT TOUCH: LINE", "NEXT TOUCH: PLAYER", "NEXT TOUCH: HANDS",
                                                    "NEXT TOUCH: CRANK", "NEXT TOUCH: CALL"};
            eu[k].kmsg = 1;                              /* (the pattern plays on until the wheel is touched) */
            if (k == song.sel % NTRK)
                ui_message(M[eu_kind(&trk[k]) % EU_NKIND]);
        }
#if ESPER_CARNYX
        cx_wheel[k] = (uint8_t)(esq_wheel[k] && eu[k].on && !eu[k].drum && eu[k].kind == EU_KCALL &&
                                trk[k].eng_req % NENGINES == 8u);   /* (eng_carnyx.c: the CALL wheel's breath) */
#endif
        gd_wheel[k] = (uint8_t)(esq_wheel[k] && eu[k].on && !eu[k].drum && eu[k].kind == EU_KGURDY &&
                                trk[k].eng_req % NENGINES == ENGI_GURDY);   /* (eng_gurdy.c: the CRANK wheel plays it) */
        gd_swon[k] = (uint8_t)(eu[k].hits[3] != 0u);
        if (eu_kpend[k]) {                               /* (a KEY from the keys: on the bar) */
            uint32_t bar = 0;
            if (seq_bar_phase(&bar, 0) < 0 || bar != eu_kbar[k]) {
                eu[k].root = (uint8_t)(eu_kpend[k] - 1u), eu[k].kfix = 1, eu_kpend[k] = 0;
                eu_write(&trk[k]);
            }
        }
        bl_key[k] = (uint8_t)(eu[k].root % 12u);         /* (its KEY, MUTATE's chords: BLADE plays them) */
        memcpy(bl_gsub[k], eu[k].gsub, sizeof bl_gsub[k]);
    }
}
/* MUTATE on a WHEEL (2026-11-25): PATTERN changes its settings, not its steps (it writes them anew, so they stay
 * the wheel's): a lane's HITS or TURN a step, a new riff, on a BLADE track a chord of PROG for one sharing two of its
 * tones and in the key (the relative or the mediant: I vi, IV ii, i III ..; never the first, the home chord), or back. AMOUNT: how
 * many at once (1 .. 3). ORBIT: from the wheel as it was when MUTATE came on, so it wanders round it and comes back;
 * DRIFT: from where it is */
static void eu_write(track_t *t);
static eu_t eu_anc[NTRK];
static uint8_t eu_anc_ok[NTRK];
static void eu_anchor(uint32_t k) { eu_anc[k % NTRK] = eu[k % NTRK], eu_anc_ok[k % NTRK] = 1; }
static int eu_wheel_on(uint32_t k) { return esq_wheel[k % NTRK] && eu[k % NTRK].on; }
static uint32_t eu_subst(uint32_t c, uint32_t kind)     /* a chord sharing two tones (0 the relative, 1 the mediant) */
{
    uint32_t r = c >> 3, q = c & 7u, maj = q == BQ_MAJ || q == BQ_DOM7 || q == BQ_MAJ7;
    if (!maj && q != BQ_MIN && q != BQ_MIN7)
        return c;                                        /* (sus, dim: none) */
    if (maj)
        return BC((r + (kind ? 4u : 9u)) % 12u, BQ_MIN);
    return BC((r + (kind ? 8u : 3u)) % 12u, BQ_MAJ);
}
/* STRUM's styles by feel (BL_PAT's order): 0 strummed, 1 chugged, 2 picked, 3 sparse; MUTATE moves among one's own */
static const uint8_t EU_SFAM[32] = {0, 0, 0, 0, 0, 1, 1, 1, 0, 3, 2, 2, 2, 3, 0, 1, 1, 1, 0, 0, 0, 1, 3, 2, 0, 0, 2, 2, 2, 2, 3, 3};
static int eu_style(track_t *t, uint32_t r)
{
    int32_t s = t->p[P_E6] - BL_NSPR, k, n = 0;
    if (s < 0 || s >= 32)
        return 0;                                        /* (a speed: no style to move) */
    for (k = 0; k < 32; k++)
        n += EU_SFAM[k] == EU_SFAM[s] && k != s;
    if (!n)
        return 0;
    n = (int32_t)(r % (uint32_t)n);
    for (k = 0; k < 32; k++)
        if (EU_SFAM[k] == EU_SFAM[s] && k != s && !n--)
            break;
    t->p[P_E6] = (int16_t)(BL_NSPR + k);
    return 1;
}
static void eu_mutate(uint32_t k)
{
    track_t *t = &trk[k % NTRK];
    eu_t *e = &eu[k % NTRK];
    const bl_prog_t *G = !e->drum && e->kind != EU_KLINE ? eu_gprog(t) : 0;
    uint32_t n = 1u + mu[k % NTRK].amt / 48u, i, l, r;
    if (!mu[k % NTRK].mode && eu_anc_ok[k % NTRK]) {     /* ORBIT: round the anchor */
        const eu_t *a = &eu_anc[k % NTRK];
        memcpy(e->hits, a->hits, sizeof e->hits), memcpy(e->rot, a->rot, sizeof e->rot);
        memcpy(e->gsub, a->gsub, sizeof e->gsub), memcpy(e->seed, a->seed, sizeof e->seed);
        if (eu_guitar(t) && mu_anc_ok[k % NTRK])         /* (and the style, as it was) */
            t->p[P_E6] = mu_anc[k % NTRK].p[P_E6];
    }
    for (i = 0; i < n; i++) {
        r = rng();
        l = (r >> 8) % (e->drum ? (uint32_t)NLANE : e->kind == EU_KLINE || e->kind == EU_KGURDY || e->kind == EU_KCALL ? EU_NLL : EU_NML);
        switch (r % 5u) {
        case 4:                                          /* BLADE: STRUM's style, a neighbour of the same feel */
            if (eu_guitar(t) && eu_style(t, r >> 7))
                break;
            if (!e->drum && e->kind == EU_KPLAY && e->hits[2]) {   /* PLAYER: ARP's ORDER, a neighbour */
                e->order = (uint8_t)((e->order + ((r >> 9) & 1u ? 1u : 8u)) % 9u);
                break;
            }
            /* fall through */
        case 0:                                          /* a lane's HITS a step (not to nothing, not past STEPS) */
            if (e->hits[l] && e->hits[l] <= e->steps[l])
                e->hits[l] = (uint8_t)clamp((int32_t)e->hits[l] + ((r >> 4) & 1u ? 1 : -1), 1, e->steps[l]);
            break;
        case 1:                                          /* .. its TURN */
            if (e->steps[l])
                e->rot[l] = (uint8_t)((e->rot[l] + ((r >> 4) & 1u ? 1u : e->steps[l] - 1u)) % e->steps[l]);
            break;
        case 2:                                          /* BLADE: a chord of PROG for its neighbour, or back */
            if (G && G->n > 1u) {
                uint32_t pl = 1u + (r >> 12) % (G->n - 1u), kd, c, sc = SCALE_MASK[eu_gminor(t, e) ? 2u : 1u], tn, ok, j;
                if (e->gsub[pl]) {
                    e->gsub[pl] = 0;                     /* (back to PROG's) */
                    break;
                }
                for (kd = 0; kd < 2u; kd++) {            /* (the relative or the mediant, whichever is in the key) */
                    c = eu_subst(G->c[pl], ((r >> 5) + kd) & 1u);
                    for (ok = c != G->c[pl], j = 0; j < 12u; j++)
                        if ((BL_QMASK[c & 7u] >> j) & 1u) {
                            tn = ((c >> 3) + j) % 12u;
                            ok &= (sc >> tn) & 1u;
                        }
                    if (ok) {
                        e->gsub[pl] = (uint8_t)(1u + c);
                        break;
                    }
                }
                break;
            }
            /* fall through */
        default:                                         /* a new riff / melody */
            e->seed[e->hp % EU_NSEED] = (uint16_t)(r >> 16);
            break;
        }
    }
    eu_write(t);
}
static void eu_gen(track_t *t, eu_t *e, step_t *o, uint32_t *len)   /* one pass (eu_epoch) of the track's wheel */
{
    if (e->drum)
        eu_drums(t, e, o, len);
    else if (e->kind == EU_KBLADE)
        eu_blade(t, e, o, len);                          /* (a BLADE track: the guitarist's hands) */
    else if (e->kind == EU_KPLAY)
        eu_player(t, e, o, len);                         /* (a POLY voice: a keyboard player) */
    else if (e->kind == EU_KGURDY)
        eu_gurdy(t, e, o, len);                          /* (a GURDY: the crank's hands) */
    else if (e->kind == EU_KCALL)
        eu_call(t, e, o, len);                           /* (a CARNYX: a horn player's calls) */
    else
        eu_line(t, e, o, len);                           /* (any other: a line) */
}
/* EUCLID writes track t: took first (the sequence as it is: its copy, for the way back), then all of it at once */
static void eu_write(track_t *t)
{
    eu_t *e = eu_of(t);
    uint32_t k = trk_index(t) % NTRK, len, i;
    static step_t o[NSTEP];
    int any = e->drum ? e->drv != 0u : (e->hits[0] | e->hits[1] | e->hits[2] | e->hits[3] | e->hits[4]) != 0u;
    if (e->on && steps_sig(t) != e->wsig)                /* edited by hand since: that is the sequence now */
        e->on = 0;
    if (!e->on && !any)
        return;
    if (fm1_ms - eu_ms > 2000u)
        undo.keep = 0;                                   /* (a new gesture: its own UNDO point) */
    eu_ms = fm1_ms;
    if (!e->on) {                                        /* the take */
        uint32_t has = 0, ln = 0;
        memcpy(eu_bk[k], t->step, sizeof t->step);
        e->len0 = t->p[P_SLEN];
        for (i = 0; i < (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); i++)
            has |= step_on(&t->step[i]), ln |= t->step[i].hit;
        e->own = (uint8_t)(has && steps_sig(t) != pat_sig[k]);   /* (an untouched factory pattern is not yours) */
        e->own_lanes = (uint8_t)(e->own ? ln : 0u);
        e->drum = (uint8_t)drum_track(t);
        if (!e->nh)
            e->nh = 1, e->hp = 0, e->seed[0] = (uint16_t)(fm1_ms * 2654435761u >> 16);
        e->on = 1;
        if (!e->drum)
            eu_key(t, e);
        if (e->drum && e->lane == 0u && e->dens)
            eu_density(e, e->steps[0], e->rot[0]);
    }
    load_begin(t, UNDO_PAT);
    if (!any) {                                          /* nothing left: the sequence back, as it was */
        fm1_irq_off();
        memcpy(t->step, eu_bk[k], sizeof t->step);
        t->p[P_SLEN] = (int16_t)clamp(e->len0, 1, NSTEP);
        fm1_irq_on();
        e->on = 0;
        eu_unquant(t);
        load_end(t);
        ui_message(e->own ? "YOUR SEQUENCE BACK" : "EUCLID OFF");
        return;
    }
    eu_epoch = song.playing ? eu_ep[k] : 0u;             /* (POLYMETER: the pass playing) */
    eu_prep[k] = 0;                                      /* (.. the next made anew, from these settings) */
    eu_gen(t, e, o, &len);
    eu_unquant(t);                                       /* (POLYMETER: on the grid; QUANTIZE as it was) */
    fm1_irq_off();
    memcpy(t->step, o, len * sizeof o[0]);
    memcpy(eu_mk[k], eu_lm[k], sizeof eu_mk[k]);
    t->p[P_SLEN] = (int16_t)len;
    fm1_irq_on();
    load_end(t);
    e->wsig = steps_sig(t);
    ui.force = 1;
}

/* ---- the ring */
static const char *const EU_LANE_N[NLANE + 1] = {"ALL", "KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
static const char *const EU_DLB[8] = {"DENSE", "STEPS", "TURN", "LANE", "PUNCH", "GHOST", "ROLL", "VARY"};
static const char *const EU_DLB1[1] = {"HITS"};
static const char *const EU_GLB[8] = {"HITS", "STEPS", "TURN", "LANE", "KEY", "PROG", "SPEED", "VARY"};   /* (BLADE) */
static const char *const EU_RRANGE[6] = {"DEEP", "LOW", "MID", "HIGH", "SKY", "WIDE"};
static const char *const EU_MLB[8] = {"HITS", "STEPS", "TURN", "LANE", "DRIFT", "RANGE", "GATE", "VARY"};   /* (LINE) */
static const char *const EU_MLANE_N[EU_NLL] = {"TUNE", "PITCH", "PUNCH", "LEAP", "SLIDE"};   /* (LINE) */
static const char *const EU_PLANE_N[EU_NML] = {"CHORD", "BASS", "ARP", "HOLD"};   /* (PLAYER) */
static const char *const EU_CLANE_N[EU_NLL] = {"TUNE", "PITCH", "BUZZ", "SWELL", "DRONE"};   /* (CRANK) */
static const char *const EU_CLB[8] = {"HITS", "STEPS", "TURN", "LANE", "DRIFT", "RANGE", "KEY", "VARY"};   /* (CRANK) */
static const char *const EU_GLANE_N[EU_NML] = {"STRUM", "BASS", "RIFF", "MUTE"};   /* (a BLADE track's) */
static const char *const EU_KLANE_N[EU_NLL] = {"BLAST", "CLIMB", "LONG", "RIP", "ROLL"};   /* (CALL) */
static const char *const *eu_lane_names(const track_t *t)
{
    uint32_t k = eu[trk_index(t) % NTRK].kind;
    return k == EU_KBLADE ? EU_GLANE_N : k == EU_KPLAY ? EU_PLANE_N : k == EU_KGURDY ? EU_CLANE_N :
           k == EU_KCALL ? EU_KLANE_N : EU_MLANE_N;
}
static int32_t eu_progv(const track_t *t, const eu_t *e) { return e->kind == EU_KBLADE ? t->p[BL_XPROG] : e->prog; }
static int32_t eu_speedv(const track_t *t, const eu_t *e) { return clamp(e->kind == EU_KBLADE ? t->p[BL_XLEN] : e->speed, 0, 10); }
static const char *eu_pfam(int32_t v)                    /* PROG's family (BLADE's knob label) */
{
    uint32_t f = 0;
    while (f + 1u < sizeof BL_PDESC / sizeof BL_PDESC[0] && v >= BL_FAM0[f + 1u])
        f++;
    return BL_PDESC[f].label;
}
static int eu_used(uint32_t f) { return f < 8u; }
static uint8_t *eu_modep(eu_t *e, int drum, uint32_t f)  /* the 0..100 a card holds (VARY, MODES), 0: none */
{
    if (drum)
        return f == 7u ? &e->vary : f >= 4u ? &e->mode[f - 4u] : 0;
    return f == 7u ? &e->vary : f == 4u && (e->kind == EU_KLINE || e->kind == EU_KGURDY) ? &e->mode[EU_MOTION] : 0;
}
static void eu_card(uint32_t f, const char **lb, char *s, int32_t *ratio)
{
    const track_t *t = TSEL;
    eu_t *e = eu_of(t);
    int drum = drum_track(t);
    uint32_t l = drum ? (e->lane ? e->lane - 1u : 0u) : e->lane % eu_nl(t);
    uint8_t *mp = eu_modep(e, drum, f & 7u);
    f &= 7u;
    *lb = drum ? (f == 0u && e->lane ? EU_DLB1[0] : EU_DLB[f]) : e->kind == EU_KLINE ? EU_MLB[f] :
          e->kind == EU_KGURDY ? EU_CLB[f] : EU_GLB[f];
    *ratio = -1;
    if (!drum && e->kind == EU_KGURDY && (f == 5u || f == 6u)) {   /* CRANK: RANGE, KEY (the drone's) */
        int32_t v;
        if (f == 5u) {
            v = clamp(e->rrange + 2, 0, 4);
            str_cpy(s, EU_RRANGE[v], 8);
            *ratio = v * 250;
        } else {
            v = clamp(t->p[P_E0], 0, 11);
            str_cpy(s, N_NOTE[v], 4);
            str_cpy(s + str_len(s), eu_minor(e) ? " MIN" : " MAJ", 5);
            *ratio = v * 1000 / 11;
        }
        return;
    }
    if (!drum && e->kind == EU_KLINE && (f == 5u || f == 6u)) {   /* LINE: RANGE, GATE (the track's) */
        int32_t v;
        if (f == 5u) {
            v = clamp(e->rrange + 2, 0, 4);
            str_cpy(s, EU_RRANGE[v], 8);
            *ratio = v * 250;
        } else {
            v = clamp(t->p[P_SGATE], 1, 127);
            fmt_int(s, v * 100 / 127);
            str_cpy(s + str_len(s), "%", 2);
            *ratio = v * 1000 / 127;
        }
        return;
    }
    if (!drum && e->kind != EU_KLINE && f >= 4u &&
        (f < 7u || (e->kind == EU_KCALL ? e->lane % EU_NLL == 1u : e->lane % EU_NML == 2u))) {   /* BLADE, PLAYER, CALL: KEY PROG
                                                          * SPEED (RIFF: RANGE, ARP: ORDER in VARY's place) */
        int32_t v;
        *lb = EU_GLB[f];
        if (f == 7u && e->kind == EU_KPLAY) {
            v = e->order % 9u;
            *lb = "ORDER";
            str_cpy(s, EU_ORDER_N[v], 8);
            *ratio = v * 125;
            return;
        }
        if (f == 7u) {
            v = clamp(e->rrange + 2, 0, 5);
            *lb = "RANGE";
            str_cpy(s, EU_RRANGE[v], 8);
            *ratio = v * 200;
            return;
        }
        if (f == 4u) {
            str_cpy(s, N_NOTE[e->root % 12u], 4);
            str_cpy(s + str_len(s), eu_gminor(t, e) ? " MIN" : " MAJ", 5);
            *ratio = (int32_t)(e->root % 12u * 1000u / 11u);
        } else if (f == 5u) {
            v = clamp(eu_progv(t, e), 0, (int32_t)BL_NPROG);
            if (!v)
                str_cpy(s, "OFF", 4);
            else {
                str_cpy(s, eu_pfam(v), 6);
                str_cpy(s + str_len(s), " ", 2);
                str_cpy(s + str_len(s), N_BLPROG[v], 4);
            }
            *ratio = v * 1000 / (int32_t)BL_NPROG;
        } else {
            v = eu_speedv(t, e);
            str_cpy(s, N_BLLEN[v], 8);
            *ratio = v * 100;
        }
        return;
    }
    if (mp) {
        fmt_int(s, *mp);
        str_cpy(s + str_len(s), "%", 2);
        *ratio = *mp * 10;
        return;
    }
    switch (f) {
    case 0:
        if (drum && !e->lane)
            fmt_int(s, e->dens), *ratio = e->dens * 125;
        else if (!drum && e->hits[l] > e->steps[l])
            str_cpy(s, l ? "ALL" : "DRONE", 6), *ratio = 1000;

        else
            fmt_int(s, e->hits[l]), *ratio = (int32_t)(e->hits[l] * 1000u / (e->steps[l] ? e->steps[l] : 16u));
        break;
    case 1: fmt_int(s, e->steps[l]); *ratio = (int32_t)(e->steps[l] * 1000u / NSTEP); break;
    case 2: fmt_int(s, e->rot[l]); *ratio = (int32_t)(e->rot[l] * 1000u / (e->steps[l] ? e->steps[l] : 16u)); break;
    default:
        if (drum)
            str_cpy(s, EU_LANE_N[e->lane % (NLANE + 1u)], 12), *ratio = (int32_t)(e->lane * 1000u / NLANE);
        else
            str_cpy(s, eu_lane_names(t)[e->lane % eu_nl(t)], 12), *ratio = (int32_t)(e->lane % eu_nl(t) * 1000u / (eu_nl(t) - 1u));
        break;
    }
}
static void eu_knob(uint32_t f, int32_t steps)
{
    track_t *t = TSEL;
    eu_t *e = eu_of(t);
    int drum = drum_track(t);
    uint32_t l, n;
    uint8_t *mp;
    if (!steps)
        return;
    if (!drum && eu_rekind(t, e) && e->on) {             /* (the voice turned since: the wheel's new kind, at a touch) */
        eu_write(t);
        ui_message(eu_kname(t));
        ui.force = 1;
        return;
    }
    l = drum ? (e->lane ? e->lane - 1u : 0u) : e->lane % eu_nl(t);
    mp = eu_modep(e, drum, f & 7u);
    f &= 7u;
    if (!drum && e->kind == EU_KGURDY && f == 6u) {     /* CRANK: KEY, the drone's (24: the major keys, the minor) */
        int32_t k = (eu_minor(e) ? 12 : 0) + clamp(t->p[P_E0], 0, 11);
        k = ((k + steps) % 24 + 24) % 24;
        t->p[P_E0] = (int16_t)(k % 12);
        e->root = (uint8_t)(k % 12), e->scale = (uint8_t)(k >= 12 ? 2u : 1u), e->kfix = 1;
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && (e->kind == EU_KLINE || e->kind == EU_KGURDY) && f == 5u) {   /* LINE, CRANK: RANGE */
        e->rrange = (int8_t)clamp(e->rrange + (steps > 0 ? 1 : -1), -2, 2);
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && e->kind == EU_KLINE && f == 6u) {      /* LINE: GATE, the track's (as it plays) */
        t->p[P_SGATE] = (int16_t)clamp(t->p[P_SGATE] + accel(EN_K1 + 2u, steps, 127), 1, 127);
        ui.force = 1;
        return;
    }
    if (!drum && e->kind == EU_KPLAY && f == 7u && e->lane % EU_NML == 2u) {   /* PLAYER ARP: ORDER */
        e->order = (uint8_t)clamp((int32_t)e->order + (steps > 0 ? 1 : -1), 0, 8);
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && e->kind == EU_KCALL && f == 7u && e->lane % EU_NLL == 1u) {   /* CALL CLIMB: RANGE */
        e->rrange = (int8_t)clamp(e->rrange + (steps > 0 ? 1 : -1), -2, 3);
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && e->kind == EU_KBLADE && f == 7u && e->lane % EU_NML == 2u) {   /* BLADE RIFF: RANGE */
        e->rrange = (int8_t)clamp(e->rrange + (steps > 0 ? 1 : -1), -2, 3);
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && (e->kind == EU_KPLAY || e->kind == EU_KCALL) && f >= 4u && f <= 6u) {   /* PLAYER, CALL: KEY, PROG,
                                                          * SPEED (the wheel's own) */
        if (f == 4u && eu_gprog(t)) {
            e->root = (uint8_t)(((int32_t)e->root + steps % 12 + 12) % 12);
            e->scale = (uint8_t)(eu_gminor(t, e) ? 2u : 1u), e->kfix = 1;
        } else if (f == 4u) {
            int32_t k = (eu_minor(e) ? 12 : 0) + (int32_t)(e->root % 12u);
            k = ((k + steps) % 24 + 24) % 24;
            e->root = (uint8_t)(k % 12), e->scale = (uint8_t)(k >= 12 ? 2u : 1u), e->kfix = 1;
        } else if (f == 5u) {
            e->prog = (uint8_t)clamp((int32_t)e->prog + steps, 0, (int32_t)BL_NPROG);
            memset(e->gsub, 0, sizeof e->gsub);
        } else
            e->speed = (uint8_t)clamp((int32_t)e->speed + (steps > 0 ? 1 : -1), 0, 10);
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (!drum && e->kind == EU_KBLADE && f >= 4u && f <= 6u) {  /* BLADE: KEY (24: the major keys, the minor), PROG, SHAPE */
        if (f == 4u && eu_gprog(t)) {                    /* (a PROG: the root; the mode is its) */
            e->root = (uint8_t)(((int32_t)e->root + steps % 12 + 12) % 12);
            e->scale = (uint8_t)(eu_gminor(t, e) ? 2u : 1u), e->kfix = 1;
        } else if (f == 4u) {
            int32_t k = (eu_minor(e) ? 12 : 0) + (int32_t)(e->root % 12u);
            k = ((k + steps) % 24 + 24) % 24;
            e->root = (uint8_t)(k % 12), e->scale = (uint8_t)(k >= 12 ? 2u : 1u), e->kfix = 1;
        } else if (f == 5u) {
            t->p[BL_XPROG] = (int16_t)clamp(t->p[BL_XPROG] + steps, 0, (int32_t)BL_NPROG);
            memset(e->gsub, 0, sizeof e->gsub);          /* (another PROG: its own chords) */
        }
        else {                                           /* SPEED: BLADE's, as it plays */
            t->p[BL_XLEN] = (int16_t)clamp(t->p[BL_XLEN] + (steps > 0 ? 1 : -1), 0, 10);
            ui.force = 1;
            return;
        }
        eu_write(t);
        ui.force = 1;
        return;
    }
    if (mp) {
        *mp = (uint8_t)clamp((int32_t)*mp + accel(EN_K1 + (f & 3u), steps, 100), 0, 100);
    } else if (!drum && f == 3u) {                       /* melodic LANE (its kind's), turning it writes nothing */
        e->lane = (uint8_t)clamp((int32_t)(e->lane % eu_nl(t)) + (steps > 0 ? 1 : -1), 0, (int32_t)eu_nl(t) - 1);
        ui.force = 1;
        return;
    } else if (drum && f == 3u) {                        /* LANE: turning it writes nothing */
        e->lane = (uint8_t)clamp((int32_t)e->lane + (steps > 0 ? 1 : -1), 0, NLANE);
        if (e->lane)
            dk_sel = (uint8_t)(e->lane - 1u);
        ui.force = 1;
        return;
    } else if (drum && !e->lane) {                       /* ALL: DENSITY, STEPS, ROTATE write the kit */
        n = e->steps[0];
        if (f == 0u)
            e->dens = (uint8_t)clamp((int32_t)e->dens + (steps > 0 ? 1 : -1), 0, 8);
        else if (f == 1u)
            n = (uint32_t)clamp((int32_t)n + steps, 2, NSTEP);
        else
            e->rot[EU_LBD] = (uint8_t)(((int32_t)e->rot[EU_LBD] + steps % (int32_t)n + (int32_t)n) % (int32_t)n);
        eu_density(e, n, e->rot[EU_LBD]);
    } else {                                             /* one lane, or the melody: HITS, STEPS, ROTATE */
        n = e->steps[l];
        if (f == 0u)                                     /* (melodic: one past STEPS, DRONE) */
            e->hits[l] = (uint8_t)clamp((int32_t)e->hits[l] + steps, 0, (int32_t)n + !drum);
        else if (f == 1u) {
            int drone = !drum && e->hits[l] > n;
            e->steps[l] = (uint8_t)clamp((int32_t)n + steps, 2, NSTEP);
            if (e->hits[l] > e->steps[l]) e->hits[l] = e->steps[l];
            if (drone)
                e->hits[l] = (uint8_t)(e->steps[l] + 1u);   /* (a DRONE stays one) */
            if (e->rot[l] >= e->steps[l]) e->rot[l] = 0;
        } else
            e->rot[l] = (uint8_t)(((int32_t)e->rot[l] + steps % (int32_t)n + (int32_t)n) % (int32_t)n);
        if (drum)
            e->drv = (uint8_t)(e->hits[l] ? e->drv | 1u << l : e->drv & ~(1u << l));
    }
    eu_write(t);
    ui.force = 1;
}
/* (POLYMETER, esper_ring.c) lane l's step now, of its STEPS: the clock's (the passes so far, the step playing); LINE's
 * PITCH the notes' */
static uint32_t eu_lpos(const track_t *t, uint32_t l, uint32_t ph)
{
    uint32_t k = trk_index(t) % NTRK, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), ep = song.playing ? eu_ep[k] : 0u;
    const eu_t *e = &eu[k];
    uint32_t nl = e->steps[l % NLANE] ? e->steps[l % NLANE] : 16u, i, c = 0;
    if (!e->drum && (e->kind == EU_KLINE || e->kind == EU_KGURDY || e->kind == EU_KCALL) && l == 1u) {
        uint32_t h = e->hits[0] > e->steps[0] ? 1u : e->hits[0];
        for (i = 0; i <= ph && i < len; i++)
            c += eu_mk[k][i] & 1u;
        return (ep * h + (c ? c - 1u : 0u)) % nl;
    }
    return (ep * len + ph) % nl;
}
static int eu_pnow(const track_t *t, uint32_t ph)        /* a PLAYER's chord playing (its place in PROG), -1 none */
{
    uint32_t k = trk_index(t) % NTRK, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    const bl_prog_t *G = eu_gprog(t);
    if (!G || (eu[k].kind != EU_KPLAY && eu[k].kind != EU_KCALL) || !eu[k].on || !esq_wheel[k])
        return -1;
    return (int)((((song.playing ? eu_ep[k] : 0u) * len + ph) / eu_pcl(&eu[k])) % G->n);
}
static void eu_variation(int dir)                        /* OCT+ a new variation, OCT- the one before */
{
    track_t *t = TSEL;
    eu_t *e = eu_of(t);
    char b[20];
    if (!e->on) {
        ui_message("TURN A KNOB: A PATTERN");
        return;
    }
    if (dir > 0) {
        if (e->nh < EU_NSEED)
            e->nh++;
        else {
            uint32_t i;                                 /* (the oldest forgotten; no memmove on the target) */
            for (i = 0; i + 1u < EU_NSEED; i++)
                e->seed[i] = e->seed[i + 1u];
        }
        e->hp = (uint8_t)(e->nh - 1u);
        e->seed[e->hp] = (uint16_t)(eu_h(fm1_ms, e->seed[e->hp ? e->hp - 1u : 0u], e->nh) >> 8);
    } else if (e->hp) {
        e->hp--;
        e->nh = (uint8_t)(e->hp + 1u);
    } else {
        ui_message("THE FIRST VARIATION");
        return;
    }
    if (!e->drum)
        eu_key(t, e);                                    /* (a NEW KEY anew with it) */
    eu_write(t);
    str_cpy(b, "VARIATION ", 12);
    fmt_int(b + str_len(b), e->hp + 1);
    ui_message(b);
}
static void eu_title(char *b)                            /* the ring's centre: the lane, or the key */
{
    const track_t *t = TSEL;
    eu_t *e = eu_of(t);
    if (drum_track(t)) {
        str_cpy(b, EU_LANE_N[e->lane % (NLANE + 1u)], 12);
        return;
    }
    if (!e->on) {
        str_cpy(b, "EUCLID", 8);
        return;
    }
    str_cpy(b, N_NOTE[e->root % 12u], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[e->scale % (sizeof SCALE_MASK / sizeof SCALE_MASK[0])], 6);
}
static void eu_sub(char *b)                              /* .. under it: where the notes come from */
{
    const track_t *t = TSEL;
    eu_t *e = eu_of(t);
    if (!e->on)
        str_cpy(b, "TURN A KNOB", 12);
    else if (e->drum && e->own)
        str_cpy(b, "YOUR SEQ", 12);
    else if (e->drum && e->lane) {                      /* (the lane's HITS / STEPS; ALL: the DENSITY) */
        fmt_int(b, e->hits[e->lane - 1u]);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), e->steps[e->lane - 1u]);
    } else if (e->drum) {
        str_cpy(b, "DENS ", 12);
        fmt_int(b + 5, e->dens);
    }
    else if (e->kfix)
        str_cpy(b, "YOUR KEY", 12);
    else if (e->key == EU_YOURS)
        str_cpy(b, "YOUR NOTES", 12);
    else if (e->key == EU_SCL)
        str_cpy(b, "SCL", 12);
    else if (e->key == EU_NEWKEY)
        str_cpy(b, "NEW KEY", 12);
    else
        str_cpy(b, "FROM T", 12), b[6] = (char)('1' + (e->key - EU_FROM)), b[7] = 0;
}

/* ---- the WHEELs kept with a project (2026-12-01). The project has no room left (project.c), so each project slot and
 * the autosave has a companion object in the SMK store (storage.c OBJ_XTRA0..): every track's QUILL / WHEEL
 * (ui.c esq_wheel), its wheel's settings (eu_t, each kind's bank too) and, for a wheel writing the track, the sequence
 * it took (eu_bk: the way back, YOUR NOTES). It is keyed to the project's stored bytes (project.c proj_key), so a
 * slot saved, renamed or sent by the editor without it never takes another project's wheels. The rest (the pass
 * playing, the next made ahead, a KEY waiting for the bar) starts anew, as after a stop.
 * EUW_VER: bump it when eu_t's fields change meaning at the same size (a new layout is refused by its size).
 * (2026-12-02) The kinds' banks (eu_t.bank, its last field: another kind's settings while a voice is turned) are
 * left out: five kinds' would not fit; a reload starts another kind anew */
#define EUW_MAGIC 0x57554545u                            /* "EEUW" */
#define EUW_VER 1u
typedef struct {
    uint32_t magic, key;
    uint16_t esz, ver;                                   /* sizeof(eu_t), EUW_VER */
    uint8_t ntrk, nstep, wheel[NTRK];                    /* NTRK, NSTEP; esq_wheel */
    uint8_t rsv[2];
} euw_hdr_t;
#define EUW_ESZ ((uint32_t)__builtin_offsetof(eu_t, bank))   /* (a track's wheel as kept: up to its banks) */
#define EUW_MAX (sizeof(euw_hdr_t) + NTRK * EUW_ESZ + sizeof eu_bk)
static uint32_t eu_blob(uint8_t *b, uint32_t key)       /* the wheels -> b (EUW_MAX at most); its length */
{
    euw_hdr_t h;
    uint32_t n, k;
    memset(&h, 0, sizeof h);
    h.magic = EUW_MAGIC, h.key = key, h.esz = (uint16_t)EUW_ESZ, h.ver = EUW_VER;
    h.ntrk = NTRK, h.nstep = NSTEP;
    for (k = 0; k < NTRK; k++)
        h.wheel[k] = (uint8_t)(esq_wheel[k] != 0u);
    memcpy(b, &h, sizeof h), n = sizeof h;
    for (k = 0; k < NTRK; k++)
        memcpy(b + n, &eu[k], EUW_ESZ), n += EUW_ESZ;
    for (k = 0; k < NTRK; k++)
        if (eu[k].on)
            memcpy(b + n, eu_bk[k], sizeof eu_bk[k]), n += sizeof eu_bk[k];
    return n;
}
static uint32_t eu_blob_key(const uint8_t *b, uint32_t n)   /* a stored blob's key (0: none) */
{
    euw_hdr_t h;
    if (n < sizeof h)
        return 0;
    memcpy(&h, b, sizeof h);
    return h.magic == EUW_MAGIC ? h.key : 0u;
}
static void eu_blob_rekey(uint8_t *b, uint32_t key)      /* (a project renamed: its wheels go with it) */
{
    memcpy(b + sizeof(uint32_t), &key, sizeof key);     /* (after the magic) */
}
/* after a project is put back (project.c): its wheels from b (n bytes; n < 0 none), when they are this project's
 * (key); otherwise every track on QUILL, its wheel anew. 1 = the wheels came back */
static int eu_unblob(const uint8_t *b, int n, uint32_t key)
{
    euw_hdr_t h;
    eu_t one;
    uint32_t k, need = sizeof h + NTRK * EUW_ESZ, ok = 0;
    if (n >= (int)sizeof h) {
        memcpy(&h, b, sizeof h);
        ok = h.magic == EUW_MAGIC && h.key == key && h.esz == EUW_ESZ && h.ver == EUW_VER && h.ntrk == NTRK &&
             h.nstep == NSTEP && (uint32_t)n >= need;
        for (k = 0; ok && k < NTRK; k++) {
            memset(&one, 0, sizeof one), memcpy(&one, b + sizeof h + k * EUW_ESZ, EUW_ESZ);
            need += one.on ? sizeof eu_bk[k] : 0u;
        }
        ok = ok && (uint32_t)n >= need;
    }
    fm1_irq_off();
    if (ok) {
        uint32_t o = sizeof h + NTRK * EUW_ESZ;
        memset(eu, 0, sizeof eu);                        /* (the banks: anew) */
        for (k = 0; k < NTRK; k++)
            memcpy(&eu[k], b + sizeof h + k * EUW_ESZ, EUW_ESZ);
        for (k = 0; k < NTRK; k++) {
            esq_wheel[k] = (uint8_t)(h.wheel[k] != 0u);
            eu[k].kmsg = 0;
            if (eu[k].on)
                memcpy(eu_bk[k], b + o, sizeof eu_bk[k]), o += sizeof eu_bk[k];
        }
    } else {
        memset(eu, 0, sizeof eu);                        /* (eu_of makes each anew when it is first used) */
        memset(esq_wheel, 0, sizeof esq_wheel);
    }
    for (k = 0; k < NTRK; k++) {                         /* (the rest: as after a stop) */
        eu_play[k] = 0, eu_ep[k] = 0, eu_prep[k] = 0, eu_kpend[k] = 0, eu_mpend[k] = 0, eu_anc_ok[k] = 0;
        bl_wheel[k] = gd_wheel[k] = 0;
#if ESPER_CARNYX
        cx_wheel[k] = 0;
#endif
    }
    fm1_irq_on();
    for (k = 0; ok && k < NTRK; k++)                     /* the marks of the pass the steps hold (the ring, the CRANK) */
        if (esq_wheel[k] && eu[k].on) {
            uint32_t len;
            eu_epoch = 0;
            eu_gen(&trk[k], &eu[k], eu_nx[k], &len);     /* (eu_nx: free, eu_prep is 0) */
            memcpy(eu_mk[k], eu_lm[k], sizeof eu_mk[k]);
        }
    return (int)ok;
}
/* what the wheels hold, hashed into the autosave's signature (project.c autosave_sig) */
static uint32_t eu_blob_sig(uint32_t h, uint32_t (*mix)(uint32_t, const void *, uint32_t))
{
    uint32_t k;
    h = mix(h, esq_wheel, sizeof esq_wheel);
    for (k = 0; k < NTRK; k++) {
        h = mix(h, &eu[k], sizeof eu[k]);
        if (eu[k].on)
            h = mix(h, eu_bk[k], sizeof eu_bk[k]);
    }
    return h;
}
