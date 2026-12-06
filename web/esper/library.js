// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: what the phone keeps (IndexedDB, this browser's own storage: it stays until deleted here or the
// site's data is cleared; "Save file" keeps a copy anywhere).
//   backups: each entry its name, when, the firmware, the archive (fm1backup.js's JSON)
//   soul:    the Toiler's and the goddess's state, one record under the key "main" (soul.js; versioned, migrated)
//   zitems, zcols: the Zotero library as synced (zotero.js), by key; zmeta: its version, the key's owner
//   pdfs:    papers' files (a Zotero attachment's key, or "local:" and a hash), with their title
//   marks:   highlights (reader.js), by id; index "doc"
const DB = "esper-companion", VERSION = 3;
let opening = null;
function open() {
  if (opening) return opening;
  opening = new Promise((resolve, reject) => {
    const r = indexedDB.open(DB, VERSION);
    r.onupgradeneeded = () => {
      const db = r.result;
      if (!db.objectStoreNames.contains("backups")) db.createObjectStore("backups", { keyPath: "id", autoIncrement: true });
      if (!db.objectStoreNames.contains("soul")) db.createObjectStore("soul");
      if (!db.objectStoreNames.contains("zitems")) db.createObjectStore("zitems", { keyPath: "key" });
      if (!db.objectStoreNames.contains("zcols")) db.createObjectStore("zcols", { keyPath: "key" });
      if (!db.objectStoreNames.contains("zmeta")) db.createObjectStore("zmeta");
      if (!db.objectStoreNames.contains("pdfs")) db.createObjectStore("pdfs");
      if (!db.objectStoreNames.contains("marks")) db.createObjectStore("marks", { keyPath: "id" }).createIndex("doc", "doc");
    };
    r.onsuccess = () => resolve(r.result);
    r.onerror = () => { opening = null; reject(r.error); };
  });
  return opening;
}
async function tx(store, mode, f) {
  const db = await open();
  return new Promise((resolve, reject) => {
    const t = db.transaction(store, mode), s = t.objectStore(store), r = f(s);
    t.oncomplete = () => resolve(r && "result" in r ? r.result : undefined);
    t.onerror = () => reject(t.error);
  });
}
export const library = {
  add: (name, file) => tx("backups", "readwrite", (s) => s.add({ name, created: file.created, firmware: file.firmware, file })),
  list: async () => ((await tx("backups", "readonly", (s) => s.getAll())) || []).sort((a, b) => b.created.localeCompare(a.created)),
  get: (id) => tx("backups", "readonly", (s) => s.get(id)),
  remove: (id) => tx("backups", "readwrite", (s) => s.delete(id)),
  rename: async (id, name) => { const e = await library.get(id); e.name = name; return tx("backups", "readwrite", (s) => s.put(e)); },
};
export const soulStore = {
  load: () => tx("soul", "readonly", (s) => s.get("main")),
  save: (v) => tx("soul", "readwrite", (s) => s.put(v, "main")),
};
export const zstore = {
  meta: (k) => tx("zmeta", "readonly", (s) => s.get(k)),
  setMeta: (k, v) => tx("zmeta", "readwrite", (s) => s.put(v, k)),
  items: () => tx("zitems", "readonly", (s) => s.getAll()),
  cols: () => tx("zcols", "readonly", (s) => s.getAll()),
  item: (k) => tx("zitems", "readonly", (s) => s.get(k)),
  // a sync's changes in one go: new and changed put, deleted removed
  apply: async (ch) => {
    const db = await open();
    return new Promise((resolve, reject) => {
      const t = db.transaction(["zitems", "zcols"], "readwrite"), it = t.objectStore("zitems"), co = t.objectStore("zcols");
      for (const x of ch.items) it.put(x);
      for (const x of ch.collections) co.put(x);
      for (const k of ch.deleted.items || []) it.delete(k);
      for (const k of ch.deleted.collections || []) co.delete(k);
      t.oncomplete = () => resolve(); t.onerror = () => reject(t.error);
    });
  },
  clear: async () => { for (const n of ["zitems", "zcols", "zmeta"]) await tx(n, "readwrite", (x) => x.clear()); },
};
export const pdfStore = {
  get: (id) => tx("pdfs", "readonly", (s) => s.get(id)),
  put: (id, v) => tx("pdfs", "readwrite", (s) => s.put(v, id)),
  keys: () => tx("pdfs", "readonly", (s) => s.getAllKeys()),
};
export const markStore = {
  of: (doc) => tx("marks", "readonly", (s) => s.index("doc").getAll(doc)),
  all: () => tx("marks", "readonly", (s) => s.getAll()),
  put: (m) => tx("marks", "readwrite", (s) => s.put(m)),
  remove: (id) => tx("marks", "readwrite", (s) => s.delete(id)),
};
