// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the service worker. It keeps the app on the phone (it opens offline) and lets an update arrive:
// a new VERSION here (bumped with every change to the app's files) is a new cache; the page offers "Reload" and the
// new version takes over. Her state is not here: it is in IndexedDB (library.js) and survives every update.
// A version's files are fetched past the browser's own cache (GitHub Pages lets it keep them 10 minutes: a fresh
// page with a stale app.js was the result), and within a version they come only from its cache: never mixed.
const VERSION = "esper-0.13.1";
const FILES = [
  "./", "index.html", "app.js", "esperlink.js", "library.js", "mockdevice.js", "themes.js", "toiler.js", "soul.js",
  "voice.js", "pad.js", "seance.js", "faders.js", "zotero.js", "reader.js", "codex.js", "paper.js", "study.js", "graph.js", "stars.js", "vault.js", "zip.js", "hearth.js", "lines.json", "manifest.webmanifest", "art/toiler.bin.gz", "fonts/PixelifySans.ttf",
  "fonts/Jacquard12.ttf", "icons/icon-192.png", "icons/icon-512.png", "icons/icon-maskable-512.png", "../fm1backup.js",
];

self.addEventListener("install", (e) => {
  // (all of it fetched, then at once in charge: the open page reloads into it, controllerchange in app.js)
  e.waitUntil(caches.open(VERSION).then((c) => c.addAll(FILES.map((f) => new Request(f, { cache: "reload" })))).then(() => self.skipWaiting()));
});
self.addEventListener("activate", (e) => {
  e.waitUntil(caches.keys().then((ks) => Promise.all(ks.filter((k) => k.startsWith("esper-") && k !== VERSION).map((k) => caches.delete(k))))
    .then(() => self.clients.claim()));
});
self.addEventListener("message", (e) => { if (e.data === "skip") self.skipWaiting(); });
// the app's files: from this version's cache (fast, offline, all of one version); what it has not got yet (pdf.js,
// the demo's recording) fetched fresh once and kept with it
self.addEventListener("fetch", (e) => {
  const u = new URL(e.request.url);
  if (e.request.method !== "GET" || u.origin !== location.origin) return;
  e.respondWith(caches.open(VERSION).then(async (c) => {
    const hit = await c.match(e.request, { ignoreSearch: true });
    if (hit) return hit;
    const r = await fetch(e.request, { cache: "no-cache" });
    if (r.ok) c.put(e.request, r.clone());
    return r;
  }));
});
// a tap on her alert opens (or brings back) the app
self.addEventListener("notificationclick", (e) => {
  e.notification.close();
  e.waitUntil(self.clients.matchAll({ type: "window" }).then((ws) => ws.length ? ws[0].focus() : self.clients.openWindow("./")));
});
