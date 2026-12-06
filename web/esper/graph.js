// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the firmament. The owner's reading as a star chart: threads are stars, papers are points, a
// paper is tied to a thread by the highlights it lends it. The same shape the Obsidian vault takes (vault.js: a
// note per paper, a note per thread, the links between); the Hearth (hearth.js) may add faint lines it suggests.
// Pure: the graph and its layout; the drawing is in stars.js.

// {nodes: [{id, kind: "thread"|"paper", key, label, n, offered}], edges: [{a, b, kind: "lends"|"pair"|"faint", n, why}]}
// marks: the highlights (with doc, threads); docs: id -> {title, year}; glosses: soul's (offered, threads, doc);
// faint: [{a, b, why}] suggested lines, by node id ("t:name", "p:docId"), kept only if both ends are drawn
export function buildGraph({ marks = [], docs = new Map(), glosses = [], faint = [] }) {
  const nodes = new Map(), edges = new Map();
  const node = (id, kind, key, label) => nodes.get(id) || (nodes.set(id, { id, kind, key, label, n: 0, offered: false }), nodes.get(id));
  for (const m of marks) {
    const d = docs.get(m.doc) || {}, p = node(`p:${m.doc}`, "paper", m.doc, d.title || "untitled");
    p.n++;
    for (const t of m.threads || []) {
      const s = node(`t:${t}`, "thread", t, t);
      s.n++;
      const k = `p:${m.doc}|t:${t}`;
      const e = edges.get(k) || (edges.set(k, { a: `p:${m.doc}`, b: `t:${t}`, kind: "lends", n: 0 }), edges.get(k));
      e.n++;
    }
  }
  // what is on the altar glows: a thread with an offered gloss on it, a paper with one
  for (const g of glosses) if (g.offered) {
    for (const t of g.threads || []) if (nodes.has(`t:${t}`)) nodes.get(`t:${t}`).offered = true;
    if (g.doc && nodes.has(`p:${g.doc}`)) nodes.get(`p:${g.doc}`).offered = true;
  }
  // papers speaking to each other: two glosses on one thread, from two papers (the oracle's pairs)
  const byThread = new Map();
  for (const g of glosses) if (g.doc) for (const t of g.threads || []) { if (!byThread.has(t)) byThread.set(t, new Set()); byThread.get(t).add(g.doc); }
  for (const [t, ds] of byThread) {
    const list = [...ds].filter((d) => nodes.has(`p:${d}`)).sort();
    for (let i = 0; i < list.length; i++) for (let j = i + 1; j < list.length; j++) {
      const k = `p:${list[i]}|p:${list[j]}`;
      if (!edges.has(k)) edges.set(k, { a: `p:${list[i]}`, b: `p:${list[j]}`, kind: "pair", n: 1, why: t });
    }
  }
  for (const f of faint) if (nodes.has(f.a) && nodes.has(f.b) && f.a !== f.b) {
    const k = [f.a, f.b].sort().join("|");
    if (!edges.has(k)) edges.set(k, { a: f.a, b: f.b, kind: "faint", n: 1, why: f.why || "" });
  }
  return { nodes: [...nodes.values()], edges: [...edges.values()] };
}

// a seeded 0..1 source (the same chart each time for the same reading)
function rng(seed) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6d2b79f5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}
const hash = (s) => { let h = 2166136261; for (const c of s) h = Math.imul(h ^ c.charCodeAt(0), 16777619); return h >>> 0; };

// where each node sits: {id: [x, y]} in -1..1, threads drawn inward, papers around them. A force layout (springs on
// the lines, every node pushing the others away, a pull to the middle), seeded by the ids: stable as it grows
export function layout(graph, iters = 260) {
  const N = graph.nodes, idx = new Map(N.map((n, i) => [n.id, i]));
  if (!N.length) return {};
  const rnd = rng(hash(N.map((n) => n.id).sort().join("\n")));
  const x = new Float64Array(N.length), y = new Float64Array(N.length);
  N.forEach((n, i) => {
    const a = (hash(n.id) / 4294967296) * Math.PI * 2, r = n.kind === "thread" ? 0.3 + rnd() * 0.2 : 0.7 + rnd() * 0.3;
    x[i] = Math.cos(a) * r; y[i] = Math.sin(a) * r;
  });
  const E = graph.edges.map((e) => [idx.get(e.a), idx.get(e.b), e.kind === "lends" ? 1 : e.kind === "pair" ? 0.35 : 0.15]);
  const k = 0.9 / Math.sqrt(N.length + 1);
  for (let it = 0; it < iters; it++) {
    const t = 0.08 * (1 - it / iters) + 0.004, dx = new Float64Array(N.length), dy = new Float64Array(N.length);
    for (let i = 0; i < N.length; i++) for (let j = i + 1; j < N.length; j++) {
      let ux = x[i] - x[j], uy = y[i] - y[j], d2 = ux * ux + uy * uy;
      if (d2 < 1e-6) { ux = rnd() - 0.5; uy = rnd() - 0.5; d2 = 1e-4; }
      const f = (k * k) / d2;
      dx[i] += ux * f; dy[i] += uy * f; dx[j] -= ux * f; dy[j] -= uy * f;
    }
    for (const [i, j, w] of E) {
      const ux = x[i] - x[j], uy = y[i] - y[j], d = Math.sqrt(ux * ux + uy * uy) || 1e-3, f = (d * w) / k;
      dx[i] -= ux * f; dy[i] -= uy * f; dx[j] += ux * f; dy[j] += uy * f;
    }
    for (let i = 0; i < N.length; i++) {
      dx[i] -= x[i] * 0.6; dy[i] -= y[i] * 0.6;                                // (the pull to the middle)
      const m = Math.sqrt(dx[i] * dx[i] + dy[i] * dy[i]) || 1;
      x[i] += (dx[i] / m) * Math.min(m, t); y[i] += (dy[i] / m) * Math.min(m, t);
    }
  }
  let s = 1e-6;
  for (let i = 0; i < N.length; i++) s = Math.max(s, Math.abs(x[i]), Math.abs(y[i]));
  const out = {};
  N.forEach((n, i) => { out[n.id] = [x[i] / s, y[i] / s]; });
  return out;
}

// the node nearest a point (in the same units as pos), within r, or null
export function nearest(pos, px, py, r) {
  let best = null, bd = r * r;
  for (const [id, [x, y]] of Object.entries(pos)) { const d = (x - px) ** 2 + (y - py) ** 2; if (d <= bd) best = id, bd = d; }
  return best;
}
