// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: studying what was read. The Catechism's questions from the owner's own highlights (a gap to fill
// in a quote; "what did your note argue"), threads (a name laid on highlights across papers), the oracle's pairs
// (two glosses that share a thread), the reading streak. Pure: no page, no storage (app.js, codex.js use them).

const DAY = 864e5;
const STOP = new Set(("a an the and or but if of to in on at by for with from as is are was were be been being this that " +
  "these those it its into than then there their they them he she his her we our you your i not no so such which who whom " +
  "what when where how all any can could may might must should would will shall do does did has have had also more most " +
  "very just only one two about over under between through each other some same").split(" "));

// a word worth asking for: long, not a little word; rarer-looking words first (length, capitals, digits)
const worth = (w) => { const b = w.replace(/^[^\p{L}\p{N}]+|[^\p{L}\p{N}]+$/gu, ""); return STOP.has(b.toLowerCase()) || b.length < 4 ? 0 : b.length + (/^\p{Lu}/u.test(b) ? 2 : 0) + (/\d/.test(b) ? 1 : 0); };

// a quote with a gap: {before, answer, after}; the gap one word (or two that belong together), seeded so the same
// card asks the same gap until it is answered. null if the quote is too short to ask
export function cloze(text, seed = 0) {
  const words = String(text || "").split(/\s+/).filter(Boolean);
  if (words.length < 6) return null;
  const scored = words.map((w, i) => ({ i, s: worth(w) })).filter((x) => x.s > 0).sort((a, b) => b.s - a.s || a.i - b.i);
  if (!scored.length) return null;
  const top = scored.slice(0, Math.min(4, scored.length)), pick = top[Math.abs(seed) % top.length];
  let from = pick.i, to = pick.i + 1;
  if (worth(words[to] || "") > 5 && to - from < 2) to++;             // (a phrase: "symbolic violence")
  const strip = (w) => w.replace(/[^\p{L}\p{N}'’-]+$/u, ""), tail = words[to - 1].slice(strip(words[to - 1]).length);
  const lead = /^[^\p{L}\p{N}]+/u.exec(words[from])?.[0] || "";
  const answer = words.slice(from, to).join(" ").slice(lead.length);
  return {
    before: words.slice(0, from).join(" ") + (from ? " " : "") + lead,
    answer: answer.slice(0, answer.length - tail.length),
    after: tail + (to < words.length ? " " : "") + words.slice(to).join(" "),
  };
}

// a guess near enough: case, accents and punctuation aside, a slip or so (one in four letters)
const fold = (s) => String(s || "").normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase().replace(/[^\p{L}\p{N}]+/gu, " ").trim();
export function near(guess, answer) {
  const a = fold(guess), b = fold(answer);
  if (!a || !b) return false;
  if (a === b) return true;
  const d = lev(a, b);
  return d <= Math.max(1, Math.floor(b.length / 4));
}
function lev(a, b) {
  let p = Array.from({ length: b.length + 1 }, (_, j) => j);
  for (let i = 1; i <= a.length; i++) {
    const q = [i];
    for (let j = 1; j <= b.length; j++) q[j] = Math.min(p[j] + 1, q[j - 1] + 1, p[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1));
    p = q;
  }
  return p[b.length];
}

// what the Catechism asks of a card. A gloss (gloss = true): with a quote it takes turns, its note then a gap in
// its quote; without one, its note ("gloss"). A highlight with no note: a gap in it. kind: "gloss" | "note" | "cloze"
export function askOf(card, gloss) {
  if (!gloss) { const c = cloze(card.text, seedOf(card)); return c ? { kind: "cloze", cloze: c } : null; }
  if (!card.quote) return { kind: "gloss" };
  const c = cloze(card.quote, seedOf(card));
  return (card.box || 0) % 2 === 1 && c ? { kind: "cloze", cloze: c } : { kind: "note" };
}
const seedOf = (c) => { let h = (c.box || 0) * 7; for (const ch of String(c.id || "")) h = (h * 31 + ch.charCodeAt(0)) | 0; return h; };

// a highlight that may be asked: one made here, with no note (a note makes it a gloss, asked as one), long enough
export const highlightAskable = (m) => !m.fromZotero && !m.comment && m.type !== "image" && (m.text || "").split(/\s+/).length >= 6;
export const dueOf = (m) => m.due ?? (m.created || 0) + DAY;

/* ------------------------------------------------ threads */
// a thread's name as kept: lower case, single spaces, no more than 40 letters
export const threadName = (s) => String(s || "").toLowerCase().replace(/[#,]/g, " ").replace(/\s+/g, " ").trim().slice(0, 40);
// every thread and its highlights: [{name, marks}] the most used first
export function threadsOf(marks) {
  const by = new Map();
  for (const m of marks) for (const t of m.threads || []) { if (!by.has(t)) by.set(t, []); by.get(t).push(m); }
  return [...by].map(([name, ms]) => ({ name, marks: ms })).sort((a, b) => b.marks.length - a.marks.length || a.name.localeCompare(b.name));
}
// a thread as Markdown: its highlights by paper (docs: id -> {title, author, year, cite})
export function threadMarkdown(name, marks, docs) {
  const by = new Map();
  for (const m of marks) { if (!by.has(m.doc)) by.set(m.doc, []); by.get(m.doc).push(m); }
  let md = `# ${name}\n\nA thread from ESPER: ${marks.length} highlight${marks.length === 1 ? "" : "s"} across ${by.size} paper${by.size === 1 ? "" : "s"}.\n`;
  for (const [id, ms] of by) {
    const d = docs.get(id) || { title: "untitled" };
    md += `\n## ${d.title}\n\n${[d.author, d.year].filter(Boolean).join(", ")}${d.cite ? ` [@${d.cite}]` : ""}\n`;
    for (const m of ms.sort((a, b) => a.page - b.page)) {
      const p = m.pageLabel || m.page + 1;
      md += m.type === "image" ? `\n> [figure, p. ${p}]${d.cite ? ` [@${d.cite}, ${p}]` : ""}\n` : `\n> ${m.text}\n> (p. ${p})${d.cite ? ` [@${d.cite}, ${p}]` : ""}\n`;
      if (m.comment) md += `\n${m.comment}\n`;
    }
  }
  return md;
}
// the oracle's pair: two glosses on different papers that share a thread, {a, b, thread}, or null
export function pairOf(glosses, rnd = Math.random) {
  const by = new Map();
  for (const g of glosses) for (const t of g.threads || []) { if (!by.has(t)) by.set(t, []); by.get(t).push(g); }
  const pairs = [];
  for (const [t, gs] of by) for (let i = 0; i < gs.length; i++) for (let j = i + 1; j < gs.length; j++)
    if ((gs[i].doc || gs[i].title) !== (gs[j].doc || gs[j].title)) pairs.push({ a: gs[i], b: gs[j], thread: t });
  return pairs.length ? pairs[Math.floor(rnd() * pairs.length)] : null;
}
// a short line out of a gloss (its first sentence that fits), for the oracle
export function sentenceOf(text, max = 90) {
  const s = String(text || "").split(/(?<=[.!?])\s+/).map((x) => x.trim()).find((x) => x.length > 8 && x.length <= max);
  if (s) return s.replace(/^\w/, (c) => c.toUpperCase());
  const t = String(text || "").trim();
  return t.length > 8 ? (t.length <= max ? t : t.slice(0, t.lastIndexOf(" ", max - 1)) + "…") : "";
}

/* ------------------------------------------------ under glass */
// What may be studied but must never shape the minds (MINDS.md §4): its notes, highlights, search, Catechism and the
// owner's vault work as ever, and the owner may ask for help with it (a gist), but nothing of it becomes the minds'
// material: no oracle pairs, no faint lines, no night, no doctrine, no lyrics. Kept in the codex's zmeta "glass":
// {docs, threads, lifted}; a gloss by itself: g.glass, and g.lifted (open, though its paper is under glass).
// Glass spreads: a thread holding a highlight from a glassed paper is under glass, unless the owner lifted it.
export const emptyGlass = () => ({ docs: [], threads: [], lifted: [] });
export function fitGlass(g) {                           // (an older veil {docs, threads} becomes glass)
  const e = emptyGlass();
  return g && typeof g === "object" ? { docs: [...(g.docs || [])], threads: [...(g.threads || [])], lifted: [...(g.lifted || [])] } : e;
}
// the threads under glass: put there by hand, or drawing on a glassed paper (and not lifted)
export function glassedThreads(glass, marks) {
  const out = new Set(glass.threads);
  for (const m of marks) if (glass.docs.includes(m.doc)) for (const t of m.threads || []) if (!glass.lifted.includes(t)) out.add(t);
  return out;
}
// why a thread is under glass: "hand", "spread" (a glassed paper's highlight in it), "lifted" (spread, but lifted), or ""
export function threadGlass(name, glass, marks) {
  if (glass.threads.includes(name)) return "hand";
  const spread = marks.some((m) => glass.docs.includes(m.doc) && (m.threads || []).includes(name));
  return spread ? (glass.lifted.includes(name) ? "lifted" : "spread") : "";
}
export function markGlassed(m, glass, gt) { return glass.docs.includes(m.doc) || (m.threads || []).some((t) => gt.has(t)); }
export function glossGlassed(g, glass, gt) {
  return !!g.glass || (!!g.doc && glass.docs.includes(g.doc) && !g.lifted) || (g.threads || []).some((t) => gt.has(t));
}
export function toggle(list, x) { return list.includes(x) ? list.filter((y) => y !== x) : [...list, x]; }

/* ------------------------------------------------ the streak */
// days in a row with a Reading of five minutes or more, to today (or to yesterday: today is not over), and the last
// seven days (oldest first) as true/false. readings: [{start, mins}]; days are the phone's own
export function streak(readings, now) {
  const dayOf = (t) => { const d = new Date(t); return new Date(d.getFullYear(), d.getMonth(), d.getDate()).getTime(); };
  const days = new Set(readings.filter((r) => r.mins >= 5).map((r) => dayOf(r.start)));
  const today = dayOf(now), back = (t, n) => { const d = new Date(t); d.setDate(d.getDate() - n); return d.getTime(); };
  let n = 0, d = days.has(today) ? today : back(today, 1);
  while (days.has(d)) { n++; d = back(d, 1); }
  const week = [];
  for (let k = 6; k >= 0; k--) week.push(days.has(back(today, k)));
  return { days: n, today: days.has(today), week };
}
