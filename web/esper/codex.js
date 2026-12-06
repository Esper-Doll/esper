// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the CODEX. The owner's Zotero library (zotero.js), papers opened in the reader (reader.js), their
// highlights kept here and sent back to Zotero; a PDF from the phone itself too. A highlight with a note is a gloss
// (soul.js): the Catechism asks about it, it may be laid on the altar. Opening a paper begins a Reading.
import { Zotero, annotationOf, noteOf, citekey, authors, year, isPDF, stored } from "./zotero.js";
import { Reader, COLOURS } from "./reader.js";
import { zstore, pdfStore, markStore } from "./library.js";

const $ = (id) => document.getElementById(id);
const CRED = "esper.zotero", MODE = "esper.readerMode";
const SKIP = new Set(["attachment", "note", "annotation"]);

export function initCodex(ctx) {          // ctx: {soul(), save(), speak(), toast(), now(), S, startReading(), plain()}
  let z = null, cred = JSON.parse(localStorage.getItem(CRED) || "null"), items = [], cols = [], shown = 60, doc = null;
  let reader = null, pending = null, sheetMark = null, pageSave = 0;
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
    if (!confirm("Forget the Zotero key on this phone? The synced library is cleared here; your highlights stay.")) return;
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
    const counts = new Map();
    for (const m of await markStore.all()) counts.set(m.doc, (counts.get(m.doc) || 0) + 1);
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
      b.querySelector(".tags").textContent = [att ? (stored(att) ? (cached.has(att.key) ? "PDF · ON PHONE" : "PDF") : "PDF ON COMPUTER") : "", n ? `${n} MARK${n > 1 ? "S" : ""}` : ""].filter(Boolean).join(" · ");
      b.disabled = !att;
      b.onclick = () => openItem(it, att);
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
      b.onclick = async () => { const bytes = await pdfStore.get(id); if (bytes) openDoc(m, bytes); else ctx.toast("That file is no longer on this phone."); };
      li.append(b); ul.append(li);
    }
    $("zRecentBox").hidden = !ul.children.length;
  }

  /* ------------------------------------------------ opening a paper */
  async function openItem(it, att) {
    if (!stored(att)) { ctx.toast("This PDF is only on your computer (a linked file). Open it from this phone's files below."); return; }
    let bytes = await pdfStore.get(att.key);
    if (!bytes) {
      ctx.toast("Fetching the PDF from Zotero…");
      try { bytes = await z.file(att.key); await pdfStore.put(att.key, bytes); }
      catch (e) { ctx.toast("Could not fetch it: " + ctx.plain(e)); return; }
    }
    const old = (await zstore.meta(`doc:${att.key}`)) || {};
    openDoc({ ...old, id: att.key, att: att.key, parent: it.key, title: it.title || att.title || "untitled", author: authors(it), year: year(it), cite: citekey(it) }, bytes);
  }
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
  async function openDoc(d, bytes) {
    doc = d;
    $("v-reader").hidden = false; document.body.classList.add("reading");
    $("rTitle").textContent = d.title; $("rPage").textContent = "";
    $("rd").classList.toggle("night", (localStorage.getItem(MODE) || "esper") === "esper");
    paintMode();
    reader ||= new Reader($("rd"), { select: onSelect, tapMark: openSheet, page: onPage });
    try {
      const r = await reader.open(bytes, await marksOf(d), d.page || 0);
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
    $("selbar").hidden = true; $("marksheet").hidden = true; $("rMenu").hidden = true;
    if (reader) reader.close();
    doc = null;
    render();
  }
  $("rBack").onclick = closeDoc;
  function onPage(i, n) {
    if (!doc) return;
    $("rPage").textContent = `${reader.pages[i]?.label || i + 1} · ${i + 1}/${n}`;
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
  function onSelect(sel) { pending = sel; $("selbar").hidden = !sel || !doc; }
  async function mark(color, note) {
    if (!pending || !doc) return;
    const m = { ...pending, id: `m${Date.now().toString(36)}${Math.floor(Math.random() * 1296).toString(36)}`, doc: doc.id, color, comment: "", created: ctx.now() };
    await markStore.put(m);
    getSelection().removeAllRanges(); pending = null; $("selbar").hidden = true;
    reader.setMarks(await marksOf(doc));
    if (note) openSheet(m);
  }
  function openSheet(m) {
    sheetMark = m;
    $("msQuote").textContent = `“${m.text}” (p. ${m.pageLabel || m.page + 1})`;
    $("msNote").value = m.comment || "";
    const g = ctx.soul().glosses.find((x) => x.mark === m.id);
    $("msAltar").checked = !!(g && g.offered);
    $("msZ").hidden = !m.fromZotero;
    $("msDelete").hidden = !!m.fromZotero;
    for (const b of $("msColours").children) b.setAttribute("aria-pressed", String(b.dataset.hex === m.color));
    $("marksheet").hidden = false;
  }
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
    if (!m.fromZotero) {
      if (m.zkey && (note !== m.comment)) m.dirty = true;
      m.comment = note;
      await markStore.put(m);
    }
    let g = soul.glosses.find((x) => x.mark === m.id);
    if (note && !g) {
      const r = ctx.S.addGloss(soul, ctx.now(), { title: doc.title, author: doc.author, text: note, offered: $("msAltar").checked, quote: m.text, page: m.pageLabel || String(m.page + 1), doc: doc.id, cite: doc.cite, mark: m.id });
      ctx.speak($("msAltar").checked ? "gloss_offered" : "gloss_good");
      if (r.woke) ctx.speak("woke");
    } else if (g) { if (note) g.text = note; g.offered = $("msAltar").checked; }
    ctx.save();
    reader.setMarks(await marksOf(doc));
  };
  $("msDelete").onclick = async () => {
    const m = sheetMark;
    $("marksheet").hidden = true;
    if (!m || m.fromZotero) return;
    if (m.zkey && !confirm("This highlight was sent to Zotero. Remove it here only? (It stays in Zotero.)")) return;
    await markStore.remove(m.id);
    reader.setMarks(await marksOf(doc));
  };

  /* ------------------------------------------------ to Zotero, and out */
  $("rMenuBtn").onclick = () => { $("rMenu").hidden = !$("rMenu").hidden; };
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
    const marks = (await marksOf(doc)).sort((a, b) => a.page - b.page || b.rects[0]?.[3] - a.rects[0]?.[3]);
    let md = `# ${doc.title}\n\n${[doc.author, doc.year].filter(Boolean).join(", ")}${doc.cite ? ` [@${doc.cite}]` : ""}\n`;
    for (const m of marks) md += `\n> ${m.text}\n> (p. ${m.pageLabel || m.page + 1})\n${m.comment ? `\n${m.comment}\n` : ""}`;
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([md], { type: "text/markdown" }));
    a.download = `${(doc.cite || doc.title).replace(/[^\w-]+/g, "_").slice(0, 60)}.md`;
    document.body.append(a); a.click(); a.remove();
  };

  function status(id, text, kind = "") { const el = $(id); el.textContent = text; el.className = "status" + (kind ? " " + kind : ""); el.hidden = !text; }

  paintAccount();
  load();
  return {
    shown: async () => { const t = (await zstore.meta("synced")) || 0; if (cred && Date.now() - t > 10 * 60e3) sync(); },
    open: openDoc,
  };
}
