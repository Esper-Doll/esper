# ESPER Companion

A web page for a phone (Android Chrome) or a computer (Chrome, Edge) that talks to an ESPER keyboard over USB MIDI.
It builds on Felucca's own web tools, which have already proven themselves on these keyboards: its backup archive
(`../fm1backup.js`) and, later, its installer (`../fm1ota.js`, `../fm1pkg.js`) and the browser emulator (`../emu`).

## The pages

| Page | What it is |
|---|---|
| ALTAR | The Toiler at home (her dollhouse, `art/toiler.bin.gz`, recorded from the firmware's own animations by `tools/gen_toiler_clips.c`), the goddess's altar, what she says |
| RITES | The Reading (a timer), the Gloss (notes on what you read; laid on the altar only when you say so), the Catechism (recall, spaced), Vespers |
| CODEX | Your Zotero library (a key you make on zotero.org, kept on the phone), papers read in ESPER's reader (pdf.js), highlights kept here, with notes as glosses, sent back to Zotero as annotations (or as a note), saved as Markdown; any PDF on the phone too. Opening a paper begins a Reading |
| SÉANCE | The keyboard's screen, mirrored live; the page's eight knobs below it (names, values). TOUCH dims the screen and lays an XY pad over it: tap a knob, then X or Y (each page remembers). Whatever is played while linked is the Offering |
| KEEP | Connecting, backups, colour (the firmware's themes), her voice and keeping, the workshop (`?workshop`, or tap the title 7 times) |

## Files

| File | What it does |
|---|---|
| `esperlink.js` | Web MIDI (`BackupConnection` from `../fm1backup.js`): INFO, backups, the keys heard, CCs, link v2's frames (MIRROR, ROWS, PAGE, KNOB) |
| `seance.js` | The SÉANCE's pure parts: ROWS into a screen, PAGE, the knob follower (the pad's position to knob clicks, closed on the knob's ratio), the demo recording |
| `faders.js` | The SÉANCE's fader bank (link v3 places, `../ESPER_LINK.md`): the page's knobs as faders, and up to 8 pinned to any parameter, global or MENU setting |
| `graph.js`, `stars.js`, `vault.js`, `zip.js` | The firmament (threads as stars, papers as points, drawn in ESPER's pixels); the Obsidian vault's ESPER/ folder, saved as a zip |
| `hearth.js`, `HEARTH.md` | The Hearth, the owner's own PC over Tailscale: the phone's half, and the contract the PC's half must meet (PDFs, the vault, a local model; its security) |
| `zotero.js`, `reader.js`, `codex.js` | The Zotero Web API client (sync, files, annotations), the PDF reader (vendor/pdfjs, loaded when a paper opens), the CODEX page |
| `soul.js`, `voice.js`, `lines.json` | Her state and its rules (pure); her words, chosen and filled in |
| `toiler.js`, `themes.js`, `pad.js` | Her house and the altar (canvas), the firmware's colours, the XY pad |
| `library.js` | What the phone keeps (IndexedDB): backups, her |
| `mockdevice.js` | A simulated ESPER: the Node tests and `?demo` (link v2 from `art/seance.bin.gz`, a session recorded from the emulator by `tests/seance_test.c`) |
| `sw.js`, `manifest.webmanifest` | Installable, opens offline; bump `VERSION` in `sw.js` with every change |

The keyboard side is `firmware/src/esper_link.c` (the protocol in its header comment; link v2 adds the mirror and the knobs).

## Try it

```sh
cd web && python3 -m http.server 8791      # then http://localhost:8791/esper/?demo&nosw  (or without ?demo, a keyboard plugged in)
node esper/test_esper.mjs                  # the link against the simulated keyboard
node esper/test_soul.mjs                   # her rules
node esper/test_firmament.mjs              # the graph and its layout, the vault, the zip, the Hearth client against a pretend PC
node esper/test_codex.mjs                  # Zotero's shapes, the client against a pretend api.zotero.org, highlight lines
node esper/test_seance.mjs                 # the screen decoder against the recording, the knob follower
node test_backup.mjs                       # Felucca's archive tests (unchanged behaviour)
tools/bench.sh                             # (the repo's root) the firmware benches, the SÉANCE's included
RECORD=build/seance.bin build/host/seance_test && gzip -9c build/seance.bin > web/esper/art/seance.bin.gz   # a new demo
```

Web MIDI needs a secure page: `localhost` on the same machine, or HTTPS (for a phone: a hosted copy, e.g. GitHub
Pages). Chrome asks once for MIDI with SysEx. `?nosw` keeps the service worker out of the way while developing.

## Next

- **Lyrics:** write lines, split syllables, preview them, send them to VOICE's SING (a link command for lyric
  objects; stored with the project).
- **Your own words:** pronunciations made on the phone, added to the keyboard's word list.
- **Install:** ESPER updates from the phone with `../fm1ota.js` (backup first, as Melodee's and Felucca's installers do).
- **Preview:** the emulator (`../emu`, the firmware itself in WebAssembly) as a virtual keyboard: hear lyrics without
  the keyboard, and test the page against the real link code.
- **MIDI routing:** pass a wind controller (a DH-100 on a USB-MIDI cable) through to the SMK.
