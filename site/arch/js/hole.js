// ============================================================================
//  hole.js -- the wallpaper.
//
//  Two black holes: a slow one behind the desktop, and a fast, close one
//  inside the CMD windows, because you asked for it behind the command line.
//
//  It is not a texture or a video.  Every frame it does, per pixel:
//    - Schwarzschild-ish deflection of a background star field around the
//      hole's shadow (approximated, and honestly: "looks like", not "is" GR),
//    - an accretion disk rendered as concentric ellipse bands in the hole's
//      equatorial plane, rotated in screen space so it tumbles,
//    - a photon ring at the shadow's edge, brighter where the disk edge is,
//    - gravitational redshift: the disk dims as it falls in,
//    - ordered dithering (core.js) down to sixteen indices, so the gradient
//      is a pattern of palette entries rather than a lie about the palette.
//
//  Cost: the desktop hole is rendered once per frame at quarter resolution
//  and expanded, which is what keeps 30fps on a phone.  The two renderers
//  share bsAt(), so the wallpaper and the pane cannot drift.
// ============================================================================

// dark -> bright, only the greys/blues the palette actually has.  A hole is
// nearly colourless; the colour comes from the disk ramp below.
// A ramp is only a ramp if its luminance rises.  LTPURPLE (0.26) is *darker*
// than RED (0.28), so putting them in that order folds the gradient back on
// itself and the disk comes out as coloured stripes instead of a glow.  These
// two lists are sorted by LUM and the build checks that they are.
const RAMP_HOLE = [BLACK, DKGRAY, LTGRAY, WHITE];
const RAMP_DISK = [BLACK, PURPLE, LTPURPLE, RED, BROWN, YELLOW, WHITE];

// one black hole, described well enough to draw either size
function makeHole(o) {
  return {
    cx: o.cx, cy: o.cy, rs: o.rs,          // centre and shadow radius
    tilt: o.tilt || 0.32,                   // disk squash
    spin: o.spin === undefined ? 1 : o.spin,
    diskIn: o.diskIn || 1.7,
    diskOut: o.diskOut || 4.6,
    heat: o.heat === undefined ? 1 : o.heat,
    quality: o.quality || 2,                // 1 = chunky, 2 = fine
    stars: o.stars || 60,
    seed: o.seed || 1,
  };
}

// Background star field: a few dozen points on a torus of angle/height, so the
// deflected view of it still looks like a field rather than a smudge.
function starAt(h, ax, ay) {
  // hash a grid cell to a brightness; cheap, stable, no Math.random per frame
  let n = (ax * 374761393 + ay * 668265263 + h.seed * 1274126177) | 0;
  n = (n ^ (n >> 13)) * 1274126177 | 0;
  const v = ((n ^ (n >> 16)) >>> 0) / 4294967296;
  return v;
}

// The core of the thing.  Given a pixel offset from the hole centre (dx, dy)
// and the current time, return [background, disk] brightness in 0..1.
//
// This is the part that decides whether it reads as a black hole, so it is
// written out rather than fudged: shadow, photon ring, a disk with Doppler
// beaming (one side approaching, one receding, so it is not symmetric), and
// the far side of the disk lensed up over the top of the shadow.
function bsAt(h, dx, dy, t, res) {
  const rs = h.rs;
  const d = Math.sqrt(dx * dx + dy * dy) || 0.0001;

  // --- the background, deflected -------------------------------------------
  // A star behind the hole is displaced outward by roughly rs^2/d.  Sampling
  // the star field at the displaced point is the cheap version of lensing, and
  // it is enough to make the field visibly crowd the shadow.
  const bend = (rs * rs) / (d * 1.15);
  const sx = dx + (dx / d) * bend, sy = dy + (dy / d) * bend;

  const cell = res > 2 ? 9 : 7;
  const ax = Math.floor(sx / cell), ay = Math.floor(sy / cell);
  const v = starAt(h, ax, ay);
  let bg = 0;
  if (v > 0.90) {
    const ox = (starAt(h, ax + 11, ay + 5) * (cell - 2)) | 0;
    const oy = (starAt(h, ax + 3, ay + 17) * (cell - 2)) | 0;
    const lx = (sx - ax * cell) - ox, ly = (sy - ay * cell) - oy;
    if (lx > -2 && lx < 1 && ly > -2 && ly < 1) bg = 1.0;
    else if (lx > -3 && lx < 2 && ly > -3 && ly < 2) bg = 0.18;
  } else if (v > 0.80) {
    bg = 0.06;
  }

  // --- the shadow ----------------------------------------------------------
  if (d < rs) bg = 0;

  // --- the disk ------------------------------------------------------------
  // Work in the disk's own plane: squash the vertical axis by the tilt.  r is
  // the distance from the centre inside that plane, ang the position around it.
  const px = dx, py = dy / h.tilt;
  const r = Math.sqrt(px * px + py * py);
  const ang = Math.atan2(py, px);
  const dIn = h.diskIn * rs, dOut = h.diskOut * rs;
  let disk = 0;

  if (r > dIn * 0.92 && r < dOut) {
    const u = (r - dIn) / (dOut - dIn);            // 0 at inner edge, 1 at outer
    // Radial temperature: rises fast off the inner edge, then decays.  A flat
    // ring has no inner edge to speak of; this is what gives it one.
    const rise = u < 0.15 ? 0.4 + (u / 0.15) * 0.6 : 1;
    const fall = Math.pow(1 - Math.min(1, Math.max(0, (u - 0.15) / 0.85)), 1.35);
    // Doppler beaming: the side rotating toward the viewer is brighter.  This
    // is the asymmetry that makes it look like matter rather than a decal.
    const doppler = 0.55 + 0.75 * (0.5 + 0.5 * -Math.sin(ang));
    // Turbulence: two travelling waves at different scales.  Multiplicative and
    // never allowed to reach zero, so it streaks rather than stripes.
    const w1 = Math.sin(ang * 2 + Math.log(r / dIn) * 3.1 - t * 1.4);
    const w2 = Math.sin(ang * 5 - Math.log(r / dIn) * 6.7 + t * 2.3);
    const turb = 0.66 + 0.22 * w1 + 0.12 * w2;
    disk = rise * fall * doppler * turb * h.heat;
    // gravitational redshift: dimmer as it approaches the shadow
    disk *= 0.55 + 0.45 * Math.min(1, (r - dIn) / (rs * 0.9) + 0.2);
  }

  // --- the far side, lensed over the top -----------------------------------
  // The disk's far half is bent up over the shadow by the same bending that
  // displaced the stars; that bright arc is the signature of the image.  Its
  // radius is slightly larger than the shadow, and it is thinnest at the top.
  if (dy < 0) {
    const arcR = rs * 1.16;
    const band = Math.abs(d - arcR) / (rs * 0.30);
    if (band < 1) {
      const tiltFade = Math.min(1, Math.abs(dy) / (rs * 0.55));
      const lensed = Math.pow(1 - band, 1.8) * 0.85 * (0.5 + 0.5 * tiltFade);
      disk = Math.max(disk, lensed * h.heat);
    }
  }

  // --- the photon ring -----------------------------------------------------
  // Thin, bright, and only just outside the shadow: the last stable orbit.
  const ringD = Math.abs(d - rs * 1.045);
  const ringW = Math.max(1.1, rs * 0.045);
  if (ringD < ringW) {
    const ring = Math.pow(1 - ringD / ringW, 1.6) * 0.95;
    disk = Math.max(disk, ring);
  }

  // The near side of the disk passes in front of the shadow: keep it, but
  // darken it so the shadow still reads as a hole.
  if (d < rs) disk *= 0.55;

  return [bg, disk];
}

// Draw a hole straight into the buffer.  Steps: qantised to `q` pixels so the
// expensive part runs on a quarter of the pixels; the block is filled with one
// dithered colour, which doubles as the dither cell.
function drawHole(h, t, clip) {
  const q = h.quality;
  const x0 = clip ? Math.max(0, clip.x) : 0;
  const y0 = clip ? Math.max(0, clip.y) : 0;
  const x1 = clip ? Math.min(SCRW, clip.x + clip.w) : SCRW;
  const y1 = clip ? Math.min(SCRH, clip.y + clip.h) : SCRH;
  // only the hole's neighbourhood is worth touching
  const R = h.rs * h.diskOut + 6;
  const bx0 = Math.max(x0, Math.floor(h.cx - R)), bx1 = Math.min(x1, Math.ceil(h.cx + R));
  const by0 = Math.max(y0, Math.floor(h.cy - R)), by1 = Math.min(y1, Math.ceil(h.cy + R));
  for (let y = by0; y < by1; y += q) {
    const dy = y + q * 0.5 - h.cy;
    for (let x = bx0; x < bx1; x += q) {
      const dx = x + q * 0.5 - h.cx;
      const r = bsAt(h, dx, dy, t, q <= 2);
      const bgv = r[0], dkv = r[1];
      // background first, disk over it
      let col;
      if (dkv > 0.03) {
        col = shadePick(x, y, dkv, RAMP_DISK);
      } else if (bgv > 0.03) {
        col = shadePick(x, y, bgv, RAMP_HOLE);
      } else {
        col = BLACK;
      }
      if (q === 1) { pset(x, y, col); }
      else { fillRect(x, y, q, q, col); }
    }
  }
}

// Darken toward the screen edge.  The wallpaper disk is big enough to run off
// the sides, and a bright band chopped by the bezel reads as a rendering bug
// rather than as a big object seen close up.  Only the outer band is touched,
// and only every other pixel row/col, because it is a falloff, not detail.
function edgeVignette() {
  const D = 56;
  for (let y = 0; y < SCRH; y++) {
    const dy = Math.min(y, SCRH - 1 - y);
    for (let x = 0; x < SCRW; x++) {
      if ((x + y) & 1) continue;
      const dx = Math.min(x, SCRW - 1 - x);
      const d = Math.min(dx, dy);
      if (d >= D) continue;
      const f = 1 - d / D;                    // 1 at the edge, 0 at D
      const cur = buf[y * SCRW + x];
      if (cur === BLACK) continue;
      const idx = nearestIdx(LUM[cur] * (1 - f * 0.85));
      buf[y * SCRW + x] = idx;
      buf32[y * SCRW + x] = PACK[idx];
    }
  }
}

// --------------------------------------------------------------- stars -----
// A handful of drifting points over the whole screen, so the frame is not
// static even where the hole is not.
function drawSky(t, clip) {
  const x0 = clip ? clip.x : 0, y0 = clip ? clip.y : 0;
  const x1 = clip ? clip.x + clip.w : SCRW, y1 = clip ? clip.y + clip.h : SCRH;
  for (let i = 0; i < 46; i++) {
    const n = starAt({ seed: 7 }, i, 3 + (i % 5));
    const x = ((n * SCRW * 3.7 + t * (6 + n * 10)) % (SCRW + 20)) - 10;
    const y = (n * 1337.7) % SCRH;
    if (x >= x0 && x < x1 && y >= y0 && y < y1) {
      pset(x | 0, y | 0, i % 7 === 0 ? WHITE : i % 3 === 0 ? LTGRAY : CYAN);
    }
  }
}

// --------------------------------------------------------------- glow ------
// The pointer's light.  Two parts, because they read differently: a tight
// core and a wide falloff, both dithered so they look like light and not like
// a grey disc.
let TRAIL = [];
const TRAIL_MAX = 22;

function pushTrail(x, y) {
  TRAIL.push({ x: x, y: y, t: performance.now() });
  while (TRAIL.length > TRAIL_MAX) TRAIL.shift();
}

function drawGlow(x, y, clip) {
  const R = 26;
  const x0 = clip ? Math.max(clip.x, x - R) : Math.max(0, x - R);
  const x1 = clip ? Math.min(clip.x + clip.w, x + R) : Math.min(SCRW, x + R);
  const y0 = clip ? Math.max(clip.y, y - R) : Math.max(0, y - R);
  const y1 = clip ? Math.min(clip.y + clip.h, y + R) : Math.min(SCRH, y + R);
  for (let py = y0; py < y1; py++) {
    for (let px = x0; px < x1; px++) {
      const dx = px - x, dy = py - y;
      const d = Math.sqrt(dx * dx + dy * dy);
      if (d > R) continue;
      const f = (1 - d / R) * (1 - d / R);      // squared falloff
      const here = pget(px, py);
      if (f > 0.55) pset(px, py, WHITE);
      else if (f > 0.28) pset(px, py, blendIdx(here, LTGRAY, 0.7));
      else if (f > 0.10) pset(px, py, blendIdx(here, CYAN, 0.55));
    }
  }
}

// The trail: a comet, not a smear of dots.  Brightness falls off along the
// tail (oldest first) and with age, and each sample is a soft disc, so the
// path reads as a streak of light rather than as a scratch.
function drawTrail(now, clip) {
  const pts = TRAIL;
  if (pts.length < 2) return;
  const LIFE = 620;
  const n = pts.length;
  for (let i = 1; i < n; i++) {
    const a = pts[i - 1], b = pts[i];
    const age = (now - b.t) / LIFE;
    if (age >= 1) continue;
    const along = i / (n - 1);                 // 0 = head, 1 = oldest
    const life = (1 - age) * (1 - along * 0.85);
    if (life <= 0.03) continue;
    const rad = 1.4 + 2.6 * life;
    const r2 = rad * rad;
    const steps = Math.max(1, Math.ceil(Math.hypot(b.x - a.x, b.y - a.y) / 1.5));
    for (let s2 = 0; s2 <= steps; s2++) {
      const px = a.x + (b.x - a.x) * (s2 / steps);
      const py = a.y + (b.y - a.y) * (s2 / steps);
      for (let oy = -4; oy <= 4; oy++) {
        for (let ox = -4; ox <= 4; ox++) {
          const dd = ox * ox + oy * oy;
          if (dd > r2) continue;
          const x = (px + ox) | 0, y = (py + oy) | 0;
          if (clip && (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h)) continue;
          const f = life * (1 - dd / (r2 + 0.5));
          const here = pget(x, y);
          if (f > 0.7) pset(x, y, WHITE);
          else if (f > 0.42) pset(x, y, blendIdx(here, LTCYAN, 0.9));
          else if (f > 0.2) pset(x, y, blendIdx(here, CYAN, 0.8));
          else if (f > 0.07) pset(x, y, blendIdx(here, BLUE, 0.7));
        }
      }
    }
  }
}
