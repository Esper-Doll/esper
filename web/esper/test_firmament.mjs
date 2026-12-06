// ESPER companion: the firmament (graph.js), the vault (vault.js, zip.js), the Hearth's phone half (hearth.js)
// run: node esper/test_firmament.mjs [out.zip]   (out.zip: the sample vault written, to open with an unzipper)
import { writeFileSync } from "node:fs";
let fails = 0;
const check = (name, ok, note = "") => { console.log(`${ok ? "PASS" : "FAIL"}  ${name}${note ? "  -- " + note : ""}`); if (!ok) fails++; };
globalThis.localStorage ??= { s: {}, getItem(k) { return this.s[k] ?? null; }, setItem(k, v) { this.s[k] = String(v); }, removeItem(k) { delete this.s[k]; } };

const G = await import("./graph.js"), V = await import("./vault.js"), Z = await import("./zip.js"), H = await import("./hearth.js");

const marks = [
  { id: "m1", doc: "A", page: 0, text: "ritual is repetition", threads: ["ritual"], rects: [[0, 0, 1, 700]] },
  { id: "m2", doc: "A", page: 3, text: "labour is ritual too", threads: ["ritual", "labour"], comment: "yes", rects: [[0, 0, 1, 500]] },
  { id: "m3", doc: "B", page: 1, text: "the factory hums", threads: ["labour"], rects: [[0, 0, 1, 400]] },
  { id: "m4", doc: "C", page: 0, text: "alone", rects: [[0, 0, 1, 300]] },
  { id: "z:KEY1", doc: "B", page: 2, text: "", type: "image", threads: ["labour"], thumb: "data:image/jpeg;base64,/9j/AA==", rects: [[0, 0, 1, 200]] },
];
const docs = new Map([["A", { id: "A", title: "On Ritual: A Study", author: "Lovelace", year: "2021", cite: "lovelace2021ritual", parent: "PAR1" }], ["B", { id: "B", title: "Factories", year: "1990" }], ["C", { id: "C", title: "Alone/Together?" }]]);
const glosses = [
  { id: "g1", mark: "m2", doc: "A", text: "yes", threads: ["labour"], offered: true },
  { id: "g2", mark: "m3", doc: "B", text: "hum", threads: ["labour"] },
  { id: "g3", title: "Berger", text: "Ways of seeing", created: 0 },
];
const g = G.buildGraph({ marks, docs, glosses, faint: [{ a: "p:C", b: "t:ritual", why: "loneliness as rite" }, { a: "p:X", b: "t:ritual" }] });
const node = (id) => g.nodes.find((n) => n.id === id), edge = (a, b) => g.edges.find((e) => (e.a === a && e.b === b) || (e.a === b && e.b === a));
check("graph: threads and papers", node("t:ritual").n === 2 && node("t:labour").n === 3 && node("p:A").n === 2 && node("p:C").kind === "paper");
check("graph: a paper lends a thread its highlights", edge("p:A", "t:ritual").n === 2 && edge("p:B", "t:labour").n === 2);
check("graph: the altar glows", node("t:labour").offered && node("p:A").offered && !node("t:ritual").offered);
check("graph: papers speaking (glosses on one thread)", edge("p:A", "p:B")?.kind === "pair" && edge("p:A", "p:B").why === "labour");
check("graph: faint lines only between what is drawn", edge("p:C", "t:ritual")?.kind === "faint" && !g.edges.some((e) => e.a === "p:X" || e.b === "p:X"));
const pos = G.layout(g), pos2 = G.layout(g);
check("layout: every node placed, in bounds", Object.keys(pos).length === g.nodes.length && Object.values(pos).every(([x, y]) => Math.abs(x) <= 1.0001 && Math.abs(y) <= 1.0001));
check("layout: the same each time", JSON.stringify(pos) === JSON.stringify(pos2));
const d = (a, b) => Math.hypot(pos[a][0] - pos[b][0], pos[a][1] - pos[b][1]);
check("layout: tied things nearer than untied", d("p:A", "t:ritual") < d("p:C", "t:labour"), `${d("p:A", "t:ritual").toFixed(2)} < ${d("p:C", "t:labour").toFixed(2)}`);
check("layout: nothing on top of anything", g.nodes.every((a) => g.nodes.every((b) => a === b || d(a.id, b.id) > 0.05)));
check("nearest: the node under a tap", G.nearest(pos, pos["t:ritual"][0] + 0.01, pos["t:ritual"][1], 0.05) === "t:ritual" && G.nearest(pos, 5, 5, 0.1) === null);
const big = G.buildGraph({ marks: Array.from({ length: 600 }, (_, i) => ({ id: `x${i}`, doc: `D${i % 120}`, page: 0, text: "t", threads: [`th${i % 25}`] })), docs: new Map() });
const t0 = Date.now(); G.layout(big);
check("layout: a big library in good time", Date.now() - t0 < 1500, `${big.nodes.length} nodes, ${Date.now() - t0} ms`);

// the vault
const files = V.vaultFiles({ docs, marks, glosses, now: Date.UTC(2026, 11, 6) });
const f = (p) => files.find((x) => x.path === p);
check("vault: names safe, cite first", f("ESPER/Papers/lovelace2021ritual.md") && f("ESPER/Papers/Alone Together.md"), files.map((x) => x.path).join(" | "));
const pa = f("ESPER/Papers/lovelace2021ritual.md").text;
check("vault: paper frontmatter", pa.startsWith("---\ntitle: \"On Ritual: A Study\"\n") && pa.includes('citekey: "lovelace2021ritual"') && pa.includes('zotero: "zotero://select/library/items/PAR1"') && pa.includes('threads: ["labour", "ritual"]'));
check("vault: quotes with block ids, notes, thread links", pa.includes("> ritual is repetition\n> (p. 1) ^m1") && pa.includes("\nyes\n") && pa.includes("[[ESPER/Threads/labour|labour]]") && pa.indexOf("^m1") < pa.indexOf("^m2"));
const th = f("ESPER/Threads/labour.md").text;
check("vault: a thread embeds its highlights from each paper", th.includes("3 highlights across 2 papers") && th.includes("![[ESPER/Papers/lovelace2021ritual#^m2]]") && th.includes("![[ESPER/Papers/Factories#^m3]]"));
check("vault: a figure as a picture file", f("ESPER/Figures/z-key1.jpg")?.bytes?.length > 0 && f("ESPER/Papers/Factories.md").text.includes("![[ESPER/Figures/z-key1.jpg]]"));
check("vault: free glosses, a readme", f("ESPER/Glosses.md")?.text.includes("## Berger") && f("ESPER/README.md"));
check("vault: every path under ESPER/", files.every((x) => x.path.startsWith("ESPER/") && !x.path.includes("..")));
const z = Z.zip(files, new Date(2026, 11, 6, 12));
check("zip: signatures, crc", new DataView(z.buffer).getUint32(0, true) === 0x04034b50 && new DataView(z.buffer).getUint32(z.length - 22, true) === 0x06054b50 && Z.crc32(new TextEncoder().encode("123456789")) === 0xcbf43926);
if (process.argv[2]) writeFileSync(process.argv[2], z);

// the Hearth: addresses, pairing, the calls, what is kept of the model's answers
let threw = (f) => { try { f(); return false; } catch (e) { return e instanceof H.HearthError; } };
check("address: https or this computer only", H.checkUrl("https://pc.tail1.ts.net/x?y") === "https://pc.tail1.ts.net" && H.checkUrl("http://localhost:8800") === "http://localhost:8800" && threw(() => H.checkUrl("http://192.168.1.5")) && threw(() => H.checkUrl("https://u:p@pc.ts.net")) && threw(() => H.checkUrl("nope")));
const seen = [];
const fake = async (url, o) => {
  seen.push({ url, o });
  const ok = o.headers.Authorization === "Bearer s3cret-s3cret-s3cret";
  if (!ok) return new Response("{}", { status: 401 });
  const p = new URL(url).pathname;
  if (p === "/hearth") return Response.json({ hearth: 1, name: "study", can: ["pdf", "vault", "llm", "shell"], model: "m" });
  if (p === "/pdf/ABCD1234") return new Response(new TextEncoder().encode("%PDF-1.7 …"), { status: 200 });
  if (p === "/pdf/NOTAPDF1") return new Response("<html>", { status: 200 });
  if (p === "/vault") return Response.json({ written: JSON.parse(o.body).files.length });
  if (p === "/llm/faint") return Response.json({ lines: [{ a: "p:C", b: "t:labour", why: "x" }, { a: "p:Q", b: "t:labour" }, { a: "t:labour", b: "t:labour" }, { a: 1, b: 2 }] });
  return new Response("{}", { status: 404 });
};
const h = new H.Hearth({ url: "https://pc.tail1.ts.net", secret: "s3cret-s3cret-s3cret", fetchFn: fake });
const info = await h.hello();
check("hello: what it can do (and nothing it shouldn't)", info.name === "study" && h.can("pdf") && h.can("llm") && !info.can.includes("shell"));
check("requests: secret sent, no cookies, no referrer", seen[0].o.credentials === "omit" && seen[0].o.referrerPolicy === "no-referrer" && seen[0].o.cache === "no-store");
check("pdf: bytes, checked to be a PDF", (await h.pdf("ABCD1234")).length > 5);
let e1 = null; try { await h.pdf("NOTAPDF1"); } catch (e) { e1 = e; }
let e2 = null; try { await h.pdf("../etc/x"); } catch (e) { e2 = e; }
check("pdf: not a PDF, refused; not a key, never asked", e1 instanceof H.HearthError && e2 instanceof H.HearthError && !seen.some((s) => s.url.includes("..")));
check("vault: sent, figures as base64", (await h.putVault(files)).written === files.length && JSON.parse(seen.at(-1).o.body).files.some((x) => x.base64 && !x.text));
let e3 = null; try { await h.putVault([{ path: "ESPER/../evil.md", text: "x" }]); } catch (e) { e3 = e; }
let e4 = null; try { await h.putVault([{ path: "Notes/x.md", text: "x" }]); } catch (e) { e4 = e; }
check("vault: paths outside ESPER/ never leave the phone", e3 && e4 && seen.at(-1).o.method === "PUT" && JSON.parse(seen.at(-1).o.body).files.length === files.length);
let e5 = null; try { await h.ask("shell", {}); } catch (e) { e5 = e; }
check("ask: only the set questions", e5 instanceof H.HearthError);
const lines = H.faintFrom(await h.ask("faint", H.faintInput(g, marks, docs)), g);
check("faint: only lines between real stars", lines.length === 1 && lines[0].a === "p:C");
const inp = H.faintInput(g, marks, docs);
check("faint input: ids, a few quotes, no figures", inp.threads.some((t) => t.id === "t:labour" && t.highlights.length === 2) && inp.papers.length === 3 && inp.existing.length > 0);
let e6 = null; try { await new H.Hearth({ url: "https://pc.tail1.ts.net", secret: "wrong-wrong-wrong-wrong", fetchFn: fake }).hello(); } catch (e) { e6 = e; }
check("a wrong secret: said plainly", e6?.status === 401 && /refused/.test(e6.message));
let e7 = null; try { await new H.Hearth({ url: "https://pc.tail1.ts.net", secret: "x", fetchFn: async () => { throw new TypeError("Failed to fetch"); } }).hello(); } catch (e) { e7 = e; }
check("unreachable: said plainly", /Tailscale/.test(e7?.message || ""));
h.save();
check("kept on the phone, loaded again", H.Hearth.load()?.url === "https://pc.tail1.ts.net" && H.Hearth.load().can("vault"));
H.Hearth.forget();
check("forgotten", H.Hearth.load() === null);

console.log(fails ? `FIRMAMENT: ${fails} FAILED` : "FIRMAMENT: all passed");
process.exit(fails ? 1 : 0);
