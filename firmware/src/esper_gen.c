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
 * SEQ > EUCLID (the drum track's): the struck lane (the last pad, eng_drumx.c dk_sel; K5 picks it too) as an euclidean
 *   rhythm, JIANT's euclid() (song_dice.c there) as written: HITS spread over the pattern's STEPS (P_SLEN), turned by
 *   ROT, ACCNT of its hits accented (spread the same way). Turning a lane's knob writes that lane's hits into the grid
 *   (0 HITS: the lane empty); the other lanes and the steps past STEPS stay. Not kept (the grid is: the rhythm stays).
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
static void mu_anchor(uint32_t k)                        /* the track as it is now: ORBIT's centre */
{
    const track_t *t = &trk[k % NTRK];
    memcpy(mu_anc[k].p, t->p, sizeof t->p);
    memcpy(mu_anc[k].step, t->step, sizeof t->step);
    mu_anc[k].eng = t->eng_req;
    mu_anc_ok[k] = 1;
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
        if (!(e == ENGI_FM6 && i == 7u) && !(e == ENGI_DRUM && i == 0u))   /* (FM6's SLOT, DRUM's KIT: they stay) */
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
static void mu_track(uint32_t k, uint32_t nb)
{
    track_t *t = &trk[k];
    uint32_t es = MU_BARS[mu[k].snd % 7u], ep = MU_BARS[mu[k].pat % 7u], amt = mu[k].amt;
    int orbit = !mu[k].mode && mu_anc_ok[k] && mu_anc[k].eng == t->eng_req;   /* (another engine since: its own now) */
    if (es && !(nb % es))
        mu_sound(t, orbit ? mu_anc[k].p : t->p, amt);
    if (ep && !(nb % ep))
        mu_pattern(t, orbit ? mu_anc[k].step : 0, amt);
}
static void mu_poll(void)
{
    uint32_t k, any = 0;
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
/* an euclidean rhythm: k hits spread over n steps, turned by rot (JIANT song_dice.c euclid, as written) */
static int euclid(uint32_t i, uint32_t k, uint32_t n, uint32_t rot)
{
    if (!n || !k) return 0;
    i = (i + rot) % n;
    return (i * k) % n < k;
}
static struct { uint8_t hits, rot, acc; } eu[NLANE];
static uint32_t eu_len(const track_t *t) { return (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); }
static void eu_write(track_t *t, uint32_t l)            /* lane l's rhythm into the grid, steps 0 .. STEPS - 1 */
{
    uint32_t i, n = eu_len(t), h = eu[l].hits, idx = 0, b = 1u << l;
    if (h > n)
        h = n;
    fm1_irq_off();
    for (i = 0; i < n; i++) {
        step_t *s = &t->step[i];
        int on = euclid(i, h, n, eu[l].rot);
        s->hit = (uint8_t)((s->hit & ~b) | (on ? b : 0u));
        s->acc = (uint8_t)((s->acc & ~b) | (on && euclid(idx, eu[l].acc, h, 0) ? b : 0u));
        idx += (uint32_t)on;
        if (s->hit && s->time != ST_NOTE) {
            s->time = ST_NOTE;
            if (!s->vel)
                s->vel = 100;
        } else if (!s->hit && !s->n && s->time == ST_NOTE) {
            s->time = ST_REST;
        }
    }
    fm1_irq_on();
}
static const char *const EU_LABEL[8] = {"HITS", "ROT", "ACCNT", "STEPS", "LANE", "", "", ""};
static int eu_used(uint32_t f) { return f < 5u; }
static void eu_card(uint32_t f, const char **lb, char *s, int32_t *ratio)
{
    const track_t *t = TSEL;
    uint32_t l = dk_sel % NLANE, n = eu_len(t);
    *lb = EU_LABEL[f & 7u];
    *ratio = -1;
    switch (f & 7u) {
    case 0: fmt_int(s, eu[l].hits); *ratio = (int32_t)(eu[l].hits * 1000u / n); break;
    case 1: fmt_int(s, eu[l].rot); *ratio = (int32_t)(eu[l].rot * 1000u / n); break;
    case 2: fmt_int(s, eu[l].acc); *ratio = eu[l].hits ? (int32_t)(eu[l].acc * 1000u / eu[l].hits) : 0; break;
    case 3: fmt_int(s, (int32_t)n); *ratio = (int32_t)(n * 1000u / NSTEP); break;
    case 4: str_cpy(s, DXP_LANE[l], 12); *ratio = (int32_t)(l * 1000u / (NLANE - 1u)); break;
    default: s[0] = 0; break;
    }
}
static void eu_knob(uint32_t f, int32_t steps)
{
    track_t *t = TSEL;
    uint32_t l = dk_sel % NLANE, n = eu_len(t), k;
    if (!steps || !drum_track(t))
        return;
    switch (f & 7u) {
    case 0: eu[l].hits = (uint8_t)clamp((int32_t)eu[l].hits + steps, 0, (int32_t)n); break;
    case 1: eu[l].rot = (uint8_t)((eu[l].rot + (uint32_t)(steps % (int32_t)n + (int32_t)n)) % n); break;
    case 2: eu[l].acc = (uint8_t)clamp((int32_t)eu[l].acc + steps, 0, (int32_t)eu[l].hits); break;
    case 3:                                              /* STEPS: the pattern's length, every euclid lane again */
        t->p[P_SLEN] = (int16_t)clamp((int32_t)n + steps, 1, NSTEP);
        n = eu_len(t);
        for (k = 0; k < NLANE; k++) {
            if (eu[k].hits > n) eu[k].hits = (uint8_t)n;
            if (eu[k].rot >= n) eu[k].rot = 0;
            if (eu[k].hits)
                eu_write(t, k);
        }
        ui.force = 1;
        return;
    case 4: dk_sel = (uint8_t)clamp((int32_t)dk_sel + (steps > 0 ? 1 : -1), 0, NLANE - 1); ui.force = 1; return;
    default: return;
    }
    if (eu[l].acc > eu[l].hits)
        eu[l].acc = eu[l].hits;
    eu_write(t, l);
    ui.force = 1;
}
