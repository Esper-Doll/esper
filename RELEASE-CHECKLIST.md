# ESPER 1.0: release checklist

Tick things off as they're done (`[x]`). The order is the order to do them in: the top sections protect other
people's devices and files, the bottom ones are presentation.

## 0. Decide what 1.0 is

- [ ] List what's in 1.0 and stop adding features. Everything else goes to a 1.1 list at the bottom of this file.
- [ ] Pick the version number: `ESPER_VERSION` in `firmware/src/core.h` is `"0.1"` now. Set `1.0` when releasing.

## 1. Safety: devices and saved files

- [ ] **A clean install.** Install both packages from a PC that has never had the tools: Python, mido and
      python-rtmidi, then `tools/fm1_install.py <package> --yes`. Write down each step that was needed.
- [ ] **Recovery, tested on purpose.** On each board: get into USB RESCUE (OCT- held at power-on), install from
      there, and go back to the stock firmware or GHOULBOX. Note the steps in the docs.
- [ ] **The "didn't come back" case.** One FM-1 install once didn't come back at the verify step. Write down what
      to do if that happens: power-cycle, then RESCUE, then install again.
- [ ] **Backups.** ESPER shares GHOULBOX's storage and can't make a backup itself. Tell people to back up with
      GHOULBOX's editor before installing.
- [ ] **Saved projects stay stable.** From 1.0 on, no more renumbering of TEXTs, presets, enums or saved slots
      without a migration. Add a bench test that loads a 1.0 project saved now (keep the file in `tests/`).
- [ ] **CPU on the hardware.** With MENU > SYSTEM > INFO open, play the heaviest cases on both boards: a 4-note
      BLADE chord with strum + FX, VOICE SING, and all four tracks playing. No glitches.
- [ ] **The SMK build on the SMK.** It hasn't had the recent updates (families, LYRIC). Flash it and play
      through every page.
- [ ] **An hour of playing on each board** without a freeze, a stuck note or lost settings (save, power off,
      power on, load).

## 2. Rough edges

- [ ] Polyrhythm: you said it "needs more work". Decide what's off, fix it or leave it out of 1.0.
- [ ] Levels: one volume-matching pass over every preset (the notes say LAMENT, TYRFING and STORMBRINGER CHUG
      are quiet).
- [ ] BLADE: about 4% of notes don't sound in 4-note chords (string sharing). Fix it, or accept and note it.
- [ ] Pages with empty knob slots: CHORDS uses 4 of 8, and 10 pages have fewer than 8 live knobs (the bench's
      "1 to do"). Fill them or decide they stay.
- [ ] LYRIC on the FM-1: the key lights should show the picked family and kind.
- [ ] YOURS (the user's own LYRIC words): fill it from the phone for 1.0, or hide the group until 1.1.
- [ ] Every page looked at on both screens. Some were only checked in bench screenshots.
- [x] Flaky tests: DRUM-X, and the dollhouse "every room visited" test (needs a fixed seed). A release build
      should pass every test, every time. *(The dollhouse walk was already seeded. The DRUM-X STACK cost check timed
      itself with the PC's clock; it now takes the best of three runs.)*
- [x] The SMK bench doesn't compile in the FM-1 worktree (`~/fm1wt`). Make one command that runs both benches
      from either branch. *(`tools/bench.sh`: the SMK bench, then the FM-1 bench where the branch has it.)*

## 3. Credit and licensing

- [x] **README.md is still GHOULBOX's**, with GHOULBOX's title, links, installer and videos. Rewrite it for ESPER and
      move ESPER.md's intro into it. Keep a clear "built on" section instead of GHOULBOX's own pitch. *(Done; GHOULBOX's
      README is kept as GHOULBOX.md.)*
- [x] **Credits.** Say plainly that ESPER is a fork of GHOULBOX, which is a fork of Felucca by Hügelton
      Instruments. Credit the SMK-37 port and JIANT's DRUM-X too. Keep the ABOUT screen's list in step with this.
      *(The ABOUT screen now names GHOULBOX's author too.)*
- [x] **GPL-3.0.** Keep `LICENSE` and the notices. Every release has its source tagged on GitHub.
- [x] **Fonts.** `LICENSES/` has the Pixelify Sans and Jacquard 12 licenses, but `LICENSING.md`'s table has no
      rows for them. Add them, and check every other ESPER asset (sprites, word lists, demos) is listed too.
- [x] **Hardware names.** Say "for the M-Vave FM-1 and SMK-37 Pro", with no maker logos and nothing that
      reads as official.
- [x] GHOULBOX's own links (ghoulbox.messy.quest, its installer and videos) appear only as credits, never as
      ESPER's.

## 4. Docs

- [ ] **Quickstart (one page):** what ESPER is, what you need, install, the buttons, how to get back to stock.
- [ ] **The guide:** a page-by-page knob list for both boards. ESPER.md and SMK37.md are the start. Include VOICE:
      STYLE, TEXT, the families and LYRIC with its 8 knobs and the pads / lowest 16 keys.
- [ ] **The phone companion:** link it (https://esper-doll.github.io/esper/web/esper/) and say what it does.
- [ ] **Known issues:** whatever is left from section 2.

## 5. Show it

- [ ] Demo audio: a handful of the best `blade-demo\` clips, normalised.
- [ ] Screenshots of the main pages (the bench writes them: `SHOTS=dir`, then `tests/esper_shots.py`).
- [ ] A short video of each board playing (optional, but it's what people watch).

## 6. Release day

- [ ] `tools/bench.sh` passes on both branches; both builds pass their image and RAM checks.
- [ ] Both packages built from the tagged commits, installed and played once more.
- [ ] Tag `esper-1.0` on both branches (fm1-smk37 and esper-fm1) and push the tags to `github`.
- [ ] A GitHub Release on Esper-Doll/esper:
  - both `.fwsc` packages, `fm1_install.py`, and SHA-256 checksums;
  - a changelog;
  - install steps and the backup warning at the top.
- [ ] The phone companion on Pages matches the release.
- [ ] The README points to the release.

## 1.1 and later

- Song sections (brainstormed 2026-12-02, nothing decided).
- YOURS words from the phone (if not in 1.0).
- More LYRIC: the line's syllables against the melody, refrains.
