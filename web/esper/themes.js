// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the keyboard's themes (firmware/src/gfx.c ESPER_THEMES, MENU > COLOR), and the shades the firmware
// derives from them (esper_palette: every shade is the frame colour over the background), as CSS variables and as the
// dollhouse's palette (esper_house.c dh_palette), so the phone looks like the keyboard it belongs to.
export const THEMES = [
  { name: "ESPER", bg: [0, 0, 0], frame: [255, 32, 32], text: [255, 228, 228], tc: [[255, 43, 214], [34, 232, 255], [122, 154, 46]] },
  { name: "ACID", bg: [0, 0, 0], frame: [150, 255, 0], text: [236, 255, 214], tc: [[255, 40, 170], [0, 210, 255], [255, 140, 0]] },
  { name: "HALLOW", bg: [10, 0, 18], frame: [170, 60, 255], text: [242, 228, 255], tc: [[170, 255, 90], [40, 230, 200], [255, 140, 220]] },
  { name: "VELLUM", bg: [232, 216, 176], frame: [30, 20, 12], text: [22, 14, 8], tc: [[150, 22, 18], [26, 48, 120], [36, 100, 70]] },
  { name: "BLOSSOM", bg: [22, 2, 14], frame: [255, 40, 160], text: [255, 220, 238], tc: [[208, 178, 255], [166, 214, 255], [168, 246, 210]] },
  { name: "BONE", bg: [0, 0, 0], frame: [255, 255, 255], text: [255, 255, 255], tc: [[255, 255, 255], [178, 178, 178], [116, 116, 116]] },
  { name: "CATHEDRAL", bg: [0, 0, 0], frame: [232, 182, 60], text: [255, 242, 214], tc: [[230, 30, 64], [50, 100, 255], [30, 200, 110]] },
];

// ux_mix: a over b by pct, per channel (the firmware does it in RGB565; the same ratios here in 8 bits)
export const mix = (a, b, pct) => a.map((v, i) => Math.round(v + (b[i] - v) * pct / 100));
const css = (c) => `rgb(${c[0]} ${c[1]} ${c[2]})`;

export function shades(t) {
  const { bg, frame: fr, text: tx } = t;
  const rose1 = mix(fr, tx, 70);
  return {
    bg, fr, tx,
    surf: mix(bg, fr, 5), line: mix(bg, fr, 20), dim: mix(bg, fr, 31), dark: mix(bg, fr, 24),
    star: mix(bg, fr, 48), mid: mix(bg, fr, 63), sel: mix(bg, fr, 59), rose1, rose2: mix(bg, rose1, 68),
    hot: mix(fr, tx, 55), t1: t.tc[0], t2: t.tc[1], t3: t.tc[2],
  };
}

// the dollhouse's palette indices (esper_scene.c SC_*, esper_house.c DH_*): 0 the background, 1..5 the frame's ramp,
// 6 the frame, 7 hot, 8 white (the text colour: the girl), 9 black, 13 / 14 the first two track colours
export function housePalette(t) {
  const s = shades(t), K = [18, 35, 55, 75, 95];
  const p = new Array(16).fill(s.bg);
  K.forEach((k, i) => { p[1 + i] = mix(s.bg, s.fr, k); });
  p[6] = s.fr; p[7] = s.hot; p[8] = s.tx; p[9] = s.bg; p[13] = s.t1; p[14] = s.t2;
  return p;
}

export function applyTheme(i, root = document.documentElement) {
  const t = THEMES[((i % THEMES.length) + THEMES.length) % THEMES.length], s = shades(t);
  for (const [k, v] of Object.entries(s)) root.style.setProperty(`--${k}`, css(v));
  root.dataset.theme = t.name;
  const meta = document.querySelector('meta[name="theme-color"]');
  if (meta) meta.content = css(s.bg);
  return t;
}
