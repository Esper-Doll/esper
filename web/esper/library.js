// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: what the phone keeps (IndexedDB, this browser's own storage: it stays until deleted here or the
// site's data is cleared; "Save file" keeps a copy anywhere).
//   backups: each entry its name, when, the firmware, the archive (fm1backup.js's JSON)
//   soul:    the Toiler's and the goddess's state, one record under the key "main" (soul.js; versioned, migrated)
const DB = "esper-companion", VERSION = 2;
let opening = null;
function open() {
  if (opening) return opening;
  opening = new Promise((resolve, reject) => {
    const r = indexedDB.open(DB, VERSION);
    r.onupgradeneeded = () => {
      const db = r.result;
      if (!db.objectStoreNames.contains("backups")) db.createObjectStore("backups", { keyPath: "id", autoIncrement: true });
      if (!db.objectStoreNames.contains("soul")) db.createObjectStore("soul");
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
