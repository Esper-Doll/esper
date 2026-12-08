// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the CODEX. The owner's Zotero library (zotero.js), papers opened in the reader (reader.js), their
// highlights kept here and sent back to Zotero; a PDF from the phone itself too. A highlight with a note is a gloss
// (soul.js): the Catechism asks about it, it may be laid on the altar. Opening a paper begins a Reading.
import { Zotero, annotationOf, noteOf, citekey, authors, year, isPDF, stored } from "./zotero.js";
import { Reader, COLOURS } from "./reader.js";
import { paperFacts, noteText, byPlace, markdownOf } from "./paper.js";
import { threadsOf, threadName, threadMarkdown, fitGlass, glassedThreads, threadGlass, markGlassed, glossGlassed, toggle } from "./study.js";
import { Hearth, HearthError, faintFrom, faintInput } from "./hearth.js";
import { buildGraph, layout } from "./graph.js";
import { Firmament } from "./stars.js";
import { vaultFiles } from "./vault.js";
import { zip } from "./zip.js";
import { zstore, pdfStore, markStore } from "./library.js";

const $ = (id) => document.getElementById(id);
const CRED = "esper.zotero", MODE = "esper.readerMode";
const SKIP = new Set(["attachment", "note", "annotation"]);

export function initCodex(ctx) {          // ctx: {soul(), save(), speak(), toast(), now(), S, startReading(), plain()}
  let z = null, cred = JSON.parse(localStorage.getItem(CRED) || "null"), items = [], cols = [], shown = 60, doc = null;
  let reader = null, pending = null, sheetMark = null, pageSave = 0, paper = null, hits = [], hitAt = 0, panel = "", thread = null;
  let allThreads = [], sheetThreads = new Set();
  let hearth = Hearth.load(), sky = null;
  const LIB = "esper.doll.librarian", librarian = () => localStorage.getItem(LIB) === "awake";
  // under glass (study.js): studied here, never the minds' material; an older veil read as glass
  const getGlass = async () => fitGlass((await zstore.meta("glass")) || (await zstore.meta("veil")));
  async function setGlass(v) { await zstore.setMeta("glass", v); ctx.marksChanged?.(); }
  const isGlassed = async (id) => (await getGlass()).docs.includes(id);
  if (cred) z = new Zotero(cred.key, cred.userID);

  /* ------------------------------------------------ connecting */
  function paintAccount() {
    $("zConnect").hidden = !!cred; $("zLib").hidden = !cred; $("zAccount").hidden = !cred;
    $("zWho").textContent = cred ? `${cred.username || "your library"} · ${cred.write ? "read and write" : "read only: highlights stay here"}` : "";
  }
  $("zConnectBtn").onclick = async () => {
    const key = $("zKey").value.replace(/\s+/g, "");
    if (!key) { status("zStatus", "Paste your key in the box first.", "err"); return; }
    status("zStatus", "Asking Zotero…");
    try {
      const w = await Zotero.whoami(key);
      if (!w.access?.user?.library) throw new Error("this key cannot read your library: make one with “Allow library access”");
      cred = { key, userID: w.userID, username: w.username, write: !!w.access.user.write, files: !!w.access.user.files };
      localStorage.setItem(CRED, JSON.stringify(cred));
      z = new Zotero(key, cred.userID);
      $("zKey").value = "";
      status("zStatus", "");
      paintAccount();
      await sync();
    } catch (e) { status("zStatus", ctx.plain(e), "err"); }
  };
  $("zKey").onkeydown = (e) => { if (e.key === "Enter") { e.preventDefault(); $("zConnectBtn").click(); } };
  $("zForget").onclick = async () => {
    if (!confirm("Forget the Zotero key on this device? The synced library is cleared here; your highlights stay.")) return;
    localStorage.removeItem(CRED); cred = null; z = null;
    await zstore.clear(); items = []; cols = [];
    paintAccount(); render();
  };

  /* ------------------------------------------------ syncing */
  async function sync() {
    if (!z || sync.busy) return;
    sync.busy = true; $("zSync").disabled = true;
    try {
      const since = (await zstore.meta("version")) || 0;
      const ch = await z.changes(since, (what, n, total) => { $("zSyncNote").textContent = `${what}: ${n} of ${total}`; });
      await zstore.apply(ch);
      await zstore.setMeta("version", ch.version || since);
      await zstore.setMeta("synced", Date.now());
      await load();
      $("zSyncNote").textContent = `synced ${new Date().toLocaleTimeString(undefined, { hour: "numeric", minute: "2-digit" })}`;
    } catch (e) {
      $("zSyncNote").textContent = "";
      ctx.toast("Zotero: " + ctx.plain(e));
    }
    sync.busy = false; $("zSync").disabled = false;
  }
  $("zSync").onclick = () => sync();
  async function load() {
    [items, cols] = await Promise.all([zstore.items(), zstore.cols()]);
    const sel = $("zCol"), was = sel.value;
    sel.textContent = "";
    sel.append(new Option("Everything", ""));
    for (const c of cols.filter((c) => !c.deleted).sort((a, b) => a.name.localeCompare(b.name))) sel.append(new Option(c.name, c.key));
    sel.value = [...sel.options].some((o) => o.value === was) ? was : "";
    render();
  }

  /* ------------------------------------------------ the list */
  const byKey = () => new Map(items.map((i) => [i.key, i]));
  function pdfsOf(parent) { return items.filter((i) => i.parentItem === parent && isPDF(i) && !i.deleted); }
  async function render() {
    const q = $("zSearch").value.trim().toLowerCase(), col = $("zCol").value;
    const counts = new Map(), every = await markStore.all();
    for (const m of every) counts.set(m.doc, (counts.get(m.doc) || 0) + 1);
    const th = threadsOf(every), tb = $("zThreads");
    tb.textContent = "";
    for (const t of th) {
      const b = document.createElement("button"), n = document.createElement("span");
      b.textContent = t.name; n.textContent = String(t.marks.length); b.append(n);
      b.onclick = () => showThread(t.name);
      tb.append(b);
    }
    $("zThreadBox").hidden = !every.length;
    tb.hidden = !th.length;
    $("zThreadLead").textContent = th.length ? "Names you've tied to highlights, across papers." : "Tie a highlight to a thread (the note sheet, in the reader) to start one.";
    $("zVaultNote").hidden = !!hearth?.can("vault");
    const cached = new Set(await pdfStore.keys());
    const list = items.filter((i) => !SKIP.has(i.itemType) && !i.deleted && (!col || (i.collections || []).includes(col)))
      .filter((i) => !q || `${i.title} ${authors(i)} ${year(i)} ${citekey(i)}`.toLowerCase().includes(q))
      .sort((a, b) => (b.dateModified || "").localeCompare(a.dateModified || ""));
    const ul = $("zList");
    ul.textContent = "";
    for (const it of list.slice(0, shown)) {
      const pdfs = pdfsOf(it.key), att = pdfs.find(stored) || pdfs[0];
      const li = document.createElement("li"), b = document.createElement("button");
      b.className = "paper";
      const n = att ? counts.get(att.key) || 0 : 0;
      b.innerHTML = `<b></b><span class="by"></span><span class="tags"></span>`;
      b.querySelector("b").textContent = it.title || "(untitled)";
      b.querySelector(".by").textContent = [authors(it), year(it)].filter(Boolean).join(" · ");
      b.querySelector(".tags").textContent = [att ? (stored(att) ? (cached.has(att.key) ? "PDF · HERE" : "PDF") : "PDF ON COMPUTER") : "", n ? `${n} MARK${n > 1 ? "S" : ""}` : ""].filter(Boolean).join(" · ");
      b.onclick = () => { thread = null; showPaper(docOf(it, att), it); };
      li.append(b); ul.append(li);
    }
    $("zMore").hidden = list.length <= shown;
    $("zEmpty").hidden = list.length > 0 || !cred;
    renderRecent();
  }
  $("zSearch").oninput = () => { shown = 60; render(); };
  $("zCol").onchange = () => { shown = 60; render(); };
  $("zMore").onclick = () => { shown += 60; render(); };
  async function renderRecent() {
    const ids = (await zstore.meta("recent")) || [], ul = $("zRecent");
    ul.textContent = "";
    for (const id of ids.slice(0, 5)) {
      const m = await zstore.meta(`doc:${id}`);
      if (!m) continue;
      const li = document.createElement("li"), b = document.createElement("button");
      b.className = "paper";
      b.innerHTML = `<b></b><span class="by"></span>`;
      b.querySelector("b").textContent = m.title;
      b.querySelector(".by").textContent = [m.author, m.year, m.page ? `p. ${m.label || m.page + 1}` : ""].filter(Boolean).join(" · ");
      b.onclick = () => showPaper(m, m.parent ? byKey().get(m.parent) : null);
      li.append(b); ul.append(li);
    }
    $("zRecentBox").hidden = !ul.children.length;
  }

  /* ------------------------------------------------ opening a paper */
  // a paper as the reader keeps it: {id (the attachment's key, or local:…), att, parent, title, author, year, cite, page…}
  function docOf(it, att) {
    return { id: att ? att.key : `item:${it.key}`, att: att?.key, parent: it.key, linked: !!att && !stored(att), noPdf: !att, title: it.title || att?.title || "untitled", author: authors(it), year: year(it), cite: citekey(it) };
  }
  async function bytesOf(d) {
    let bytes = await pdfStore.get(d.id);
    if (bytes) return bytes;
    if (d.att && hearth?.can("pdf")) {
      status("zpStatus", "Fetching the PDF from your PC…");
      try { bytes = await hearth.pdf(d.att); await pdfStore.put(d.id, bytes); status("zpStatus", ""); return bytes; }
      catch (e) { if (d.linked || !z) { status("zpStatus", ctx.plain(e), "err"); return null; } }
    }
    if (!d.att || d.linked || !z) return bytes;
    status("zpStatus", "Fetching the PDF from Zotero…");
    try { bytes = await z.file(d.att); await pdfStore.put(d.id, bytes); status("zpStatus", ""); return bytes; }
    catch (e) { status("zpStatus", "Could not fetch it: " + ctx.plain(e), "err"); return null; }
  }

  /* ------------------------------------------------ a paper's own page: what it is, its highlights, then the PDF */
  async function showPaper(d, it) {
    const old = (await zstore.meta(`doc:${d.id}`)) || {};
    d = { ...old, ...d, page: old.page, label: old.label };
    paper = { d, it };
    $("zHome").hidden = true; $("zThread").hidden = true; $("zPaper").hidden = false;
    scrollTo(0, 0);
    const f = paperFacts(it, cols, d);
    $("zpTitle").textContent = f.title;
    $("zpBy").textContent = f.by;
    $("zpPub").textContent = f.pub;
    $("zpPub").hidden = !f.pub;
    const tags = $("zpTags");
    tags.textContent = "";
    for (const c of f.cols) { const s = document.createElement("span"); s.className = "col"; s.textContent = c; tags.append(s); }
    for (const t of f.tags) { const s = document.createElement("span"); s.textContent = t; tags.append(s); }
    tags.hidden = !tags.children.length;
    $("zpAbs").textContent = f.abstract; $("zpAbsBox").hidden = !f.abstract;
    $("zpCite").textContent = [d.cite ? `@${d.cite}` : "", f.doi ? `doi:${f.doi}` : ""].filter(Boolean).join(" · ");
    const here = (await pdfStore.keys()).includes(d.id);
    const local = d.id.startsWith("local:"), viaPC = !!(d.att && hearth?.can("pdf"));
    $("zpOpen").disabled = !here && (d.noPdf || local || (d.linked && !viaPC));
    $("zpPickL").hidden = here || !(d.linked || d.noPdf);
    $("zpLinkBtn").hidden = !(local && cred && items.length); $("zpLinkBox").hidden = true;
    $("zpOpen").textContent = d.page ? `Go on reading · p. ${d.label || d.page + 1}` : "Read it";
    $("zpFile").textContent = !here && viaPC && !local ? "The PDF will come from your PC." : (d.linked || d.noPdf) && here ? "Its PDF, chosen from this device." : local ? (here ? "A PDF from this device." : "That file is no longer kept here: open it again from this device's files.") : d.noPdf ? "No PDF in Zotero for this one." : d.linked && !here ? "The PDF is a linked file on your computer, not in Zotero's storage: open it from this device's files on the Codex page." : here ? "The PDF is on this device." : "The PDF will be fetched from Zotero.";
    const notes = it ? items.filter((i) => i.itemType === "note" && i.parentItem === it.key && !i.deleted) : [];
    $("zpNotesBox").hidden = !notes.length;
    $("zpNotesN").textContent = notes.length ? `(${notes.length})` : "";
    const nb = $("zpNotes");
    nb.textContent = "";
    for (const n of notes) { const p = document.createElement("div"); p.className = "znote"; p.textContent = noteText(n.note); nb.append(p); }
    await paintPaperMarks();
    const glassed = await isGlassed(d.id);
    $("zpGlass").textContent = glassed ? "Under glass · take it out" : "Put it under glass";
    $("zpGlass").classList.toggle("danger", glassed);
    $("zpGlassNote").hidden = !glassed;
    const gist = librarian() ? await zstore.meta(`gist:${d.id}`) : null, can = librarian() && hearth?.can("llm");
    $("zpGistBox").hidden = !can && !gist;
    $("zpGist").textContent = gist || ""; $("zpGist").hidden = !gist;
    $("zpGistBtn").textContent = gist ? "Ask again" : "Ask the librarian"; $("zpGistBtn").hidden = !can;
  }
  // what the paper argues, in a few sentences, from the owner's own model (the PC reads the PDF if Zotero has it)
  $("zpGistBtn").onclick = async () => {
    if (!paper || !hearth || !librarian()) return;
    const glassed = await isGlassed(paper.d.id);         // (help asked for, under glass: the PC keeps nothing of it)
    const d = paper.d, b = $("zpGistBtn");
    b.disabled = true; b.textContent = "Your PC is reading…";
    try {
      const marks = byPlace(await marksOf(d)).filter((m) => m.type !== "image").slice(0, 20).map((m) => m.text.slice(0, 400));
      const r = await hearth.ask("gist", { title: d.title, author: d.author || "", year: d.year || "", att: d.att || "", text: "", highlights: marks, ...(glassed ? { glass: true } : {}) });
      if (typeof r?.gist !== "string" || !r.gist.trim()) throw new HearthError("Your PC's model gave no answer.");
      await zstore.setMeta(`gist:${d.id}`, r.gist.trim().slice(0, 2400));
      if (paper?.d.id === d.id) showPaper(paper.d, paper.it);
    } catch (e) { status("zpStatus", ctx.plain(e), "err"); b.textContent = "Ask your PC"; }
    b.disabled = false;
  };
  async function paintPaperMarks() {
    if (!paper) return;
    const marks = byPlace(await marksOf(paper.d));
    $("zpN").textContent = marks.length ? `(${marks.length})` : "";
    $("zpNone").hidden = !!marks.length; $("zpExport").hidden = !marks.length;
    markList($("zpMarks"), marks, async (m) => { const bytes = await bytesOf(paper.d); if (bytes) openDoc(paper.d, bytes, m); });
  }
  function markList(ul, marks, onTap) {
    ul.textContent = "";
    for (const m of marks) {
      const li = document.createElement("li"), b = document.createElement("button");
      b.style.setProperty("--c", m.color || COLOURS[0].hex);
      b.innerHTML = `<q></q><span class="note"></span><span class="pn"></span>`;
      if (m.type === "image") {
        const q = b.querySelector("q");
        if (m.thumb) { const img = document.createElement("img"); img.src = m.thumb; img.alt = "a figure"; q.replaceWith(img); } else q.textContent = "a figure";
      } else b.querySelector("q").textContent = m.text;
      b.querySelector(".note").textContent = m.comment || "";
      b.querySelector(".note").hidden = !m.comment;
      b.querySelector(".pn").textContent = `P. ${m.pageLabel || m.page + 1}${m.fromZotero ? " · FROM ZOTERO" : ""}${m.threads?.length ? " · " + m.threads.join(" · ").toUpperCase() : ""}`;
      b.onclick = () => onTap(m);
      li.append(b); ul.append(li);
    }
  }
  function closePaper() { paper = null; $("zPaper").hidden = true; if (thread) showThread(thread); else { $("zHome").hidden = false; render(); } }

  /* ------------------------------------------------ the firmament: threads as stars, papers as points */
  async function skyData() {
    const marks = await markStore.all(), docs = await docsOf(new Set(marks.map((m) => m.doc))), faint = librarian() ? (await zstore.meta("faint")) || [] : [];
    return { marks, docs, faint, graph: buildGraph({ marks, docs, glosses: ctx.soul().glosses, faint }) };
  }
  async function openSky() {
    $("v-stars").hidden = false; document.body.classList.add("reading");
    $("stSheet").hidden = true; $("stMenu").hidden = true;
    const { graph, faint } = await skyData();
    sky ||= new Firmament($("stCv"), { select: skySelect });
    sky.set(graph, layout(graph)); sky.reset(); sky.start();
    const nt = graph.nodes.filter((n) => n.kind === "thread").length, np = graph.nodes.length - nt;
    $("stSub").textContent = `${nt} thread${nt === 1 ? "" : "s"} · ${np} paper${np === 1 ? "" : "s"}${faint.length ? ` · ${faint.length} faint` : ""}`;
    $("stEmpty").hidden = nt > 0;
    $("stFaint").hidden = !(librarian() && hearth?.can("llm")); $("stFaintClear").hidden = !faint.length;
  }
  function closeSky() { sky?.stop(); $("v-stars").hidden = true; $("stSheet").hidden = true; $("stMenu").hidden = true; document.body.classList.remove("reading"); }
  function skySelect(n) {
    $("stSheet").hidden = !n;
    if (!n) return;
    const es = sky.graph.edges.filter((e) => e.a === n.id || e.b === n.id), other = (e) => sky.byId.get(e.a === n.id ? e.b : e.a);
    $("stKind").textContent = n.kind === "thread" ? "a thread" : "a paper";
    $("stName").textContent = n.label;
    if (n.kind === "thread") {
      const ps = es.filter((e) => e.kind === "lends").length;
      $("stMeta").textContent = `${n.n} highlight${n.n === 1 ? "" : "s"} across ${ps} paper${ps === 1 ? "" : "s"}${n.offered ? " · on the altar" : ""}`;
    } else {
      const ts = es.filter((e) => e.kind === "lends").map((e) => other(e)?.label).filter(Boolean);
      $("stMeta").textContent = `${n.n} highlight${n.n === 1 ? "" : "s"}${ts.length ? ` · ${ts.join(", ")}` : " · no thread yet"}`;
    }
    const why = es.filter((e) => e.kind !== "lends").map((e) => e.kind === "pair" ? `speaks with ${short(other(e)?.label)} (${e.why})` : `faint: ${short(other(e)?.label)}${e.why ? `: ${e.why}` : ""}`);
    $("stWhy").textContent = why.join("\n"); $("stWhy").hidden = !why.length; $("stWhy").style.whiteSpace = "pre-wrap";
    $("stOpen").textContent = n.kind === "thread" ? "Open the thread" : "Open the paper";
    $("stOpen").onclick = async () => {
      closeSky();
      if (n.kind === "thread") return showThread(n.key);
      thread = null;
      const d = (await zstore.meta(`doc:${n.key}`)) || { id: n.key, title: n.label };
      showPaper(d, d.parent ? byKey().get(d.parent) : null);
    };
  }
  const short = (s) => { const t = String(s || "").split(/[:.?!]/)[0].trim(); return t.length > 40 ? t.slice(0, 39) + "…" : t; };
  $("zSky").onclick = openSky;
  $("stBack").onclick = closeSky;
  $("stX").onclick = () => sky?.choose(null);
  $("stMenuBtn").onclick = () => { $("stMenu").hidden = !$("stMenu").hidden; };
  $("stVault").onclick = () => { $("stMenu").hidden = true; writeVault(); };
  $("stFaintClear").onclick = async () => { $("stMenu").hidden = true; await zstore.setMeta("faint", []); openSky(); };
  $("stFaint").onclick = async () => {
    $("stMenu").hidden = true;
    if (!hearth || !librarian()) return;
    ctx.toast("The librarian is looking…");
    try {
      const { marks, docs, graph } = await skyData(), v = await getGlass(), gt = glassedThreads(v, marks);
      const open = marks.filter((m) => !markGlassed(m, v, gt));           // (under glass: never the minds' material)
      const seen = buildGraph({ marks: open, docs, glosses: ctx.soul().glosses.filter((g) => !glossGlassed(g, v, gt)) });
      const lines = faintFrom(await hearth.ask("faint", faintInput(seen, open, docs)), seen);
      await zstore.setMeta("faint", lines);
      ctx.toast(lines.length ? `${lines.length} faint line${lines.length === 1 ? "" : "s"}: tap a star to see why.` : "The librarian saw no new lines.");
      if (!$("v-stars").hidden) openSky();
    } catch (e) { ctx.toast(ctx.plain(e)); }
  };

  /* ------------------------------------------------ the vault: ESPER/ for Obsidian (a zip now, the Hearth later) */
  async function writeVault() {
    const marks = await markStore.all(), glosses = ctx.soul().glosses;
    const docs = await docsOf(new Set([...marks.map((m) => m.doc), ...glosses.filter((g) => g.doc).map((g) => g.doc)]));
    const files = vaultFiles({ docs, marks, glosses, now: Date.now() });
    if (hearth?.can("vault")) {
      try { const r = await hearth.putVault(files); ctx.toast(`Written into your vault on ${hearth.info.name}: ${r?.written ?? files.length} files.`); return; }
      catch (e) { ctx.toast(`${ctx.plain(e)} Saving a zip instead.`); }
    }
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([zip(files)], { type: "application/zip" }));
    a.download = `esper-vault-${new Date().toISOString().slice(0, 10)}.zip`;
    document.body.append(a); a.click(); a.remove();
    ctx.toast(`Saved (${files.length} files). Unzip it into your Obsidian vault: it makes an ESPER folder.`);
  }
  $("zVault").onclick = writeVault;

  /* ------------------------------------------------ the Hearth: pairing (KEEP) */
  function paintHearth() {
    $("hOff").hidden = !!hearth; $("hOn").hidden = !hearth;
    if (hearth) $("hWho").textContent = `Paired with ${hearth.info.name} (${hearth.url.replace(/^https?:\/\//, "")}). It can: ${hearth.info.can.map((c) => ({ pdf: "PDFs", vault: "the vault", llm: `the model${hearth.info.model ? ` (${hearth.info.model})` : ""}` })[c]).join(", ") || "nothing set up yet"}.`;
  }
  $("hPair").onclick = async () => {
    try {
      const secret = $("hSecret").value.trim();
      if (secret.length < 16) throw new HearthError("That secret is too short: copy the whole thing from your PC.");
      const h = new Hearth({ url: $("hUrl").value, secret });
      status("hStatus", "Asking your PC…");
      await h.hello();
      h.save(); hearth = h;
      localStorage.setItem("esper.hearthEver", "1");      // (from now on, a cold Hearth means a Toiler without words)
      ctx.hearthChanged?.();
      $("hSecret").value = "";
      status("hStatus", `Paired with ${h.info.name}.`, "good");
      paintHearth(); render();
    } catch (e) { status("hStatus", ctx.plain(e), "err"); }
  };
  $("hCheck").onclick = async () => {
    if (!hearth) return;
    status("hStatus", "Asking your PC…");
    try { await hearth.hello(); hearth.save(); status("hStatus", "It's there.", "good"); paintHearth(); }
    catch (e) { status("hStatus", ctx.plain(e), "err"); }
  };
  $("dLibrarian").checked = librarian();
  $("dLibrarian").onchange = () => {
    localStorage.setItem(LIB, $("dLibrarian").checked ? "awake" : "asleep");
    ctx.toast($("dLibrarian").checked ? "The librarian is awake." : "The librarian is back on its shelf.");
  };
  $("hForget").onclick = () => {
    if (!confirm("Unpair your PC? This device forgets its address and secret. (Also make a new secret on the PC if the phone was lost.)")) return;
    Hearth.forget(); hearth = null; status("hStatus", ""); paintHearth(); render(); ctx.hearthChanged?.();
  };

  /* ------------------------------------------------ a thread: its highlights across papers */
  async function docsOf(ids) {
    const m = new Map();
    for (const id of ids) m.set(id, (await zstore.meta(`doc:${id}`)) || { id, title: "untitled" });
    return m;
  }
  async function showThread(name) {
    thread = name; paper = null;
    $("zHome").hidden = true; $("zPaper").hidden = true; $("zThread").hidden = false;
    scrollTo(0, 0);
    const marks = byPlace((await markStore.all()).filter((m) => (m.threads || []).includes(name)));
    const docs = await docsOf(new Set(marks.map((m) => m.doc)));
    $("ztName").textContent = name;
    const why = threadGlass(name, await getGlass(), await markStore.all());
    $("ztGlass").textContent = why === "hand" ? "Under glass · take it out" : why === "spread" ? "Under glass: it holds a glassed paper's highlights · lift it"
      : why === "lifted" ? "Lifted: open, though it holds a glassed paper's highlights · back under glass" : "Put this thread under glass";
    $("ztGlass").classList.toggle("danger", why === "hand" || why === "spread");
    $("ztCount").textContent = `${marks.length} highlight${marks.length === 1 ? "" : "s"} across ${docs.size} paper${docs.size === 1 ? "" : "s"}`;
    const box = $("ztList");
    box.textContent = "";
    for (const [id, d] of docs) {
      const h = document.createElement("h3"), ul = document.createElement("ul");
      h.textContent = [d.title, d.year].filter(Boolean).join(", ");
      ul.className = "marks";
      markList(ul, marks.filter((m) => m.doc === id), async (m) => { const bytes = await bytesOf(d); if (bytes) openDoc(d, bytes, m); else ctx.toast("That PDF is not on this device."); });
      box.append(h, ul);
    }
  }
  $("ztGlass").onclick = async () => {
    if (!thread) return;
    const v = await getGlass(), why = threadGlass(thread, v, await markStore.all());
    if (why === "spread" || why === "lifted") {
      v.lifted = toggle(v.lifted, thread);
      ctx.toast(why === "spread" ? "Lifted. Its other highlights are open again; the glassed paper's stay under glass." : "Back under glass.");
    } else {
      v.threads = toggle(v.threads, thread);
      ctx.toast(v.threads.includes(thread) ? "Under glass. Study it as ever; it won't shape the minds." : "Out of glass.");
    }
    await setGlass(v);
    showThread(thread);
  };
  $("ztBack").onclick = () => { thread = null; $("zThread").hidden = true; $("zHome").hidden = false; render(); };
  $("ztExport").onclick = async () => {
    if (!thread) return;
    const marks = (await markStore.all()).filter((m) => (m.threads || []).includes(thread));
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([threadMarkdown(thread, marks, await docsOf(new Set(marks.map((m) => m.doc))))], { type: "text/markdown" }));
    a.download = `thread-${thread.replace(/[^\w-]+/g, "_").slice(0, 50)}.md`;
    document.body.append(a); a.click(); a.remove();
  };
  $("zpBack").onclick = closePaper;
  // under glass: the paper, its highlights and glosses studied as ever, help asked for when wanted; never the minds'
  // material. Threads holding its highlights go under glass with it (unless lifted)
  $("zpGlass").onclick = async () => {
    if (!paper) return;
    const v = await getGlass();
    v.docs = toggle(v.docs, paper.d.id);
    await setGlass(v);
    ctx.toast(v.docs.includes(paper.d.id) ? "Under glass. Study it as ever; it won't shape the minds." : "Out of glass.");
    showPaper(paper.d, paper.it);
  };
  // a PDF Zotero has no copy of (a linked file on the computer, or none): this device's own copy, kept for the paper
  $("zpPick").onchange = async (e) => {
    const f = e.target.files[0];
    e.target.value = "";
    if (!f || !paper) return;
    await pdfStore.put(paper.d.id, new Uint8Array(await f.arrayBuffer()));
    showPaper(paper.d, paper.it);
  };
  // a PDF from the phone tied to its paper in Zotero: its highlights, glosses and place go with it
  $("zpLinkBtn").onclick = () => { $("zpLinkBox").hidden = false; $("zpLinkQ").value = paper?.d.title || ""; linkList(); $("zpLinkQ").focus(); };
  $("zpLinkQ").oninput = () => linkList();
  function linkList() {
    const q = $("zpLinkQ").value.trim().toLowerCase().split(/\s+/).filter((w) => w.length > 2), ul = $("zpLinkList");
    ul.textContent = "";
    const score = (i) => { const s = `${i.title} ${authors(i)} ${year(i)}`.toLowerCase(); return q.filter((w) => s.includes(w)).length; };
    const list = items.filter((i) => !SKIP.has(i.itemType) && !i.deleted).map((i) => [i, score(i)]).filter(([, s]) => s > 0 || !q.length)
      .sort((a, b) => b[1] - a[1]).slice(0, 8);
    for (const [it] of list) {
      const li = document.createElement("li"), b = document.createElement("button");
      b.className = "paper";
      b.innerHTML = `<b></b><span class="by"></span>`;
      b.querySelector("b").textContent = it.title || "(untitled)";
      b.querySelector(".by").textContent = [authors(it), year(it)].filter(Boolean).join(" · ");
      b.onclick = () => relink(paper.d, it);
      li.append(b); ul.append(li);
    }
  }
  async function relink(d, it) {
    if (!confirm(`Tie this PDF to “${it.title}” in Zotero? Its highlights and glosses go with it.`)) return;
    const pdfs = pdfsOf(it.key), nd = docOf(it, pdfs.find(stored) || pdfs[0]);
    const bytes = await pdfStore.get(d.id);
    if (bytes && !(await pdfStore.get(nd.id))) await pdfStore.put(nd.id, bytes);
    for (const m of await markStore.of(d.id)) { m.doc = nd.id; await markStore.put(m); }
    const s = ctx.soul();
    for (const g of s.glosses) if (g.doc === d.id) Object.assign(g, { doc: nd.id, title: nd.title, author: nd.author, cite: nd.cite });
    ctx.save();
    const old = (await zstore.meta(`doc:${d.id}`)) || {};
    await zstore.setMeta(`doc:${nd.id}`, { ...old, ...nd });
    await zstore.setMeta("recent", ((await zstore.meta("recent")) || []).map((x) => (x === d.id ? nd.id : x)).filter((x, i, a) => a.indexOf(x) === i));
    ctx.marksChanged?.();
    ctx.toast("Tied to Zotero.");
    showPaper(nd, it);
  }
  $("zpOpen").onclick = async () => { if (!paper) return; const bytes = await bytesOf(paper.d); if (bytes) openDoc(paper.d, bytes); };
  $("zpExport").onclick = async () => { if (paper) download(paper.d, await marksOf(paper.d)); };
  $("localPdf").onchange = async (e) => {
    const f = e.target.files[0];
    e.target.value = "";
    if (!f) return;
    const bytes = new Uint8Array(await f.arrayBuffer());
    const h = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)).slice(0, 8), (b) => b.toString(16).padStart(2, "0")).join("");
    const id = `local:${h}`;
    await pdfStore.put(id, bytes);
    const old = (await zstore.meta(`doc:${id}`)) || {};
    openDoc({ id, title: f.name.replace(/\.pdf$/i, ""), author: "", year: "", cite: "", ...old }, bytes);
  };
  async function marksOf(d) {
    const own = await markStore.of(d.id), sent = new Set(own.map((m) => m.zkey).filter(Boolean));
    const fromZ = !d.att ? [] : items.filter((i) => i.itemType === "annotation" && i.parentItem === d.att && !i.deleted && !sent.has(i.key)
      && (i.annotationType === "highlight" || i.annotationType === "underline")).map((a) => {
      let pos = {};
      try { pos = JSON.parse(a.annotationPosition); } catch { /* (not a position we know) */ }
      return { id: `z:${a.key}`, doc: d.id, page: pos.pageIndex || 0, rects: pos.rects || [], text: a.annotationText || "", comment: a.annotationComment || "", color: a.annotationColor, pageLabel: a.annotationPageLabel, fromZotero: true, zkey: a.key };
    });
    return [...own, ...fromZ];
  }
  async function openDoc(d, bytes, focus = null) {
    doc = d;
    $("v-reader").hidden = false; document.body.classList.add("reading");
    $("rTitle").textContent = d.title; $("rPage").textContent = ""; $("rChip").textContent = "";
    $("rd").classList.toggle("night", (localStorage.getItem(MODE) || "esper") === "esper");
    paintMode(); closePanel(); endHits(); bars(true); areaMode(false);
    pagesSeen.clear();
    $("rAlong").classList.toggle("min", localStorage.getItem(ALONG) === "min");
    try { ctx.along?.open($("rAlongCv")); } catch { /* (her clips did not load: the corner stays dark) */ }
    alongGlass = false;
    isGlassed(d.id).then((g) => { alongGlass = g; });
    setTimeout(() => doc === d && (alongGlass ? alongSay("along_glass", {}, true) : alongSay("along_open", { title: shortTitle(d.title) }, true)), 1400);
    alongPoke();
    reader ||= new Reader($("rd"), { select: onSelect, tapMark: openSheet, page: onPage, tap2: () => bars(), zoom: paintZoom, scrolled, area: onArea });
    reader.gap = 74;
    try {
      const r = await reader.open(bytes, await marksOf(d), focus ? focus.page : d.page || 0);
      $("rSlide").max = String(r.pages - 1);
      paintZoom(1);
      if (focus) requestAnimationFrame(() => requestAnimationFrame(() => reader.show(focus)));
      if (!d.author && r.info.Author) d.author = r.info.Author;
      if (d.id.startsWith("local:") && r.info.Title && r.info.Title.length > 3) d.title = r.info.Title, $("rTitle").textContent = d.title;
    } catch (e) { ctx.toast("This PDF did not open: " + ctx.plain(e)); closeDoc(); return; }
    d.opened = ctx.now();
    await zstore.setMeta(`doc:${d.id}`, d);
    const rec = ((await zstore.meta("recent")) || []).filter((x) => x !== d.id);
    await zstore.setMeta("recent", [d.id, ...rec].slice(0, 20));
    $("rZotero").hidden = !(d.att && cred);
    ctx.startReading(d.title);
  }
  function closeDoc() {
    $("v-reader").hidden = true; document.body.classList.remove("reading");
    $("selbar").hidden = true; $("marksheet").hidden = true; $("rMenu").hidden = true; closePanel(); endHits();
    if (reader) reader.close();
    ctx.along?.close(); clearTimeout(idleT); $("rAlongSay").hidden = true;
    doc = null;
    if (paper) showPaper(paper.d, paper.it); else if (thread) showThread(thread); else render();
  }
  /* ------------------------------------------------ the Toiler in the corner: reading too, a word now and then */
  const ALONG = "esper.along", pagesSeen = new Set();
  let alongT = 0, alongLast = 0, idleT = 0;
  const shortTitle = (t) => String(t || "").split(/[:.?!]/)[0].trim().toLowerCase().slice(0, 42);
  let alongGlass = false;                                // (a paper under glass: she says so once, then nothing of it)
  function alongSay(moment, fill = {}, urgent = false) {
    if (!doc || !ctx.along || $("rAlong").classList.contains("min")) return;
    if (alongGlass && moment !== "along_glass") return;
    const gap = Date.now() - alongLast;
    if (gap < (urgent ? 6e3 : 40e3)) return;
    const l = ctx.along.line(moment, fill);
    if (!l) return;
    alongLast = Date.now();
    const box = $("rAlongSay");
    box.textContent = l; box.hidden = false;
    if (ctx.along.said) {
      const t = document.createElement("span"), k = document.createElement("button"), s = document.createElement("button");
      t.className = "taste"; k.textContent = "✶ kindle"; s.textContent = "snuff";
      const paint = () => { k.setAttribute("aria-pressed", String(ctx.along.judged("kindle"))); s.setAttribute("aria-pressed", String(ctx.along.judged("snuff"))); };
      k.onclick = (e) => { e.stopPropagation(); ctx.along.judge("kindle"); paint(); };
      s.onclick = (e) => { e.stopPropagation(); ctx.along.judge("snuff"); paint(); };
      paint(); t.append(k, s); box.append(t);
    }
    clearTimeout(alongT); alongT = setTimeout(() => { $("rAlongSay").hidden = true; }, 7000);
  }
  function alongPoke() { clearTimeout(idleT); idleT = setTimeout(() => alongSay("along_idle", {}, true), 5 * 60e3); }
  $("rAlong").onclick = () => {
    const min = !$("rAlong").classList.contains("min");
    $("rAlong").classList.toggle("min", min); localStorage.setItem(ALONG, min ? "min" : "on");
    if (min) $("rAlongSay").hidden = true; else alongSay("along_open", { title: shortTitle(doc?.title) }, true);
  };

  /* ------------------------------------------------ the bars: over the pages, away while reading, back with a double tap */
  let shownAt = 0, down = 0;
  function bars(on) {
    const v = $("v-reader"), show = on ?? v.classList.contains("bare");
    v.classList.toggle("bare", !show);
    if (show) shownAt = performance.now(), down = 0;
    else $("rMenu").hidden = true;
  }
  function scrolled(dy) {
    if ($("v-reader").classList.contains("bare") || !$("rPanel").hidden || !$("rMenu").hidden || !$("selbar").hidden || !$("marksheet").hidden) return;
    if (performance.now() - shownAt < 900) return;
    down = dy > 0 ? down + dy : 0;
    if (down > 140) bars(false);
  }
  $("rChip").onclick = () => bars(true);
  // (volume keys: most phones keep them from web pages, but where one arrives it brings the bars back)
  document.addEventListener("keydown", (e) => {
    if (!doc) return;
    if (["AudioVolumeUp", "AudioVolumeDown", "VolumeUp", "VolumeDown"].includes(e.key)) bars(true);
    else if (e.key === "Escape") { if (!$("rPanel").hidden) closePanel(); else bars(); }
  });
  function paintZoom(z) { $("rFit").textContent = `${Math.round(z * 100)}%`; }
  $("rIn").onclick = () => reader.setZoom(reader.zoom * 1.25);
  $("rOut").onclick = () => reader.setZoom(reader.zoom / 1.25);
  $("rFit").onclick = () => reader.setZoom(1);
  $("rSlide").oninput = () => {
    const i = Number($("rSlide").value);
    $("rPage").textContent = `${reader.pages[i]?.label || i + 1} · ${i + 1}/${reader.pages.length}`;
    reader.go(i);
  };

  /* ------------------------------------------------ the panel: contents, search, marks */
  function openPanel(kind, title) {
    panel = kind;
    $("rPanelTitle").textContent = title; $("rPanelNote").textContent = ""; $("rPanelList").textContent = "";
    $("rQ").hidden = kind !== "find";
    $("rPanelList").className = kind === "marks" ? "marks" : "plist";
    $("rPanel").hidden = false; $("rMenu").hidden = true;
  }
  function closePanel() { panel = ""; $("rPanel").hidden = true; }
  $("rPanelX").onclick = closePanel;
  function row(text, pn, onTap, indent = 0) {
    const li = document.createElement("li"), b = document.createElement("button");
    const t = document.createElement("span"), p = document.createElement("span");
    t.textContent = text; p.className = "pn"; p.textContent = pn;
    b.append(t, p); b.style.paddingLeft = `${10 + indent * 14}px`;
    b.onclick = onTap;
    li.append(b); $("rPanelList").append(li);
    return t;
  }
  $("rToc").onclick = async () => {
    openPanel("toc", "Contents");
    $("rPanelNote").textContent = "…";
    const o = await reader.outline();
    if (panel !== "toc") return;
    $("rPanelNote").textContent = o.length ? "" : "This PDF has no contents of its own. Search, or the page slider, will find your way.";
    for (const x of o) row(x.title, x.page >= 0 ? `p. ${reader.pages[x.page]?.label || x.page + 1}` : "", () => { if (x.page >= 0) { closePanel(); reader.go(x.page); } }, Math.min(x.depth, 4));
  };
  $("rMarks").onclick = async () => {
    openPanel("marks", "Highlights");
    const marks = byPlace(await marksOf(doc));
    $("rPanelNote").textContent = marks.length ? "" : "None yet. Select text to highlight it.";
    markList($("rPanelList"), marks, (m) => { closePanel(); reader.show(m); });
  };
  $("rFind").onclick = () => {
    openPanel("find", "Search");
    if (hits.length) listHits();
    $("rQ").focus();
  };
  let findT = 0;
  $("rQ").oninput = () => { clearTimeout(findT); findT = setTimeout(find, 450); };
  $("rQ").onkeydown = (e) => { if (e.key === "Enter") { e.preventDefault(); clearTimeout(findT); find(); $("rQ").blur(); } };
  async function find() {
    const q = $("rQ").value.trim();
    if (q.length < 2) { endHits(); $("rPanelList").textContent = ""; $("rPanelNote").textContent = ""; return; }
    $("rPanelNote").textContent = "Searching…";
    const r = await reader.search(q, (i, n) => { if (panel === "find") $("rPanelNote").textContent = `Searching… ${i} of ${n} pages`; });
    if (!r) return;                                      // (a newer search took over)
    hits = r; hitAt = 0;
    if (panel === "find") listHits();
  }
  function listHits() {
    const ul = $("rPanelList");
    ul.className = "plist"; ul.textContent = "";
    $("rPanelNote").textContent = hits.length ? `${hits.length}${hits.length >= 500 ? "+" : ""} found` : "Not found in this paper. (A scanned PDF has no text to search.)";
    hits.slice(0, 300).forEach((h, k) => {
      const t = row("", `p. ${h.label}`, () => { closePanel(); goHit(k); });
      t.className = "sn";
      const em = document.createElement("em");
      em.textContent = h.snippet[1];
      t.append("…" + h.snippet[0], em, h.snippet[2] + "…");
    });
  }
  function goHit(k) {
    if (!hits.length) return;
    hitAt = (k + hits.length) % hits.length;
    reader.showHit(hits[hitAt]);
    $("rHitAt").textContent = `${hitAt + 1} / ${hits.length}`;
    $("rHitNav").hidden = false;
  }
  function endHits() { hits = []; $("rHitNav").hidden = true; reader?.clearHits(); }
  $("rHitPrev").onclick = () => goHit(hitAt - 1);
  $("rHitNext").onclick = () => goHit(hitAt + 1);
  $("rHitX").onclick = () => { endHits(); $("rQ").value = ""; };
  $("rBack").onclick = closeDoc;
  function onPage(i, n) {
    if (!doc) return;
    $("rPage").textContent = `${reader.pages[i]?.label || i + 1} · ${i + 1}/${n}`;
    $("rChip").textContent = `${reader.pages[i]?.label || i + 1} · ${i + 1}/${n}`;
    if (document.activeElement !== $("rSlide")) $("rSlide").value = String(i);
    if (!pagesSeen.has(i)) {
      pagesSeen.add(i);
      if (pagesSeen.size > 1 && pagesSeen.size % 7 === 0) alongSay(pagesSeen.size >= 28 && Math.random() < 0.5 ? "along_far" : "along_page", { page: reader.pages[i]?.label || i + 1 });
    }
    alongPoke();
    doc.page = i, doc.label = reader.pages[i]?.label;
    clearTimeout(pageSave); pageSave = setTimeout(() => doc && zstore.setMeta(`doc:${doc.id}`, doc), 1500);
  }
  const paintMode = () => { $("rMode").textContent = $("rd").classList.contains("night") ? "ESPER" : "PAPER"; };
  $("rMode").onclick = () => { const n = !$("rd").classList.contains("night"); $("rd").classList.toggle("night", n); localStorage.setItem(MODE, n ? "esper" : "paper"); paintMode(); };

  /* ------------------------------------------------ marking */
  for (const c of COLOURS) {
    const b = document.createElement("button");
    b.className = "sw"; b.style.setProperty("--c", c.hex); b.setAttribute("aria-label", `highlight ${c.name}`);
    b.onclick = () => mark(c.hex, false);
    $("selColours").append(b);
  }
  $("selNote").onclick = () => mark(COLOURS[0].hex, true);
  function areaMode(on) {
    reader?.setArea(on);
    $("rArea").setAttribute("aria-pressed", String(!!on)); $("rAreaHint").hidden = !on;
    if (on) { getSelection().removeAllRanges(); closePanel(); }
  }
  $("rArea").onclick = () => areaMode($("rArea").getAttribute("aria-pressed") !== "true");
  async function onArea(sel) {
    areaMode(false);
    if (!doc) return;
    const m = { ...sel, id: `m${Date.now().toString(36)}${Math.floor(Math.random() * 1296).toString(36)}`, doc: doc.id, color: COLOURS[2].hex, comment: "", created: ctx.now() };
    await markStore.put(m);
    reader.setMarks(await marksOf(doc));
    ctx.marksChanged?.();
    alongSay("along_figure", {}, true);
    openSheet(m);
  }
  function onSelect(sel) { pending = sel; $("selbar").hidden = !sel || !doc; if (sel) $("rHitNav").hidden = true; else if (hits.length) $("rHitNav").hidden = false; }
  async function mark(color, note) {
    if (!pending || !doc) return;
    const m = { ...pending, id: `m${Date.now().toString(36)}${Math.floor(Math.random() * 1296).toString(36)}`, doc: doc.id, color, comment: "", created: ctx.now() };
    await markStore.put(m);
    getSelection().removeAllRanges(); pending = null; $("selbar").hidden = true;
    reader.setMarks(await marksOf(doc));
    ctx.marksChanged?.();
    alongPoke();
    if (note) openSheet(m); else if (Math.random() < 0.7) alongSay("along_mark", {}, true);
  }
  function openSheet(m) {
    sheetMark = m;
    const q = $("msQuote");
    q.textContent = "";
    if (m.type === "image") {
      if (m.thumb) { const img = document.createElement("img"); img.src = m.thumb; img.alt = "the figure"; q.append(img); }
      q.append(`a figure (p. ${m.pageLabel || m.page + 1})`);
    } else q.textContent = `“${m.text}” (p. ${m.pageLabel || m.page + 1})`;
    sheetThreads = new Set(m.threads || []);
    $("msThreadNew").value = "";
    markStore.all().then((all) => { allThreads = threadsOf(all).map((t) => t.name); paintThreads(); });
    paintThreads();
    $("msNote").value = m.comment || "";
    const g = ctx.soul().glosses.find((x) => x.mark === m.id);
    $("msAltar").checked = !!(g && g.offered);
    $("msZ").hidden = !m.fromZotero;
    $("msDelete").hidden = !!m.fromZotero;
    for (const b of $("msColours").children) b.setAttribute("aria-pressed", String(b.dataset.hex === m.color));
    $("marksheet").hidden = false;
  }
  function paintThreads() {
    const box = $("msThreads");
    box.textContent = "";
    for (const t of new Set([...sheetThreads, ...allThreads])) {
      const b = document.createElement("button");
      b.textContent = t; b.setAttribute("aria-pressed", String(sheetThreads.has(t)));
      b.onclick = () => { if (sheetThreads.has(t)) sheetThreads.delete(t); else sheetThreads.add(t); paintThreads(); };
      box.append(b);
    }
    box.hidden = !box.children.length;
  }
  $("msThreadNew").onkeydown = (e) => {
    if (e.key !== "Enter") return;
    e.preventDefault();
    const t = threadName($("msThreadNew").value);
    if (!t) return;
    const fresh = !allThreads.includes(t);
    sheetThreads.add(t); if (fresh) allThreads.unshift(t);
    $("msThreadNew").value = "";
    paintThreads();
    if (fresh) alongSay("along_thread", { thread: t }, true);
  };
  for (const c of COLOURS) {
    const b = document.createElement("button");
    b.className = "sw"; b.dataset.hex = c.hex; b.style.setProperty("--c", c.hex); b.setAttribute("aria-label", c.name);
    b.onclick = () => { if (sheetMark && !sheetMark.fromZotero) { sheetMark.color = c.hex; for (const x of $("msColours").children) x.setAttribute("aria-pressed", String(x === b)); } };
    $("msColours").append(b);
  }
  $("msDone").onclick = async () => {
    const m = sheetMark;
    $("marksheet").hidden = true;
    if (!m || !doc) return;
    const note = $("msNote").value.trim(), soul = ctx.soul();
    const t = $("msThreadNew").value.trim() ? threadName($("msThreadNew").value) : "";
    if (t) sheetThreads.add(t);
    const threads = [...sheetThreads], moved = threads.join("|") !== (m.threads || []).join("|");
    m.threads = threads;
    if (!m.fromZotero) {
      if (m.zkey && (note !== m.comment || moved)) m.dirty = true;
      m.comment = note;
      await markStore.put(m);
    } else if (moved) await markStore.put({ ...m });   // (Zotero's highlight: its threads kept here, beside it)
    let g = soul.glosses.find((x) => x.mark === m.id);
    if (note && !g) {
      const r = ctx.S.addGloss(soul, ctx.now(), { title: doc.title, author: doc.author, text: note, offered: $("msAltar").checked, quote: m.type === "image" ? "" : m.text, page: m.pageLabel || String(m.page + 1), doc: doc.id, cite: doc.cite, mark: m.id, threads });
      ctx.speak($("msAltar").checked ? "gloss_offered" : "gloss_good");
      alongSay("along_note", {}, true);
      if (r.woke) ctx.speak("woke");
    } else if (g) { if (note) g.text = note; g.offered = $("msAltar").checked; g.threads = threads; }
    ctx.save();
    reader.setMarks(await marksOf(doc));
    ctx.marksChanged?.();
  };
  $("msDelete").onclick = async () => {
    const m = sheetMark;
    $("marksheet").hidden = true;
    if (!m || m.fromZotero) return;
    if (m.zkey && !confirm("This highlight was sent to Zotero. Remove it here only? (It stays in Zotero.)")) return;
    await markStore.remove(m.id);
    reader.setMarks(await marksOf(doc));
    ctx.marksChanged?.();
  };

  /* ------------------------------------------------ to Zotero, and out */
  $("rMenuBtn").onclick = () => { $("rMenu").hidden = !$("rMenu").hidden; closePanel(); };
  $("rZotero").onclick = async () => {
    $("rMenu").hidden = true;
    if (!doc || !doc.att || !z) return;
    if (!cred.write) { status("rStatus", "This key is read only. Make a key with write access on zotero.org to send highlights.", "err"); return; }
    const marks = (await markStore.of(doc.id)).filter((m) => !m.zkey);
    if (!marks.length) { status("rStatus", "Nothing new to send: every highlight here is in Zotero already.", "good"); return; }
    status("rStatus", `Sending ${marks.length} highlight${marks.length > 1 ? "s" : ""} to Zotero…`);
    try {
      const r = await z.create(marks.map((m) => annotationOf(m, doc.att)));
      let ok = 0;
      for (const [i, it] of Object.entries(r.successful || {})) { const m = marks[Number(i)]; m.zkey = it.key; m.zversion = it.version; await markStore.put(m); ok++; }
      const bad = Object.values(r.failed || {});
      if (bad.length) {
        status("rStatus", `Zotero took ${ok}, refused ${bad.length}: ${bad[0].code} ${bad[0].message}. You can send them as a note on the paper instead.`, "err");
        $("rNoteFallback").hidden = false;
      } else status("rStatus", `${ok} highlight${ok > 1 ? "s" : ""} sent. Sync Zotero on your computer: they should show on the PDF there.`, "good");
    } catch (e) { status("rStatus", "Zotero: " + ctx.plain(e), "err"); $("rNoteFallback").hidden = false; }
  };
  $("rNoteFallback").onclick = async () => {
    if (!doc || !z) return;
    try {
      await z.create([noteOf(await markStore.of(doc.id), doc.parent, doc.title)]);
      status("rStatus", "Sent as a note on the paper in Zotero.", "good");
      $("rNoteFallback").hidden = true;
    } catch (e) { status("rStatus", "Zotero: " + ctx.plain(e), "err"); }
  };
  $("rExport").onclick = async () => {
    $("rMenu").hidden = true;
    if (!doc) return;
    download(doc, await marksOf(doc));
  };
  function download(d, marks) {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([markdownOf(d, marks)], { type: "text/markdown" }));
    a.download = `${(d.cite || d.title).replace(/[^\w-]+/g, "_").slice(0, 60)}.md`;
    document.body.append(a); a.click(); a.remove();
  }

  function status(id, text, kind = "") { const el = $(id); el.textContent = text; el.className = "status" + (kind ? " " + kind : ""); el.hidden = !text; }

  paintAccount();
  paintHearth();
  load();
  return {
    shown: async () => { const t = (await zstore.meta("synced")) || 0; if (cred && Date.now() - t > 10 * 60e3) sync(); },
    get reader() { return reader; },
    get sky() { return sky; },
    set hearth(h) { hearth = h; paintHearth(); },
    open: openDoc,
  };
}
