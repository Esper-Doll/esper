# ESPER

**ESPER** is synth firmware for the **M-Vave SMK-37 Pro** and the **M-Vave FM-1**: four tracks of strange,
dark instruments around a ring of eight knobs and a {8/2} star, with a small doll at work in a gothic window.
It is a fork of [GHOULBOX](https://github.com/jasonpersinger/ghoulbox-fm1-dungeon-synth), which is a fork of
[Felucca](https://github.com/hugelton/Felucca) by Hügelton Instruments.

> **Status: before 1.0.** ESPER runs on both boards, but it is a hobby project tested on one of each.
> **Install at your own risk, and back up first** (below).

## What's in it

- **BLADE:** an electric guitar per track. Strummed, picked and muted strings, an amp and cabinet, chord
  progressions, tunings and a capo.
- **VOICE:** it speaks and sings in English. Seven delivery styles (SPEAK CHANT PLEAD HOWL GROWL MOAN WHISPER, and
  SING), ad-lib texts (TALE WIZARD LUST FILTH WIRES CUTUP), the goddess texts (prayers, invocations, litanies), and
  **LYRIC**: write your own lines on the device from a 770-word bank, with rhymes.
- **SOLMIZED** (a choir singing the notes' names), **CARNYX** (a physical-model lip-reed horn: alphorn, shofar,
  didgeridoo), **WHEEL's pipe organ** registrations, and GURDY, CHOIR, FM6 and the rest from GHOULBOX and Felucca.
- **DRUM-X** on track 4: JIANT's drum voice, two layers per hit, its own editor, MUTATE and EUCLID.
- **The WHEEL sequencer:** euclidean rings that write the steps for each kind of track (drums, a line, chords,
  guitar hands, hurdy-gurdy crank, horn calls). It sits beside QUILL, the step sequencer.
- **Breath controllers** (a Casio DH-100, an EWI) play CARNYX and the mod matrix.
- **A phone companion:** [esper-doll.github.io/esper/web/esper](https://esper-doll.github.io/esper/web/esper/)
  (Android Chrome over USB, Web MIDI) for backups and more.

The full tour: [ESPER.md](ESPER.md). Controls on the SMK-37 Pro: [SMK37.md](SMK37.md).

## The boards

| Board | Branch | Package |
| --- | --- | --- |
| M-Vave SMK-37 Pro (37 keys, 8 knobs, 16 pads, 4 faders) | `fm1-smk37` (default) | `esper-smk37.fwsc` |
| M-Vave FM-1 (27 keys) | `esper-fm1` | `esper-fm1.fwsc` |

On the FM-1, the pads' jobs go to the keys (for example on the LYRIC page, the lowest 16 keys pick the word
groups).

## Before you install

1. **Have the way back.** Keep M-Vave's stock package for your board and M-Vave's updater (M-UPGRADE), and check
   they work. ESPER keeps the board's model name, so the stock package installs over it afterwards.
2. **Back up.** ESPER uses GHOULBOX's storage and can't make a backup itself yet. If the board runs GHOULBOX, save
   a backup with GHOULBOX's editor first.
3. **Know the rescue.** Hold **OCT-** while switching on: USB RESCUE, with no sound and no menu, where the
   installer still works. Two failed starts in a row open it on their own.

## Install (Windows)

With [Python](https://www.python.org/) installed, in PowerShell:

```powershell
py -m pip install mido python-rtmidi
```

```powershell
py tools\fm1_install.py esper-fm1.fwsc --yes
```

Use `esper-smk37.fwsc` for the SMK-37 Pro. Run `py tools\fm1_install.py --info` first to check which board is
connected, since both show up as "Felucca". Keep the USB cable in until the board has restarted.

To go back to stock: `py tools\fm1_install.py <stock package>.fwsc`, or M-UPGRADE with the stock package.

## Build it

On Windows with WSL2: see [ESPER.md](ESPER.md#build-on-a-windows-pc-wsl2) and [BUILDING.md](BUILDING.md).
`BOARD=smk37 ./build.sh` builds the SMK-37 Pro package; on the `esper-fm1` branch, `BOARD=esperfm1 ./build.sh`
builds the FM-1's. The host benches (`tests/esper_test.c`, `tests/esper_fm1_test.c`) run the firmware's own code on
a computer, sound and screens included.

## Credits and licence

ESPER is GPL-3.0-only, like everything it is built on:

- **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita / Hügelton Instruments: the firmware,
  sequencer, engines and tools underneath everything. Please support the original
  ([GitHub Sponsors](https://github.com/sponsors/hugelton), [itch.io](https://hugelton.itch.io/felucca)).
- **[GHOULBOX](https://github.com/jasonpersinger/ghoulbox-fm1-dungeon-synth)** by Jason Persinger: the dungeon-synth
  fork ESPER grew from: its sounds, screens, storage and rescue. GHOULBOX's own README is kept here as
  [GHOULBOX.md](GHOULBOX.md).
- **The SMK-37 port** by M. Geisler ([genkigenki](https://github.com/genkigenki/Felucca)), which ESPER's SMK-37
  Pro build starts from.
- **DRUM-X** by Juan Ignacio Antonucci ([JIANT](https://github.com/juanjiant-bit/JIANT)): the drum voice, its
  factory kits, MUTATE and EUCLID; its engine wrapper from [SKIFF](https://github.com/illuminus5/skiff) by
  illuminus5.

Every third-party component (fonts, samples, ported DSP) and its licence is listed in [LICENSING.md](LICENSING.md);
on the device, HOME held > ABOUT shows the credits.

M-Vave, FM-1 and SMK-37 are trademarks of their owners. ESPER is not affiliated with or endorsed by M-Vave,
Hügelton Instruments or the GHOULBOX project.
