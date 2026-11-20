# GHOULBOX on the M-Vave SMK-37

**This branch builds ESPER** for the SMK-37 Pro (`BOARD=smk37`): see [ESPER.md](ESPER.md) for what it is, how to
build it on Windows (WSL2), test it in the emulator, and flash it. The controls below are ESPER's where marked.

GHOULBOX also builds for the M-Vave SMK-37, a 37-key controller with the same chip as the FM-1. The FM-1 build is
unchanged; everything for the SMK-37 is behind `BOARD_SMK37`. On the SMK-37 it is the same GHOULBOX: the same
sounds, screens, boot and manual.

Until this project's releases include SMK-37 packages, unofficial builds can be installed with the web installer: https://genkigenki.github.io/smk37/

## Supported models

- **SMK-37 Pro**: the default build (package identity `SMK-37 Pro_900`).
- **SMK-37 Elite**: `MODEL=elite` (identity `SMK-37 Elite_900`).
- **MKE-P37**: `MODEL=mke` (identity `MKE-P37_900`).
- **Starrykey 37 Play**: uses the SMK-37 Pro build.

All of them are the same hardware; each build carries its model's name, so M-Vave's updater still takes the
unit's factory package afterwards.

## Controls

The FM-1's manual and the guide still apply; the SMK-37's controls map onto the FM-1's like this. The screen keeps
the FM-1's names (HOME, SAVE, OCT-, OCT+, ...).

| SMK-37 | GHOULBOX |
| --- | --- |
| Keys F3..G5 (the middle 27) | the FM-1's 27 keys, with velocity |
| Keys C3..E3 and G#5..C6 (the outer 10) | more notes for the selected track, as keys (its chord, the drone latch, velocity); with HOME > KEYS SPLIT, C3..E3 play the split track, with LAYER both tracks |
| 16 pads | ESPER: the drum track (T4, DRUM-X) on every page but SEQ: a column a drum, KICK SNARE CLAP HAT CL HAT OP TOM RIM BELL from left to right; the top row the drum as mixed, the pad below it the same drum with B leaning in (its A/B halfway on to B). Each drum its colour, the lower pad dimmer, a held pad bright, a muted lane nearly dark. On SEQ > STEP: the 16 steps (a tap puts the cursor there, the keys write it; lit in the track's colour, the playhead white, past LEN dark), with the drums selected GHOULBOX's DRUM grid. Without a DRUM track, in NAME and in a layer: GHOULBOX's white keys. While recording, the pads record into the drum track |
| Keys | ESPER: the last melodic track selected, on every page (on SEQ the selected track's, whose steps they write); the wheels bend that track. With the drums selected, HOME's footer shows it (KEYS T3, a bar under its dot) |
| K1..K4 (top row) | ESPER: KNOB 1..4 of the page |
| K5..K8 (bottom row) | ESPER: KNOB 5..8: the page's partner (ENV DEST under ENV, LFO 2 under LFO, EDIT 2 under EDIT 1, ...); on HOME the track's LEVEL, PAN, REV, DLY; with a cranked GURDY, K8 on HOME is the crank. In the menu K5 moves the row and K6 the tab. MASTER is no knob (it is on fader bank E) |
| FX, SCALE, CHORD, NOTE REPEAT, PARA, GLOBE | FX, SCL, ENV, LFO, EDIT, GLO |
| PATCH / BT | HOME / SAVE. ESPER: a PATCH tap always goes HOME; MIXER and CLOCK + KEYS are GLOBE's pages now (SONG, MIXER, CLOCK) |
| ARP / SEQ | ARP / SEQ |
| SEQ PLAY / SEQ REC | PLAY / REC. ESPER: REC is one switch: on, every track is armed, so whatever you play records into the track that sounds it (the pads into the drum track, the keys into theirs, a knob's automation into its track); off, all of them |
| OCTAVE- / OCTAVE+ | OCT- / OCT+ |
| KNOB BANK | ESPER: the next track (4 wraps to 1); in the menu, closes it. PATCH held opens the menu |
| < / > | ESPER: on HOME the selected track's previous / next sound (on T4 its kits), in the full-screen preset selector; elsewhere the previous / next page of the section (the screen says which: "<> SOUND", "<> KIT", "<> 2/3"); in the menu, the previous / next row |
| FADER BANK | ESPER: E MAIN (at power-on: MASTER, DIST of every track, REV send of every track, the delay's MIX), then A LEVEL, B PAN, C REV send, D DLY send of tracks 1..4 (lit off bank E) |
| Faders 1..4 | ESPER: soft takeover: a fader sets its value only once it reaches (or crosses) it; until then the header says where it is ("MASTER 90  FADER 40 UP"). A value changed by a knob or a sound load lets go of its fader. E's DIST and REV scale the tracks' own values (not saved) |
| Pitch wheel | pitch bend of the selected track (its MIDI channel's bend range, 2 semitones unless set); also sent as MIDI |
| Mod wheel | the selected track's mod wheel (CC1, the MOD matrix's MODW source); also sent as MIDI. ESPER: on DRUM-X it sweeps A/B (STACK's balance) from the knob's value to the far end |
| OCTAVE- + OCTAVE+ held at power-on | HARDWARE CALIBRATION: teach the buttons and knobs again |
| OCTAVE- held at power-on | the USB RESCUE |
| OCTAVE- + OCTAVE+ held 5 s | UPDATE MODE |

NOTE NAMES names the outer keys' notes too. The SMK-37's TRS jack is a MIDI output and this build does not use it;
there is no TRS MIDI IN. MIDI works over USB.

## Build

See [BUILDING.md](BUILDING.md) for the toolchain.

```sh
BOARD=smk37 ./build.sh                 # build/esper-smk37.fwsc (SMK-37 Pro, Starrykey 37 Play)
BOARD=smk37 MODEL=elite ./build.sh     # build/esper-smk37-elite.fwsc
BOARD=smk37 MODEL=mke ./build.sh       # build/esper-smk37-mke.fwsc
./build.sh                             # the FM-1 build again before tests/run_tests.sh (the tests use its files)
```

## Install

Connect the keyboard by USB and run, with the package for your model:

```sh
python3 tools/fm1_install.py build/esper-smk37.fwsc
```

`fm1_install.py` needs `mido` and `python-rtmidi` (`pip3 install mido python-rtmidi`). It checks that the package
is for the connected keyboard.

## Going back to the stock firmware

Install M-Vave's firmware package for your model with M-Vave's updater, M-UPGRADE. It works directly, because
the installed package keeps the keyboard's model name. `tools/fm1_install.py` can also install the stock SMK-37 Pro
V016 package.

## Safety

- Back up first: have M-Vave's stock package for your model and M-UPGRADE ready before you install.
- Keep the USB cable connected until the install has finished and the keyboard has restarted.
- The first start clears the stock firmware's settings, and any other firmware's data, in the shared data area
  (Felucca's too: GHOULBOX keeps some settings in other places).
- The firmware never writes the keyboard's calibration, Bluetooth pairing or key areas; the flash map refuses
  them at compile time and again in the flash driver.
- Installing other firmware is at your own risk.
