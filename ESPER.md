# ESPER on the M-Vave SMK-37 Pro

ESPER is GHOULBOX's controls and screen reworked for the SMK-37 Pro: 8 knobs a page on a ring, a drum track on
the pads, fader bank E, soft takeover, a red and black pixel look. It builds from this tree with `BOARD=smk37`
(the FM-1 build is unchanged, byte for byte). Controls: [SMK37.md](SMK37.md). GPL-3.0, on GHOULBOX, Felucca and the
SMK-37 port (their notices and credits stand; the ABOUT screen lists them).

Status: phase 1 is built and tested in the emulator (`tests/esper_test.c`, every acceptance check). It has **not
been built with the JieLi toolchain or run on a keyboard yet**: the first build tells whether it fits (image, RAM,
pool), and the first flash is a test.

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
   git fetch /mnt/c/Users/YOU/Downloads/esper.bundle esper:esper   # the bundle from the ESPER session, or a pushed branch
   git checkout esper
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

## Test in the browser emulator first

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
4. Check the eight phase-1 points by hand: all 8 knobs on a page; no jumps on page, track or fader bank changes;
   arrows (sounds on HOME, pages elsewhere); PATCH home; KNOB BANK through the four tracks; fader bank E at power-on;
   the pads (drums everywhere, steps on SEQ); the pads' colours.

The same firmware runs headless in `tests/esper_test.c` (no Emscripten needed):
```sh
cc -O1 -ffp-contract=off -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
   -o build/esper_test tests/esper_test.c -lm && SHOTS=build/esper_shots build/esper_test
python3 tests/esper_shots.py build/esper_shots    # the screens as PNGs (GALLERY=1: every screen)
```

## Before the first flash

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

## After the first flash: what to look at

- the splash (the octagram, ESPER), then HOME's ring;
- the pads: the drums only once a track uses the DRUM engine (a fresh GHOULBOX scene may have none: load a DRUM kit
  on a track, e.g. HOME arrows on T4, or a project with drums);
- the screen's speed: the ring redraws ~12 times a second (~25 while a knob turns); stutter, a slow knob or audio
  dropouts mean it costs too much (MENU > INFO shows the CPU);
- army green (track 3) on the real LCD: visible enough?
- the faders: a fader takes over only once it reaches its value; the header says where it is.
