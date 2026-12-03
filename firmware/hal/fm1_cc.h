/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM1_INLINE: register helpers that must inline into their caller, so the
 * SFR access sequence (and its timing, in ISRs and IRQ-off sections) is the
 * one written at the call site; -Os would otherwise out-line a helper with
 * several callers. RAM-resident code (.ram_text) may only use these, never
 * a called helper (build.py checks .ram_text for calls). */
#pragma once

#define FM1_INLINE static inline __attribute__((always_inline))

/* Target board: 0 = M-Vave FM-1 (default), 1 = M-Vave SMK-37 Pro (same AC791N, SPL and
 * update loader; different panel wiring). build.py sets it from BOARD=smk37. */
#ifndef BOARD_SMK37
#define BOARD_SMK37 0
#endif
/* SMK_MODEL: the model name the SMK build reports (its identity, its update loader's): the SMK-37 Pro,
 * SMK-37 Elite and MKE-P37 are the same keyboard under three names, and M-Vave's updater only takes a
 * unit's own factory package. build.py sets it from MODEL=elite / mke. */
/* ESPER: ESPER's controls, look and sounds (the SMK-37 Pro's, or the FM-1's with ESPER=1: build.py BOARD=esperfm1).
 * BOARD_SMK37 stays the SMK hardware alone (its panel, pads, faders, wheels, flash map); ESPER_BLADE the BLADE engine
 * (engine 1; the SMK only for now) */
#ifndef ESPER
#define ESPER BOARD_SMK37
#endif
#ifndef ESPER_BLADE
#define ESPER_BLADE BOARD_SMK37
#endif
/* ESPER_SAMPLES 0 (ESPER, the SMK's and the FM-1's, 2026-11-25): no SAMPLE sets in flash, so neither SAMPLE nor GRAIN
 * is offered (a sound that has one plays their sine fallback) */
#ifndef ESPER_SAMPLES
#define ESPER_SAMPLES (!ESPER)
#endif
#ifndef ESPER_CARNYX                     /* ESPER (2026-12-01): CARNYX in GRAIN's place, engine 8 (eng_carnyx.c) */
#define ESPER_CARNYX (ESPER && !ESPER_SAMPLES)
#endif
#if BOARD_SMK37 && !defined(SMK_MODEL)
#define SMK_MODEL "SMK-37 Pro"
#endif
