// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the two voices. Lines live in lines.json (edit it to change how they talk); a line is filled in
// with the owner's own things ({title} {author} {key} {mins} {thing} {room} {doing}) and not said again for a few days.
const DAY = 24 * 3600e3, NOREPEAT = 3 * DAY;

export async function loadLines(url = new URL("./lines.json", import.meta.url)) {
  const r = await fetch(url);
  if (!r.ok) throw new Error("The lines did not load");
  return r.json();
}

// a line for this moment: one not said lately if there is one (else the one said longest ago), filled in; null when
// the moment has no lines or a field it needs is missing. Her taste (s.taste, taught by the owner): a snuffed line
// is never said again, a kindled one is twice as likely. lastLine(): what was just said, to be kindled or snuffed
let last = null;
export const lineKey = (who, moment, t) => `${who}.${moment}:${t}`;   // (by its words, not its place in the file)
export const lastLine = () => last;
export function say(lines, s, now, who, moment, fill = {}, rnd = Math.random) {
  last = null;
  const pool = lines?.[who]?.[moment];
  if (!pool || !pool.length) return null;
  const taste = s.taste || { kindled: {}, snuffed: {} };
  const ok = pool.map((t, i) => ({ t, id: `${who}.${moment}.${i}`, key: lineKey(who, moment, t) }))
    .filter(({ key }) => !taste.snuffed?.[key])
    .filter(({ t }) => [...t.matchAll(/\{(\w+)\}/g)].every((m) => fill[m[1]] != null && fill[m[1]] !== ""));
  if (!ok.length) return null;
  const fresh = ok.filter(({ id }) => !(s.said[id] > now - NOREPEAT));
  const from = fresh.length ? fresh : [...ok].sort((a, b) => (s.said[a.id] || 0) - (s.said[b.id] || 0)).slice(0, 1);
  const weighted = from.flatMap((c) => (taste.kindled?.[c.key] ? [c, c] : [c]));
  const c = weighted[Math.floor(rnd() * weighted.length)];
  s.said[c.id] = now;
  for (const [k, v] of Object.entries(s.said)) if (v < now - 30 * DAY) delete s.said[k];
  const text = c.t.replace(/\{(\w+)\}/g, (_, k) => String(fill[k]));
  last = { key: c.key, text, who, moment };
  return text;
}
// the owner's verdict on a line said: "kindle", "snuff", or null (taken back). Every verdict is logged: her taste,
// and later the examples her voice is tuned on
export function judge(s, now, said, verdict) {
  s.taste ||= { kindled: {}, snuffed: {}, log: [] };
  delete s.taste.kindled[said.key]; delete s.taste.snuffed[said.key];
  if (verdict === "kindle") s.taste.kindled[said.key] = now;
  if (verdict === "snuff") s.taste.snuffed[said.key] = now;
  s.taste.log.unshift({ at: now, key: said.key, text: said.text, verdict });
  s.taste.log.length = Math.min(s.taste.log.length, 1000);
  return s.taste;
}
