/* SPDX-License-Identifier: GPL-3.0-only
 * ESPER: GPL-3.0-only */
/* ESPER LYRIC (2026-12-04): your own lines for VOICE, written on the keyboard from its word bank (esper_lex.h LX_GRP:
 * the shelved rework's families, the goddess's words, the cosmic ones; tools/gen_speak.py). EDIT > LYRIC, a VOICE
 * track's: the pads pick a group, the top row its kind (PEOPLE THINGS PLACES BODY DID DO DESCRIBE SMALL), the bottom
 * row its family (TALE WIZARD LUST FILTH WIRES GODDESS COSMIC YOURS); the knobs:
 *   K1 LINE  the line (of LY_NL)        K5 RHYME  the group narrowed to the words rhyming the line above's last
 *   K2 WORD  the word in it             K6 GRAB   (turned on) the line an ad-lib TEXT just said, into this one
 *   K3 PICK  the group's words there,   K7 EDIT   on: a gap put in at the word, back: the word taken out
 *            "--" none; each said once  K8 COPY   on: the line above copied here, back: this line cleared
 *   K4 END   what ends the word: none , . !
 * TEXT LYRIC (eng_speak.c ly_line) says or sings the lines in turn, in the STYLE set. Kept with the project (project.c:
 * its companion, after the WHEELs). YOURS: your own words, later (the phone) */

static uint8_t ly_ln, ly_pos, ly_fam = 1, ly_kind, ly_rhy;   /* the line, the word, the group (WIZARD PEOPLE), RHYME */
static uint16_t ly_cand[400];                    /* the group's words now (RHYME: those rhyming); [0] none */
static uint32_t ly_ncand;
static uint32_t ly_prev_end;                     /* fm1_ms the word previewed ends (0: none) */
static uint8_t ly_prev_t, ly_rhy_none;           /* (RHYME: 0 the group's rhymes, 1 its vowel's, 2 none rhyme) */

static int lyr_page(void)
{
    return !ui.home && !ui.menu && !page_over && (cur_page()->graph == GR_LYR || cur_page()->graph == GR_LYR2);
}
static uint32_t ly_word(uint32_t l, uint32_t i)  /* the word at line l, place i (LX_NW: none) */
{
    uint32_t tk = ly_w[l % LY_NL][i % LY_NW], w = (tk & 0xFFFu) - 1u;
    return tk && w < LX_NW ? w : LX_NW;
}
static uint32_t ly_len(uint32_t l)               /* past the line's last word */
{
    uint32_t n = LY_NW;
    while (n && !ly_w[l % LY_NL][n - 1u])
        n--;
    return n;
}
static uint32_t ly_target(void)                  /* RHYME: the line above's last word (LX_NW: none) */
{
    uint32_t l, n;
    for (l = ly_ln; l-- > 0;)
        if ((n = ly_len(l)) > 0)
            return ly_word(l, n - 1u);
    return LX_NW;
}
static void ly_build(void)                        /* ly_cand: the group's words (RHYME on: the rhymes, else the vowel's) */
{
    uint32_t g = (ly_kind == LG_NKIND - 1u ? 0u : ly_fam) * LG_NKIND + ly_kind, a = LX_GRPOFS[g], b = LX_GRPOFS[g + 1u];
    uint32_t i, t = ly_rhy ? ly_target() : LX_NW, pass;
    ly_ncand = 1, ly_cand[0] = 0xFFFFu, ly_rhy_none = 0;
    for (pass = 0; pass < 3u && ly_ncand == 1u; pass++)
        for (i = a; i < b && ly_ncand < NELEM(ly_cand); i++) {
            uint32_t w = LX_GRP[i];
            if (pass < 2u && t < LX_NW && (w == t || (pass ? LX_RHV[w] != LX_RHV[t] : LX_RHY[w] != LX_RHY[t])))
                continue;                            /* (a rhyme; none: its vowel; none: every word) */
            ly_cand[ly_ncand++] = (uint16_t)w;
        }
    ly_rhy_none = (uint8_t)(t < LX_NW && ly_ncand > 1u ? pass - 1u : 0u);   /* 0 rhymes, 1 its vowel's, 2 none */
}
static uint32_t ly_at(void)                       /* where the word at the cursor is in ly_cand (0: none / not there) */
{
    uint32_t w = ly_word(ly_ln, ly_pos), i;
    for (i = 1; w < LX_NW && i < ly_ncand; i++)
        if (ly_cand[i] == w)
            return i;
    return 0;
}
static void ly_changed(void) { ly_gen++; ui.force = 1; }
static void ly_preview(uint32_t w)                /* PICK: the word said once on the selected VOICE track (stopped) */
{
    track_t *t = TSEL;
    uint32_t j, syl = 0;
    if (w >= LX_NW || song.playing || t->eng_req % NENGINES != 13u)
        return;
    for (j = LX_OFS[w]; j < LX_OFS[w + 1u]; j++)
        syl += (LX_PH[j] >> 6) != 0u;
    fm1_irq_off();
    if (ly_prev_end)
        trk_note_off(&trk[ly_prev_t % NTRK], 60);
    ly_prev = (uint16_t)w, ly_gen++;
    trk_note_on(t, 60, 96);
    fm1_irq_on();
    ly_prev_t = (uint8_t)(song.sel % NTRK);
    ly_prev_end = (fm1_ms + 260u + syl * 230u) | 1u;
}
static void ly_service(void)                      /* every pass: the preview's end */
{
    if (ly_prev_end && (int32_t)(fm1_ms - ly_prev_end) >= 0) {
        fm1_irq_off();
        trk_note_off(&trk[ly_prev_t % NTRK], 60);
        ly_prev = 0xFFFFu, ly_gen++;
        fm1_irq_on();
        ly_prev_end = 0;
    }
}
static void ly_grab(void)                         /* GRAB: the ad-lib line just said, its pauses the words' ENDs */
{
    uint32_t i, n = 0;
    if (!ly_nlast) {
        ui_message("NOTHING SAID YET");
        return;
    }
    memset(ly_w[ly_ln], 0, sizeof ly_w[ly_ln]);
    for (i = 0; i < ly_nlast; i++) {
        uint32_t w = ly_last[i];
        if (w >= 0xF000u) {
            if (n && (w & 7u) <= 3u && (w & 7u))
                ly_w[ly_ln][n - 1u] = (uint16_t)((ly_w[ly_ln][n - 1u] & 0xFFFu) | (w & 7u) << 12);
        } else if (n < LY_NW && w < LX_NW)
            ly_w[ly_ln][n++] = (uint16_t)(w + 1u);
    }
    ly_pos = 0;
    ui_message("GRABBED");
}
static void ly_knob(uint32_t k, int32_t steps)
{
    uint16_t *ln = ly_w[ly_ln];
    int32_t d = steps > 0 ? 1 : -1;
    switch (k & 7u) {
    case 0:                                          /* LINE */
        ly_ln = (uint8_t)clamp((int32_t)ly_ln + d, 0, LY_NL - 1);
        ly_pos = (uint8_t)(ly_pos > ly_len(ly_ln) ? ly_len(ly_ln) : ly_pos);
        if (ly_pos >= LY_NW)
            ly_pos = LY_NW - 1u;
        ly_build();
        break;
    case 1: {                                        /* WORD: up to one past the last */
        int32_t top = (int32_t)ly_len(ly_ln);
        ly_pos = (uint8_t)clamp((int32_t)ly_pos + d, 0, top < (int32_t)LY_NW - 1 ? top : (int32_t)LY_NW - 1);
        break;
    }
    case 2: {                                        /* PICK */
        int32_t i = (int32_t)ly_at() + accel(EN_K1 + 2u, steps, (int32_t)ly_ncand);
        uint32_t e = ln[ly_pos] >> 12;
        i = clamp(i, 0, (int32_t)ly_ncand - 1);
        ln[ly_pos] = i ? (uint16_t)((ly_cand[i] + 1u) | e << 12) : 0u;
        ly_changed();
        if (i)
            ly_preview(ly_cand[i]);
        return;
    }
    case 3:                                          /* END */
        if (ln[ly_pos])
            ln[ly_pos] = (uint16_t)((ln[ly_pos] & 0xFFFu) | (uint32_t)clamp((int32_t)(ln[ly_pos] >> 12) + d, 0, 3) << 12);
        break;
    case 4:                                          /* RHYME */
        ly_rhy = d > 0;
        ly_build();
        break;
    case 5:                                          /* GRAB */
        if (d > 0)
            ly_grab();
        break;
    case 6:                                          /* EDIT: a gap in, or the word out */
        if (d > 0) {
            uint32_t i;
            for (i = LY_NW - 1u; i > ly_pos; i--)
                ln[i] = ln[i - 1u];
            ln[ly_pos] = 0;
        } else {
            uint32_t i;
            for (i = ly_pos; i + 1u < LY_NW; i++)
                ln[i] = ln[i + 1u];
            ln[LY_NW - 1u] = 0;
        }
        break;
    default:                                         /* COPY: the line above here, or this one cleared */
        if (d > 0 && ly_ln)
            memcpy(ln, ly_w[ly_ln - 1u], sizeof ly_w[0]);
        else if (d < 0)
            memset(ln, 0, sizeof ly_w[0]), ly_pos = 0;
        break;
    }
    ly_changed();
}
static const char *const LY_LABEL[8] = {"LINE", "WORD", "PICK", "END", "RHYME", "GRAB", "EDIT", "COPY"};
static const char *const LY_END[4] = {"--", ",", ".", "!"};
static void ly_card(uint32_t c, const char **lb, char *s, int32_t *ratio)
{
    uint32_t w = ly_word(ly_ln, ly_pos);
    *lb = LY_LABEL[c & 7u];
    *ratio = -1;
    switch (c & 7u) {
    case 0: fmt_int(s, ly_ln + 1); *ratio = (int32_t)ly_ln * 1000 / (LY_NL - 1u); break;
    case 1: fmt_int(s, ly_pos + 1); *ratio = (int32_t)ly_pos * 1000 / (LY_NW - 1u); break;
    case 2: str_cpy(s, w < LX_NW ? LX_NAME[w] : "--", 12); *ratio = ly_ncand > 1u ? (int32_t)(ly_at() * 1000u / (ly_ncand - 1u)) : 0; break;
    case 3: str_cpy(s, LY_END[ly_w[ly_ln][ly_pos] >> 12 & 3u], 12); break;
    case 4: str_cpy(s, !ly_rhy ? "OFF" : ly_target() >= LX_NW ? "--" : ly_rhy_none == 2u ? "NONE" : ly_rhy_none ? "NEAR" : "ON", 12); *ratio = ly_rhy ? 1000 : 0; break;
    case 5: str_cpy(s, ly_nlast ? "TURN" : "--", 12); break;
    case 6: str_cpy(s, "+/-", 12); break;
    default: str_cpy(s, ly_ln ? "UP/CLR" : "CLR", 12); break;
    }
}
static void ly_pad(uint32_t lo, uint32_t l)      /* SMK: the top row the kind, the bottom row the family; FM-1: the
                                                  * lowest 8 keys the family, the next 8 the kind */
{
    char b[24];
    if (lo)
        ly_fam = (uint8_t)(l % LG_NFAM);
    else
        ly_kind = (uint8_t)(l % LG_NKIND);
    ly_build();
    str_cpy(b, ly_kind == LG_NKIND - 1u ? "" : LG_FAMN[ly_fam], sizeof b);
    if (b[0])
        str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), LG_KINDN[ly_kind], sizeof b - str_len(b));
    ui_message(ly_ncand > 1u ? b : ly_fam == LG_NFAM - 1u ? "YOURS: FROM THE PHONE" : "NO WORDS HERE");
    ui.force = 1;
}
/* the project's lyric (project.c, its companion after the WHEELs): the lines, then LY_MAGIC; taken back when the
 * companion is this project's (ok), else none */
#define LY_MAGIC 0x3152594Cu                     /* "LYR1" */
#define LY_BLOB (sizeof ly_w + 4u)
static uint32_t ly_blob(uint8_t *b)
{
    uint32_t m = LY_MAGIC;
    memcpy(b, ly_w, sizeof ly_w);
    memcpy(b + sizeof ly_w, &m, 4);
    return LY_BLOB;
}
static void ly_unblob(const uint8_t *b, int n, int ok)
{
    uint32_t m = 0, l, i;
    if (ok && n >= (int)LY_BLOB)
        memcpy(&m, b + n - 4, 4);
    if (m == LY_MAGIC)
        memcpy(ly_w, b + n - (int)LY_BLOB, sizeof ly_w);
    else
        memset(ly_w, 0, sizeof ly_w);
    for (l = 0; l < LY_NL; l++)                      /* (a word past the lexicon: none) */
        for (i = 0; i < LY_NW; i++)
            if (ly_w[l][i] && (ly_w[l][i] & 0xFFFu) - 1u >= LX_NW)
                ly_w[l][i] = 0;
    ly_ln = ly_pos = 0;
    ly_build();
    ly_gen++;
}
static uint32_t ly_sig(uint32_t h, uint32_t (*mix)(uint32_t, const void *, uint32_t)) { return mix(h, ly_w, sizeof ly_w); }
