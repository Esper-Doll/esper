/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro)
 * ESPER test bench: GPL-3.0-only */
/* The SMK-37 Pro's input layer for the host builds (tests/hostsim.c, web/emu/felucca_web.c with BOARD_SMK37=1):
 * firmware/hal/smk_input.h's API and state without its hardware (no registers, no ISR). The test or the page sets
 * the state through smk_host_* below; the firmware reads it exactly as it reads the scan's. The tables and the
 * pad-to-note logic are smk_input.h's, copied: keep them in step with it (smk_host_check() in tests/esper_test.c
 * compares the copies with the original's values). */
#pragma once
#include <stdint.h>
#include <string.h>

#define FM1_NCOL 16u
#define FM1_NBTN 18u
#define FM1_NKEY 37u
#define FM1_NENC 8u
#define SMK_NPAD 16u
#define SMK_NLED 19u
#define SMK_KEY_F3 5u
enum { FM1_BTN_OCT_DOWN = 4, FM1_BTN_OCT_UP = 5 };
enum { SMK_BTN_KNOB_BANK = 0, SMK_BTN_FADER_BANK = 1, SMK_BTN_LEFT = 2, SMK_BTN_RIGHT = 3 };
#define FM1_OCT_BOTH (1u << FM1_BTN_OCT_DOWN | 1u << FM1_BTN_OCT_UP)

static const uint8_t SMK_WHITE_NOTE[SMK_NPAD] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static volatile uint8_t smk_pad_grid;
#define SMK_PAD_OF_WHITE(w) (smk_pad_grid ? (w) : (w) < 8u ? (w) + 8u : (w) - 8u)
static const int8_t SMK_PIANO_NOTE[SMK_NPAD] = {7, 9, 11, 12, 14, 16, 18, 19, 8, 10, -1, 13, 15, 17, -1, 20};
static volatile uint8_t smk_pad_piano;
static uint8_t smk_pad_note[SMK_NPAD];
#define SMK_WHITE_OF_PAD(p) (smk_pad_grid ? (p) : (p) < 8u ? (p) + 8u : (p) - 8u)
#define SMK_TRIM_FLASH 0xC1000u

static volatile struct {
    uint32_t notes, knotes, pnotes, buttons, pressed, released, notes_pressed;
    uint64_t keys;
    uint8_t key_vel[FM1_NKEY];
    int16_t enc_steps[FM1_NENC];
    uint32_t enc_dfr[FM1_NENC];
    uint16_t pad_raw[SMK_NPAD], pad_base[SMK_NPAD];
    uint8_t pad_st[SMK_NPAD], pad_press[SMK_NPAD];
    uint8_t fader[4];
    uint16_t wheel[2], pedal, batt, fad_raw[4];
    uint32_t adc_ok, adc_miss, frames;
} fm1_in;

#define SMK_EXTQ 32u
static volatile uint16_t smk_extq[SMK_EXTQ];
static volatile uint8_t smk_extq_w, smk_extq_r;
static uint8_t fm1_led[SMK_NLED];

static void smk__extq(uint32_t k, uint32_t vel)
{
    uint8_t w = smk_extq_w;
    if ((uint8_t)(w + 1u) % SMK_EXTQ == smk_extq_r)
        return;
    smk_extq[w] = (uint16_t)(k << 8 | vel);
    smk_extq_w = (uint8_t)((w + 1u) % SMK_EXTQ);
}

static void fm1_input_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u; i++)
        fm1_in.wheel[i] = 550u;                     /* (rest: smk_wheels takes the centre from here) */
    fm1_in.batt = 620u;
}
static void fm1_input_tick(void) {}
static void fm1_input_scan(void) {}
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    return p;
}
static uint32_t fm1_input_note_edges(void)
{
    uint32_t p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    return p;
}
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = fm1_in.enc_steps[e % FM1_NENC];
    fm1_in.enc_steps[e % FM1_NENC] = 0;
    return s;
}
static int32_t smk_extkey_take(void)
{
    int32_t v = -1;
    if (smk_extq_r != smk_extq_w) {
        v = smk_extq[smk_extq_r];
        smk_extq_r = (uint8_t)((smk_extq_r + 1u) % SMK_EXTQ);
    }
    return v;
}
static void fm1_led_key(uint32_t id, int on)
{
    if (id < SMK_NLED)
        fm1_led[id] = (uint8_t)(on != 0);
}
static int smk_trim_load(const uint8_t *rec) { (void)rec; return 0; }

/* the FM-1's MASTER pot: knob K1 as a virtual pot, as smk_input.h fm1_adc_read */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
#define SMK_ENC_MASTER 0u
static int32_t smk_master = 724;
static void fm1_adc_init(void) {}
static int32_t fm1_adc_read(uint32_t ch)
{
    if (ch == FM1_ADC_BATT)
        return fm1_in.batt ? (int32_t)fm1_in.batt : -1;
    if (ch == FM1_ADC_MASTER) {
        smk_master += fm1_enc_take(SMK_ENC_MASTER) * 24;
        smk_master = smk_master < 0 ? 0 : smk_master > 1023 ? 1023 : smk_master;
        return smk_master;
    }
    return -1;
}

/* the pad LEDs (lcd.c's on the target): the colours the UI set, read back by the test / the page */
#define PADLED_N 16u
static uint32_t padled_rgb[PADLED_N];
static uint32_t padled_hold_until;
static void padled_set(uint32_t i, uint8_t r, uint8_t g, uint8_t b)
{
    if (i < PADLED_N)
        padled_rgb[i] = (uint32_t)r << 16 | (uint32_t)g << 8 | b;
}
static void padled_flush(void) {}

/* ------------------------------------------------- the bench's controls --- */
/* a button down / up by its SMK id (0..17, smk_input.h's list) */
static void smk_host_button(uint32_t id, int down)
{
    uint32_t bit = 1u << id, on = (fm1_in.buttons & bit) != 0u;
    if (id >= FM1_NBTN || on == (uint32_t)(down != 0))
        return;
    fm1_in.buttons ^= bit;
    if (down)
        fm1_in.pressed |= bit;
    else
        fm1_in.released |= bit;
}
/* knob e (0..7 = K1..K8): n detents, + clockwise */
static void smk_host_knob(uint32_t e, int32_t n)
{
    if (e < FM1_NENC) {
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + n);
        fm1_in.enc_dfr[e] = fm1_in.frames;
    }
}
static void smk_host_fader(uint32_t f, uint32_t v)   /* fader 0..3 at 0..127 */
{
    if (f < 4u)
        fm1_in.fader[f] = (uint8_t)(v > 127u ? 127u : v);
}
/* keybed key k (0 = C3 .. 36 = C6), vel 1..127 or 0 = release: as smk_input.h smk__key_event */
static void smk_host_key(uint32_t k, uint32_t vel)
{
    if (k >= FM1_NKEY)
        return;
    if (vel)
        fm1_in.key_vel[k] = (uint8_t)vel;
    if (k >= SMK_KEY_F3 && k < SMK_KEY_F3 + 27u) {
        uint32_t bit = 1u << (k - SMK_KEY_F3);
        if (vel) {
            fm1_in.knotes |= bit;
            fm1_in.notes_pressed |= bit;
        } else {
            fm1_in.knotes &= ~bit;
        }
        fm1_in.notes = fm1_in.knotes | fm1_in.pnotes;
    } else {
        smk__extq(k, vel);
    }
    if (vel)
        fm1_in.keys |= (uint64_t)1u << k;
    else
        fm1_in.keys &= ~((uint64_t)1u << k);
}
/* hardware pad p (0..7 top row, 8..15 bottom row) hit at vel, or released (0): as smk_input.h smk__padq */
static void smk_host_pad(uint32_t pad, uint32_t vel)
{
    int32_t n0;
    uint32_t n, bit;
    if (pad >= SMK_NPAD)
        return;
    n0 = smk_pad_piano ? SMK_PIANO_NOTE[pad] : (int32_t)SMK_WHITE_NOTE[SMK_WHITE_OF_PAD(pad)];
    if (vel) {
        if (n0 < 0)
            return;
        smk_pad_note[pad] = (uint8_t)(n0 + 1);
        fm1_in.pad_st[pad] = 0x80;
    } else {
        if (!smk_pad_note[pad])
            return;
        n0 = smk_pad_note[pad] - 1;
        smk_pad_note[pad] = 0;
        fm1_in.pad_st[pad] = 0;
    }
    n = (uint32_t)n0;
    bit = 1u << n;
    if (vel) {
        fm1_in.key_vel[SMK_KEY_F3 + n] = (uint8_t)vel;
        fm1_in.pnotes |= bit;
        fm1_in.notes_pressed |= bit;
    } else {
        fm1_in.pnotes &= ~bit;
    }
    fm1_in.notes = fm1_in.knotes | fm1_in.pnotes;
}
