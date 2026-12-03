// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the backups kept on the phone (IndexedDB, this browser's own storage: they stay until deleted
// here or the site's data is cleared; "Save file" keeps one anywhere). Each entry: its name, when, the firmware, the
// archive (fm1backup.js's JSON).
const DB = "esper-companion", STORE = "backups";
function open() {
  return new Promise((resolve, reject) => {
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => r.result.createObjectStore(STORE, { keyPath: "id", autoIncrement: true });
    r.onsuccess = () => resolve(r.result);
    r.onerror = () => reject(r.error);
  });
}
async function tx(mode, f) {
  const db = await open();
  return new Promise((resolve, reject) => {
    const t = db.transaction(STORE, mode), s = t.objectStore(STORE), r = f(s);
    t.oncomplete = () => resolve(r && "result" in r ? r.result : undefined);
    t.onerror = () => reject(t.error);
  });
}
export const library = {
  add: (name, file) => tx("readwrite", (s) => s.add({ name, created: file.created, firmware: file.firmware, file })),
  list: async () => ((await tx("readonly", (s) => s.getAll())) || []).sort((a, b) => b.created.localeCompare(a.created)),
  get: (id) => tx("readonly", (s) => s.get(id)),
  remove: (id) => tx("readwrite", (s) => s.delete(id)),
  rename: async (id, name) => { const e = await library.get(id); e.name = name; return tx("readwrite", (s) => s.put(e)); },
};
