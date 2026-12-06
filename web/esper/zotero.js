// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the owner's Zotero library over the Zotero Web API (api.zotero.org, v3; it allows any web page,
// CORS *). A key the owner makes on zotero.org (Settings > Security), kept only in this browser. The library synced
// in: collections, items, attachments, notes and annotations, then only what changed since (Last-Modified-Version).
// A PDF attachment's file fetched when opened. Highlights sent back as Zotero annotation items, as Zotero's own apps
// sync them (an item type the API docs do not describe yet: so its answer is shown as it is), or as a child note.
const API = "https://api.zotero.org";

export class ZoteroError extends Error {
  constructor(status, text) { super(status === 403 ? `the key was refused (403: ${text || "forbidden"})` : `${status}: ${text || "no answer"}`); this.status = status; }
}

export class Zotero {
  constructor(key, userID) { this.key = key; this.userID = userID; this.backoff = 0; }
  async req(path, { method = "GET", body, headers = {}, raw = false } = {}) {
    if (this.backoff > Date.now()) await new Promise((r) => setTimeout(r, this.backoff - Date.now()));
    const r = await fetch(API + path, {
      method, body: body === undefined ? undefined : typeof body === "string" ? body : JSON.stringify(body),
      headers: { "Zotero-API-Key": this.key, "Zotero-API-Version": "3", ...(body !== undefined ? { "Content-Type": "application/json" } : {}), ...headers },
    });
    const wait = Number(r.headers.get("Backoff") || r.headers.get("Retry-After") || 0);
    if (wait) this.backoff = Date.now() + wait * 1000;
    if (r.status === 429 && wait) return this.req(path, { method, body, headers, raw });
    if (!r.ok && r.status !== 304) throw new ZoteroError(r.status, (await r.text().catch(() => "")).slice(0, 300));
    return raw ? r : { status: r.status, version: Number(r.headers.get("Last-Modified-Version") || 0), total: Number(r.headers.get("Total-Results") || 0), data: r.status === 304 ? null : await r.json() };
  }
  // who the key belongs to, and what it may do: {userID, username, access}
  static async whoami(key) {
    const z = new Zotero(key, 0), r = await z.req("/keys/current");
    return r.data;
  }
  // everything since `since` (0: all), page by page: {version, collections, items, deleted}
  async changes(since, onProgress = () => {}) {
    const u = `/users/${this.userID}`, all = async (what) => {
      const out = [];
      let version = 0;
      for (let start = 0; ; start += 100) {
        const r = await this.req(`${u}/${what}?since=${since}&limit=100&start=${start}&includeTrashed=1`);
        version = version || r.version;
        out.push(...r.data.map((x) => x.data));
        onProgress(what, out.length, r.total);
        if (out.length >= r.total || !r.data.length) break;
      }
      return { out, version };
    };
    const cols = await all("collections"), items = await all("items");
    const del = since ? (await this.req(`${u}/deleted?since=${since}`)).data : { collections: [], items: [] };
    return { version: Math.max(cols.version, items.version), collections: cols.out, items: items.out, deleted: del };
  }
  // an attachment's file (Zotero's storage: the stored file; a linked file is not there)
  async file(key) {
    const r = await this.req(`/users/${this.userID}/items/${key}/file`, { raw: true });
    return new Uint8Array(await r.arrayBuffer());
  }
  // new items (annotations, notes): {successful: {i: item}, failed: {i: {code, message}}}
  async create(items) {
    const token = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, "0")).join("");
    return (await this.req(`/users/${this.userID}/items`, { method: "POST", body: items, headers: { "Zotero-Write-Token": token } })).data;
  }
  async update(item) {                                   // (an item as fetched: its key and version)
    return this.req(`/users/${this.userID}/items/${item.key}`, { method: "PATCH", body: item, headers: { "If-Unmodified-Since-Version": String(item.version) } });
  }
}

// a highlight (reader.js mark) as a Zotero annotation item on its PDF attachment
const pad = (n, w) => String(Math.max(0, Math.floor(n))).padStart(w, "0");
export function annotationOf(mark, attachmentKey) {
  const r0 = mark.rects[0] || [0, 0, 0, 0];
  return {
    itemType: "annotation", parentItem: attachmentKey, annotationType: mark.type === "image" ? "image" : "highlight",
    ...(mark.type === "image" ? {} : { annotationText: mark.text }),
    annotationComment: mark.comment || "", annotationColor: mark.color || "#ffd400",
    annotationPageLabel: String(mark.pageLabel || mark.page + 1),
    annotationSortIndex: `${pad(mark.page, 5)}|${pad(mark.offset || 0, 6)}|${pad((mark.pageHeight || 792) - r0[3], 5)}`,
    annotationPosition: JSON.stringify({ pageIndex: mark.page, rects: mark.rects.map((r) => r.map((v) => Math.round(v * 1000) / 1000)) }),
    tags: [{ tag: "esper" }, ...(mark.threads || []).map((t) => ({ tag: t }))],
  };
}
// the fallback: the highlights as one child note on the paper (HTML, as Zotero's notes are)
export function noteOf(marks, parentKey, title) {
  const esc = (t) => String(t).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
  const body = marks.map((m) => `<blockquote>${esc(m.type === "image" ? "[figure]" : m.text)}</blockquote><p>(p. ${esc(m.pageLabel || m.page + 1)})${m.comment ? ` ${esc(m.comment)}` : ""}</p>`).join("");
  return { itemType: "note", parentItem: parentKey, note: `<h1>ESPER: highlights in ${esc(title)}</h1>${body}`, tags: [{ tag: "esper" }] };
}

// an item's citation key: Zotero's own field, Better BibTeX's line in Extra, else first author + year + first word
export function citekey(it) {
  if (!it) return "";
  if (it.citationKey) return it.citationKey;
  const m = /^Citation Key:\s*(\S+)/m.exec(it.extra || "");
  if (m) return m[1];
  const who = (it.creators || [])[0], name = (who && (who.lastName || who.name)) || "anon";
  const year = (/\d{4}/.exec(it.date || "") || [""])[0], word = ((it.title || "").toLowerCase().match(/[a-z]{4,}/) || [""])[0];
  return `${name.toLowerCase().replace(/[^a-z]/g, "")}${year}${word}`;
}
export function authors(it) {
  const c = (it.creators || []).filter((x) => !x.creatorType || x.creatorType === "author" || x.creatorType === "editor");
  const n = (x) => x.lastName || x.name || "";
  return c.length > 2 ? `${n(c[0])} et al.` : c.map(n).join(" & ");
}
export const year = (it) => (/\d{4}/.exec(it.date || "") || [""])[0];
export const isPDF = (it) => it.itemType === "attachment" && (it.contentType === "application/pdf" || /\.pdf$/i.test(it.filename || ""));
export const stored = (it) => it.linkMode === "imported_file" || it.linkMode === "imported_url";   // (in Zotero's storage)
