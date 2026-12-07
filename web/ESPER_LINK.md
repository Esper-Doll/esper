# ESPER LINK v3

Status: **steps 1–3 built.**
- 2026-12-06, step 1: HELLO, NO, and GET / SET / DESC on spaces 0–3, with the phone's fader bank.
- 2026-12-07, steps 2–3: HANDS and the keyboard's lock; WATCH, CHANGED and EVENT, with live faders and a transport line on the phone.

All of it is on both boards. Steps 4–6 are agreed but not built. Link v2 stays answered exactly as it was.

## Why v3 doesn't have to be redone every time

v1 and v2 grew one command per feature, and the app learned each one by its version number. That doesn't scale. v3 changes how features are added:

1. **The phone asks what the keyboard can do.** HELLO returns a list of features, each with its own version number. The app draws only what's on the list. An old app ignores features it doesn't know; a new app hides what an old firmware lacks.
2. **Unknown frames get a NO reply,** not silence. The app knows at once that a feature is missing, instead of waiting for a timeout.
3. **Most new features need no new command.** Anything with a value (a track parameter, a global, a MENU setting, favour, the house's state) is a **place** with an address. GET, SET, DESC and WATCH work on every place. A new feature is usually a new place number, and the phone can draw a slider for it from DESC without any app change.
4. **Commands are only for things that aren't values:** the screen mirror, snapshots, lyric text, and messages on the screen.

So most later work is: add a place on the keyboard, and the phone already knows how to read, set, watch and draw it.

## Frames

As v2: `F0 7D 46 4C cmd args.. F7`; all bytes 7-bit.

- **v14:** a value in two bytes, **low 7 bits first**, stored as value + 8192 (so −8192..8191). The same as Felucca's editor protocol.
- **str:** ASCII, 0-terminated.

## Commands

| cmd | name | phone → keyboard | keyboard → phone |
|---|---|---|---|
| 1 | INFO | as v2 (kept for old apps) | as v2; the link version byte becomes 3 |
| 2 | **HELLO** | — | `ESPER <version>` str, link version 3, board (1 FM-1, 2 SMK-37), knobs per page (4 or 8), tracks, P_COUNT, P_E0, G_COUNT, the longest frame it accepts (v14), then the features: id, version … until 0 |
| 3 | **NO** | — | the cmd refused, why: 0 unknown, 1 bad length, 2 busy (a song owns that value, a flash write), 3 hands off (below), 4 no such place, or out of reach |
| 25 | PING | as v2 | as v2 |
| 65–67 | BACKUP | as v2 | as v2 |
| 80–83 | MIRROR, ROWS, PAGE, KNOB | as v2 | as v2; KNOB with hands off → NO 3 |
| 84 | **GET** | address | address, v14 value |
| 85 | **SET** | address, v14, how (optional): 0 set, 1 add, 2 **ask** | address, v14 the value now (after clamping); with *ask*: nothing until answered (below). Until *ask* is built: NO 0 |
| 86 | **DESC** | address | address, format, v14 min, v14 max, v14 default, label str, unit str, then (format ENUM) the names str, as many as fit in one frame (the rest are shown as numbers) |
| 87 | **WATCH** | up to 16 addresses, then an event mask (below); none = stop | how many places, the mask. Every watched place and wanted event is then sent once at once, as it stands |
| 88 | **CHANGED** (pushed) | — | address, v14: a watched place changed (on the keyboard, by a knob, by motion, by a song) |
| 89 | **EVENT** (pushed) | — | kind, then its bytes (below). For a page's knob, CHANGED names the place it stands for now |
| 90 | **HANDS** | 0 take hands away, 1 give back, none = ask | hands now (0/1), and the lock (0 none, 1 the keyboard's). Also sent unasked when the lock changes |
| 91 | **SNAP** | op: 0 list; 1 take, slot; 2 put back, slot; 3 forget, slot | op, rc, then per slot: used, age in seconds (v14) |
| 92 | **LYRIC** | op: 0 get line n; 1 set line n, word ids (v14 each) | n, word ids |
| 93 | **SAY** | how long (tenths of a second), str (≤ 24 chars) | — (a short line shown on the keyboard's screen) |

## Addresses (places)

An address is **space, a, b** (three bytes).

| space | what | a | b |
|---|---|---|---|
| 0 | a track's parameter | track 0..3 | P_* id |
| 1 | a global | 0 | G_* id |
| 2 | a MENU setting | 0 | item |
| 3 | the page's knob, as the ring shows it | 0 | knob 0..7 |
| 4 | **ESPER's own state** | 0 | 0 favour (0..100), 1 the house's mood, 2 the scene's intensity … (more added later) |
| 5 | **modulation from the phone** (SÉANCE sources) | 0 | source 0..7: a value the phone holds there, which the keyboard can assign like an LFO |

Space 3 is how a fader bank follows whatever page is up. **Its replies name the place the knob stands for** (space 0 or 1), so the phone learns what it is moving. A knob that is an action, a step page's knob, or K5–K8 answers NO 4. Spaces 0–2 reach any value, without the page changing.

Spaces 4 and 5 are not built yet.

New spaces and new ids in space 4 are how most features arrive. DESC tells the phone how to draw them.

## The perception stream

WATCH's event mask chooses what the keyboard tells the phone unasked:

| bit | event | its bytes |
|---|---|---|
| 0 | transport | playing 0/1, bpm v14 |
| 1 | page | the page's name (as PAGE) |
| 2 | track selected | track |
| 3 | pattern / song section | slot, section |
| 4 | the position, while playing | the selected track, its step (v14) |

Notes already come out over USB as ordinary MIDI. That is how the phone hears the playing.

Places and events are checked every 50 ms and sent only when they change, as USB has room. Nothing waits for USB, as with the mirror. The watch stops after 8 seconds without any frame from the phone; the mirror's keep-alive, or a PING, keeps it going.

## Hands (the kill switch)

- **Hands on (the default):** SET, KNOB, SNAP put back and LYRIC set are accepted.
- **HANDS 0 from the link:** every write is refused with NO 3. Reads, WATCH and the mirror carry on. Anything can take hands away at any time, and the phone has a big button for it.
- **The keyboard's lock:** **OCT- and OCT+ held together 0.6–2 seconds, then let go** (neither board has SHIFT or STOP). It takes hands away **and locks them**, and the screen says PHONE HANDS OFF. While locked, HANDS 1 from the link is refused; only the same combination on the keyboard gives them back (PHONE HANDS ON). Held 2 seconds or more, it is UPDATE MODE's countdown, as before, and the lock is left alone.
- **RAM only:** a restart gives the hands back.
- **Hands off refuses** SET and KNOB with NO 3. The backup and restore are not affected: they are the owner's own, asked for on purpose.
- **On the screen:** a write from the link lights the page's knob it landed on, as if turned, so writes are never invisible.
- **Not built yet:** a lasting hand mark on the screen while hands are off. It is better placed with the keyboard in front of us.

## Ask: proposals on the screen

`SET … how 2` doesn't change anything yet. The keyboard shows the proposal (for example `CUT → 40%?`) with the knob it would move. The owner chooses:

- press ENTER (or the knob's own push) to accept;
- press BACK, or simply play on, to refuse. It times out after 10 seconds.

The answer comes back as SET's reply (the value now), or NO 4 if refused. This is how a helper on the phone or the PC suggests changes without hands.

## Snapshots

- **Slots:** 4 in RAM: the live sound of all four tracks (their parameters and the globals). About 1 KB each. Not saved to flash.
- **The automatic slot:** before the first write after a quiet minute, the keyboard takes slot 0 by itself. So "undo whatever the phone just did" is always SNAP put back 0.
- **Saving:** keeping a snapshot for good is the phone's job: it GETs the values and stores them.

## Per board

| feature id | feature | FM-1 | SMK-37 |
|---|---|---|---|
| 1 | backup | ✓ | ✓ |
| 2 | mirror | ✓ | ✓ |
| 3 | page + knob | ✓ (knobs 0–3) | ✓ (0–7) |
| 4 | places: GET / SET / DESC | ✓ | ✓ |
| 5 | watch + events | ✓ | ✓ |
| 6 | hands | ✓ (the lock: SHIFT + STOP) | ✓ (the lock: SHIFT + STOP) |
| 7 | ask (proposals on screen) | ✓ | ✓ |
| 8 | snapshots | ✓ | ✓ |
| 9 | phone sources (space 5) | ✓ | ✓ |
| 10 | lyric | ✓ | ✓ |
| 11 | say | ✓ | ✓ |

The table describes what HELLO reports. If a board runs short of flash or RAM, a feature is left off that board and the app simply doesn't show it.

## What this costs

Measured for step 1: **+2,064 B of flash and +16 B of RAM** on the SMK-37 (image 524,760 B; RAM 93,728 B of the 96 KiB limit, so about 4.5 KB is left). Steps 2–3: **+208 B of RAM** (93,936 B; FM-1 92,368 B). The snapshot slots below need re-thinking against that.

Estimated for the whole of v3:

- **Flash:** roughly 3–5 KB of code (DESC reuses the existing parameter tables).
- **RAM:** about 4 KB for the snapshots, plus a 16-address watch list. To check against each board's headroom before building.

## Order of building

1. **Built:** HELLO, NO, GET/SET/DESC on spaces 0–3, and the phone's **fader bank** (the page's knobs, plus up to 8 faders pinned to any parameter).
2. **Built:** hands, with the keyboard's lock (the lasting screen mark still to do).
3. **Built:** WATCH, CHANGED, events. The phone's faders move live, and the SÉANCE shows the transport.
4. Snapshots with the automatic slot.
5. Space 4, favour, and space 5, the phone sources assignable in the mod matrix.
6. Ask, SAY, LYRIC.

Each step is testable on the bench (the emulator and the node tests) before hardware.

## To agree

1. ~~The lock's key combination~~: OCT- + OCT+ held a second (there is no SHIFT or STOP). It doesn't stop the mirror.
2. Four snapshot slots in RAM, or fewer to save RAM.
3. Whether *ask* times out as a refusal (proposed) or stays up until answered.
4. Whether space 5 (phone sources) replaces the XY pad's CCs, or sits alongside them. Proposed: alongside. The CCs stay for other gear.
