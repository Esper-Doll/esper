# ESPER on the M-Vave SMK-37 Pro

ESPER is GHOULBOX's controls and screen reworked for the SMK-37 Pro: 8 knobs a page on a ring, DRUM-X on T4 and
the pads, fader bank E, soft takeover, a red and black pixel look. It builds from this tree with `BOARD=smk37`
(the FM-1 build is unchanged, byte for byte). Controls: [SMK37.md](SMK37.md). GPL-3.0, on GHOULBOX, Felucca, the
SMK-37 port and JIANT's DRUM-X (their notices and credits stand; the ABOUT screen lists them).

Status: built with the JieLi toolchain and running on an SMK-37 Pro; "What's in it" works on the keyboard. "Added
since" is built and passes the host bench (`tests/esper_test.c`), but not all of it has been on a keyboard yet
(the newest: the pipes, CARNYX, CALL, the wheels kept, the link). The browser emulator runs the same firmware.

## What's in it

- **The ring.** HOME's 8 knobs K1..K8 clockwise from 12 o'clock on a 75 px circle, joined by a {8/2} star (two
  squares) that flashes with the scene. In its octagon a **gothic window**: the **rose** in the arch shows Home and the
  track (or the page), and lights in the track's colour with the knob's name and value while one turns; under the
  transom the selected track's **engine scene**: a stick-figure girl at her labour, in the track's colour, moving with
  the notes: DRUM-X (eight pieces under a gallows), FM6 (the algorithm as gears, cranked), GURDY (the drone wheel),
  WHEEL (the organ's bellows lever), VOICE (bowing to the mouth altar, the mouth shaping VOWL), NOISE (the haunted TV,
  FREQ smearing the static); any other engine an altar. The tracks' scopes bright behind; the envelope on its own
  page. KNOB BANK steps through the four tracks; < / > on HOME open the full-screen preset selector.
- **T4 the drum track, DRUM-X.** JIANT's DRUM-X voice in DRUM's place (same lanes, grid, mutes, GM map, choke):
  KIT TUNE TONE DECY NOIS A/B FOLD FM, the 9 factory kits plus FOUNDRY, RUST BELT and PISTON. DRUM lives on T4 only.
  Every lane of every kit is level-matched (within 2 dB).
- **STACK** (after the volca drum's two layers): every hit strikes both of a drum's patches, A and B, as two voices
  summed. A/B is their balance (0 A alone, 64 both, 127 B alone); the mod wheel sweeps it.
- **The drum editor** (EDIT, 8 knobs a page, the drum you last struck):
  - **DRUM LAYER**: one layer, PITCH PMOD DECAY NOISE / COLOR WAVE (SINE FM METAL BELL **SAW**) FILT PM. On this page a
    **top pad picks that drum's A, a bottom pad its B** (lit brighter); they still play.
  - **DRUM PART**: the drum's SNAP DRIVE (OFF, 1..7) BIT (OFF, 1..7) LAYER / FDBK PAN REV DLY.
  - **DRUM MIX**: the 8 drums' A/B, one knob each. HOME's A/B tilts them all (64: as mixed).
  The kit (both layers, each drum's A/B and BIT) is saved with the project; PAN / REV / DLY too.
- **The pads.** A column per drum: the top row the drum as mixed, the pad below it with layer B leaning in (dimmer). On SEQ > STEP,
  the 16 steps.
- **SEQ > MUTATE** (pattern and sound, ORBIT / DRIFT, every 1..32 bars) and **SEQ > EUCLID** on T4 (HITS ROT ACCNT
  STEPS on the struck lane), both from JIANT; MUTATE is saved with the project.
- **REVERB TYPEs 3 and 4: TUBE and STRING**, the volca drum's waveguide resonator (TUNE, SIZE as ring time, DAMP as
  body). TUNE is saved with the project.
- **FOLD, on every track** (FX > FOLD, after DIST): FOLD (to 150 %), BIAS (lopsided, even folds), MIX. Off in every
  project from before.
- **Each drum's own PAN, REV and DLY** (DRUM-X, the volca's part send): a fresh kit starts with JIANT's factory sends.
- **MENU > COLOR:** 8 themes (ESPER ACID COBALT AMBER RUST TOXIC ICE MONO).
- **Faders:** bank E at power-on, soft takeover (a fader takes over once it reaches its value; the header says
  where it is).
- **Fonts:** Jacquard 12 for names, Pixelify Sans for values (both SIL OFL 1.1).
- **No scenes:** power-on is Felucca's four parts (T1 BLADE's GRAM, T3 TRIO's SYNC LEAD).
- **Fewer engines:** LOFI is not offered (TRIO is the chip voice; an old LOFI sound still plays); SLICE and the FLUTE
  and SAX samples (aliases of RECORDER now) are not built: ~140 KB of flash for the scenes and what comes next.

## Added since (2026-11-21 .. 12-03)

ESPER's own engines take the slots the SMK build never offered; a sound a project or a user preset holds in such a
slot plays the new engine.

- **BLADE** (engine 1, DIGITAL's place): an electric guitar, one per part (6 STR, 5 STR, PWR 3): its strings
  strummed, picked, muted; its HAND page (TUNE CAPO NECK BODY, CHIME PINCH SYMPA FEEL), CHORDS (KEY PROG SPEED), an
  amp and cabinet. Sword-named presets (GRAM at power-on).
- **SOLMIZED** (engine 3, LOFI's place): a choir singing the notes' names in the historical solmizations.
- **VOICE** (engine 13, SLICE's place): it speaks: stories, prayers, invocations and litanies in English, on the
  notes held, in seven styles (SPEAK CHANT PLEAD HOWL GROWL MOAN WHISPER). CHOIR (engine 5) sings vowels.
- **CARNYX** (engine 8, GRAIN's place: no samples here): a lip-reed horn, a physical model: TUBE (KEYS, or a fixed
  tube whose natural harmonics the keys pick: an alphorn), LIPS BLOW MOUTH | BELL AIR GROWL RASP. Presets CARNYX
  SHOFAR ALPHORN DIDGERIDOO GROWL BASS LUR TWIN HORNS GJALLARHORN. Two voices a part.
- **Breath controllers** (a Casio DH-100, an EWI): channel or poly aftertouch and CC2 are a breath. A CARNYX note
  begun within 3 s of one follows it live (soft breath: soft, not silent); the keys alone play by velocity as ever.
  The breath is also the mod matrix's AT for every engine. The SMK has MIDI in over USB only (its TRS jack is an
  output, unused); on the FM-1 its 3.5 mm MIDI IN takes a wind controller with a TRS-to-DIN adapter (Type A or B).
- **WHEEL's pipes:** REG past its 16 drawbar settings picks 8 pipe registrations (HYMN GREAT WOODS REEDS HUMAN DEEP
  BLAZE TUTTI): the ranks tuned a little apart, speaking in turn, with PERC CLICK ROTR as WIND (the pitch sags as
  more pipes are drawn) CHIFF (a breath as a pipe speaks) TREM (a tremulant). Presets BASILICA REQUIEM VOX HUMANA
  TOCCATA WOOD FLUTE BOMBARDE.
- **The sequencer: QUILL or WHEEL** on each track (SEQ tapped on the sequencer page flips it). QUILL is the step
  sequencer; the WHEEL writes the steps from euclidean rings, polymetric (each ring its own length), by the track's
  kind: drums (EUCLID), **LINE** (a mono voice: TUNE PITCH PUNCH LEAP SLIDE), **PLAYER** (a poly voice: CHORD BASS
  ARP HOLD over KEY PROG SPEED), **HANDS** (BLADE: STRUM BASS RIFF MUTE), **CRANK** (GURDY: TUNE PITCH BUZZ SWELL
  DRONE) and **CALL** (CARNYX: horn calls from the chord's natural harmonics only: BLAST CLIMB LONG RIP ROLL; a
  held note swells the breath, a rip accents it; TWIN HORNS answer a harmonic up).
- **The wheels are kept with a project** (each slot and the autosave has a companion record, A/B in the store's
  last sectors: on the FM-1 the tail of user sample slot 3, which ESPER does not use). Projects from before load
  with every track on QUILL.
- **ESPER LINK:** over USB MIDI SysEx, the keyboard answers who it is and gives and takes a whole backup (projects,
  their wheels, settings, user presets), the format GHOULBOX's editor used; for a phone companion (Android Chrome,
  Web MIDI). The web editor itself is still not in ESPER.

## Build on a Windows PC (WSL2)

The JieLi toolchain is Linux x86-64: build in WSL2 (Ubuntu). Install over USB from Windows itself (WSL has no
USB MIDI).

1. **WSL2 and Ubuntu.** In PowerShell as administrator: `wsl --install -d Ubuntu`, restart, open Ubuntu, make a user.
2. **Packages** (Ubuntu):
   ```sh
   sudo apt update
   sudo apt install -y git python3 python3-pil python3-fonttools build-essential curl xz-utils nodejs
   ```
3. **The source, with the ESPER branch.** Work inside the Linux file system (`~`), not under `/mnt/c` (much faster):
   ```sh
   cd ~
   git clone --branch ghoulbox-smk37 https://github.com/genkigenki/Felucca.git
   cd Felucca
   git fetch /mnt/c/Users/YOU/Downloads/esper-2026-12-01.bundle fm1-smk37:fm1-smk37   # the latest bundle
   git checkout fm1-smk37                       # (ESPER on the SMK; esper-fm1 is ESPER on the FM-1)
   ```
4. **The JieLi toolchain and the AC79 SDK** (once):
   ```sh
   tools/get_toolchain.sh                      # -> ~/.jieli/toolchain
   git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
   ```
5. **Build.**
   ```sh
   ./build.sh                                  # the FM-1 build first: build/gen, and what the tests use
   tests/run_tests.sh                          # optional: every host test, ESPER's bench among them
   BOARD=smk37 ./build.sh                      # ESPER -> build/esper-smk37.fwsc
   ```
   The build ends with a line like `image N B; RAM .data+.bss N B of 98304; pool N B of 344064` and stops with an
   error if the image does not fit its slot (619,520 B), RAM passes 96 KiB or the pool's spare drops under 8 KiB.
   Keep that output: it is the flash / RAM report.

## Test in the browser emulator

1. Emscripten (once, in Ubuntu):
   ```sh
   git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
   cd ~/emsdk && ./emsdk install latest && ./emsdk activate latest && source ./emsdk_env.sh
   ```
2. Build and serve ESPER's page:
   ```sh
   cd ~/Felucca
   source ~/emsdk/emsdk_env.sh
   BOARD=smk37 web/emu/build.sh                # -> build/emu-smk
   python3 -m http.server -d build/emu-smk 8790
   ```
3. Open <http://localhost:8790/> in Chrome or Edge on Windows, press **Switch on**. Knobs: drag or scroll; pads:
   click (shift: soft); keys: click or A W S E D F T G Y H U J K; arrows: `<` `>`; space: SEQ PLAY.

The same firmware runs headless in `tests/esper_test.c` (no Emscripten needed):
```sh
cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
   -o build/esper_test tests/esper_test.c -lm && SHOTS=build/esper_shots build/esper_test
python3 tests/esper_shots.py build/esper_shots    # the screens as PNGs (GALLERY=1: every screen)
```

## Before flashing (first time)

1. **The way back.** Have M-Vave's stock firmware package for your model (SMK-37 Pro: `SMK-37_Pro_016.fwsc`, V016)
   and M-Vave's updater **M-UPGRADE** on the PC, and know they work. The installed package keeps the keyboard's model
   name (`SMK-37 Pro_900`), so M-UPGRADE takes the stock package afterwards; `tools/fm1_install.py
   SMK-37_Pro_016.fwsc` installs it too (it checks the file's hash).
2. **Back up.** If the keyboard runs GHOULBOX now: open GHOULBOX's editor page in Chrome (serve `web/` as above and
   open `editor.html` from `localhost`; Web MIDI needs it), connect, and **Backup > save** (the song, projects A..D,
   user presets, user samples, settings). On the stock firmware: its own data is cleared on ESPER's first start
   (SMK37.md, Safety).
3. **Know the rescue.** OCTAVE- held at power-on: USB RESCUE (installs again over USB). OCTAVE- + OCTAVE+ held 5 s:
   UPDATE MODE. Neither is changed by ESPER.
4. **What ESPER keeps of GHOULBOX's data.** The same store (owner tag `GHOULBX`): projects, user presets and samples
   carry over and stay readable by GHOULBOX (no format change). The learned panel table (HARDWARE CALIBRATION) resets
   to ESPER's default once.

## Flash (from Windows)

In PowerShell (Python for Windows, <https://www.python.org/>):
```powershell
py -m pip install mido python-rtmidi
py \\wsl$\Ubuntu\home\YOU\Felucca\tools\fm1_install.py \\wsl$\Ubuntu\home\YOU\Felucca\build\esper-smk37.fwsc
```
Keep the USB cable in until the keyboard has restarted. `--info` prints the connected keyboard's identity.

Back to stock: `py ...\tools\fm1_install.py SMK-37_Pro_016.fwsc`, or M-UPGRADE with the stock package.

## After a flash: a quick check

- the splash (the octagram, ESPER), then HOME's ring;
- T4 plays DRUM-X, and the pads light a column per drum;
- the screen keeps up: no stutter, slow knobs or audio dropouts (MENU > INFO shows the CPU);
- the faders take over only once they reach their value.
