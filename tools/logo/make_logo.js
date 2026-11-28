#!/usr/bin/env node
// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Generates every copy of the MashTouch logo from one description:
//
//   docs/img/logo-mark.svg              the mark (barley ear in a temperature dial)
//   docs/img/logo-light.svg, -dark.svg  mark + wordmark, for light and dark pages
//   web/index.html                      header mark and browser-tab icon (between
//                                       the <!--logo--> markers and the icon link)
//   src/ui/logo_img.c                   LVGL images for the touch UI (RGB565A8)
//
// The wordmark is set in Outfit SemiBold (SIL Open Font License 1.1) and
// stored as outlines, so it looks the same everywhere.
// The LVGL images are rasterised by headless Chrome or Edge; set CHROME to its
// path if it is not found.
//
//   cd tools/logo && npm install && node make_logo.js
'use strict';

const fs = require('fs');
const os = require('os');
const path = require('path');
const {execFileSync} = require('child_process');
const opentype = require('opentype.js');

const ROOT = path.resolve(__dirname, '..', '..');
const font = opentype.loadSync(require.resolve('@fontsource/outfit/files/outfit-latin-600-normal.woff'));

// Colours (the web UI's palette)
const C = {
  tileTop: '#242a32', tileBottom: '#111418', tileEdge: '#353b45', track: '#2c323b',
  dial: ['#f0b13d', '#ff8a4c', '#e5483a'], knob: '#fff4dc',
  kernelTop: '#ffd98a', kernelBottom: '#e09a26', stemTop: '#e9a73a', stemBottom: '#9c6a1a',
  light: {text: '#17191c', accent: '#c47f17'},
  dark: {text: '#e6e8ec', accent: '#f0b13d'},
};

const f = (n) => +n.toFixed(2);
const pt = (cx, cy, r, deg) => {
  const a = deg * Math.PI / 180;
  return [f(cx + r * Math.cos(a)), f(cy + r * Math.sin(a))];
};
const arc = (cx, cy, r, a0, a1) => {
  const [x0, y0] = pt(cx, cy, r, a0), [x1, y1] = pt(cx, cy, r, a1);
  return `M${x0} ${y0}A${r} ${r} 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${x1} ${y1}`;
};

// The mark on a 128 x 128 grid. `id` prefixes the gradient ids, so several
// copies can share a page.
function mark(id) {
  const cx = 64, cy = 66, r = 41;
  const start = 135, end = 405, value = 345;  // 270° dial, gap at the bottom
  const [kx, ky] = pt(cx, cy, r, value);
  const kernel = (x, y, rot) =>
    `<ellipse cx="${x}" cy="${y}" rx="5.4" ry="8.8" transform="rotate(${rot} ${x} ${y})" fill="url(#${id}k)"/>`;
  let ear = `<path d="M64 104V46" stroke="url(#${id}g)" stroke-width="3" stroke-linecap="round"/>`;
  for (const y of [84, 70, 56]) ear += kernel(56.8, y, -34) + kernel(71.2, y, 34);
  ear += kernel(64, 42.5, 0);
  const grad = (name, x2, y2, stops) =>
    `<linearGradient id="${id}${name}" x1="0" y1="${y2 ? 0 : 1}" x2="${x2}" y2="${y2}">` +
    stops.map(([o, c]) => `<stop offset="${o}" stop-color="${c}"/>`).join('') + '</linearGradient>';
  return '<defs>' +
    grad('t', 0, 1, [[0, C.tileTop], [1, C.tileBottom]]) +
    grad('a', 1, 0, [[0, C.dial[0]], [0.6, C.dial[1]], [1, C.dial[2]]]) +
    grad('k', 0, 1, [[0, C.kernelTop], [1, C.kernelBottom]]) +
    grad('g', 0, 1, [[0, C.stemTop], [1, C.stemBottom]]) +
    '</defs>' +
    `<rect x="2" y="2" width="124" height="124" rx="28" fill="url(#${id}t)" stroke="${C.tileEdge}" stroke-width="2"/>` +
    `<path d="${arc(cx, cy, r, start, end)}" fill="none" stroke="${C.track}" stroke-width="8" stroke-linecap="round"/>` +
    `<path d="${arc(cx, cy, r, start, value)}" fill="none" stroke="url(#${id}a)" stroke-width="8" stroke-linecap="round"/>` +
    `<circle cx="${kx}" cy="${ky}" r="6.5" fill="${C.knob}" stroke="${C.tileBottom}" stroke-width="2.5"/>` +
    ear;
}

function markSvg(id, size) {
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="${size}" height="${size}" role="img" aria-label="MashTouch">` +
    `<title>MashTouch</title>${mark(id)}</svg>`;
}

// Mark + "Mash" + "Touch", 128 units high.
function wideSvg(colors) {
  const size = 78, gap = 26;
  const capH = font.tables.os2.sCapHeight / font.unitsPerEm * size;
  const baseline = f(64 + capH / 2);
  const x1 = 128 + gap, w1 = font.getAdvanceWidth('Mash', size);
  const x2 = x1 + w1 + 1, w2 = font.getAdvanceWidth('Touch', size);
  const W = Math.ceil(x2 + w2 + 4);
  return {
    width: W,
    svg: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} 128" width="${W * 2.5}" height="320" role="img" aria-label="MashTouch">` +
      `<title>MashTouch</title>${mark('m')}` +
      `<path d="${font.getPath('Mash', x1, baseline, size).toPathData(2)}" fill="${colors.text}"/>` +
      `<path d="${font.getPath('Touch', x2, baseline, size).toPathData(2)}" fill="${colors.accent}"/></svg>`,
  };
}

const pretty = (svg) => svg.replace(/></g, '>\n<') + '\n';

// ---------------------------------------------------------------------------
// docs/img
// ---------------------------------------------------------------------------
const img = path.join(ROOT, 'docs', 'img');
fs.writeFileSync(path.join(img, 'logo-mark.svg'), pretty(markSvg('m', 256)));
fs.writeFileSync(path.join(img, 'logo-light.svg'), pretty(wideSvg(C.light).svg));
const wideDark = wideSvg(C.dark);
fs.writeFileSync(path.join(img, 'logo-dark.svg'), pretty(wideDark.svg));

// ---------------------------------------------------------------------------
// web/index.html: header mark and tab icon
// ---------------------------------------------------------------------------
const pagePath = path.join(ROOT, 'web', 'index.html');
let page = fs.readFileSync(pagePath, 'utf8');
const headerMark = `<!--logo--><svg class="mark" viewBox="0 0 128 128" aria-hidden="true">${mark('lg')}</svg><!--/logo-->`;
const iconUri = 'data:image/svg+xml;base64,' + Buffer.from(markSvg('i', 64)).toString('base64');
const before = page;
page = page.replace(/<!--logo-->[\s\S]*?<!--\/logo-->/, headerMark)
  .replace(/<link rel="icon"[^>]*>/, `<link rel="icon" type="image/svg+xml" href="${iconUri}">`);
if (!page.includes(headerMark) || !page.includes(iconUri)) {
  console.error('web/index.html: <!--logo--><!--/logo--> markers or <link rel="icon"> missing');
  process.exit(1);
}
if (page !== before) fs.writeFileSync(pagePath, page);

// ---------------------------------------------------------------------------
// src/ui/logo_img.c: LVGL images (rasterised by headless Chrome/Edge)
// ---------------------------------------------------------------------------
function findChrome() {
  const list = [process.env.CHROME,
    'C:/Program Files/Google/Chrome/Application/chrome.exe',
    'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
    '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
    '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser'];
  const p = list.find((x) => x && fs.existsSync(x));
  if (!p) throw new Error('Chrome or Edge not found: set CHROME');
  return p;
}

// Returns unpremultiplied RGBA pixels for each {svg, w, h}.
function rasterise(items) {
  const html = '<body><pre id="o">wait</pre><script>(async () => {const out = [];' +
    `for (const it of ${JSON.stringify(items.map((i) => ({
      w: i.w, h: i.h, src: 'data:image/svg+xml;base64,' + Buffer.from(i.svg).toString('base64')})))}) {` +
    'const im = new Image(); im.src = it.src; await im.decode();' +
    'const c = document.createElement("canvas"); c.width = it.w; c.height = it.h;' +
    'const g = c.getContext("2d"); g.drawImage(im, 0, 0, it.w, it.h);' +
    'out.push(Array.from(g.getImageData(0, 0, it.w, it.h).data).join(","));}' +
    'document.getElementById("o").textContent = out.join(";");})();</script>';
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mt-logo-'));
  const file = path.join(dir, 'r.html');
  fs.writeFileSync(file, html);
  try {
    const dom = execFileSync(findChrome(), ['--headless=new', '--disable-gpu', '--virtual-time-budget=5000',
      '--dump-dom', 'file:///' + file.replace(/\\/g, '/')], {maxBuffer: 64 << 20, stdio: ['ignore', 'pipe', 'ignore']}).toString();
    const m = dom.match(/<pre id="o">([^<]*)<\/pre>/);
    if (!m || m[1] === 'wait') throw new Error('rasterising failed');
    return m[1].split(';').map((s) => Uint8Array.from(s.split(',').map(Number)));
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
}

// LVGL RGB565A8: w*h little-endian RGB565 values, then w*h alpha bytes.
function lvglImage(name, comment, w, h, rgba) {
  const bytes = [];
  for (let i = 0; i < w * h; i++) {
    const [r, g, b, a] = rgba.subarray(i * 4, i * 4 + 4);
    const v = a ? ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3) : 0;
    bytes.push(v & 0xff, v >> 8);
  }
  for (let i = 0; i < w * h; i++) bytes.push(rgba[i * 4 + 3]);
  const rows = [];
  for (let i = 0; i < bytes.length; i += 24) {
    rows.push('  ' + bytes.slice(i, i + 24).map((b) => '0x' + b.toString(16).padStart(2, '0')).join(',') + ',');
  }
  return `// ${comment}, ${w} x ${h}\n` +
    `static const uint8_t ${name}_map[] = {\n${rows.join('\n')}\n};\n\n` +
    `const lv_image_dsc_t ${name} = {\n` +
    `  .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8, .flags = 0,\n` +
    `             .w = ${w}, .h = ${h}, .stride = ${w * 2}},\n` +
    `  .data_size = sizeof(${name}_map),\n  .data = ${name}_map,\n};\n`;
}

const SPLASH_H = 96, MARK_PX = 30;
const splashW = Math.round(SPLASH_H * wideDark.width / 128);
const [markPx, splashPx] = rasterise([
  {svg: markSvg('m', 128), w: MARK_PX, h: MARK_PX},
  {svg: wideDark.svg, w: splashW, h: SPLASH_H},
]);
fs.writeFileSync(path.join(ROOT, 'src', 'ui', 'logo_img.c'),
  '// Generated by tools/logo/make_logo.js - do not edit.\n' +
  '// MashTouch logo images for LVGL. SPDX-License-Identifier: GPL-3.0-or-later\n\n' +
  '#include <lvgl.h>\n\n' +
  lvglImage('mt_logo_mark', 'Mark for the top bar', MARK_PX, MARK_PX, markPx) + '\n' +
  lvglImage('mt_logo_wide', 'Mark + wordmark for the start-up screen', splashW, SPLASH_H, splashPx));

console.log(`logo: docs/img, web/index.html, src/ui/logo_img.c (mark ${MARK_PX}px, splash ${splashW}x${SPLASH_H})`);
