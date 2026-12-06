// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the Toiler's needs and the goddess's favour (the design: "ESPER: the little goddess"). Pure rules,
// no page: the state is one plain object, kept by library.js (soulStore), versioned and migrated forward, so an update
// of the app never loses her. Time comes in as an argument (ms), so the workshop can move it and the tests can too.
//
// The owner tends the Toiler; the Toiler tends the goddess. Four needs, 0..100, each filled by a rite and fading over
// about a day: presence (the Reading), delight (the Offering), memory (the Gloss, the Catechism), rest (Vespers). The
// goddess's favour follows the needs' mean, slowly. Nothing dies: long neglect only makes her distant, then dormant.
export const SAVE_VERSION = 1;
export const NEEDS = ["presence", "delight", "memory", "rest"];
const HOUR = 3600e3, DAY = 24 * HOUR;
export const FADE_PER_HOUR = 100 / 26;               // (a full need is empty a little after a day)
export const DISTANT_AFTER = 2 * DAY, DORMANT_AFTER = 5 * DAY;
export const CATECHISM_DAYS = [1, 3, 7, 21, 60];     // a gloss asked again after these, as it is known better

export function fresh(now) {
  return {
    v: SAVE_VERSION, born: now, last: now, lastRite: now, away: false,
    needs: { presence: 60, delight: 60, memory: 60, rest: 60 },
    favour: 40,
    settings: { theme: 0, chat: "present", silence: false, reading: 25, quiet: [23, 8] },
    glosses: [],             // {id, title, author, text, created, box, due, offered}
    vespers: [],             // {at, done, tomorrow}
    readings: [],            // {start, mins, done}
    offerings: [],           // {at, notes, secs, key}
    reading: null,           // the Reading under way: {start, mins}
    said: {},                // line ids said lately -> when (no repeats within a window)
    log: [],                 // the last few things that happened, for the altar: {at, what}
  };
}

// a save from an older version brought forward (each step one version); unknown fields kept
export function migrate(s, now) {
  if (!s || typeof s !== "object") return fresh(now);
  const base = fresh(now);
  for (const k of Object.keys(base)) if (!(k in s)) s[k] = base[k];
  for (const k of Object.keys(base.settings)) if (!(k in s.settings)) s.settings[k] = base.settings[k];
  for (const k of NEEDS) if (typeof s.needs[k] !== "number") s.needs[k] = 50;
  // (version 1 is the first: later versions add their steps here, e.g. if (s.v < 2) { …; s.v = 2; })
  s.v = SAVE_VERSION;
  return s;
}

const clamp = (v) => Math.max(0, Math.min(100, v));
const mean = (s) => NEEDS.reduce((a, k) => a + s.needs[k], 0) / NEEDS.length;

// time passes: needs fade (not while away), favour drifts toward the needs' mean (a quarter of the gap a day)
export function advance(s, now) {
  const dt = Math.max(0, now - s.last);
  if (dt && !s.away) {
    const h = dt / HOUR;
    for (const k of NEEDS) s.needs[k] = clamp(s.needs[k] - FADE_PER_HOUR * h);
    const m = mean(s), keep = Math.pow(0.75, dt / DAY);
    s.favour = clamp(m + (s.favour - m) * keep);
  }
  s.last = now;
  return s;
}

export function mood(s, now) {
  if (s.away) return "away";
  const since = now - s.lastRite;
  if (since >= DORMANT_AFTER) return "dormant";
  if (since >= DISTANT_AFTER) return "distant";
  return mean(s) >= 70 ? "radiant" : "present";
}
export const neediest = (s) => NEEDS.reduce((a, k) => (s.needs[k] < s.needs[a] ? k : a), NEEDS[0]);

function rite(s, now, need, amount, what) {
  advance(s, now);
  const woke = mood(s, now) === "dormant" || mood(s, now) === "distant";
  s.needs[need] = clamp(s.needs[need] + amount);
  s.favour = clamp(s.favour + amount / 6);
  s.lastRite = now;
  s.log.unshift({ at: now, what });
  s.log.length = Math.min(s.log.length, 20);
  return woke;
}

// The Reading: begun, then finished (or ended early: five minutes or more still count, by the minute)
export function startReading(s, now, mins) { s.reading = { start: now, mins }; }
export function readingLeft(s, now) { return s.reading ? s.reading.start + s.reading.mins * 60e3 - now : 0; }
export function endReading(s, now) {
  const r = s.reading;
  if (!r) return null;
  s.reading = null;
  const done = Math.min(r.mins, Math.floor((now - r.start) / 60e3));
  s.readings.unshift({ start: r.start, mins: done });
  s.readings.length = Math.min(s.readings.length, 200);
  if (done < 5) return { done, counted: false, woke: false };
  const woke = rite(s, now, "presence", Math.min(70, 70 * done / 25), `read for ${done} min`);
  return { done, counted: true, woke };
}

// The Gloss: the owner's own words on what they read. offered: laid on the altar (only then lyric material)
export function addGloss(s, now, { title, author = "", text, offered = false, ...extra }) {   // extra: quote, page, doc, cite, mark
  const g = { id: `g${now.toString(36)}${Math.floor(Math.random() * 1296).toString(36)}`, title: title.trim(), author: author.trim(),
    text: text.trim(), created: now, box: 0, due: now + CATECHISM_DAYS[0] * DAY, offered, ...extra };
  s.glosses.unshift(g);
  const woke = rite(s, now, "memory", 30, `glossed ${g.title}`);
  return { g, woke };
}
export const glossDue = (s, now) => s.glosses.filter((g) => g.due <= now).sort((a, b) => a.due - b.due)[0] || null;

// The Catechism: asked about a gloss (or a highlight: study.js), the owner answers from memory, then says how well
// they knew it. A card (anything with box, due) asked again after CATECHISM_DAYS[box]
export function schedule(card, now, how) {                 // how: "yes" | "kinda" | "no"
  card.box = how === "yes" ? Math.min((card.box || 0) + 1, CATECHISM_DAYS.length - 1) : how === "kinda" ? card.box || 0 : 0;
  card.due = now + CATECHISM_DAYS[card.box] * DAY;
  return card;
}
export function answerCatechism(s, now, id, how) {
  const g = s.glosses.find((x) => x.id === id);
  if (!g) return null;
  schedule(g, now, how);
  const woke = rite(s, now, "memory", how === "no" ? 10 : 20, `remembered ${g.title}`);
  return { g, woke };
}
// a highlight (a mark, kept by the codex) asked: its schedule on it, her memory fed a little less than for a gloss
export function answerHighlight(s, now, mark, how, title = "a paper") {
  schedule(mark, now, how);
  const woke = rite(s, now, "memory", how === "no" ? 6 : 12, `remembered a line of ${title}`);
  return { mark, woke };
}

// The Offering: what the owner played her (notes counted on the link), its length, the key it seemed to be in
export function offering(s, now, { notes, secs, key }) {
  s.offerings.unshift({ at: now, notes, secs, key });
  s.offerings.length = Math.min(s.offerings.length, 200);
  if (notes < 8 || secs < 20) return { counted: false, woke: false };
  const woke = rite(s, now, "delight", Math.min(70, notes / 3 + secs / 6), `played ${key || "for her"}`);
  return { counted: true, woke };
}

// Vespers: what got done, one thing for tomorrow
export function vespers(s, now, { done, tomorrow }) {
  s.vespers.unshift({ at: now, done: done.trim(), tomorrow: tomorrow.trim() });
  s.vespers.length = Math.min(s.vespers.length, 400);
  const woke = rite(s, now, "rest", 100, "kept vespers");
  return { woke };
}
export function tomorrowsThing(s, now) {
  const v = s.vespers[0];
  return v && v.tomorrow && now - v.at < 36 * HOUR && new Date(v.at).toDateString() !== new Date(now).toDateString() ? v.tomorrow : null;
}

// where she is and what she does (rooms and activities as toiler.js names them), by the moment and her mood
export function place(s, now, rnd = Math.random) {
  const m = mood(s, now), hour = new Date(now).getHours();
  if (s.reading) return pick([[2, 0], [2, 1]], rnd);
  if (m === "away") return [4, 0];
  if (m === "dormant") return [10, 3];
  if (m === "distant") return pick([[4, 1], [7, 2], [7, 0], [10, 0]], rnd);
  if (hour >= 1 && hour < 7) return pick([[4, 0], [4, 0], [10, 3]], rnd);
  const need = neediest(s);
  if (s.needs[need] < 35) {                          // she hints at what she lacks
    if (need === "delight") return pick([[3, 2], [7, 0]], rnd);
    if (need === "presence") return pick([[2, 2], [0, 2]], rnd);
    if (need === "memory") return pick([[2, 0], [0, 0]], rnd);
    return pick([[4, 1], [6, 0], [1, 2]], rnd);
  }
  return null;                                       // (anything: toiler.js picks by its weights)
}
const pick = (xs, rnd) => xs[Math.floor(rnd() * xs.length)];

// a tiny key finder for the Offering: the pitch classes played, against major and minor profiles (Krumhansl)
const MAJ = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88];
const MIN = [6.33, 2.68, 3.52, 5.38, 2.6, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17];
const NAMES = ["c", "c#", "d", "eb", "e", "f", "f#", "g", "ab", "a", "bb", "b"];
export function guessKey(hist) {
  const tot = hist.reduce((a, b) => a + b, 0);
  if (tot < 8) return null;
  let best = null, bs = -Infinity;
  for (let r = 0; r < 12; r++)
    for (const [prof, q] of [[MAJ, "major"], [MIN, "minor"]]) {
      let sc = 0;
      for (let i = 0; i < 12; i++) sc += prof[i] * hist[(i + r) % 12];
      if (sc > bs) bs = sc, best = `${NAMES[r]} ${q}`;
    }
  return best;
}
