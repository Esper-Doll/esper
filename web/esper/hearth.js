// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the Hearth, the owner's own PC at home, reached over their private network (Tailscale): PDFs
// from Zotero desktop's storage, the Obsidian vault's ESPER/ folder written, their own language model asked set
// questions. The phone's half; the PC's half follows HEARTH.md. Nothing here works until the owner pairs a Hearth
// (an https address and a secret, kept on this device); everything here is optional and fails quietly to the rest.
const KEY = "esper.hearth";
export const JOBS = ["faint", "gist"];                     // the questions the phone may put to the model (HEARTH.md)

export class HearthError extends Error {
  constructor(message, status = 0) { super(message); this.status = status; }
}

// an address the app may use: https (the app is served over https and may only call https), or this computer's own
// (for trying a Hearth out); no path, no query, no credentials in it
export function checkUrl(s) {
  let u;
  try { u = new URL(String(s || "").trim()); } catch { throw new HearthError("That isn't an address. It looks like https://your-pc.your-tailnet.ts.net"); }
  const local = u.hostname === "localhost" || u.hostname === "127.0.0.1";
  if (u.protocol !== "https:" && !(local && u.protocol === "http:")) throw new HearthError("The address must start with https:// (Tailscale gives your PC one).");
  if (u.username || u.password) throw new HearthError("Leave the name and password out of the address: the secret goes in its own box.");
  return u.origin;
}

export class Hearth {
  static load() { try { const c = JSON.parse(localStorage.getItem(KEY) || "null"); return c?.url && c?.secret ? new Hearth(c) : null; } catch { return null; } }
  static forget() { localStorage.removeItem(KEY); }
  constructor({ url, secret, can = [], name = "", model = "", fetchFn = null }) {
    this.url = checkUrl(url); this.secret = String(secret || ""); this.info = { can, name, model };
    this.fetch = fetchFn || ((...a) => fetch(...a));
  }
  save() { localStorage.setItem(KEY, JSON.stringify({ url: this.url, secret: this.secret, ...this.info })); }
  can(what) { return this.info.can.includes(what); }
  async req(path, { method = "GET", body, raw = false, timeout = 20000 } = {}) {
    const ctl = new AbortController(), t = setTimeout(() => ctl.abort(), timeout);
    let r;
    try {
      r = await this.fetch(this.url + path, {
        method, signal: ctl.signal, cache: "no-store", credentials: "omit", referrerPolicy: "no-referrer",
        headers: { Authorization: `Bearer ${this.secret}`, ...(body ? { "Content-Type": "application/json" } : {}) },
        body: body ? JSON.stringify(body) : undefined,
      });
    } catch (e) {
      throw new HearthError(e?.name === "AbortError" ? "Your PC took too long to answer." : "Can't reach your PC. Is it on, and is Tailscale on on this device?");
    } finally { clearTimeout(t); }
    if (r.status === 401 || r.status === 403) throw new HearthError("Your PC refused the pairing secret.", r.status);
    if (!r.ok) { let m = ""; try { m = (await r.json()).error || ""; } catch { /* (no reason given) */ } throw new HearthError(`Your PC said no (${r.status}${m ? `: ${m}` : ""}).`, r.status); }
    return raw ? r : r.json();
  }
  // who it is and what it can do: {name, version, can: ["pdf", "vault", "llm"], model}
  async hello() {
    const h = await this.req("/hearth", { timeout: 8000 });
    if (h?.hearth !== 1) throw new HearthError("Something answered, but it isn't a Hearth.");
    this.info = { can: (h.can || []).filter((x) => ["pdf", "vault", "llm"].includes(x)), name: String(h.name || "your PC").slice(0, 40), model: String(h.model || "").slice(0, 60) };
    return this.info;
  }
  // a Zotero attachment's PDF, from the PC's Zotero (stored or linked): bytes
  async pdf(attKey) {
    if (!/^[A-Z0-9]{8}$/.test(attKey)) throw new HearthError("Not a Zotero attachment key.");
    const r = await this.req(`/pdf/${attKey}`, { raw: true, timeout: 120000 });
    const b = new Uint8Array(await r.arrayBuffer());
    if (b.length < 5 || String.fromCharCode(...b.slice(0, 5)) !== "%PDF-") throw new HearthError("What came back isn't a PDF.");
    return b;
  }
  // the vault's ESPER/ folder, written whole: files [{path, text} | {path, bytes}] (every path under ESPER/)
  async putVault(files) {
    for (const f of files) if (!/^ESPER\/[^\0]*$/.test(f.path) || f.path.split("/").some((p) => p === ".." || p === "." || !p)) throw new HearthError(`Not a vault path: ${f.path}`);
    const body = { files: files.map((f) => (f.bytes ? { path: f.path, base64: b64(f.bytes) } : { path: f.path, text: f.text })) };
    return this.req("/vault", { method: "PUT", body, timeout: 60000 });
  }
  // a set question to the model (JOBS): its answer, as data (checked by whoever asked)
  async ask(job, input) {
    if (!JOBS.includes(job)) throw new HearthError(`Not a question the Hearth is asked: ${job}`);
    return this.req(`/llm/${job}`, { method: "POST", body: input, timeout: 180000 });
  }
}
function b64(bytes) { let s = ""; for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000)); return btoa(s); }

// the model's faint lines, kept only where both ends are on the chart and the reason is short text
export function faintFrom(answer, graph, max = 12) {
  const ids = new Set(graph.nodes.map((n) => n.id)), out = [];
  for (const l of Array.isArray(answer?.lines) ? answer.lines : []) {
    if (typeof l?.a !== "string" || typeof l?.b !== "string" || !ids.has(l.a) || !ids.has(l.b) || l.a === l.b) continue;
    out.push({ a: l.a, b: l.b, why: String(l.why || "").replace(/\s+/g, " ").slice(0, 160) });
    if (out.length >= max) break;
  }
  return out;
}
// what the model is shown for faint lines: the chart's nodes and a few quotes each (never the whole library)
export function faintInput(graph, marks, docs, perNode = 4) {
  const quotes = (ms) => ms.filter((m) => m.type !== "image" && m.text).slice(0, perNode).map((m) => ({ quote: m.text.slice(0, 300), note: (m.comment || "").slice(0, 300) }));
  return {
    threads: graph.nodes.filter((n) => n.kind === "thread").map((n) => ({ id: n.id, name: n.label, highlights: quotes(marks.filter((m) => (m.threads || []).includes(n.key))) })),
    papers: graph.nodes.filter((n) => n.kind === "paper").map((n) => { const d = docs.get(n.key) || {}; return { id: n.id, title: n.label, author: d.author || "", year: d.year || "", highlights: quotes(marks.filter((m) => m.doc === n.key)) }; }),
    existing: graph.edges.filter((e) => e.kind !== "faint").map((e) => [e.a, e.b]),
  };
}
