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
// the moment has no lines or a field it needs is missing
export function say(lines, s, now, who, moment, fill = {}, rnd = Math.random) {
  const pool = lines?.[who]?.[moment];
  if (!pool || !pool.length) return null;
  const ok = pool.map((t, i) => ({ t, id: `${who}.${moment}.${i}` }))
    .filter(({ t }) => [...t.matchAll(/\{(\w+)\}/g)].every((m) => fill[m[1]] != null && fill[m[1]] !== ""));
  if (!ok.length) return null;
  const fresh = ok.filter(({ id }) => !(s.said[id] > now - NOREPEAT));
  const from = fresh.length ? fresh : [...ok].sort((a, b) => (s.said[a.id] || 0) - (s.said[b.id] || 0)).slice(0, 1);
  const c = from[Math.floor(rnd() * from.length)];
  s.said[c.id] = now;
  for (const [k, v] of Object.entries(s.said)) if (v < now - 30 * DAY) delete s.said[k];
  return c.t.replace(/\{(\w+)\}/g, (_, k) => String(fill[k]));
}
