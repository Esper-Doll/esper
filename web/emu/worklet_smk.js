// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); ESPER: GPL-3.0-only
// ESPER in an AudioWorklet: felucca.wasm built with BOARD_SMK37=1 (web/emu/build.sh, BOARD=smk37) is the whole ESPER
// firmware against a simulated SMK-37 Pro (web/emu/felucca_web.c, tests/smk_host_input.h). As worklet.js (the FM-1's),
// with the SMK-37's controls: buttons by their SMK ids, 8 knobs, 4 faders, 16 pads, 37 keys; out: the screen, the
// button LEDs, the 16 pads' colours, the flash the page keeps.

// The flash the page keeps: the SMK store (storage.c, BOARD_SMK37: FL_DATA 0x9D000..0xBAFFF: projects, user presets,
// autosave, settings, the FM6 bank) and the user sample slots (USRFLASH 0xC2000..0xEAFFF). {offset: bytes}
export const STORE_AREAS = [[0x9D000, 0xBB000], [0xC2000, 0xEB000]];
export function storeSectors(nor) {
  const out = {};
  for (const [a, b] of STORE_AREAS)
    for (let off = a; off < b; off += 4096) {
      const s = nor.subarray(off, off + 4096);
      if (s.some((v) => v !== 0xFF)) out[off] = s.slice();
    }
  return out;
}
export function restoreSectors(nor, sectors) {
  for (const [k, v] of Object.entries(sectors || {})) {
    const off = +k, b = v instanceof Uint8Array ? v : new Uint8Array(v);
    if (STORE_AREAS.some(([a, e]) => off >= a && off + 4096 <= e && off % 4096 === 0) && b.length === 4096)
      nor.set(b, off);
  }
}

export const HOLD_MS = 24;   // a change of a button, a pad or a key stays this long of device time before the next

if (typeof registerProcessor === "function") {
  const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();
  class Esper extends AudioWorkletProcessor {
    constructor() {
      super();
      this.ex = null;
      this.sentDraws = -1;
      this.sentWrites = -1;
      this.sentLeds = "";
      this.lastFrame = 0;
      this.period = 1 / 30;
      this.busy = 0;
      this.frames = 0;
      this.queue = [];
      this.nextOk = 0;
      this.port.onmessage = (e) => this.onMessage(e.data);
    }

    async onMessage(m) {
      if (m.type === "load") {
        try {
          const { instance } = await WebAssembly.instantiate(m.wasm, {});
          const ex = instance.exports;
          if (!ex.web_smk_buttons) throw new Error("this felucca.wasm is the FM-1's: build it with BOARD=smk37");
          ex._initialize();
          ex.web_nor_erase();
          restoreSectors(new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size()), m.sectors);
          ex.web_boot();
          this.ex = ex;
          this.sentWrites = ex.web_flash_writes_count();
          this.port.postMessage({ type: "ready", rate: ex.web_sample_rate() });
        } catch (err) {
          this.port.postMessage({ type: "error", message: String(err && err.message || err) });
        }
        return;
      }
      const ex = this.ex;
      if (!ex) return;
      if (m.type === "buttons" || m.type === "pad" || m.type === "key") this.queue.push(m);
      else if (m.type === "knob") ex.web_smk_knob(m.k | 0, m.n | 0);
      else if (m.type === "fader") ex.web_smk_fader(m.f | 0, m.v | 0);
      else if (m.type === "midi") ex.web_midi(m.data[0] | 0, m.data[1] | 0, m.data[2] | 0);
      else if (m.type === "visible") this.period = m.on ? 1 / 30 : 1 / 4;
    }

    publish() {
      const ex = this.ex, mem = ex.memory.buffer;
      const msg = { type: "frame" };
      const pads = [];
      for (let p = 0; p < 16; p++) pads.push(ex.web_smk_padled(p) >>> 0);
      const leds = ex.web_smk_leds() >>> 0, key = leds + ";" + pads.join(",");
      if (key !== this.sentLeds) {
        this.sentLeds = key;
        msg.leds = leds;
        msg.pads = pads;
      }
      if (this.frames >= 44100) {
        msg.load = this.busy / (this.frames / 44.1);
        this.busy = this.frames = 0;
      }
      const transfer = [];
      const draws = ex.web_screen_draws();
      if (draws !== this.sentDraws) {
        this.sentDraws = draws;
        msg.fb = new Uint16Array(mem, ex.web_screen(), 240 * 240).slice();
        transfer.push(msg.fb.buffer);
      }
      const writes = ex.web_flash_writes_count();
      if (writes !== this.sentWrites) {
        this.sentWrites = writes;
        msg.sectors = storeSectors(new Uint8Array(mem, ex.web_nor(), ex.web_nor_size()));
      }
      if (msg.leds !== undefined || msg.fb || msg.sectors || msg.load !== undefined) this.port.postMessage(msg, transfer);
    }

    input() {
      const ex = this.ex, now = ex.web_now_ms();
      while (this.queue.length && now - this.nextOk >= 0) {
        const m = this.queue.shift();
        if (m.type === "buttons") ex.web_smk_buttons(m.ids >>> 0);
        else if (m.type === "pad") ex.web_smk_pad(m.p | 0, m.vel | 0);
        else ex.web_smk_key(m.k | 0, m.vel | 0);
        this.nextOk = now + HOLD_MS;
      }
    }

    process(inputs, outputs) {
      const ex = this.ex;
      if (!ex) return true;
      if (this.queue.length) this.input();
      const out = outputs[0], n = out[0].length;
      const t0 = clock();
      ex.web_render(n);
      this.busy += clock() - t0;
      this.frames += n;
      out[0].set(new Float32Array(ex.memory.buffer, ex.web_out_l(), n));
      if (out[1]) out[1].set(new Float32Array(ex.memory.buffer, ex.web_out_r(), n));
      if (currentTime - this.lastFrame >= this.period) {
        this.lastFrame = currentTime;
        this.publish();
      }
      return true;
    }
  }
  registerProcessor("esper", Esper);
}
