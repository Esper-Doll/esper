// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the reading as an Obsidian vault's folder (ESPER/): a note per paper (its highlights as quotes
// with block ids, your notes under them, its threads as links), a note per thread (the highlights embedded from
// their papers), the glosses written in RITES, the figures as pictures. The same shape as the firmament (graph.js),
// so Obsidian's graph shows what ESPER's does. Saved as a zip now; sent to the Hearth (hearth.js) when there is one.
// ESPER owns ESPER/ and writes it whole each time: your own notes go elsewhere in the vault and link in.

// a name safe as a file name on every system and as an Obsidian link
export const safeName = (s) => String(s || "untitled").replace(/[\\/:*?"<>|#^[\]]+/g, " ").replace(/\s+/g, " ").trim().slice(0, 80) || "untitled";
const blockId = (id) => String(id).toLowerCase().replace(/[^a-z0-9-]+/g, "-").replace(/^-+|-+$/g, "");
const yamlStr = (s) => JSON.stringify(String(s ?? ""));
const yamlList = (xs) => `[${xs.map(yamlStr).join(", ")}]`;
const zoteroLink = (d) => (d.parent ? `zotero://select/library/items/${d.parent}` : "");

// the paper notes' names: a citation key where there is one (as Zotero users name them), else the title; unique
export function paperNames(docs) {
  const names = new Map(), used = new Set();
  for (const [id, d] of docs) {
    let n = safeName(d.cite || d.title), k = 2;
    while (used.has(n.toLowerCase())) n = `${safeName(d.cite || d.title)} ${k++}`;
    used.add(n.toLowerCase()); names.set(id, n);
  }
  return names;
}
const byPlace = (ms) => [...ms].sort((a, b) => a.page - b.page || (b.rects?.[0]?.[3] ?? 0) - (a.rects?.[0]?.[3] ?? 0));
const page = (m) => m.pageLabel || m.page + 1;
const day = (t) => new Date(t).toISOString().slice(0, 10);

// [{path, text} | {path, bytes}]: docs: id -> {title, author, year, cite, parent}; marks; glosses (soul's)
export function vaultFiles({ docs, marks, glosses = [], now = Date.now() }) {
  const files = [], names = paperNames(docs), threadNote = (t) => `[[ESPER/Threads/${safeName(t)}|${t}]]`;
  const byDoc = new Map(), threads = new Map();
  for (const m of marks) {
    if (!byDoc.has(m.doc)) byDoc.set(m.doc, []);
    byDoc.get(m.doc).push(m);
    for (const t of m.threads || []) { if (!threads.has(t)) threads.set(t, []); threads.get(t).push(m); }
  }
  const glossOf = new Map(glosses.filter((g) => g.mark).map((g) => [g.mark, g]));
  files.push({ path: "ESPER/README.md", text: `# ESPER\n\nWritten by ESPER's phone companion on ${day(now)}. ESPER rewrites this folder each time it is saved: write your own notes outside it and link in (a highlight: \`![[ESPER/Papers/name#^id]]\`).\n\n- Papers/: a note per paper, its highlights and your notes on them\n- Threads/: a note per thread, its highlights from every paper\n- Glosses.md: what you wrote in RITES\n- Figures/: figures you boxed\n` });

  for (const [id, ms] of byDoc) {
    const d = docs.get(id) || { title: "untitled" }, ts = [...new Set(ms.flatMap((m) => m.threads || []))].sort();
    let md = `---\ntitle: ${yamlStr(d.title)}\n`;
    if (d.author) md += `author: ${yamlStr(d.author)}\n`;
    if (d.year) md += `year: ${yamlStr(d.year)}\n`;
    if (d.cite) md += `citekey: ${yamlStr(d.cite)}\n`;
    if (zoteroLink(d)) md += `zotero: ${yamlStr(zoteroLink(d))}\n`;
    md += `threads: ${yamlList(ts)}\ntags: [esper, paper]\n---\n\n# ${d.title}\n\n`;
    md += [[d.author, d.year].filter(Boolean).join(", "), d.cite ? `[@${d.cite}]` : "", zoteroLink(d) ? `[Open in Zotero](${zoteroLink(d)})` : ""].filter(Boolean).join(" · ") + "\n";
    if (ts.length) md += `\nThreads: ${ts.map(threadNote).join(", ")}\n`;
    md += `\n## Highlights\n`;
    for (const m of byPlace(ms)) {
      const bid = blockId(m.id);
      if (m.type === "image") {
        const fig = `ESPER/Figures/${bid}.jpg`, bytes = m.thumb ? dataBytes(m.thumb) : null;
        if (bytes) files.push({ path: fig, bytes });
        md += `\n${bytes ? `![[${fig}]]` : "[figure]"}\n(figure, p. ${page(m)}) ^${bid}\n`;
      } else md += `\n> ${m.text.replace(/\n+/g, " ")}\n> (p. ${page(m)}) ^${bid}\n`;
      const g = glossOf.get(m.id), note = m.comment || g?.text || "";
      if (note) md += `\n${note}\n`;
      if (m.threads?.length) md += `\n${m.threads.map(threadNote).join(" ")}\n`;
    }
    const loose = glosses.filter((g) => g.doc === id && !g.mark);
    if (loose.length) { md += `\n## Glosses\n`; for (const g of loose) md += `\n${g.text}\n`; }
    files.push({ path: `ESPER/Papers/${names.get(id)}.md`, text: md });
  }

  for (const [t, ms] of [...threads].sort((a, b) => a[0].localeCompare(b[0]))) {
    const docsIn = [...new Set(ms.map((m) => m.doc))];
    let md = `---\nthread: ${yamlStr(t)}\ntags: [esper, thread]\n---\n\n# ${t}\n\n${ms.length} highlight${ms.length === 1 ? "" : "s"} across ${docsIn.length} paper${docsIn.length === 1 ? "" : "s"}.\n`;
    for (const id of docsIn) {
      const d = docs.get(id) || { title: "untitled" };
      md += `\n## [[ESPER/Papers/${names.get(id)}|${d.title}]]\n`;
      for (const m of byPlace(ms.filter((x) => x.doc === id))) md += `\n![[ESPER/Papers/${names.get(id)}#^${blockId(m.id)}]]\n`;
    }
    files.push({ path: `ESPER/Threads/${safeName(t)}.md`, text: md });
  }

  const free = glosses.filter((g) => !g.doc);
  if (free.length) {
    let md = `---\ntags: [esper, glosses]\n---\n\n# Glosses\n\nWritten in RITES.\n`;
    for (const g of [...free].sort((a, b) => a.created - b.created)) md += `\n## ${g.title}${g.author ? ` (${g.author})` : ""}\n\n*${day(g.created)}*${g.offered ? " · laid on the altar" : ""}\n\n${g.text}\n`;
    files.push({ path: "ESPER/Glosses.md", text: md });
  }
  return files;
}
function dataBytes(url) {
  const m = /^data:[^;]+;base64,(.*)$/.exec(url || "");
  if (!m) return null;
  const s = atob(m[1]), b = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i);
  return b;
}
