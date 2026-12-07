// SPDX-License-Identifier: GPL-3.0-only
// The companion's Toiler: favour that only rises and settles, moods by absence, the rites' rules, the Catechism's spacing, an old
// save brought forward, the lines never repeating, the dollhouse file read whole.   node web/esper/test_soul.mjs
import * as S from "./soul.js";
import { say, lastLine, judge, lineKey } from "./voice.js";
import { emptyGlass, fitGlass, glassedThreads, threadGlass, markGlassed, glossGlassed, toggle } from "./study.js";
import { parseClips, frames, ACTS } from "./toiler.js";
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(74)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const H = 3600e3, D = 24 * H, T0 = Date.parse("2026-12-06T10:00:00");

/* favour and moods: no meters */
let s = S.fresh(T0);
ok(S.mood(s, T0) === "present" && !("needs" in s), "a new Toiler is present, and has no needs to keep up");
S.advance(s, T0 + 30 * D);
ok(s.favour === 40, "an absence takes nothing below the calm middle");
ok(S.mood(s, T0 + 3 * D) === "distant" && S.mood(s, T0 + 6 * D) === "dormant", "two days without a rite: distant; five: asleep");
s = S.fresh(T0); s.favour = 90;
S.advance(s, T0 + 7 * D);
ok(s.favour < 70 && s.favour > S.CALM, "above the middle, favour settles back over a week");
S.advance(s, T0 + 200 * D);
ok(Math.abs(s.favour - S.CALM) < 0.01, "and rests at the calm middle, never lower");

/* away: time does not count */
s = S.fresh(T0); s.away = true; s.favour = 90;
S.advance(s, T0 + 10 * D);
ok(s.favour === 90 && S.mood(s, T0 + 10 * D) === "away", "away: nothing settles, no mood from absence");

/* the Reading */
s = S.fresh(T0);
S.startReading(s, T0, 25);
ok(S.readingLeft(s, T0 + 5 * 60e3) === 20 * 60e3, "a Reading counts down");
let r = S.endReading(s, T0 + 25 * 60e3);
ok(r.counted && r.done === 25 && s.favour === 52 && s.reading === null, "a full Reading raises favour");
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
ok(S.offering(s, T0, { notes: 40, secs: 90, key: "d minor" }).counted && s.favour > 40, "an offering raises favour");
const hist = new Array(12).fill(0);
for (const n of [62, 64, 65, 67, 69, 70, 72, 62, 65, 69, 62, 69, 65, 62]) hist[n % 12]++;
ok(S.guessKey(hist) === "d minor", "d minor heard as d minor");

/* Vespers and tomorrow's thing */
s = S.fresh(T0);
S.vespers(s, T0 + 12 * H, { done: "read ch 2", tomorrow: "chapter 3" });
ok(s.favour === 48, "vespers raises favour");
ok(S.tomorrowsThing(s, T0 + 12 * H) === null && S.tomorrowsThing(s, T0 + D) === "chapter 3", "tomorrow's thing shows the next day");

/* an old save brought forward */
const old = { v: 1, needs: { presence: 10 }, favour: 63, settings: { theme: 3 }, last: T0, lastRite: T0, glosses: [], custom: 7 };
const m = S.migrate(old, T0);
ok(m.v === S.SAVE_VERSION && !("needs" in m) && m.favour === 63 && m.settings.theme === 3 && m.settings.chat === "present" && m.custom === 7, "an old save migrates: needs let go, the rest kept");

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


/* her taste: kindled and snuffed lines */
{
  const t = S.fresh(T0), L2 = { toiler: { m: ["a", "b", "c"] } };
  say(L2, t, T0, "toiler", "m", {}, () => 0);
  const first = lastLine();
  ok(first && first.text === "a" && first.key === lineKey("toiler", "m", "a"), "what was just said, by its words");
  judge(t, T0, first, "snuff");
  let heard = new Set();
  for (let i = 0; i < 30; i++) heard.add(say(L2, t, T0 + i * 4 * D, "toiler", "m", {}, Math.random));
  ok(!heard.has("a") && heard.has("b") && heard.has("c"), "a snuffed line is never said again");
  judge(t, T0, { key: lineKey("toiler", "m", "b"), text: "b" }, "kindle");
  let b = 0;
  for (let i = 0; i < 400; i++) { t.said = {}; if (say(L2, t, T0, "toiler", "m") === "b") b++; }
  ok(b > 220 && b < 320, `a kindled line comes twice as often (${b} of 400)`);
  judge(t, T0, first, null);
  ok(!t.taste.snuffed[first.key] && t.taste.log.length === 3 && t.taste.log[0].verdict === null, "a verdict taken back; every verdict logged");
  ok(S.migrate({ v: 2, favour: 50, settings: {}, glosses: [] }, T0).taste.log.length === 0, "an older save gains an empty taste");
}

/* under glass */
{
  const glass = { docs: ["A"], threads: ["hand"], lifted: [] };
  const marks = [
    { doc: "A", threads: ["race"] },                       // a glassed paper's highlight in thread "race"
    { doc: "B", threads: ["race"] },                       // an open paper's, in the same thread
    { doc: "B", threads: ["sound"] },
    { doc: "C", threads: ["hand"] },
  ];
  let gt = glassedThreads(glass, marks);
  ok(gt.has("race") && gt.has("hand") && !gt.has("sound"), "a thread holding a glassed paper's highlight is under glass; one put there by hand too");
  ok(markGlassed(marks[0], glass, gt) && markGlassed(marks[1], glass, gt) && !markGlassed(marks[2], glass, gt) && markGlassed(marks[3], glass, gt),
    "glass spreads: the open paper's highlight in that thread is under glass too");
  ok(threadGlass("race", glass, marks) === "spread" && threadGlass("hand", glass, marks) === "hand" && threadGlass("sound", glass, marks) === "", "why a thread is under glass");
  glass.lifted.push("race");
  gt = glassedThreads(glass, marks);
  ok(!gt.has("race") && markGlassed(marks[0], glass, gt) && !markGlassed(marks[1], glass, gt) && threadGlass("race", glass, marks) === "lifted",
    "a lifted thread is open again; the glassed paper's own highlight stays under glass");
  ok(glossGlassed({ glass: true }, emptyGlass(), new Set()) && glossGlassed({ doc: "A" }, glass, gt) && !glossGlassed({ doc: "A", lifted: true }, glass, gt) &&
    !glossGlassed({ doc: "B" }, glass, gt) && glossGlassed({ doc: "B", threads: ["hand"] }, glass, gt),
    "a gloss: by hand, by its paper (unless lifted), by a glassed thread");
  ok(JSON.stringify(fitGlass({ docs: ["X"], threads: ["y"] })) === JSON.stringify({ docs: ["X"], threads: ["y"], lifted: [] }) &&
    fitGlass(null).lifted.length === 0, "an older veil is read as glass");
  const old = S.migrate({ v: 2, favour: 50, settings: {}, glosses: [{ text: "a", veiled: true }, { text: "b", veiled: false }] }, T0);
  ok(old.glosses[0].glass === true && !("veiled" in old.glosses[0]) && !old.glosses[1].glass && !("veiled" in old.glosses[1]), "a veiled gloss becomes glassed");
  ok(toggle(["x"], "x").length === 0 && toggle([], "x")[0] === "x", "glass goes on and off");
}

console.log(fails ? `${fails} FAILED` : "all passed");
process.exit(fails ? 1 : 0);
