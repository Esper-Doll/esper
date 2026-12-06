// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the ESPER LINK (firmware/src/esper_link.c) over Web MIDI. Find the keyboard, ask who it is, take
// and give back its backup (../fm1backup.js, Felucca's archive: validated before the first write, the live music
// restored last). A transport is anything with request([cmd, args], {timeout, retries}) -> the reply's arguments
// (the bytes after F0 7D 46 4C cmd), and close(): Web MIDI (BackupConnection) or a simulated device (mockdevice.js).
import { BackupConnection, captureBackup, restoreBackup, readBackup } from "../fm1backup.js";

export const CMD = { INFO: 1, PING: 25 };
export const CAP = { BACKUP: 1, MIRROR: 2, KNOBS: 4 };  // INFO's capability bits

// the ports a keyboard may show up as (other gear is never sent anything): the FM-1 / SMK models and firmwares
export const PORT_RE = /fm-1|smk|elite|mke-p37|starry|felucca|esper|composite|usb-midi/i;
// a port's name without its in / out part (Windows: "MIDIIN2 (X)" / "MIDIOUT2 (X)")
export const portBase = (n) => n.replace(/^MIDI(?:IN|OUT)(\d*) \((.*)\)$/i, "$2 $1")
  .replace(/[ -](?:in|out|input|output)$/i, "").trim().toLowerCase();

// INFO's reply: "FELUCCA <v> ESPER <v>" 0, tracks, the link's version, its capabilities (older ESPER, a Felucca or a
// GHOULBOX: the string alone, or the editor's longer reply)
export function parseInfo(a) {
  const z = a.indexOf(0);
  if (z < 0) throw new Error("Not a Felucca-family keyboard");
  const text = String.fromCharCode(...a.slice(0, z));
  const esper = /\bESPER (\S+)/.exec(text), felucca = /^FELUCCA (\S+)/.exec(text);
  if (!felucca) throw new Error("Not a Felucca-family keyboard");
  return {
    text, felucca: felucca[1], esper: esper ? esper[1] : null,
    tracks: esper ? a[z + 1] ?? 0 : 0, link: esper ? a[z + 2] ?? 0 : 0, caps: esper ? a[z + 3] ?? 0 : 0,
  };
}

// the input / output pairs that may be a keyboard, the output named alike (an FM-1 and an SMK both plugged in: two)
export function findPorts(access) {
  const outs = [...access.outputs.values()].filter((o) => PORT_RE.test(o.name));
  const pairs = [];
  for (const i of access.inputs.values()) {
    if (!PORT_RE.test(i.name)) continue;
    const o = outs.find((x) => portBase(x.name) === portBase(i.name)) || (outs.length === 1 ? outs[0] : null);
    if (o) pairs.push({ input: i, output: o, name: portBase(i.name) });
  }
  return pairs;
}

export class EsperLink {
  constructor(transport, name = "") { this.t = transport; this.name = name; this.device = null; }
  static midi(input, output) { return new EsperLink(new BackupConnection(input, output), portBase(input.name)); }
  request(r, o = {}) { return this.t.request(r, o); }
  async info() { this.device = parseInfo(await this.request([CMD.INFO, []], { timeout: 1500, retries: 0 })); return this.device; }
  async ping() { await this.request([CMD.PING, []], { timeout: 1000 }); return true; }
  can(cap) { return !!(this.device && this.device.caps & cap); }
  async backup(onProgress) {
    if (!this.can(CAP.BACKUP)) throw new Error("This firmware has no backup over the link");
    const file = await captureBackup((r, o) => this.request(r, o), this.device.text, onProgress);
    file.device = this.name;
    return file;
  }
  async restore(file, onProgress) {
    if (!this.can(CAP.BACKUP)) throw new Error("This firmware has no backup over the link");
    return restoreBackup((r, o) => this.request(r, o), file, onProgress);
  }
  // the keyboard's own channel messages (its keys' notes come out over USB): fn([status, d1, d2]) for each, SysEx not
  // included. Returns a function that stops listening.
  listen(fn) {
    if (this.t.listen) return this.t.listen(fn);                 // (a simulated keyboard)
    const input = this.t.input;
    if (!input) return () => {};
    const h = (e) => { const d = e.data; if (d[0] >= 0x80 && d[0] < 0xf0) fn(Array.from(d)); };
    input.addEventListener("midimessage", h);
    return () => input.removeEventListener("midimessage", h);
  }
  // a channel message to the keyboard (the XY pad's CCs)
  send(bytes) {
    if (this.t.send) return this.t.send(bytes);
    if (this.t.output && !this.t.closed) this.t.output.send(bytes);
  }
  cc(channel, cc, value) { this.send([0xb0 | (channel & 15), cc & 127, Math.max(0, Math.min(127, Math.round(value)))]); }
  // link v2 (the SÉANCE): frames sent without waiting for a reply, and the ones the keyboard sends unasked
  sysex(cmd, args = []) { this.send([0xf0, 0x7d, 0x46, 0x4c, cmd, ...args, 0xf7]); }
  onSysex(fn) {                                                   // fn(cmd, args) for every link frame that comes in
    if (this.t.onSysex) return this.t.onSysex(fn);
    const input = this.t.input;
    if (!input) return () => {};
    const h = (e) => {
      const d = e.data;
      if (d.length >= 6 && d[0] === 240 && d[1] === 125 && d[2] === 70 && d[3] === 76 && d[d.length - 1] === 247) fn(d[4], d.subarray(5, -1));
    };
    input.addEventListener("midimessage", h);
    return () => input.removeEventListener("midimessage", h);
  }
  mirror(on) { this.sysex(80, [on]); }                             // 1 start afresh, 2 still here (now and then), 0 stop
  askPage() { this.sysex(82); }
  knob(k, steps) {                                                  // k 0..7 as the ring's; steps -63..63 clicks
    for (let s = Math.round(steps); s;) { const d = Math.max(-63, Math.min(63, s)); this.sysex(83, [k & 7, 64 + d]); s -= d; }
  }
  close() { this.t.close(); }
}

// ask Web MIDI for the keyboard: every likely port pair asked INFO in turn; the first that answers as ESPER (else the
// first Felucca-family one, for a clear message)
export async function connect(nav = globalThis.navigator) {
  if (!nav || !nav.requestMIDIAccess) throw Object.assign(new Error("This browser has no Web MIDI (use Chrome on Android, or Chrome / Edge on a computer)"), { code: "nomidi" });
  let access;
  try { access = await nav.requestMIDIAccess({ sysex: true }); }
  catch { throw Object.assign(new Error("MIDI access was not allowed"), { code: "denied" }); }
  const pairs = findPorts(access);
  if (!pairs.length) throw Object.assign(new Error("No keyboard found. Plug it in over USB and try again."), { code: "notfound" });
  let other = null;
  for (const p of pairs) {
    const link = EsperLink.midi(p.input, p.output);
    try {
      const d = await link.info();
      if (d.esper) return link;
      other = other || d;
    } catch { /* not answering: the next */ }
    link.close();
  }
  if (other) throw Object.assign(new Error(`This keyboard runs ${other.text}, not ESPER`), { code: "other" });
  throw Object.assign(new Error("The keyboard did not answer. Is ESPER installed and the keyboard switched on?"), { code: "silent" });
}

export { readBackup };
