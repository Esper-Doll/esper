// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: a paper's facts, as its own page in the CODEX shows them (codex.js), from the Zotero item; its
// highlights in reading order; its notes as plain text; Markdown of the lot.
import { citekey } from "./zotero.js";

const name = (c) => c.name || [c.firstName, c.lastName].filter(Boolean).join(" ");
const ROLE = { editor: "ed.", translator: "trans.", seriesEditor: "series ed.", bookAuthor: "" };

// {title, by, pub, tags[], cols[], abstract, doi}: it may be null (a PDF from the phone: what the doc knows)
export function paperFacts(it, cols = [], d = {}) {
  if (!it) return { title: d.title || "untitled", by: [d.author, d.year].filter(Boolean).join(" · "), pub: "", tags: [], cols: [], abstract: "", doi: "" };
  const cs = it.creators || [];
  const people = cs.map((c) => `${name(c)}${ROLE[c.creatorType] ? ` (${ROLE[c.creatorType]})` : ""}`).filter((x) => x.trim());
  const by = [people.length > 6 ? `${people.slice(0, 5).join(", ")} and ${people.length - 5} more` : people.join(", "), it.date || ""].filter(Boolean).join(" · ");
  const where = it.publicationTitle || it.bookTitle || it.proceedingsTitle || it.websiteTitle || it.university || it.publisher || "";
  const pub = [where, it.volume ? `vol. ${it.volume}` : "", it.issue ? `no. ${it.issue}` : "", it.pages ? `pp. ${it.pages}` : "",
    where === it.publisher ? "" : it.publisher || "", it.place || ""].filter(Boolean).join(", ");
  const byKey = new Map(cols.map((c) => [c.key, c.name]));
  return {
    title: it.title || d.title || "untitled", by, pub,
    tags: (it.tags || []).map((t) => t.tag).filter(Boolean),
    cols: (it.collections || []).map((k) => byKey.get(k)).filter(Boolean),
    abstract: (it.abstractNote || "").trim(), doi: it.DOI || "", cite: citekey(it),
  };
}

// a Zotero note (HTML) as plain text: paragraphs kept, tags gone, the common entities read
export function noteText(html = "") {
  return String(html)
    .replace(/<\s*br\s*\/?>/gi, "\n")
    .replace(/<\/(p|div|h[1-6]|li|blockquote|tr)>/gi, "\n")
    .replace(/<li[^>]*>/gi, "· ")
    .replace(/<[^>]*>/g, "")
    .replace(/&nbsp;/g, " ").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&quot;/g, '"').replace(/&#39;|&apos;/g, "'")
    .replace(/&#(\d+);/g, (_, n) => String.fromCodePoint(Number(n))).replace(/&amp;/g, "&")
    .replace(/[ \t]+\n/g, "\n").replace(/\n{3,}/g, "\n\n").trim();
}

// highlights in reading order: by page, then top to bottom, then left to right
export function byPlace(marks) {
  return [...marks].sort((a, b) => a.page - b.page || (b.rects?.[0]?.[3] ?? 0) - (a.rects?.[0]?.[3] ?? 0) || (a.rects?.[0]?.[0] ?? 0) - (b.rects?.[0]?.[0] ?? 0));
}

export function markdownOf(d, marks) {
  let md = `# ${d.title}\n\n${[d.author, d.year].filter(Boolean).join(", ")}${d.cite ? ` [@${d.cite}]` : ""}\n`;
  for (const m of byPlace(marks)) md += `\n> ${m.type === "image" ? "[figure]" : m.text}\n> (p. ${m.pageLabel || m.page + 1})${m.threads?.length ? ` ${m.threads.map((t) => `#${t.replace(/ /g, "-")}`).join(" ")}` : ""}\n${m.comment ? `\n${m.comment}\n` : ""}`;
  return md;
}
