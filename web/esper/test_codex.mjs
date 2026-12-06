// SPDX-License-Identifier: GPL-3.0-only
// The CODEX's pure parts: highlights' lines (reader.js lineRects), Zotero's shapes (zotero.js annotationOf, noteOf,
// citekey), and the client against a pretend api.zotero.org (paging, since, deleted, the write token). node test_codex.mjs
globalThis.IntersectionObserver ||= class { observe() {} disconnect() {} };
const { lineRects } = await import("./reader.js");
const Z = await import("./zotero.js");

let fails = 0;
const check = (name, ok, note = "") => { console.log(`${ok ? "PASS" : "FAIL"}  ${name}${note ? "  -- " + note : ""}`); if (!ok) fails++; };

// two words on one line and a line below: two rects, top line first
const L = lineRects([[100, 700, 150, 712], [152, 699.5, 220, 712.5], [72, 686, 140, 698]]);
check("lineRects: one rect a line, top first", L.length === 2 && L[0][0] === 100 && L[0][2] === 220 && L[1][0] === 72, JSON.stringify(L));

const mark = { page: 2, pageLabel: "7", pageHeight: 792, rects: [[91.83, 676.03, 414.1, 688.31]], text: "a quote", comment: "mine", color: "#e56eee", offset: 111 };
const a = Z.annotationOf(mark, "ATT00001");
const pos = JSON.parse(a.annotationPosition);
check("annotation: a highlight on its attachment", a.itemType === "annotation" && a.parentItem === "ATT00001" && a.annotationType === "highlight");
check("annotation: sort index page|offset|top", a.annotationSortIndex === "00002|000111|00103", a.annotationSortIndex);
check("annotation: position in PDF points", pos.pageIndex === 2 && pos.rects[0][0] === 91.83 && pos.rects[0][3] === 688.31);
check("annotation: label, text, comment, colour", a.annotationPageLabel === "7" && a.annotationText === "a quote" && a.annotationComment === "mine" && a.annotationColor === "#e56eee");
const n = Z.noteOf([mark, { ...mark, text: "<b>&", comment: "" }], "PARENT01", "A & B");
check("note: escaped, on the paper", n.parentItem === "PARENT01" && n.note.includes("&lt;b&gt;&amp;") && n.note.includes("A &amp; B") && n.note.includes("(p. 7)"));

check("citekey: Zotero's own", Z.citekey({ citationKey: "berger1972" }) === "berger1972");
check("citekey: Better BibTeX's line", Z.citekey({ extra: "foo\nCitation Key: haraway1988situated\n" }) === "haraway1988situated");
check("citekey: made", Z.citekey({ creators: [{ lastName: "Berger" }], date: "1972-01-01", title: "Ways of Seeing" }) === "berger1972ways");
check("authors: et al.", Z.authors({ creators: [{ lastName: "A" }, { lastName: "B" }, { lastName: "C" }] }) === "A et al.");

// a pretend api.zotero.org: 230 items, so three pages; the key and the version header checked
const items = Array.from({ length: 230 }, (_, i) => ({ key: `K${i}`, version: 5, data: { key: `K${i}`, itemType: "book", title: `t${i}` } }));
const seen = [];
globalThis.fetch = async (url, o) => {
  const u = new URL(url), h = o.headers;
  seen.push({ path: u.pathname + u.search, h, method: o.method, body: o.body });
  const hdr = (v, t) => new Headers({ "Last-Modified-Version": String(v), "Total-Results": String(t) });
  if (h["Zotero-API-Key"] !== "k3y" || h["Zotero-API-Version"] !== "3") return new Response("bad key", { status: 403 });
  if (u.pathname === "/keys/current") return new Response(JSON.stringify({ userID: 42, username: "her", access: { user: { library: true, write: true } } }), { status: 200 });
  if (u.pathname.endsWith("/collections")) return new Response("[]", { status: 200, headers: hdr(9, 0) });
  if (u.pathname.endsWith("/items") && o.method === "POST") return new Response(JSON.stringify({ successful: { 0: { key: "NEW1", version: 10 } }, failed: {} }), { status: 200 });
  if (u.pathname.endsWith("/items")) {
    const start = Number(u.searchParams.get("start")), lim = Number(u.searchParams.get("limit"));
    return new Response(JSON.stringify(items.slice(start, start + lim)), { status: 200, headers: hdr(9, items.length) });
  }
  if (u.pathname.endsWith("/deleted")) return new Response(JSON.stringify({ items: ["K3"], collections: [] }), { status: 200, headers: hdr(9, 0) });
  return new Response("?", { status: 404 });
};
const who = await Z.Zotero.whoami("k3y");
check("whoami: the key's owner", who.userID === 42 && who.access.user.write);
const z = new Z.Zotero("k3y", 42), ch = await z.changes(0);
check("sync: every page, the version", ch.items.length === 230 && ch.version === 9 && seen.filter((s) => s.path.includes("/items?")).length === 3, `${ch.items.length} items, v${ch.version}`);
const ch2 = await z.changes(9);
check("sync since: the deleted asked too", ch2.deleted.items[0] === "K3" && seen.some((s) => s.path.startsWith("/users/42/deleted?since=9")));
const r = await z.create([a]);
const post = seen.at(-1);
check("create: POSTed with a write token, as JSON", post.method === "POST" && /^[0-9a-f]{32}$/.test(post.h["Zotero-Write-Token"]) && JSON.parse(post.body)[0].itemType === "annotation" && r.successful[0].key === "NEW1");
let refused = null;
try { await new Z.Zotero("wrong", 42).changes(0); } catch (e) { refused = e; }
check("a bad key: an error with its status", refused && refused.status === 403);

// the reader's search, its sharpness, a paper's page
{
  const R = await import("./reader.js"), P = await import("./paper.js");
  check("density: the screen's own when it fits", R.density(400, 520, 3) === 3);
  const d = R.density(2000, 2600, 3);
  check("density: less when a page would be too many pixels", d < 3 && 2000 * 2600 * d * d <= 10e6 + 1, d.toFixed(2));
  const items = [{ str: "The Goddess", transform: [10, 0, 0, 10, 100, 700], width: 55, height: 10 }, { str: "asks for very little", transform: [10, 0, 0, 10, 160, 700], width: 90, height: 10, hasEOL: true }, { str: "goddess again", transform: [10, 0, 0, 10, 100, 680], width: 60, height: 10 }];
  const t = R.pageText(items), f = R.findIn(t, "goddess");
  check("search: every place, any case", f.length === 2 && f[0].from === 4 && f[1].from === t.at[2]);
  check("search: across items, spaces folded", R.findIn(t, "goddess   asks").length === 1);
  check("search: too short is nothing", R.findIn(t, "g").length === 0);
  const hr = R.hitRects(items, t, f[0].from, f[0].to);
  check("search: the hit's rect cut to its chars", hr.length === 1 && Math.abs(hr[0][0] - (100 + 55 * 4 / 11)) < 0.01 && Math.abs(hr[0][2] - 155) < 0.01 && hr[0][1] < 700 && hr[0][3] > 700);
  check("search: a hit across two items, two rects", R.hitRects(items, t, ...Object.values(R.findIn(t, "goddess asks")[0])).length === 2);
  const it = { key: "P", title: "T", creators: [{ creatorType: "author", firstName: "Ada", lastName: "Lovelace" }, { creatorType: "editor", name: "Coll" }], date: "2021", publicationTitle: "J", volume: "1", pages: "2-3", tags: [{ tag: "x" }], collections: ["C"], abstractNote: " A. ", DOI: "10.1/z" };
  const pf = P.paperFacts(it, [{ key: "C", name: "Devotion" }]);
  check("paper: people, roles, where, tags, collections", pf.by === "Ada Lovelace, Coll (ed.) · 2021" && pf.pub === "J, vol. 1, pp. 2-3" && pf.cols[0] === "Devotion" && pf.tags[0] === "x" && pf.abstract === "A.", JSON.stringify(pf));
  check("paper: a phone PDF from what the doc knows", P.paperFacts(null, [], { title: "Q", author: "B", year: "1999" }).by === "B · 1999");
  check("note: HTML to text", P.noteText("<h1>N</h1><p>a &amp; b</p><ul><li>one</li></ul>") === "N\na & b\n· one");
  const ms = [{ page: 2, rects: [[0, 0, 1, 500]] }, { page: 1, rects: [[0, 0, 1, 100]] }, { page: 1, rects: [[0, 0, 1, 700]] }];
  check("marks: reading order", P.byPlace(ms).map((m) => m.rects[0][3]).join() === "700,100,500");
}

console.log(fails ? `CODEX: ${fails} FAILED` : "CODEX: all passed");
process.exit(fails ? 1 : 0);
