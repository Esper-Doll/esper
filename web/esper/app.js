// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the page. The Toiler at home and the goddess's altar (ALTAR), the rites that tend them (RITES), the
// keyboard's screen and the pad over it (SÉANCE), the keyboard's link, backups, colour and her keeping (KEEP). Her state: soul.js; her words: voice.js
// and lines.json; her house: toiler.js; what the phone keeps: library.js.
import { connect, EsperLink, CAP, readBackup, CMD, r14, FEATURE, EV, parseEvent } from "./esperlink.js";
import { library, soulStore } from "./library.js";
import { MockEsper } from "./mockdevice.js";
import { THEMES, applyTheme, shades } from "./themes.js";
import { loadClips, HousePlayer, Altar, ACTS, ROOMS, actName } from "./toiler.js";
import * as S from "./soul.js";
import { loadLines, say, lastLine, judge } from "./voice.js";
import { XYPad, TARGETS, targetOf } from "./pad.js";
import { Screen, parsePage, Follower, LINK, loadRecording } from "./seance.js";
import { FaderBank } from "./faders.js";
import { initCodex } from "./codex.js";
import { markStore, zstore } from "./library.js";
import { askOf, near, highlightAskable, dueOf, pairOf, sentenceOf, streak, emptyGlass, fitGlass, glassedThreads, glossGlassed } from "./study.js";
import { Hearth } from "./hearth.js";

export const APP_VERSION = "0.13.1";
let codex = null;
const $ = (id) => document.getElementById(id);
const params = new URLSearchParams(location.search);
const DEMO = params.has("demo");
const plain = (e) => (e && e.message) || String(e);
const when = (t) => new Date(t).toLocaleString(undefined, { dateStyle: "medium", timeStyle: "short" });

// the clock: real time, or moved on in the workshop (kept on this device only)
let offset = Number(localStorage.getItem("esper.offset") || 0);
const now = () => Date.now() + offset;

let soul = null, lines = null, link = null, busy = false, player = null, altar = null, saveTimer = 0, lastSpoke = 0, clipSet = null;
const save = () => { clearTimeout(saveTimer); saveTimer = setTimeout(() => soulStore.save(soul).catch((e) => toast("She could not be kept: " + plain(e))), 300); };

function toast(text, btn, f) {
  $("toastText").textContent = text;
  $("toastBtn").hidden = !btn;
  if (btn) { $("toastBtn").textContent = btn; $("toastBtn").onclick = () => { $("toast").hidden = true; f(); }; }
  $("toast").hidden = false;
  clearTimeout(toast.t);
  if (!btn) toast.t = setTimeout(() => { $("toast").hidden = true; }, 3500);
}
// anything that breaks: said on the screen, not lost (so it can be told, and fixed)
function shout(e) {
  const m = (e && (e.message || e.reason?.message || e.reason)) || String(e);
  console.error(e);
  toast(`Something broke: ${String(m).slice(0, 160)}`);
}
addEventListener("error", (e) => shout(e.error || e.message));
addEventListener("unhandledrejection", (e) => shout(e.reason));
function status(el, text, kind = "") { el.textContent = text; el.className = "status" + (kind ? " " + kind : ""); }

/* ---------------------------------------------------------------- views */
function show(view) {
  for (const b of document.querySelectorAll("nav button")) b.setAttribute("aria-current", b.dataset.view === view ? "page" : "false");
  for (const v of document.querySelectorAll(".view")) v.hidden = v.id !== `v-${view}`;
  if (soul) renderSeance();
  if (view === "codex" && codex) codex.shown();
  if (view === "rites") renderRites();
  history.replaceState(null, "", `#${view}`);
  scrollTo(0, 0);
}
for (const b of document.querySelectorAll("nav button")) b.onclick = () => show(b.dataset.view);
// on a computer: 1 to 5 for the pages (not while typing, nor over the reader or the firmament)
addEventListener("keydown", (e) => {
  if (e.altKey || e.ctrlKey || e.metaKey || e.repeat || !/^[1-5]$/.test(e.key)) return;
  if (e.target.closest?.("input, textarea, select, [contenteditable]")) return;
  if (!$("v-reader").hidden || !$("v-stars").hidden) return;
  e.preventDefault();
  show(document.querySelectorAll("nav button")[Number(e.key) - 1].dataset.view);
});

/* ---------------------------------------------------------------- theme */
let colors = null;
function theme(i) {
  const t = applyTheme(i), s = shades(t), css = (c) => `rgb(${c.join(" ")})`;
  colors = Object.fromEntries(Object.entries(s).map(([k, v]) => [k, css(v)]));
  if (player) player.theme(t);
  if (altar) altar.theme(t);
  pad.colors = colors; pad.draw();
  if (soul) renderSeance();
  for (const b of $("swatches").children) b.setAttribute("aria-pressed", String(Number(b.dataset.i) === i));
}
THEMES.forEach((t, i) => {
  const b = document.createElement("button"), css = (c) => `rgb(${c.join(" ")})`;
  b.dataset.i = i;
  b.style.cssText = `background:${css(t.bg)};color:${css(t.text)};border-color:${css(t.frame)}`;
  const sw = document.createElement("span");
  for (const c of [t.frame, ...t.tc]) { const x = document.createElement("i"); x.style.background = css(c); sw.append(x); }
  b.append(sw, t.name);
  b.onclick = () => { soul.settings.theme = i; save(); theme(i); };
  $("swatches").append(b);
});

/* ---------------------------------------------------------------- her words */
// Without words: once a Hearth has been paired, the Toiler speaks only while it can be reached (her words come from
// there, in time); when it can't, she goes nonverbal: marks and gestures. Before any Hearth, her written lines.
const EVER = "esper.hearthEver";
let hearthUp = null;
const mute = () => localStorage.getItem(EVER) === "1" && hearthUp === false;
async function pingHearth() {
  const h = Hearth.load(), was = hearthUp;
  if (!h) { hearthUp = null; return; }
  try { await h.hello(); hearthUp = true; } catch { hearthUp = false; }
  if (was === false && hearthUp) speak("hearth_back");
  else if (was !== hearthUp && soul) speak(hearthUp ? "hello" : "hearth_cold");
}
const GESTURES = [
  [/^(hello|morning|hearth_back)/, ["✶", "…!", "~ ✶"]], [/^late|^dormant/, ["…", "z z"]], [/^woke/, ["!", "…!"]],
  [/^hearth_cold/, ["…", "· · ·"]], [/^idle/, ["…", "~", "✶"]], [/^reading/, ["…", "✶"]],
  [/^gloss_offered/, ["♡", "✶ ♡"]], [/^gloss|^along_note/, ["✶", "✶ ✶"]], [/^catechism_yes/, ["!", "✶!"]],
  [/^catechism_kinda/, ["~", "…?"]], [/^catechism_no/, ["…", "?"]], [/^catechism/, ["?", "…?"]],
  [/^along_mark|^along_thread/, ["✶", "!"]], [/^along_figure/, ["!", "◻"]], [/^along_idle/, ["?", "…?"]],
  [/^oracle_pair/, ["✶ … ✶"]], [/^offering/, ["~", "✶"]],
];
function gesture(moment) {
  const g = (GESTURES.find(([re]) => re.test(moment)) || [null, ["…"]])[1];
  return g[Math.floor(Math.random() * g.length)];
}
function speak(moment, fill = {}) {
  if (!soul || !lines) return;
  const t = now();
  let line = mute() ? gesture(moment) : say(lines, soul, t, "toiler", moment, { ...fill, ...placeFill() });
  if (!line) return;
  const said = mute() ? null : lastLine();
  if (soul.settings.silence) line = ["…", "✶", "†", "‥ ✶ ‥"][Math.floor(Math.random() * 4)];
  $("toilerLine").textContent = line;
  showTaste(soul.settings.silence ? null : said);
  lastSpoke = Date.now();
  save();
}
// kindle / snuff: the owner teaching her taste, a line at a time
let judging = null;
function showTaste(said) {
  judging = said;
  $("taste").hidden = !said;
  if (said) for (const [id, v] of [["tKindle", "kindle"], ["tSnuff", "snuff"]])
    $(id).setAttribute("aria-pressed", String(!!soul.taste?.[v === "kindle" ? "kindled" : "snuffed"]?.[said.key]));
}
function verdict(said, v, after) {
  if (!said) return;
  const on = !!soul.taste?.[v === "kindle" ? "kindled" : "snuffed"]?.[said.key];
  judge(soul, now(), said, on ? null : v);
  save(); paintTaste(); after?.();
  if (!on) toast(v === "kindle" ? "Kindled. She'll say it more." : "Snuffed. She won't say that again.");
}
$("tKindle").onclick = () => verdict(judging, "kindle", () => showTaste(judging));
$("tSnuff").onclick = () => verdict(judging, "snuff", () => showTaste(judging));
function paintTaste() {
  const k = Object.keys(soul.taste?.kindled || {}).length, s = Object.keys(soul.taste?.snuffed || {}).length;
  $("tasteNote").textContent = k || s ? `Her taste so far: ${k} line${k === 1 ? "" : "s"} kindled, ${s} snuffed. (Kept with her, for tuning her voice one day.)` : "Kindle or snuff what she says, under her words on the altar: she learns your taste.";
  $("tasteClear").hidden = !s;
}
$("tasteClear").onclick = () => {
  if (!confirm("Let every snuffed line back? She may say them again.")) return;
  for (const key of Object.keys(soul.taste.snuffed)) judge(soul, now(), { key, text: "" }, null);
  save(); paintTaste();
};
function oracle(moment, fill = {}) {
  if (mute()) return;                                // (the Hearth cold: her last words stay where they are)
  const line = lines && say(lines, soul, now(), "goddess", moment, fill);
  if (line) $("oracle").textContent = line;
  save();
}
function placeFill() {
  const p = player?.now;
  return p ? { room: ROOMS[p.room], doing: actName(p.room, p.act) } : {};
}

/* ---------------------------------------------------------------- her house and the altar */
// her scene and its caption, always together
function playAt(room, act) {
  player.play(room, act);
  $("caption").textContent = `She's in the ${ROOMS[room]}, ${actName(room, act)}.`;
}
function nextClip() {
  const t = now(), want = S.place(soul, t);
  let room, act;
  if (want) [room, act] = want;
  else {                                            // anything, by the firmware's own weights, not what she just did
    const all = [];
    ACTS.forEach((acts, r) => acts.forEach(([, w], a) => { if (!(player?.now && player.now.room === r && player.now.act === a)) for (let k = 0; k < w; k++) all.push([r, a]); }));
    [room, act] = all[Math.floor(Math.random() * all.length)];
  }
  playAt(room, act);
  const chat = soul.settings.chat, m = S.mood(soul, t);
  if (Date.now() - lastSpoke < 45e3) return;         // (what she just said stays up a while)
  if ((chat === "talkative" && Math.random() < 0.5) || (chat === "present" && Math.random() < 0.2)) idleLine(m);
}
function idleLine(m = S.mood(soul, now())) {
  if (m === "radiant") return speak("idle_radiant");
  if (m === "distant") return speak("idle_distant");
  if (m === "dormant" || m === "away") return speak("dormant");
  speak("idle_present");
}

const MOOD_WORDS = { radiant: "she glows", present: "she is near", distant: "she is distant", dormant: "she sleeps", away: "away · she sleeps" };
function renderAltar() {
  const t = now();
  S.advance(soul, t);
  const m = S.mood(soul, t);
  altar.set(soul.favour, m === "dormant" || m === "away");
  $("moodWord").textContent = MOOD_WORDS[m];
  const st = streak(soul.readings, t), wk = $("streakWk");
  wk.textContent = "";
  st.week.forEach((on, k) => { const x = document.createElement("i"); x.className = (on ? "on" : "") + (k === 6 ? " today" : ""); wk.append(x); });
  $("streakN").textContent = st.days ? `${st.days} day${st.days > 1 ? "s" : ""}` : "—";
  $("streak").setAttribute("aria-label", `reading streak: ${st.days} days`);
  const th = S.tomorrowsThing(soul, t);
  $("tomorrow").hidden = !th;
  if (th) $("tomorrow").textContent = `You said you'd do: ${th}`;
  save();
}

// the first look of the day: a morning line and the goddess's oracle (from the owner's own glosses when there are)
function greet(woke) {
  const t = now(), hour = new Date(t).getHours(), today = new Date(t).toDateString();
  const m = S.mood(soul, t);
  if (woke) { speak("woke"); oracle("absence"); return; }
  if (m === "distant" || m === "dormant") { idleLine(m); oracle("absence"); return; }
  if (hour >= 1 && hour < 5) { speak("late"); oracle("late"); return; }
  if (soul.lastGreet !== today) {
    soul.lastGreet = today;
    const open = soul.glosses.filter((x) => !glossGlassed(x, glass, glassT));   // (under glass: never her material)
    const pair = Math.random() < 0.5 && m !== "dormant" ? pairOf(open) : null;
    if (pair) {
      const a = sentenceOf(pair.a.text, 64), b = sentenceOf(pair.b.text, 64);
      if (a && b) {
        $("oracle").textContent = `${a} ✶ ${b}`;
        speak("oracle_pair", { title: pair.a.title, other: pair.b.title, thread: pair.thread });
        return;
      }
    }
    if (hour < 12) speak("morning", { thing: S.tomorrowsThing(soul, t) }); else speak("hello");
    const g = open[Math.floor(Math.random() * open.length)];
    const sentence = g && g.text.split(/(?<=[.!?])\s+/).find((x) => x.length > 12 && x.length < 90);
    if (sentence && m !== "dormant") $("oracle").textContent = sentence.replace(/^\w/, (c) => c.toUpperCase());
    else oracle("oracle");
    return;
  }
  idleLine(m);
  if (m === "radiant") oracle("radiant");
}

/* ---------------------------------------------------------------- the Reading */
const MINS = [15, 25, 45, 60];
let readingTimer = 0;
function renderReading() {
  const r = soul.reading;
  $("readingIdle").hidden = !!r; $("readingOn").hidden = !r;
  clearInterval(readingTimer);
  if (!r) return;
  const tick = () => {
    const left = S.readingLeft(soul, now());
    if (left <= 0) return finishReading(true);
    const m = Math.floor(left / 60e3), s = Math.floor(left / 1000) % 60;
    $("readingClock").textContent = `${m}:${String(s).padStart(2, "0")}`;
    $("readingNote").textContent = `until ${new Date(r.start + r.mins * 60e3 - offset).toLocaleTimeString(undefined, { hour: "numeric", minute: "2-digit" })}`;
  };
  tick();
  readingTimer = setInterval(tick, 1000);
}
for (const n of MINS) {
  const b = document.createElement("button");
  b.textContent = `${n} min`; b.dataset.n = n;
  b.onclick = () => { soul.settings.reading = n; save(); paintMins(); };
  $("readingMins").append(b);
}
const paintMins = () => { for (const b of $("readingMins").children) b.setAttribute("aria-pressed", String(Number(b.dataset.n) === soul.settings.reading)); };
$("readingStart").onclick = () => {
  S.startReading(soul, now(), soul.settings.reading);
  save(); renderReading(); nextClip();
  speak("reading_start", { mins: soul.settings.reading });
};
$("readingStop").onclick = () => finishReading(false);
function finishReading(full) {
  clearInterval(readingTimer);
  const r = S.endReading(soul, now());
  if (!r) return;
  save(); renderReading(); renderAltar(); nextClip();
  if (r.counted) speak("reading_end", { mins: r.done }); else speak("reading_short");
  if (r.woke) speak("woke");
  if (full) notify("The Reading is over", `${r.done} minutes. she noticed.`);
  toast(r.counted ? `A Reading of ${r.done} min, kept.` : "Under five minutes: not counted.");
}

/* ---------------------------------------------------------------- the Offering: whatever is played, while linked */
// every note the keyboard sends while it is connected is heard; 30 s of quiet after them ends the offering
let offer = null, offerEars = null;
function hear(on) {
  if (offerEars) { offerEars(); offerEars = null; }
  if (!on) { endOffer(); return; }
  offerEars = link.listen(([st, n, v]) => {
    if ((st & 0xf0) !== 0x90 || !v) return;
    if (!offer) offer = { start: now(), notes: 0, hist: new Array(12).fill(0), last: now() };
    offer.notes++; offer.hist[n % 12]++; offer.last = now();
    listeningLine();
  });
  listeningLine();
}
setInterval(() => { if (offer && now() - offer.last > 30e3) endOffer(); }, 2000);
let heardLast = "";
function listeningLine() {
  let t = "";
  if (offer) { const k = S.guessKey(offer.hist); t = `she's listening · ${offer.notes} note${offer.notes === 1 ? "" : "s"}${k ? ` · ${k}` : ""}`; }
  else if (link) t = heardLast || "she's listening";
  $("listening").textContent = t;
  $("offerDemo").hidden = !(DEMO && link);
}
$("offerDemo").onclick = () => { const base = 62, sc = [0, 2, 3, 5, 7, 8, 10, 12]; link.t.play(Array.from({ length: 16 }, (_, i) => base + sc[(i * 3) % 8] - (i % 5 === 4 ? 12 : 0))); };
function endOffer() {
  if (!offer) return;
  const secs = Math.round((offer.last - offer.start) / 1000), key = S.guessKey(offer.hist);
  const r = S.offering(soul, now(), { notes: offer.notes, secs, key });
  offer = null; save(); renderAltar();
  heardLast = r.counted ? `she heard it${key ? ` · ${key}` : ""}` : "";
  listeningLine();
  if (r.counted) speak("offering_after", { key: key || "some key" });
  if (r.woke) speak("woke");
  nextClip();
}

/* ---------------------------------------------------------------- the Gloss and the Catechism */
$("gSave").onclick = () => {
  const title = $("gTitle").value, text = $("gText").value;
  if (!title.trim() || text.trim().length < 3) return status($("gStatus"), "A title and a few words, at least.", "err");
  const { g, woke } = S.addGloss(soul, now(), { title, author: $("gAuthor").value, text, offered: $("gOffer").checked });
  save();
  $("gText").value = ""; $("gOffer").checked = false;
  status($("gStatus"), g.offered ? "Given, and laid on the altar." : "Given. It stays yours.", "good");
  speak(g.offered ? "gloss_offered" : "gloss_good");
  if (woke) speak("woke");
  playAt(g.offered ? 0 : 2, 1);
  renderRites(); renderAltar();
};
// what may be asked: her glosses (soul), and the highlights made in the Codex with no note (their schedule on them)
let asking = null, markCards = [], docTitles = new Map(), glass = emptyGlass(), glassT = new Set();
async function refreshCards() {
  try {
    const all = await markStore.all();
    glass = fitGlass((await zstore.meta("glass")) || (await zstore.meta("veil")));
    glassT = glassedThreads(glass, all);
    markCards = all.filter(highlightAskable);
    for (const id of new Set(markCards.map((m) => m.doc))) if (!docTitles.has(id)) docTitles.set(id, (await zstore.meta(`doc:${id}`))?.title || "a paper");
  } catch { markCards = []; }
}
function nextCard(t) {
  const g = S.glossDue(soul, t);
  const m = markCards.filter((x) => dueOf(x) <= t).sort((a, b) => dueOf(a) - dueOf(b))[0];
  if (g && (!m || g.due <= dueOf(m))) return { card: g, gloss: true };
  return m ? { card: m, gloss: false } : null;
}
function renderCatechism() {
  const t = now(), c = nextCard(t);
  $("catAsk").hidden = !c; $("catNone").hidden = !!c;
  if (!c) {
    const next = [...soul.glosses.map((x) => x.due), ...markCards.map(dueOf)].sort((a, b) => a - b)[0];
    $("catNoneText").textContent = next == null ? "Nothing to recall yet. Write a gloss, or highlight a paper in the Codex."
      : `Nothing due. She'll ask again ${new Date(next - offset).toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "short" })}.`;
    asking = null;
    return;
  }
  if (asking && asking.card.id === c.card.id) return;
  const ask = askOf(c.card, c.gloss) || { kind: "gloss" }, card = c.card;
  const title = c.gloss ? card.title : docTitles.get(card.doc) || "a paper", page = c.gloss ? card.page : card.pageLabel || card.page + 1;
  asking = { ...c, ask, title };
  const moment = { gloss: "catechism_ask", note: "catechism_note", cloze: "catechism_cloze" }[ask.kind];
  $("catLine").textContent = say(lines, soul, t, "toiler", moment, { title, author: card.author || "they", page: page || "" })
    || (ask.kind === "cloze" ? `${title}. fill the gap` : `${title}. remind me`);
  const q = $("catQ");
  q.textContent = "";
  if (ask.kind === "cloze") {
    const gap = document.createElement("span"); gap.className = "gap"; gap.textContent = "\u00a0";
    q.append(`“${ask.cloze.before}`, gap, `${ask.cloze.after}” (p. ${page})`);
  } else if (ask.kind === "note") q.textContent = `“${card.quote}” (p. ${page})`;
  q.hidden = ask.kind === "gloss";
  $("catLabel").textContent = ask.kind === "cloze" ? "The missing words" : "From memory";
  $("catAnswer").rows = ask.kind === "cloze" ? 1 : 3;
  $("catAnswer").placeholder = ask.kind === "cloze" ? "the word that goes there" : "what you remember…";
  $("catReveal").textContent = ask.kind === "cloze" ? "Show the words" : ask.kind === "note" ? "Show my note" : "Show my gloss";
  $("catAnswer").value = ""; $("catShown").hidden = true; $("catReveal").hidden = false; $("catOk").hidden = true;
}
$("catReveal").onclick = () => {
  if (!asking) return;
  const { ask, card, gloss } = asking, out = $("catGloss");
  out.textContent = "";
  if (ask.kind === "cloze") {
    const ok = near($("catAnswer").value, ask.cloze.answer), em = document.createElement("em");
    em.className = "was"; em.textContent = ask.cloze.answer;
    out.append(`“${ask.cloze.before}`, em, `${ask.cloze.after}”`);
    if (gloss && card.text) out.append(`\n\nYour note: ${card.text}`);
    $("catOk").hidden = !$("catAnswer").value.trim();
    $("catOk").textContent = ok ? "✓ you had it" : "not quite";
    $("catOk").className = "catok" + (ok ? "" : " miss");
    $("catYou").textContent = "The passage";
  } else { out.textContent = card.text; $("catYou").textContent = ask.kind === "note" ? "Your note" : "You wrote"; }
  $("catShown").hidden = false; $("catReveal").hidden = true;
};
for (const [id, how] of [["catYes", "yes"], ["catKinda", "kinda"], ["catNo", "no"]])
  $(id).onclick = async () => {
    if (!asking) return;
    const a = asking;
    const r = a.gloss ? S.answerCatechism(soul, now(), a.card.id, how) : S.answerHighlight(soul, now(), a.card, how, a.title);
    if (!r) return;
    if (!a.gloss) await markStore.put(a.card);
    save(); asking = null;
    speak(`catechism_${how}`);
    if (r.woke) speak("woke");
    renderRites(); renderAltar();
  };

function renderGlosses() {
  const ul = $("glossList"); ul.textContent = "";
  $("glossEmpty").hidden = soul.glosses.length > 0;
  for (const g of soul.glosses.slice(0, 60)) {
    const li = document.createElement("li");
    const nm = document.createElement("div"); nm.className = "name"; nm.textContent = g.title + (g.author ? ` — ${g.author}` : "");
    const meta = document.createElement("div"); meta.className = "meta";
    const gw = g.glass ? "hand" : g.doc && glass.docs.includes(g.doc) ? (g.lifted ? "lifted" : "paper") : (g.threads || []).some((t) => glassT.has(t)) ? "thread" : "";
    meta.textContent = `${when(g.created - offset)}${g.offered ? " · on the altar" : ""}${gw === "hand" ? " · under glass" : gw === "paper" ? " · under glass (its paper)" : gw === "thread" ? " · under glass (a thread)" : gw === "lifted" ? " · lifted from its paper's glass" : ""}`;
    const tx = document.createElement("p"); tx.className = "gloss-text small"; tx.textContent = g.text;
    const row = document.createElement("div"); row.className = "row";
    const b1 = document.createElement("button"); b1.className = "ghost"; b1.textContent = g.offered ? "Take back" : "Offer";
    b1.onclick = () => { g.offered = !g.offered; if (g.offered) { g.glass = false; if (gw === "paper") g.lifted = true; } save(); renderGlosses(); };
    // glass: by hand; or, under its paper's glass, lifted (the owner's own thinking may be open while its source isn't)
    const bv = document.createElement("button"); bv.className = "ghost";
    bv.textContent = gw === "paper" ? "Lift" : gw === "lifted" ? "Back under glass" : g.glass ? "Out of glass" : "Under glass";
    bv.onclick = () => {
      if (gw === "paper" || gw === "lifted") g.lifted = gw === "paper";
      else { g.glass = !g.glass; if (g.glass) g.offered = false; }
      save(); renderGlosses();
    };
    b1.disabled = gw === "paper" || gw === "thread";
    if (b1.disabled) b1.title = "under glass: lift it first";
    const b2 = document.createElement("button"); b2.className = "danger"; b2.textContent = "Delete";
    b2.onclick = () => { if (confirm(`Delete the gloss on "${g.title}"? This cannot be undone.`)) { soul.glosses = soul.glosses.filter((x) => x !== g); save(); renderRites(); } };
    row.append(b1, bv, b2);
    li.append(nm, meta, tx, row);
    ul.append(li);
  }
}
$("glossExport").onclick = () => {
  const by = new Map();
  for (const g of [...soul.glosses].reverse()) { const k = g.title + (g.author ? ` (${g.author})` : ""); if (!by.has(k)) by.set(k, []); by.get(k).push(g); }
  let md = `# Glosses\n\nSaved ${new Date().toLocaleString()} from ESPER.\n`;
  for (const [k, gs] of by) {
    md += `\n## ${k}\n`;
    for (const g of gs) md += `\n*${new Date(g.created - offset).toLocaleDateString()}*${g.offered ? " · offered" : ""}\n\n${g.text}\n`;
  }
  download(new Blob([md], { type: "text/markdown" }), `glosses-${new Date().toISOString().slice(0, 10)}.md`);
};

/* ---------------------------------------------------------------- Vespers */
$("vSave").onclick = () => {
  if (!$("vDone").value.trim() && !$("vTomorrow").value.trim()) return toast("Say something about the day, even one word.");
  const r = S.vespers(soul, now(), { done: $("vDone").value, tomorrow: $("vTomorrow").value });
  $("vDone").value = ""; $("vTomorrow").value = "";
  save(); speak("vespers"); if (r.woke) speak("woke");
  renderAltar(); playAt(4, 0);
  toast("The day is closed.");
};
function renderRites() { if (!soul) return; paintMins(); renderReading(); renderCatechism(); renderGlosses(); refreshCards().then(renderCatechism); }

/* ---------------------------------------------------------------- the Toiler in the reader's corner, reading along */
const ALONG = [[0, 2], [4, 1], [2, 0], [2, 1], [6, 1]];
const along = {
  p: null,
  open(cv) {
    if (!clipSet) return;
    if (!this.p || this.p.cv !== cv) { this.p = new HousePlayer(cv, clipSet); this.p.onEnd = () => this.next(); }
    this.p.theme(applyTheme(soul.settings.theme));
    this.next();
  },
  next() { const [r, a] = ALONG[Math.floor(Math.random() * ALONG.length)]; this.p?.play(r, a); },
  close() { this.p?.stop(); },
  line(moment, fill = {}) {
    if (!soul || !lines) return null;
    let l = mute() ? gesture(moment) : say(lines, soul, now(), "toiler", moment, fill);
    this.said = l && !mute() && !soul.settings.silence ? lastLine() : null;
    if (l && soul.settings.silence) l = ["…", "✶", "†"][Math.floor(Math.random() * 3)];
    if (l) save();
    return l;
  },
  said: null,
  judge(v) { verdict(this.said, v); },
  judged(v) { return !!(this.said && soul.taste?.[v === "kindle" ? "kindled" : "snuffed"]?.[this.said.key]); },
};

/* ---------------------------------------------------------------- alerts */
async function notify(title, body) {
  if (!("Notification" in window) || Notification.permission !== "granted" || document.visibilityState === "visible") return;
  try { const reg = await navigator.serviceWorker?.ready; reg ? reg.showNotification(title, { body, icon: "icons/icon-192.png", badge: "icons/icon-192.png", tag: "esper" }) : new Notification(title, { body }); }
  catch { /* (no alerts here) */ }
}
$("notifyBtn").onclick = async () => {
  if (!("Notification" in window)) return status($("notifyStatus"), "This browser has no alerts.", "err");
  const p = await Notification.requestPermission();
  status($("notifyStatus"), p === "granted" ? "Alerts on. For now she sends one when a Reading ends; reminders while the app is closed come later." : "Alerts not allowed.", p === "granted" ? "good" : "err");
};

/* ---------------------------------------------------------------- her settings */
for (const c of ["whisper", "present", "talkative"]) {
  const b = document.createElement("button"); b.textContent = c; b.dataset.c = c;
  b.onclick = () => { soul.settings.chat = c; save(); paintChat(); };
  $("chat").append(b);
}
const paintChat = () => { for (const b of $("chat").children) b.setAttribute("aria-pressed", String(b.dataset.c === soul.settings.chat)); };
$("silence").onchange = () => { soul.settings.silence = $("silence").checked; save(); };
$("away").onchange = () => {
  S.advance(soul, now());
  soul.away = $("away").checked;
  if (!soul.away) soul.lastRite = now();          // (back from away: the absence is not held against anyone)
  save(); renderAltar(); nextClip();
};
$("soulSave").onclick = () => download(new Blob([JSON.stringify(soul)], { type: "application/json" }), `esper-her-${new Date().toISOString().slice(0, 10)}.json`);
$("soulIn").onchange = async () => {
  const f = $("soulIn").files[0]; $("soulIn").value = "";
  if (!f) return;
  try {
    const s = JSON.parse(await f.text());
    if (!s || !s.settings || typeof s.favour !== "number") throw new Error("not one of hers");
    if (!confirm("Bring her back from this file? Her state on this device is replaced.")) return;
    soul = S.migrate(s, now()); save(); boot2(false);
    status($("soulStatus"), "She's back.", "good");
  } catch (e) { status($("soulStatus"), "That file is not her: " + plain(e), "err"); }
};
function download(blob, name) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob); a.download = name;
  document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

/* ---------------------------------------------------------------- the SÉANCE */
// the keyboard's screen (link v2: MIRROR / ROWS), the page's eight knobs (PAGE), two of them on the pad (KNOB). An
// older ESPER (link 1): no screen; the pad's knobs are CCs (pad.js TARGETS). Each page remembers which knob is X, Y.
// Or an axis is pinned to any control of the full list (a CC, on a track): that stays, whatever page is up.
const screen = new Screen(), scx = $("screen").getContext("2d");
const CC_KNOBS = [21, 22, 23, 24, 74, 91, 94, 92].map((cc) => targetOf(cc));
let page = null, chosen = -1, mirrorOn = false, keepAlive = 0, sxOff = null, ccVals = new Array(8).fill(64);
const fx = new Follower((k, s) => link && link.knob(k, s)), fy = new Follower((k, s) => link && link.knob(k, s));
const mirrored = () => !!(link && link.can(CAP.MIRROR));
const sv = () => { const v = (soul.settings.seance ||= { touch: false, pages: {} }); v.pins ||= { x: null, y: null }; return v; };
const pinOf = (axis) => sv().pins[axis];               // {cc, track, v} or null
function axes() {                                       // {x, y}: knob numbers (-1 none) for this page
  const key = page ? page.title : "", ps = sv().pages;
  if (!ps[key]) {
    const used = page ? page.knobs.map((q, k) => (q.used ? k : -1)).filter((k) => k >= 0) : [];
    ps[key] = { x: used[0] ?? -1, y: used[1] ?? -1 };
  }
  return ps[key];
}
const knobRatio = (k) => (k < 0 || !page ? -1 : page.knobs[k].ratio);
function padToKnobs() {                                 // (the pad's point where its knobs are: nothing sent)
  const a = axes(), r = (k, d) => { const v = mirrored() ? knobRatio(k) : (k < 0 ? -1 : ccVals[k] / 127 * 1000); return v < 0 ? d : Math.round(v / 1000 * 127); };
  const px = pinOf("x"), py = pinOf("y");
  pad.place(px ? px.v : r(a.x, pad.x), py ? py.v : r(a.y, pad.y));
}
const pad = new XYPad($("pad"), (x, y) => {
  const a = { ...axes() }, px = pinOf("x"), py = pinOf("y");
  if (!link || !hands.hands) return;                    // (hands off: the pad turns nothing)
  for (const [p, v] of [[px, x], [py, y]]) if (p) { p.v = v; link.cc(targetOf(p.cc).global ? 0 : p.track - 1, p.cc, v); }
  if (px) a.x = -1;
  if (py) a.y = -1;
  if (px || py) { clearTimeout(pinSave); pinSave = setTimeout(save, 800); pinsLine(); }
  if (mirrored()) {
    if (a.x >= 0) fx.aim(a.x, x, knobRatio(a.x));
    if (a.y >= 0) fy.aim(a.y, y, knobRatio(a.y));
  } else {
    for (const [k, v] of [[a.x, x], [a.y, y]]) if (k >= 0) {
      const t = CC_KNOBS[k]; ccVals[k] = v; link.cc(0, t.cc, v);
      page.knobs[k].val = String(v); page.knobs[k].ratio = Math.round(v / 127 * 1000);
    }
    renderKeys();
  }
});
pad.clear = true;
let pinSave = 0;
// the full list, under the knobs: X and Y each "this page's knob" or a control of their own, on a track
for (const ax of ["x", "y"]) {
  const sel = $(`pin${ax.toUpperCase()}`), tr = $(`pinTr${ax.toUpperCase()}`);
  const o = document.createElement("option"); o.value = ""; o.textContent = "page knob"; sel.append(o);
  for (const t of TARGETS) { const q = document.createElement("option"); q.value = t.cc; q.textContent = t.name; sel.append(q); }
  for (let k = 1; k <= 4; k++) { const q = document.createElement("option"); q.value = k; q.textContent = `TRACK ${k}`; tr.append(q); }
  const edit = () => {
    const pins = sv().pins, cc = sel.value === "" ? null : Number(sel.value);
    pins[ax] = cc === null ? null : { cc, track: Number(tr.value) || 1, v: pins[ax]?.cc === cc ? pins[ax].v : 64 };
    save(); padToKnobs(); renderKeys();
  };
  sel.onchange = edit; tr.onchange = edit;
}
function pinsLine() {
  for (const ax of ["x", "y"]) {
    const p = pinOf(ax), A = ax.toUpperCase(), t = p && targetOf(p.cc);
    $(`pin${A}`).value = p ? p.cc : ""; $(`pinTr${A}`).value = p ? p.track : 1;
    $(`pinTr${A}`).disabled = !p || !!t.global;
    $(`pinV${A}`).textContent = p ? p.v : "";
  }
  const p = pinOf("x") || pinOf("y");
  $("pinHint").textContent = p ? `${targetOf(p.cc).hint}. stays on whatever page is up.` : "tap a knob above, then X or Y. or pick anything here.";
}
for (let k = 0; k < 8; k++) {
  const b = document.createElement("button");
  b.dataset.k = k;
  b.innerHTML = '<span class="kl"></span><span class="kv"></span><span class="kb"><i></i></span><span class="ka"></span>';
  b.onclick = () => { chosen = chosen === k ? -1 : k; renderKeys(); };
  $("keys").append(b);
}
function assign(axis) {
  if (chosen < 0 || !page) return;                      // (the page changed under the finger: nothing chosen now)
  const a = axes();
  if (axis === "x" || axis === "y") {
    const other = axis === "x" ? "y" : "x";
    if (a[other] === chosen) a[other] = a[axis];       // (the knob already on the other axis: they swap)
    a[axis] = chosen;
    sv().pins[axis] = null;                              // (a page knob takes the axis back from the full list)
  } else { if (a.x === chosen) a.x = -1; if (a.y === chosen) a.y = -1; }
  chosen = -1; save(); padToKnobs(); renderKeys();
}
$("toX").onclick = () => assign("x"); $("toY").onclick = () => assign("y"); $("toNone").onclick = () => assign(null);
function renderKeys() {
  const a = page ? { ...axes() } : { x: -1, y: -1 };
  if (pinOf("x")) a.x = -1;
  if (pinOf("y")) a.y = -1;
  [...$("keys").children].forEach((b, k) => {
    const q = page ? page.knobs[k] : { used: false, label: "", val: "", ratio: -1 };
    b.disabled = !q.used;
    b.querySelector(".kl").textContent = q.used ? q.label : `K${k + 1}`;
    b.querySelector(".kv").textContent = q.used ? q.val : "·";
    b.querySelector(".kb i").style.width = q.used && q.ratio >= 0 ? `${q.ratio / 10}%` : "0";
    b.querySelector(".ka").textContent = k === a.x ? (k === a.y ? "XY" : "X") : k === a.y ? "Y" : "";
    b.setAttribute("aria-pressed", String(k === chosen));
    b.setAttribute("aria-label", q.used ? `knob ${k + 1}: ${q.label} ${q.val}` : `knob ${k + 1}: not used`);
  });
  $("assign").hidden = chosen < 0 || !page || !page.knobs[chosen]?.used;
  if (!$("assign").hidden) $("assignName").textContent = `${page.knobs[chosen].label} onto`;
  const nm = (ax, k) => {
    const p = pinOf(ax);
    if (p) { const t = targetOf(p.cc); return t.global ? t.name : `${t.name} T${p.track}`; }
    return k >= 0 && page?.knobs[k]?.used ? page.knobs[k].label : "";
  };
  const nx = nm("x", a.x), ny = nm("y", a.y);
  $("axXName").textContent = nx ? `X · ${nx}` : ""; $("axYName").textContent = ny ? `Y · ${ny}` : "";
  $("axXName").hidden = !sv().touch || !nx; $("axYName").hidden = !sv().touch || !ny;
  pinsLine();
}
function renderSeance() {
  if (!soul) return;
  const touch = sv().touch, m = mirrored();
  $("sWatch").setAttribute("aria-pressed", String(!touch)); $("sTouch").setAttribute("aria-pressed", String(touch));
  $("glass").classList.toggle("touch", touch);
  $("pad").hidden = !touch || !link;
  if (!link) page = null;
  else if (!m && (!page || page.title !== "CC"))
    page = { title: "CC", track: 0, knobs: CC_KNOBS.map((t, k) => ({ used: true, label: t.name, val: String(ccVals[k]), ratio: Math.round(ccVals[k] / 127 * 1000) })) };
  $("sTitle").textContent = page ? (page.title === "CC" ? "Séance · CC" : page.title) : "Séance";
  $("sVeil").hidden = !!link && (m || touch);       // (link 1, touching: the pad over the dark)
  // the keyboard's screen is a choice (off: the page's knobs say what it would, and the link is quieter); off and
  // watching, the glass goes and the knobs and faders have the page
  const glassOff = !!link && m && !sv().screen && !touch;
  $("glass").hidden = glassOff;
  $("v-seance").classList.toggle("noglass", glassOff);
  $("sScreen").hidden = !m;
  $("sScreen").setAttribute("aria-pressed", String(!!sv().screen));
  $("sConnect").hidden = !!link;
  $("sVeilText").textContent = !link ? "she's not here yet. connect the keyboard." : !m
    ? "this firmware can't show its screen. the pad still turns things (MIDI CC, track 1)." : "";
  if (touch) { pad.colors = colors; padToKnobs(); }
  renderKeys(); listeningLine();
  mirrorWanted();
  if (!bank.show()) bank.forget();
  else if (!$("v-seance").hidden) bankSoon();
  handsUI(); stateLine();
  if (link && link.has(FEATURE.HANDS) && !$("v-seance").hidden && !handsAsked) askHands();
}
// what the keyboard says of the hands (never assumed: they stay off on it until given back, across reconnecting)
let handsAsked = false;
function askHands() {
  handsAsked = true;
  link.hands().then((h) => { hands = h; handsUI(); }).catch(() => { handsAsked = false; setTimeout(() => { if (link && !handsAsked) renderSeance(); }, 1500); });
}
$("sScreen").onclick = () => { sv().screen = !sv().screen; save(); renderSeance(); };
$("sWatch").onclick = () => { sv().touch = false; chosen = -1; save(); renderSeance(); };
$("sTouch").onclick = () => { sv().touch = true; save(); renderSeance(); };
$("sConnect").onclick = () => $("connectBtn").click();
// the mirror runs while the page is up, the screen wanted and the phone awake; MIRROR 1 every 2 s keeps it going (it
// stops after 6 s). The screen not wanted: the page (its knobs' names and values) asked for instead, a few times a second
let pagePoll = 0;
function mirrorWanted() {
  const up = mirrored() && !$("v-seance").hidden && document.visibilityState === "visible";
  const want = up && !!sv().screen;
  if (up && !want) { if (!pagePoll) { link.askPage(); pagePoll = setInterval(() => link && link.askPage(), 150); } }
  else { clearInterval(pagePoll); pagePoll = 0; }
  if (want === mirrorOn) return;
  mirrorOn = want;
  clearInterval(keepAlive);
  if (want) {
    screen.reset();
    link.mirror(1); keepAlive = setInterval(() => link && link.mirror(2), 2000);
    link.askPage();
    requestAnimationFrame(paintScreen);
  } else if (link) link.mirror(0);
}
function paintScreen() {
  if (!mirrorOn) return;
  if (screen.dirty) { screen.dirty = false; scx.putImageData(screen.img, 0, 0); }
  requestAnimationFrame(paintScreen);
}
// the fader bank (link v3): read again when the page changes, at most every 250 ms, while the SÉANCE is up
const bank = new FaderBank($("fBody"), {
  state: () => { const v = sv(); v.faders ||= { pins: [], follow: true }; return v.faders; }, save, link: () => link,
  watched: (places) => watchNow(places),
});
// link 3 step 3: the faders' places and the transport watched (their changes come unasked); MIRROR's keep-alive, or
// this every 3 s, keeps the watch going
let watchList = [], watchT = 0;
function watchNow(places = watchList) {
  watchList = places;
  if (!link || !link.has(FEATURE.WATCH) || $("v-seance").hidden) return;
  link.watch(places, [EV.TRANSPORT, EV.TRACK, EV.SONG]).catch(() => {});
  clearInterval(watchT);
  watchT = setInterval(() => { if (!link || $("v-seance").hidden || document.visibilityState !== "visible") { clearInterval(watchT); return; } if (!mirrorOn) link.ping().catch(() => {}); }, 3000);
}
// link 3 step 2: hands. The phone can take them away (and give them back); the keyboard can lock them away
let hands = { hands: true, lock: false };
function handsUI() {
  const b = $("sHands"), on = !!(link && link.has(FEATURE.HANDS));
  b.hidden = !on;
  if (!on) return;
  b.textContent = hands.lock ? "hands off · locked on the keyboard" : hands.hands ? "✋ take hands away" : "hands are off · give them back";
  b.classList.toggle("danger", !hands.hands);
  b.setAttribute("aria-pressed", String(!hands.hands));
  b.title = hands.lock ? "OCT- and OCT+ held together a second, on the keyboard, gives them back" : "";
  bank.setHands(hands.hands);
}
$("sHands").onclick = async () => {
  if (!link) return;
  try { hands = await link.hands(hands.lock ? undefined : !hands.hands); } catch (e) { toast(plain(e)); }
  handsUI();
  if (hands.lock) toast("locked on the keyboard: hold OCT- and OCT+ together a second there to give them back.");
};
let transport = null, song = null;
function stateLine() {
  const t = transport;
  $("sState").textContent = !t ? "" : `${t.playing ? "▶" : "■"} ${t.bpm} bpm${song?.running ? ` · song §${song.section + 1}` : ""}`;
}
let bankT = 0;
function bankSoon() {
  if (bankT || $("v-seance").hidden) return;
  bankT = setTimeout(() => { bankT = 0; bank.refresh(); }, 250);
}
function onFrame(cmd, a) {
  if (cmd === LINK.ROWS) { if (mirrorOn) screen.rows(a); return; }
  if ((cmd === CMD.SET || cmd === CMD.CHANGED) && a.length >= 5) { bank.heard({ s: a[0], a: a[1], b: a[2] }, r14(a, 3)); return; }
  if (cmd === CMD.HANDS && a.length >= 2) { hands = { hands: !!a[0], lock: !!a[1] }; handsUI(); return; }
  // a fader's or a knob's write refused: said, and the faders put back to what the keyboard has
  if (cmd === CMD.NO && a.length >= 2 && (a[0] === CMD.SET || a[0] === LINK.KNOB)) {
    if (a[1] === 3) { if (hands.hands) toast("the keyboard has the hands off: give them back with the button above."); askHands(); }
    else if (a[1] === 2) toast("a song is playing: its sections own that value.");
    bankSoon();
    return;
  }
  if (cmd === CMD.EVENT) {
    const e = parseEvent(a);
    if (e.kind === "transport") transport = e;
    else if (e.kind === "song") song = e;
    else if (e.kind === "track") bankSoon();             // (the page's knobs stand for another track's values now)
    stateLine();
    return;
  }
  if (cmd !== LINK.PAGE) return;
  const was = page?.title;
  page = parsePage(a);
  if (page.title !== was) { chosen = -1; $("sTitle").textContent = page.title; bank.descs.clear(); bankSoon(); }
  else if (!link?.has(FEATURE.WATCH)) bankSoon();        // (no watch: read again when the page says something moved)
  const ax = axes();
  if (ax.x >= 0) fx.heard(ax.x, page.knobs[ax.x].ratio);
  if (ax.y >= 0) fy.heard(ax.y, page.knobs[ax.y].ratio);
  if (!pad.down && sv().touch) padToKnobs();
  renderKeys();
}
document.addEventListener("visibilitychange", () => { if (soul) mirrorWanted(); });

/* ---------------------------------------------------------------- the keyboard */
function linkUI() {
  $("linkTag").textContent = link ? "LINKED" : "ALONE";
  $("linkTag").classList.toggle("on", !!link);
  $("backupBtn").disabled = busy || !link || !link.can(CAP.BACKUP);
  document.querySelectorAll("#lib button").forEach((x) => { x.disabled = busy || (x.dataset.needs === "link" && !link); });
  $("connectBtn").disabled = busy;
  if (soul) { renderSeance(); listeningLine(); }
}
function setBusy(b) { busy = b; linkUI(); }
$("demoTag").hidden = !DEMO;
if (DEMO) $("connectLead").textContent = "Demo mode: a simulated ESPER keyboard, nothing is sent anywhere.";
$("connectBtn").onclick = async () => {
  if (busy) return;
  setBusy(true); status($("connectStatus"), "Looking for the keyboard…");
  try {
    if (link) link.close();
    if (sxOff) { sxOff(); sxOff = null; }
    bank.forget(); handsAsked = false; hands = { hands: true, lock: false }; transport = song = null; clearInterval(watchT);
    mirrorOn = false; clearInterval(keepAlive); clearInterval(pagePoll); pagePoll = 0; page = null; hear(false);
    link = DEMO ? new EsperLink(new MockEsper({ latency: 2, recording: loadRecording() }), "simulated SMK-37 Pro") : await connect();
    const d = await link.info();
    sxOff = link.onSysex(onFrame); hear(true);
    $("device").hidden = false;
    $("device").textContent = `${link.name || "keyboard"} · ESPER ${d.esper} (Felucca ${d.felucca}) · link ${d.link || "none"}`;
    $("connectBtn").textContent = "Reconnect";
    status($("connectStatus"), "Connected. The shrine is awake.", "good");
    speak("connected");
  } catch (e) {
    link = null; $("device").hidden = true; page = null;
    status($("connectStatus"), plain(e), "err");
  }
  setBusy(false);
};
$("backupBtn").onclick = async () => {
  if (busy || !link) return;
  setBusy(true); $("backupProg").hidden = false; $("backupProg").value = 0;
  status($("backupStatus"), "Reading the keyboard… keep it connected.");
  try {
    const file = await link.backup((done, total) => { $("backupProg").value = total ? done / total : 1; });
    const d = new Date();
    await library.add(`Backup ${d.toLocaleDateString(undefined, { day: "numeric", month: "short" })} ${d.toLocaleTimeString(undefined, { hour: "2-digit", minute: "2-digit" })}`, file);
    status($("backupStatus"), "Backed up and kept on this device.", "good");
    await refreshLib();
  } catch (e) { status($("backupStatus"), plain(e), "err"); }
  $("backupProg").hidden = true;
  setBusy(false);
};
async function restore(entry) {
  if (!link) return status($("libStatus"), "Connect the keyboard first.", "err");
  if (!confirm(`Restore "${entry.name}"?\n\nThis replaces the keyboard's four project slots, their wheels, your presets, its settings and the music now. Stop playback first and keep it connected.`)) return;
  setBusy(true); $("restoreProg").hidden = false; $("restoreProg").value = 0;
  status($("libStatus"), "Restoring… keep the keyboard connected.");
  try {
    await link.restore(entry.file, (done, total) => { $("restoreProg").value = total ? done / total : 1; });
    status($("libStatus"), `Restored "${entry.name}".`, "good");
  } catch (e) { status($("libStatus"), plain(e) + " (A part may have been written: restore again to be sure.)", "err"); }
  $("restoreProg").hidden = true;
  setBusy(false);
}
async function refreshLib() {
  let items = [];
  try { items = await library.list(); } catch (e) { status($("libStatus"), "This browser cannot keep backups: " + plain(e), "err"); }
  const ul = $("lib"); ul.textContent = "";
  $("libEmpty").hidden = items.length > 0;
  for (const e of items) {
    const li = document.createElement("li");
    const nm = document.createElement("div"); nm.className = "name"; nm.textContent = e.name;
    const meta = document.createElement("div"); meta.className = "meta"; meta.textContent = `${when(e.created)} · ${e.firmware || "unknown firmware"}`;
    const row = document.createElement("div"); row.className = "row";
    const mk = (label, cls, f, needs) => { const b = document.createElement("button"); b.textContent = label; b.className = cls; if (needs) b.dataset.needs = needs; b.onclick = f; return b; };
    row.append(
      mk("Restore", "", () => restore(e), "link"),
      mk("Save", "ghost", () => download(new Blob([JSON.stringify(e.file)], { type: "application/json" }), `${e.name.replace(/[^\w .-]+/g, "_")}.esper.json`)),
      mk("Rename", "ghost", async () => { const n = prompt("Name", e.name); if (n && n.trim()) { await library.rename(e.id, n.trim()); refreshLib(); } }),
      mk("Delete", "danger", async () => { if (confirm(`Delete "${e.name}" from this device? This cannot be undone.`)) { await library.remove(e.id); refreshLib(); } }),
    );
    li.append(nm, meta, row);
    ul.append(li);
  }
  linkUI();
}
$("fileIn").onchange = async () => {
  const f = $("fileIn").files[0]; $("fileIn").value = "";
  if (!f) return;
  try {
    const file = JSON.parse(await f.text());
    readBackup(file);                                    // (every byte checked before it is kept)
    await library.add(f.name.replace(/\.esper\.json$|\.json$/i, ""), file);
    status($("libStatus"), `Added "${f.name}".`, "good");
    refreshLib();
  } catch (e) { status($("libStatus"), "Not a usable backup: " + plain(e), "err"); }
};

/* ---------------------------------------------------------------- the workshop (?workshop, or the title tapped seven times) */
let taps = 0;
$("title").onclick = () => { if (++taps >= 7) { taps = 0; openWorkshop(); } };
function openWorkshop() {
  $("workshop").hidden = false;
  if (!$("wsMoment").children.length) {
    for (const who of ["toiler", "goddess"]) for (const k of Object.keys(lines?.[who] || {})) { const o = document.createElement("option"); o.value = `${who}.${k}`; o.textContent = `${who} · ${k}`; $("wsMoment").append(o); }
    ACTS.forEach((acts, r) => acts.forEach(([n], a) => { const o = document.createElement("option"); o.value = `${r}:${a}`; o.textContent = `${ROOMS[r]} · ${n}`; $("wsClip").append(o); }));
  }
  wsClock();
}
const wsClock = () => { $("wsClock").textContent = `Her clock: ${new Date(now()).toLocaleString()}${offset ? ` (${(offset / 864e5).toFixed(2)} days ahead)` : " (real time)"} · ${S.mood(soul, now())}`; };
const shift = (ms) => { offset = ms === null ? 0 : offset + ms; localStorage.setItem("esper.offset", String(offset)); renderAltar(); nextClip(); renderRites(); wsClock(); };
$("ws1h").onclick = () => shift(3600e3); $("ws1d").onclick = () => shift(864e5); $("ws3d").onclick = () => shift(3 * 864e5); $("ws6d").onclick = () => shift(6 * 864e5); $("wsNow").onclick = () => shift(null);
$("wsSay").onclick = () => { const [who, k] = $("wsMoment").value.split("."); if (who === "goddess") oracle(k); else { soul.said = {}; speak(k, { title: "Ways of Seeing", author: "Berger", key: "d minor", mins: 25, thing: "chapter 3" }); } show("altar"); };
$("wsPlay").onclick = () => { const [r, a] = $("wsClip").value.split(":").map(Number); playAt(r, a); show("altar"); };
$("wsFill").onclick = () => { soul.favour = 90; soul.lastRite = now(); save(); renderAltar(); };
$("wsEmpty").onclick = () => { soul.favour = 5; save(); renderAltar(); };
$("wsDue").onclick = () => { for (const g of soul.glosses) g.due = now() - 1; save(); renderRites(); toast("Every gloss is due."); };
$("wsReset").onclick = () => { if (confirm("Start her over? Everything she has (glosses, vespers, her state) is lost unless you saved her.")) { soul = S.fresh(now()); save(); boot2(false); } };

/* ---------------------------------------------------------------- start */
function boot2(first) {
  // the codex first, on its own: nothing drawn from her state below can keep it from being wired
  try {
    codex ||= initCodex({
      soul: () => soul, save, speak, toast, now, S, plain, along,
      marksChanged: () => { if (soul) refreshCards().then(renderCatechism); },
      hearthChanged: () => pingHearth(),
      startReading: () => {                              // (a paper opened: a Reading begins, if none is under way)
        if (soul.reading) return;
        S.startReading(soul, now(), soul.settings.reading);
        save(); renderReading(); nextClip();
        speak("reading_start", { mins: soul.settings.reading });
      },
    });
  } catch (e) { shout(e); }
  theme(soul.settings.theme);
  delete soul.settings.pad;                       // (0.2.0's pad setups: the séance's knobs now)
  paintChat(); paintMins(); paintTaste();
  $("silence").checked = soul.settings.silence; $("away").checked = soul.away;
  const t = now();
  S.advance(soul, t);
  for (const f of [renderAltar, renderRites, renderSeance, nextClip]) try { f(); } catch (e) { shout(e); }
  if (first) greet(false);
  else idleLine();
  if (soul.reading && S.readingLeft(soul, t) <= 0) finishReading(true);
  pingHearth();
}

async function boot() {
  $("version").textContent = `companion ${APP_VERSION}`;
  // the page and its code of one version? (a cache that mixed them: the page's buttons may do nothing)
  const pageV = document.querySelector('meta[name="esper-version"]')?.content;
  if (pageV && pageV !== APP_VERSION) toast(`Parts of the app are out of date (${pageV} / ${APP_VERSION}).`, "Repair", repair);
  pad.colors = null;
  try { lines = await loadLines(); } catch { lines = { toiler: {}, goddess: {} }; }
  try {
    const set = clipSet = await loadClips();
    player = new HousePlayer($("house"), set);
    player.onEnd = () => nextClip();
  } catch (e) { $("caption").textContent = "Her house did not load: " + plain(e); player = { play() {}, theme() {}, now: null }; }
  altar = new Altar($("altar"));
  let s = null;
  try { s = await soulStore.load(); } catch (e) { toast("This browser cannot keep her: " + plain(e)); }
  soul = S.migrate(s, now());
  boot2(true);
  if (params.has("workshop")) openWorkshop();
  if (DEMO) window.esper = { get link() { return link; }, get soul() { return soul; }, get codex() { return codex; } };   // (the demo's insides, for testing)
  const hashView = () => { const v = location.hash.slice(1); if (["altar", "rites", "codex", "seance", "keep"].includes(v)) show(v); };
  hashView();
  addEventListener("hashchange", hashView);
  refreshLib();
  setInterval(() => { if (document.visibilityState === "visible") renderAltar(); }, 60e3);
  setInterval(() => { if (document.visibilityState === "visible") pingHearth(); }, 5 * 60e3);
  document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") { renderAltar(); renderReading(); pingHearth(); } });
}
boot();

/* ---------------------------------------------------------------- installable: the service worker, and its updates */
// Repair: every cached copy of the app let go and the page loaded fresh (her state, the library, the papers stay)
async function repair() {
  try {
    for (const k of await caches.keys()) if (k.startsWith("esper-")) await caches.delete(k);
    for (const r of await navigator.serviceWorker?.getRegistrations?.() || []) await r.unregister();
  } catch { /* (nothing cached: a plain reload) */ }
  location.reload();
}
$("repairBtn").onclick = () => { if (confirm("Reload the app fresh from the web? Her state, your library and your papers stay.")) repair(); };
if ("serviceWorker" in navigator && !params.has("nosw")) {
  navigator.serviceWorker.register("sw.js").then((reg) => {
    reg.addEventListener("updatefound", () => {
      const w = reg.installing;
      w?.addEventListener("statechange", () => {
        if (w.state === "installed" && navigator.serviceWorker.controller) toast("A new version is ready.", "Reload", () => { w.postMessage("skip"); });
      });
    });
  }).catch(() => {});
  let reloaded = false;
  navigator.serviceWorker.addEventListener("controllerchange", () => { if (!reloaded) { reloaded = true; location.reload(); } });
}
