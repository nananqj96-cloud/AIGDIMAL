// ============================================================================
//  foxxyOS 3.0 "blackhole" -- core: the frame buffer, the font, and colour.
//
//  Still not an emulator.  This is a re-creation of a machine you can see:
//  a 640x480 16-colour frame buffer, 8x8 cells, the TempleOS font, and a
//  window manager on top of it.  What changed in 3.0 is the desktop: it is
//  tiled like a small Arch setup, and the wallpaper is a black hole.
//
//  The font is TempleOS's own (Kernel/FontStd.HC) via tools/build_font.py.
//  The palette is foxxyOS's, from foxxy/hc/FoxxyTheme.HC -- the build fills
//  ["#14161A", "#2A3A4A", "#9BD37F", "#63D8E8", "#E86A5C", "#2A1A3A", "#C07020", "#8A919C", "#272B33", "#0B0D10", "#101216", "#33383F", "#FF6A5A", "#4A2A5E", "#FF9E3D", "#E6E9EF"] in, so there is no second copy to drift.
// ============================================================================
"use strict";

const SCRW = 640, SCRH = 480, CW = 8, CH = 8;
const COLS = SCRW / CW, ROWS = SCRH / CH;

// ---------------------------------------------------------------- palette --
// TempleOS's numeric order.  Two of these sixteen (BLACK, LTGREEN, DKGRAY...)
// are surfaces in this edition, not text; see the guards at the bottom.
const BLACK = 0, BLUE = 1, GREEN = 2, CYAN = 3, RED = 4, PURPLE = 5, BROWN = 6,
  LTGRAY = 7, DKGRAY = 8, LTBLUE = 9, LTGREEN = 10, LTCYAN = 11, LTRED = 12,
  LTPURPLE = 13, YELLOW = 14, WHITE = 15;

const DARK = ["#14161A", "#2A3A4A", "#9BD37F", "#63D8E8", "#E86A5C", "#2A1A3A", "#C07020", "#8A919C", "#272B33", "#0B0D10", "#101216", "#33383F", "#FF6A5A", "#4A2A5E", "#FF9E3D", "#E6E9EF"];

// The stock TempleOS palette, kept so F12 can show the difference instead of
// claiming one.
const STOCK = [
  "#000000", "#0000AA", "#00AA00", "#00AAAA", "#AA0000", "#AA00AA", "#AA5500", "#AAAAAA",
  "#555555", "#5555FF", "#55FF55", "#55FFFF", "#FF5555", "#FF55FF", "#FFFF55", "#FFFFFF",
];

// TempleOS's own 8x8 font, pasted in by tools/build_arch.py as base64: 2048
// bytes are 2732 base64 characters against 10497 as "0x00," text.  Decoded
// once at boot into the same Uint8Array the hex literal used to produce, so
// nothing downstream can tell the difference.
const FOXYFONT = (function (b64) {
  const A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const idx = new Int16Array(128).fill(-1);
  for (let i = 0; i < A.length; i++) idx[A.charCodeAt(i)] = i;
  // '=' is padding: it marks "no more bits", and a decoder that treats it as a
  // value silently corrupts the last byte.  2048 bytes is 2732 characters,
  // which needs one '='.
  const at = (i) => (i < b64.length && b64.charCodeAt(i) !== 61)
    ? idx[b64.charCodeAt(i)] : 0;
  const out = new Uint8Array(2048);
  let o = 0;
  for (let i = 0; i < b64.length && o < 2048; i += 4) {
    const a = at(i), b = at(i + 1), c = at(i + 2), d = at(i + 3);
    out[o++] = (a << 2) | (b >> 4);
    if (o < 2048) out[o++] = ((b & 15) << 4) | (c >> 2);
    if (o < 2048) out[o++] = ((c & 3) << 6) | d;
  }
  return out;
})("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");

let PALETTE = DARK.slice();

// Anything that paints text must use these; the rest are surfaces.  This is
// the same policy foxxyOS 2.x used, kept because a 16-colour machine reads as
// grey mush the moment a mid-tone is used for a letter.
const TEXT_ON_DARK = [WHITE, GREEN, CYAN, YELLOW, LTGRAY, LTRED, BROWN, LTGREEN, LTCYAN];
const SURFACE_ONLY = [BLACK, BLUE, PURPLE, DKGRAY, LTBLUE, LTPURPLE];

// A black hole in sixteen colours needs more than sixteen colours.  It gets
// them the way a demoscene 16-colour screen always did: ordered dithering.
// index -> luminance, so the renderer can say "this pixel is 62% bright" and
// get a stable pattern of two neighbouring indices back.
const LUM = [0.05, 0.30, 0.35, 0.62, 0.28, 0.20, 0.45, 0.55,
  0.37, 0.07, 0.09, 0.40, 0.55, 0.26, 0.72, 0.92];

// ---------------------------------------------------------------- surface --
let canvas = null, ctx = null, img = null, buf = null, buf32 = null;

function initCanvas(c) {
  canvas = c;
  ctx = canvas.getContext("2d", { alpha: false });
  ctx.imageSmoothingEnabled = false;
  img = ctx.createImageData(SCRW, SCRH);
  buf32 = new Uint32Array(img.data.buffer);
  buf = new Uint8ClampedArray(SCRW * SCRH);   // palette indices, for shading
}

function pack(hex) {
  const r = parseInt(hex.slice(1, 3), 16);
  const g = parseInt(hex.slice(3, 5), 16);
  const b = parseInt(hex.slice(5, 7), 16);
  return (255 << 24) | (b << 16) | (g << 8) | r;   // little-endian ABGR
}

let PACK = DARK.map(pack);
function setPalette(p) {
  PALETTE = p.slice();
  PACK = p.map(pack);
  // nothing is cached: the next frame repaints every pixel with the new PACK,
  // so the palette swap is a single assignment rather than a re-layout
}

// ---------------------------------------------------------------- pixels ---
function pset(x, y, col) {
  x |= 0; y |= 0;
  if (x < 0 || y < 0 || x >= SCRW || y >= SCRH) return;
  const i = y * SCRW + x;
  buf[i] = col;
  buf32[i] = PACK[col];
}

function pget(x, y) {
  x |= 0; y |= 0;
  if (x < 0 || y < 0 || x >= SCRW || y >= SCRH) return BLACK;
  return buf[y * SCRW + x];
}

function fillRect(x, y, w, h, col) {
  const c = PACK[col];
  const x0 = Math.max(0, x | 0), y0 = Math.max(0, y | 0);
  const x1 = Math.min(SCRW, (x | 0) + (w | 0)), y1 = Math.min(SCRH, (y | 0) + (h | 0));
  for (let j = y0; j < y1; j++) {
    const row = j * SCRW;
    for (let i = x0; i < x1; i++) { buf[row + i] = col; buf32[row + i] = c; }
  }
}

function rect(x, y, w, h, col) {
  fillRect(x, y, w, 1, col); fillRect(x, y + h - 1, w, 1, col);
  fillRect(x, y, 1, h, col); fillRect(x + w - 1, y, 1, h, col);
}

// Average the palette index already at a pixel with col.  Used to blend glows
// and the trail without needing more than sixteen colours.
function blendIdx(a, b, t) {
  const la = LUM[a] * (1 - t) + LUM[b] * t;
  return nearestIdx(la);
}
function nearestIdx(l) {
  let best = 0, d = 1e9;
  for (let i = 0; i < 16; i++) {
    const dd = Math.abs(LUM[i] - l);
    if (dd < d) { d = dd; best = i; }
  }
  return best;
}

// ---------------------------------------------------------------- text -----
// TempleOS's font leaves the last row of each cell blank; that is what gives
// its text its density, so this does not "fix" it.
function drawChar(cx, cy, ch, fg, bg) {
  // Text may not be painted in a surface colour -- except BLACK on a bright
  // fill, which is inverse video and is what the desk strip and the subtab tabs
  // use.  The flag is explicit so a genuine slip (BLACK on black) still trips.
  const inverse = fg === BLACK && bg >= 0;
  if (deskMode === "foxxy" && (SURFACE_ONLY.indexOf(fg) >= 0 && !inverse) &&
      ch !== 0x20 && ch !== 0 && TEXT_VIOLATIONS.indexOf(fg) < 0) {
    TEXT_VIOLATIONS.push(fg);
  }
  const g = (ch & 0xFF) * 8;
  for (let row = 0; row < 8; row++) {
    const bits = FOXYFONT[g + row];
    const y = cy + row;
    if (y < 0 || y >= SCRH) continue;
    const base = y * SCRW;
    if (bg >= 0) {
      const c = PACK[bg];
      const x0 = cx < 0 ? 0 : cx, x1 = Math.min(SCRW, cx + 8);
      for (let x = x0; x < x1; x++) { buf[base + x] = bg; buf32[base + x] = c; }
    }
    if (bits) {
      const c = PACK[fg];
      for (let b = 0; b < 8; b++) {
        const x = cx + b;
        if ((bits & (1 << b)) && x >= 0 && x < SCRW) {
          buf[base + x] = fg; buf32[base + x] = c;
        }
      }
    }
  }
}

// Text at a cell position.  bg < 0 means "leave the pixels alone", which is
// what makes glyphs sit on the black hole instead of in a box.
function drawText(cx, cy, s, fg, bg) {
  if (!s) return;
  for (let i = 0; i < s.length; i++) {
    drawChar(cx + i * CW, cy, s.charCodeAt(i), fg, bg);
  }
}
function pad(s, n) {
  s = String(s);
  while (s.length < n) s += " ";
  return s;
}
function drawTextPx(x, y, s, fg, bg) { drawText(x, y, s, fg, bg); }

// A shaded horizontal rule, drawn with glyphs rather than pixels so it lines
// up with the text grid: '=' is the heavy one, 0xB0 the light one.
function shadeRule(x, y, cells, light) {
  drawText(x, y, (light ? "\u00b0" : "=").repeat(cells), light ? LTBLUE : BLUE, -1);
}

// Darken a rectangle toward BLACK by factor f (0..1).  Used for the scrim
// under text so a bright accretion disk cannot eat a line of CMD output.
function dimRect(x, y, w, h, f) {
  const x0 = Math.max(0, x | 0), y0 = Math.max(0, y | 0);
  const x1 = Math.min(SCRW, (x | 0) + (w | 0)), y1 = Math.min(SCRH, (y | 0) + (h | 0));
  for (let j = y0; j < y1; j++) {
    const row = j * SCRW;
    for (let i = x0; i < x1; i++) {
      const cur = buf[row + i];
      if (cur === BLACK) continue;
      const idx = nearestIdx(LUM[cur] * (1 - f));
      buf[row + i] = idx;
      buf32[row + i] = PACK[idx];
    }
  }
}

// ---------------------------------------------------------------- dither ---
// 4x4 Bayer matrix, 0..15.  h(x,y) returns 0..0.9375.
function bayer(x, y) {
  return BAYER4[(y & 3) * 4 + (x & 3)] / 16;
}
const BAYER4 = [
  0, 8, 2, 10,
  12, 4, 14, 6,
  3, 11, 1, 9,
  15, 7, 13, 5,
];

// Map a 0..1 brightness to a palette index whose luminance brackets it, then
// let the Bayer threshold decide which side of the bracket this pixel is.
// `ramp` is the ordered list of indices that may be used, darkest first.
function shadePick(x, y, v, ramp) {
  v = v < 0 ? 0 : v > 1 ? 1 : v;
  const last = ramp.length - 1;
  if (v <= LUM[ramp[0]]) return ramp[0];
  if (v >= LUM[ramp[last]]) return ramp[last];
  let i = 1;
  while (i <= last && LUM[ramp[i]] < v) i++;
  const a = ramp[i - 1], b = ramp[i];
  const la = LUM[a], lb = LUM[b];
  const f = (v - la) / (lb - la || 1);
  return bayer(x, y) < f ? b : a;
}
