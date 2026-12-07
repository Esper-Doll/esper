// SPDX-License-Identifier: GPL-3.0-only
// The SÉANCE's pure parts: the screen and page decoders against the recorded session (art/seance.bin.gz, from
// tests/seance_test.c), and the knob follower against a simulated knob. node web/esper/test_seance.mjs [out.ppm]
import { readFileSync, writeFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
globalThis.ImageData ||= class { constructor(w, h) { this.width = w; this.height = h; this.data = new Uint8ClampedArray(w * h * 4); } };
const { Screen, parsePage, encodePage, Follower, LINK } = await import("./seance.js");

let fails = 0;
const check = (name, ok, note = "") => { console.log(`${ok ? "PASS" : "FAIL"}  ${name}${note ? "  -- " + note : ""}`); if (!ok) fails++; };

const raw = gunzipSync(readFileSync(new URL("art/seance.bin.gz", import.meta.url)));
check("recording: SEAN", raw.subarray(0, 4).toString() === "SEAN");
const sc = new Screen(), titles = new Set();
let rows = 0, pages = 0, last = null, i = 4;
while (i + 6 <= raw.length) {
  const n = raw.readUInt16LE(i + 4), m = raw.subarray(i + 6, i + 6 + n), a = m.subarray(5, -1);
  if (m[4] === LINK.ROWS) sc.rows(a), rows++;
  else if (m[4] === LINK.PAGE) last = parsePage(a), titles.add(last.title), pages++;
  i += 6 + n;
}
check("recording: read to its end", i === raw.length, `${rows} ROWS, ${pages} PAGE`);
check("pages: HOME and EDIT's", titles.has("HOME") && [...titles].some((t) => /EDIT/.test(t)), [...titles].join(", "));
const px = new Uint32Array(sc.img.data.buffer), colours = new Set(px);
check("screen: drawn (colours, and more than black)", colours.size > 8 && px.filter((v) => v !== 0xff000000).length > px.length / 20, `${colours.size} colours`);
const p2 = parsePage(encodePage(last));
check("PAGE: encode, parse again", JSON.stringify(p2) === JSON.stringify(last), `${last.title}: ${last.knobs.filter((q) => q.used).map((q) => q.label + " " + q.val).join(", ")}`);
if (process.argv[2]) {                                   // (to look at: the last screen as a PPM)
  const out = Buffer.alloc(240 * 240 * 3);
  for (let j = 0; j < 240 * 240; j++) out[j * 3] = px[j] & 255, out[j * 3 + 1] = px[j] >> 8 & 255, out[j * 3 + 2] = px[j] >> 16 & 255;
  writeFileSync(process.argv[2], Buffer.concat([Buffer.from("P6 240 240 255\n"), out]));
}

// the follower: a knob of 64 clicks end to end (~15.6 ratio a click), its PAGE 40 ms after the clicks
for (const clicks of [64, 200, 24]) {
  let ratio = 500, t = 0, sends = 0;
  const q = [];
  const f = new Follower((k, s) => { sends++; q.push([t + 40, s]); });
  const tick = () => {
    while (q.length && q[0][0] <= t) { const [, s] = q.shift(); ratio = Math.max(0, Math.min(1000, Math.round(ratio + s * 1000 / clicks))); f.heard(0, ratio, t); }
  };
  f.aim(0, 127, ratio);
  for (; t < 1500; t += 10) tick();
  const hit = Math.abs(ratio - 1000) <= 1000 / clicks;
  f.aim(0, 32, ratio);
  for (; t < 3000; t += 10) tick();
  const goal = 32 / 127 * 1000;
  check(`follower: a knob of ${clicks} clicks, to the end and back to a quarter`, hit && Math.abs(ratio - goal) <= 1000 / clicks + 4, `ratio ${ratio} (goal ${goal.toFixed(0)}), ${sends} sends`);
}
{ // no ratio: one click per 6 pad steps
  const got = [];
  const f = new Follower((k, s) => got.push(s));
  f.aim(3, 64, -1); f.aim(3, 76, -1); f.aim(3, 70, -1);
  check("follower: a knob with no ratio, relative", got.join() === "2,-1", got.join());
}

// link v3 (web/ESPER_LINK.md): HELLO, places, NO, against the simulated keyboard
{
  const { EsperLink, FEATURE, SPACE, v14, r14, parseDesc, showValue, placeKey } = await import("./esperlink.js");
  const { MockEsper } = await import("./mockdevice.js");
  const { placesOf } = await import("./faders.js");
  const dev = new MockEsper({ recording: Promise.resolve([]) }), link = new EsperLink(dev, "mock");
  const d = await link.info();
  check("v3: INFO says link 3, then HELLO: the board, its counts, the places feature", d.link === 3 && link.hello && link.hello.board === "SMK-37" && link.hello.knobs === 8 && link.has(FEATURE.PLACES) && !link.has(9), JSON.stringify(link.hello.features));
  check("v3: v14 both ways, low byte first", r14(v14(-5)) === -5 && r14(v14(8191)) === 8191 && v14(1)[0] === 1 && v14(0)[1] === 64);
  const lvl = { s: SPACE.TRACK, a: 1, b: 0 };
  let g = await link.get(lvl);
  check("v3: GET a track's parameter", g.value === 100 && placeKey(g.place) === "0.1.0");
  const now = await link.setWait(lvl, 999);
  check("v3: SET past the top: clamped", now === 127 && dev.tp[1][0] === 127);
  await link.setWait(lvl, -27, 1);
  check("v3: SET add", dev.tp[1][0] === 100);
  const wave = await link.desc({ s: SPACE.TRACK, a: 0, b: 4 });
  check("v3: DESC of an F_ENUM, its names; shown by name", wave.label === "WAVE" && wave.names.join() === "SAW,SQR,TRI,SIN" && showValue(wave, 2) === "TRI");
  const tune = await link.desc({ s: SPACE.MENU, a: 0, b: 23 });
  check("v3: DESC of a MENU setting with a unit", tune.unit === "ct" && tune.min === -50 && showValue(tune, 12) === "12 ct");
  g = await link.get({ s: SPACE.KNOB, a: 0, b: 2 });
  check("v3: the page's K3 resolves to its place", placeKey(g.place) === "0.0.2" && g.value === 90);
  let why = null;
  try { await link.get({ s: SPACE.KNOB, a: 0, b: 7 }); } catch (e) { why = e.no; }
  check("v3: a place that isn't: NO 4, at once (no timeout)", why === 4);
  why = null;
  try { await link.ask(99); } catch (e) { why = e.no; }
  check("v3: an unknown command: NO 0", why === 0);
  const t0 = Date.now(), all = await Promise.all([0, 1, 2, 3].map((b) => link.get({ s: SPACE.TRACK, a: 2, b })));
  check("v3: requests in turn, each its own answer", all.map((x) => x.place.b).join() === "0,1,2,3" && Date.now() - t0 < 500);
  const heard = [];
  link.onSysex((c, a) => { if (c === 85) heard.push(r14(a, 3)); });
  link.set({ s: SPACE.GLOBAL, a: 0, b: 0 }, 133);
  check("v3: SET without waiting: its reply comes as a frame", heard[0] === 133 && dev.gv[0] === 133);
  check("v3: the picker's places: a track's, the globals", placesOf("t3", link.hello).length === link.hello.pCount && placesOf("g", link.hello)[1].b === 1);
  const old = new EsperLink(new MockEsper(), "old");
  await old.info();
  check("v3: an older keyboard (link 1): no HELLO asked, no places", !old.hello && !old.has(FEATURE.PLACES));
}


// link 3 steps 2 and 3: hands, watch, events
{
  const { EsperLink, FEATURE, SPACE, EV, CMD, r14, parseEvent } = await import("./esperlink.js");
  const { MockEsper } = await import("./mockdevice.js");
  const dev = new MockEsper({ recording: Promise.resolve([]) }), link = new EsperLink(dev, "mock");
  await link.info();
  check("v3: HELLO lists watch and hands", link.has(FEATURE.WATCH) && link.has(FEATURE.HANDS));
  let h = await link.hands();
  check("hands: on, unlocked at first", h.hands && !h.lock);
  h = await link.hands(false);
  let why = null;
  try { await link.setWait({ s: SPACE.TRACK, a: 0, b: 0 }, 5); } catch (e) { why = e.no; }
  check("hands off: a SET is refused with NO 3, nothing changed", !h.hands && why === 3 && dev.tp[0][0] === 100);
  h = await link.hands(true);
  check("hands back", h.hands && !h.lock);
  const frames = [];
  link.onSysex((c, a) => frames.push([c, Array.from(a)]));
  dev.toggleLock();
  check("the keyboard's lock: the phone told unasked", frames.some(([c, a]) => c === CMD.HANDS && a[0] === 0 && a[1] === 1));
  h = await link.hands(true);
  check("locked: the phone can't give them back", !h.hands && h.lock);
  dev.toggleLock();
  frames.length = 0;
  await link.watch([{ s: SPACE.TRACK, a: 1, b: 2 }, { s: SPACE.KNOB, a: 0, b: 0 }], [EV.TRANSPORT, EV.TRACK]);
  const changed = frames.filter(([c]) => c === CMD.CHANGED), events = frames.filter(([c]) => c === CMD.EVENT).map(([, a]) => parseEvent(a));
  check("watch: each place sent at once (the page's knob as its place)", changed.length === 2 && changed[1][1].slice(0, 3).join() === "0,0,0", JSON.stringify(changed));
  check("watch: the transport and the track as they stand", events.some((e) => e.kind === "transport" && e.bpm === 120 && !e.playing) && events.some((e) => e.kind === "track" && e.track === 0));
  frames.length = 0;
  dev.turnValue(1, 2, -10);
  const c2 = frames.filter(([c]) => c === CMD.CHANGED);
  check("watch: a value turned on the keyboard comes unasked", c2.length === 1 && r14(c2[0][1], 3) === 80);
  frames.length = 0;
  dev.turnValue(3, 3, 5);
  check("watch: an unwatched value: nothing", !frames.length);
  check("events: parsed", parseEvent([3, 1, 2]).section === 2 && parseEvent([4, 1, 8192 + 7 & 127, (8192 + 7) >> 7]).step === 7 && parseEvent([1, 72, 79, 0]).title === "HO");
}

console.log(fails ? `SEANCE (companion): ${fails} FAILED` : "SEANCE (companion): all passed");
process.exit(fails ? 1 : 0);
