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
console.log(fails ? `SEANCE (companion): ${fails} FAILED` : "SEANCE (companion): all passed");
process.exit(fails ? 1 : 0);
