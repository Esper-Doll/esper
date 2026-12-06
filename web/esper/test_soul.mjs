// SPDX-License-Identifier: GPL-3.0-only
// The companion's Toiler: her needs fade and fill, moods by absence, the rites' rules, the Catechism's spacing, an old
// save brought forward, the lines never repeating, the dollhouse file read whole.   node web/esper/test_soul.mjs
import * as S from "./soul.js";
import { say } from "./voice.js";
import { parseClips, frames, ACTS } from "./toiler.js";
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(74)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const H = 3600e3, D = 24 * H, T0 = Date.parse("2026-12-06T10:00:00");

/* needs and moods */
let s = S.fresh(T0);
ok(S.mood(s, T0) === "present", "a new Toiler is present");
S.advance(s, T0 + 13 * H);
ok(Math.abs(s.needs.presence - (60 - 13 * S.FADE_PER_HOUR)) < 1e-9, "needs fade by the hour");
S.advance(s, T0 + 3 * D);
ok(S.NEEDS.every((k) => s.needs[k] === 0), "needs stop at empty");
ok(S.mood(s, T0 + 3 * D) === "distant", "two days without a rite: distant");
ok(S.mood(s, T0 + 6 * D) === "dormant", "five days: dormant");
ok(s.favour < 40 && s.favour > 0, "favour drifts down, slowly");

/* away: nothing fades, no mood from absence */
s = S.fresh(T0); s.away = true;
S.advance(s, T0 + 10 * D);
ok(s.needs.rest === 60 && S.mood(s, T0 + 10 * D) === "away", "away: nothing fades");

/* the Reading */
s = S.fresh(T0);
S.startReading(s, T0, 25);
ok(S.readingLeft(s, T0 + 5 * 60e3) === 20 * 60e3, "a Reading counts down");
let r = S.endReading(s, T0 + 25 * 60e3);
ok(r.counted && r.done === 25 && s.needs.presence === 100 && s.reading === null, "a full Reading fills presence");
S.startReading(s, T0 + H, 25);
r = S.endReading(s, T0 + H + 3 * 60e3);
ok(!r.counted, "under five minutes is not counted");
s = S.fresh(T0); S.advance(s, T0 + 6 * D);
S.startReading(s, T0 + 6 * D, 15);
r = S.endReading(s, T0 + 6 * D + 15 * 60e3);
ok(r.woke && S.mood(s, T0 + 6 * D + 15 * 60e3) !== "dormant", "a rite wakes her from dormancy");

/* the Gloss and the Catechism */
s = S.fresh(T0);
const { g } = S.addGloss(s, T0, { title: " Ways of Seeing ", author: "Berger", text: "Seeing comes before words." });
ok(g.title === "Ways of Seeing" && !g.offered && s.glosses.length === 1, "a gloss is kept, private unless offered");
ok(S.glossDue(s, T0 + 12 * H) === null && S.glossDue(s, T0 + D) === g, "asked again after a day");
S.answerCatechism(s, T0 + D, g.id, "yes");
ok(g.box === 1 && g.due === T0 + D + 3 * D, "known: next in three days");
S.answerCatechism(s, T0 + 4 * D, g.id, "yes");
ok(g.due === T0 + 4 * D + 7 * D, "known again: a week");
S.answerCatechism(s, T0 + 11 * D, g.id, "no");
ok(g.box === 0 && g.due === T0 + 12 * D, "forgotten: back to a day");

/* the Offering and its key */
s = S.fresh(T0);
ok(!S.offering(s, T0, { notes: 4, secs: 10, key: null }).counted, "a few notes are not an offering");
ok(S.offering(s, T0, { notes: 40, secs: 90, key: "d minor" }).counted && s.needs.delight > 60, "an offering fills delight");
const hist = new Array(12).fill(0);
for (const n of [62, 64, 65, 67, 69, 70, 72, 62, 65, 69, 62, 69, 65, 62]) hist[n % 12]++;
ok(S.guessKey(hist) === "d minor", "d minor heard as d minor");

/* Vespers and tomorrow's thing */
s = S.fresh(T0);
S.vespers(s, T0 + 12 * H, { done: "read ch 2", tomorrow: "chapter 3" });
ok(s.needs.rest === 100, "vespers fills rest");
ok(S.tomorrowsThing(s, T0 + 12 * H) === null && S.tomorrowsThing(s, T0 + D) === "chapter 3", "tomorrow's thing shows the next day");

/* an old save brought forward */
const old = { needs: { presence: 10 }, settings: { theme: 3 }, last: T0, lastRite: T0, glosses: [], custom: 7 };
const m = S.migrate(old, T0);
ok(m.v === S.SAVE_VERSION && m.needs.delight === 50 && m.settings.theme === 3 && m.settings.chat === "present" && m.custom === 7, "an old save migrates, keeping what it had");

/* lines: filled in, never twice running */
s = S.fresh(T0);
const L = { toiler: { a: ["one {title}", "two", "three"], b: ["needs {key}"] } };
const said = new Set();
for (let i = 0; i < 3; i++) said.add(say(L, s, T0 + i, "toiler", "a", { title: "X" }));
ok(said.size === 3 && said.has("one X"), "three lines, no repeat, filled in");
ok(say(L, s, T0, "toiler", "b", {}) === null, "a line missing its field is not said");

/* the dollhouse file */
const set = parseClips(new Uint8Array(gunzipSync(readFileSync(new URL("./art/toiler.bin.gz", import.meta.url)))));
const n = ACTS.reduce((a, x) => a + x.length, 0);
ok(set.clips.size === n && set.W === 120 && set.H === 52, `the dollhouse: ${n} clips, every activity`);
let frames_ok = true;
for (const c of set.clips.values()) {
  let k = 0, white = 0;
  for (const f of frames(set, c)) { k++; if (k === 1) white = f.filter((v) => v === 8).length; }
  if (k !== c.frames || !white) frames_ok = false;
}
ok(frames_ok, "every clip decodes whole, and she is in it");

console.log(fails ? `${fails} FAILED` : "all passed");
process.exit(fails ? 1 : 0);
