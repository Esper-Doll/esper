# ESPER Companion

A web page for a phone (Android Chrome) or a computer (Chrome, Edge) that talks to an ESPER keyboard over USB MIDI.
It builds on Felucca's own web tools, which have already proven themselves on these keyboards: its backup archive
(`../fm1backup.js`) and, later, its installer (`../fm1ota.js`, `../fm1pkg.js`) and the browser emulator (`../emu`).

## Layers

| Layer | File | What it does |
|---|---|---|
| Transport | `esperlink.js` (`BackupConnection` from `../fm1backup.js`) | Web MIDI with SysEx; finds the keyboard's in / out ports by name; one request at a time, timeouts |
| Device | `esperlink.js` (`EsperLink`, `parseInfo`) | INFO: "FELUCCA v ESPER v", tracks, the link's version and capability bits; features turn on by capability |
| Features | `esperlink.js`, `library.js` | Backup and restore (Felucca's archive, ESPER's 15 objects incl. the project companions); a library of backups kept in the browser (IndexedDB), saved as `.esper.json` files |
| Test device | `mockdevice.js` | A simulated ESPER at the link's level: the Node tests and the page's demo mode (`?demo`) |
| Page | `index.html` | Mobile-first; no build step, no dependencies |

The keyboard side is `firmware/src/esper_link.c` (protocol in its header comment; the archive commands as
`web/EDITOR_PROTOCOL.md` describes them).

## Try it

```sh
cd web && python3 -m http.server 8791      # then http://localhost:8791/esper/?demo  (or without ?demo, a keyboard plugged in)
node esper/test_esper.mjs                  # the link against the simulated keyboard
node test_backup.mjs                       # Felucca's archive tests (unchanged behaviour)
```

Web MIDI needs a secure page: `localhost` on the same machine, or HTTPS (for a phone: a hosted copy, e.g. GitHub
Pages). Chrome asks once for MIDI with SysEx.

## Next

- **Lyrics:** write lines, split syllables, preview them, send them to VOICE's SING (a link command for lyric
  objects; stored with the project).
- **Your own words:** pronunciations made on the phone, added to the keyboard's word list.
- **Install:** ESPER updates from the phone with `../fm1ota.js` (backup first, as Melodee's and Felucca's installers do).
- **Preview:** the emulator (`../emu`, the firmware itself in WebAssembly) as a virtual keyboard: hear lyrics without
  the keyboard, and test the page against the real link code.
- **MIDI routing:** pass a wind controller (a DH-100 on a USB-MIDI cable) through to the SMK.
