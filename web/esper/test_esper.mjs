// SPDX-License-Identifier: GPL-3.0-only
// The ESPER companion's link against a simulated ESPER (mockdevice.js): INFO parsed, other firmwares told apart, a
// 15-object backup taken (wheels included), the device spoiled, the backup given back, every object as it was; a
// playing keyboard refuses; Felucca's own archives still read.   node web/esper/test_esper.mjs
import { EsperLink, parseInfo, findPorts, portBase, CAP } from "./esperlink.js";
import { MockEsper } from "./mockdevice.js";
import { readBackup, BACKUP_IDS, BACKUP_IDS_ESPER } from "../fm1backup.js";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(74)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const athrows = async (f) => { try { await f(); return false; } catch { return true; } };
const bytes = (s) => [...s].map((c) => c.charCodeAt(0));

/* INFO */
const d0 = parseInfo([...bytes("FELUCCA WEB ESPER 0.1"), 0, 4, 1, 1]);
ok(d0.esper === "0.1" && d0.felucca === "WEB" && d0.tracks === 4 && d0.link === 1 && d0.caps === CAP.BACKUP, "INFO: ESPER's reply parsed");
const g = parseInfo([...bytes("FELUCCA 1.5 GB2.1"), 0, 15, 90]);
ok(g.esper === null && g.caps === 0, "INFO: a GHOULBOX is not taken for ESPER");
ok(await athrows(async () => parseInfo(bytes("hello"))), "INFO: not a Felucca-family keyboard refused");

/* ports: in and out paired by name, other gear left alone */
const port = (name) => ({ name });
const access = { inputs: new Map([["a", port("SMK-37 Pro")], ["b", port("Launchpad")], ["c", port("MIDIIN2 (FM-1)")]]),
                 outputs: new Map([["x", port("SMK-37 Pro")], ["y", port("Launchpad")], ["z", port("MIDIOUT2 (FM-1)")]]) };
const pairs = findPorts(access);
ok(pairs.length === 2 && pairs.every((p) => portBase(p.input.name) === portBase(p.output.name)), "ports: the keyboards paired in / out, the Launchpad left alone");

/* a backup and its restore */
const dev = new MockEsper();
const link = new EsperLink(dev, "smk-37 pro");
await link.info();
let prog = 0;
const file = await link.backup((done, total) => { prog = done / total; });
ok(file.objects.length === 15 && file.objects.map((o) => o.id).join() === BACKUP_IDS_ESPER.join() && prog === 1, "backup: 15 objects, the wheels (10..14) among them");
ok(file.objects[12].size === 1064 && file.objects[4].size === 3840, "backup: slot 2 and its wheels' companion (id 12) have bytes");
const json = JSON.stringify(file);
ok(readBackup(json).objects.length === 15, "backup: the saved file reads back (JSON)");
const before = new Map([...dev.objs].map(([k, v]) => [k, v.slice()]));
for (const id of [1, 4, 9, 12]) dev.objs.get(id).fill(0x5a);    // the keyboard spoiled
await link.restore(json);
ok([...before].every(([k, v]) => v.length === dev.objs.get(k).length && v.every((b, i) => b === dev.objs.get(k)[i])), "restore: every object as it was");
const order = dev.log.filter((c) => c === 67).length;
ok(order > 0, "restore: written through BACKUP_PUT");

/* refusals */
const playing = new MockEsper({ playing: true }), l2 = new EsperLink(playing);
await l2.info();
ok(await athrows(() => l2.backup()), "a playing keyboard: the backup refused (stop it first)");
const old = new EsperLink({ request: async () => [...bytes("FELUCCA 1.5 ESPER 0.0"), 0], close() {} });
await old.info();
ok(await athrows(() => old.backup()), "an ESPER without the link's backup: refused, plainly");

/* Felucca's archives: still Felucca's */
ok(BACKUP_IDS.length === 13 && BACKUP_IDS_ESPER.length === 15, "Felucca's id list untouched beside ESPER's");

console.log(fails ? `${fails} FAILED` : "esper companion tests passed");
process.exit(fails ? 1 : 0);
