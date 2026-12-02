// ============================================================================
//  main.js -- boot, the frame loop, input, and the panes that are not a shell.
//
//  Everything the hardware can do and everything the on-screen pad can do
//  arrives at sendKey().  That is deliberate: the phone controls and the
//  keyboard cannot drift apart if there is only one path.
// ============================================================================

const BOOT_AT = performance.now();
let ANIM = true;
let FPS = 60;
let deskMode = "foxxy";
let TEXT_VIOLATIONS = [];
let mouse = { x: SCRW / 2, y: SCRH / 2, in: false };
let boot = { phase: 0, at: BOOT_AT, lines: [] };
let running = false;      // the desktop has started
let stopped = false;      // the loop has been asked to stop
let lastFrame = 0, acc = 0;

// ---------------------------------------------------------------- spawn -----
// A pane object is anything with kind/title()/draw(); the WM gives it a task.
function spawnPane(win, name) {
  const task = { x: 0, y: 0, w: 0, h: 0, name: name || win.title() };
  win.task = task;
  task.win = win;
  task.onTitle = () => { task.name = win.title(); };
  splitWith(win);
  return task;
}

function spawnTerm() {
  const t = new Term();
  spawnPane(t, "cmd");
  t.out("foxxyOS 3.0 blackhole -- Tab splits this pane and opens another cmd", CYAN);
  t.out("type help; C for a shared tab, c for the demo visualiser", LTGRAY);
  t.promptEcho("");
  return t;
}

function openMusic(fromTerm) {
  const m = new Music();
  spawnPane(m, "spotify");
  return m;
}

// ---------------------------------------------------------------- music ----
// A small pane, not a Spotify client: it plays tones this page synthesises and
// says so on its face.  It is here so a CMD window can hand you something to
// look at next to cava.
class Music {
  constructor() {
    this.kind = "music";
    this.task = null;
    this.playing = false;
    this.track = 0;
    this.tracks = [
      { name: "Event Horizon", hz: 55, scale: [0, 3, 5, 7, 10] },
      { name: "Accretion", hz: 73, scale: [0, 2, 3, 7, 9] },
      { name: "Photon Ring", hz: 98, scale: [0, 4, 7, 11, 14] },
    ];
    this.ctx = null;
    this.osc = null;
    this.t0 = 0;
    this.noteAt = 0;
    this.noteIdx = 0;
  }
  title() { return "spotify " + (this.playing ? "\u25b6" : "\u23f8"); }
  hint() { return "demo"; }

  play() {
    if (this.playing) return;
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    if (!this.ctx) this.ctx = new AC();
    if (this.ctx.state === "suspended") this.ctx.resume();
    const ac = this.ctx;
    const o = ac.createOscillator();
    const g = ac.createGain();
    o.type = "triangle";
    o.frequency.value = this.tracks[this.track].hz;
    g.gain.value = 0.05;
    o.connect(g); g.connect(ac.destination);
    o.start();
    this.osc = o; this.gain = g;
    this.playing = true;
    this.t0 = performance.now();
    this.noteAt = 0;
  }
  stop() {
    if (this.osc) { try { this.osc.stop(); } catch (e) {} this.osc = null; }
    this.playing = false;
  }
  tick(now) {
    if (!this.playing || !this.osc) return;
    if (now - this.noteAt < 420) return;
    this.noteAt = now;
    const tr = this.tracks[this.track];
    // step through the scale, two octaves, a fifth up now and then
    const i = (this.noteIdx++) % (tr.scale.length * 2 + 3);
    const semi = tr.scale[i % tr.scale.length] + 12 * Math.floor(i / tr.scale.length);
    this.osc.frequency.value = tr.hz * Math.pow(2, semi / 12);
    if (this.gain) this.gain.gain.value = 0.045 + Math.random() * 0.02;
  }
  draw(now) {
    const r = this.task;
    if (!r) return;
    fillRect(r.x, r.y, r.w, r.h, BLACK);
    drawHole(makeHole({ cx: r.x + r.w * 0.5, cy: r.y + r.h * 0.62, rs: 18, diskIn: 1.5, diskOut: 3.6, heat: 0.8, quality: 2, spin: 2.1, seed: 21 }), now, r);
    drawSky(now, r);
    const tr = this.tracks[this.track];
    drawText(r.x + CW, r.y + CH, "spotify  (demo source -- these are tones this page makes,", WHITE, -1);
    drawText(r.x + CW, r.y + CH * 2, "not a stream from any service)", LTGRAY, -1);
    drawText(r.x + CW, r.y + CH * 4, (this.playing ? "\u25b6 " : "\u23f8 ") + tr.name, CYAN, -1);
    drawText(r.x + CW, r.y + CH * 5, "space play/pause  n next  c cava", LTGRAY, -1);
    if (this.playing) {
      const el = (now - this.t0) / 1000;
      const bars = Math.min(((r.w - 4 * CW) / CW) | 0, 20);
      for (let i = 0; i < bars; i++) {
        const v = Math.abs(Math.sin(el * 2.2 + i * 0.7)) * Math.abs(Math.sin(el * 0.7 + i));
        drawText(r.x + 2 * CW + i * CW * 2, r.y + CH * 7, v > 0.66 ? "\u2588" : v > 0.33 ? "\u2593" : "\u2591", v > 0.5 ? GREEN : LTCYAN, -1);
      }
    }
  }
  key(e) {
    if (e.key === " ") { this.playing ? this.stop() : this.play(); return true; }
    if (e.key === "n" || e.key === "N") { this.track = (this.track + 1) % this.tracks.length; if (this.playing) { this.stop(); this.play(); } return true; }
    return false;
  }
}

// ---------------------------------------------------------------- keys ------
// The single router.  `key` is a KeyboardEvent-like key name; `t` is the
// focused window (or null).  opts.mod = "alt"|"ctrl"|"".
function sendKey(key, opts) {
  opts = opts || {};
  const mod = opts.mod || "";
  const fw = focusPane && focusPane.win;

  // --- global, always ------------------------------------------------
  if (mod === "alt") {
    if (key === "1" || key === "2" || key === "3") { switchDesk(+key); return true; }
    if (key === "h" || key === "j" || key === "k" || key === "l") {
      const dir = (key === "j" || key === "l") ? 1 : -1;
      // alt+h/l move focus sideways; alt+j/k move it down/up the tiling
      nextPane(dir); return true;
    }
    if (key === "Left" || key === "ArrowLeft") { resizePane(fw, -24, "h"); return true; }
    if (key === "Right" || key === "ArrowRight") { resizePane(fw, 24, "h"); return true; }
    if (key === "Up" || key === "ArrowUp") { resizePane(fw, -24, "v"); return true; }
    if (key === "Down" || key === "ArrowDown") { resizePane(fw, 24, "v"); return true; }
    if (key === "q") { if (fw) killPane(fw); return true; }
  }
  if (mod === "ctrl") {
    if (key === "t") { tabSpawn(); return true; }
    if (key === "w") { if (fw) killPane(fw); return true; }
    if (key === "l") { if (fw && fw.kind === "term") { fw.lines = []; } return true; }
  }
  if (key === "F12") { FoxxyToggle(); return true; }
  if (key === "F1") { openHelpPane(); return true; }
  if (key === "F10" || key === "F5") { ANIM = !ANIM; return true; }

  // --- the one you asked for: Tab opens another cmd, correctly halved ---
  if (key === "Tab" && !mod) {
    if (fw && fw.kind === "editor") return fw.key({ key: "Tab" });   // editor owns Tab
    tabSpawn();
    return true;
  }

  // --- keys the focused pane claims first -----------------------------
  if (fw && fw.kind === "term") {
    if (key === "c" && opts.plainCava) { cavaStart("demo"); return true; }
    if (fw.key({ key: key, ctrlKey: false, metaKey: false, shiftKey: !!opts.shift })) return true;
    return false;
  }
  if (fw && fw.kind === "editor") {
    if (fw.key({ key: key, ctrlKey: false, metaKey: false, shiftKey: !!opts.shift })) return true;
    return false;
  }
  if (fw && fw.key) return fw.key({ key: key });
  return false;
}

// Tab -> a new cmd, in a new half.  Kept separate so the test can call it.
function tabSpawn() {
  const t = spawnTerm();
  if (CAVA.on) t.hint = () => "cava";
  return t;
}

function killPane(win) {
  const found = findLeaf(trees[desk], win);
  if (found) removePane(win);
  if (win && win.kind === "editor" && win.term) win.term = null;
}

function openHelpPane() {
  const t = spawnTerm();
  t.run("help");
  return t;
}

// ---------------------------------------------------------------- input -----
function canvasPos(e) {
  const r = canvas.getBoundingClientRect();
  const sx = SCRW / r.width, sy = SCRH / r.height;
  const pt = (e.touches && e.touches[0]) || (e.changedTouches && e.changedTouches[0]) || e;
  return { x: (pt.clientX - r.left) * sx, y: (pt.clientY - r.top) * sy };
}

function onDown(e) {
  const p = canvasPos(e);
  mouse.x = p.x; mouse.y = p.y; mouse.in = true;
  pushTrail(p.x, p.y);
  // a click on the bar's desk strip switches desk
  if (p.y < BARH) {
    let x = 2;
    for (let i = 0; i < desks.length; i++) {
      const w = 3 * CW + 4;
      if (p.x >= x && p.x < x + w) { switchDesk(desks[i]); return; }
      x += w;
    }
    return;
  }
  const leaf = paneAt(p.x, p.y);
  if (!leaf) return;
  focusWin(leaf.win);
  // dragging a pane's title strip resizes its split
  const r = leaf.rect;
  if (p.y < r.y + PANE_BAR) {
    draggingPane = leaf;
    dragStart = { x: p.x, y: p.y, w: r.w, h: r.h };
  }
}

function onMove(e) {
  const p = canvasPos(e);
  mouse.x = p.x; mouse.y = p.y; mouse.in = true;
  pushTrail(p.x, p.y);
  if (draggingPane) {
    const found = findLeaf(trees[desk], draggingPane.win);
    if (found && found.parent) {
      const axis = found.parent.axis === "h" ? "h" : "v";
      const cur = axis === "h" ? found.node.rect.w : found.node.rect.h;
      const want = axis === "h" ? p.x - found.node.rect.x : p.y - found.node.rect.y;
      const start = axis === "h" ? dragStart.w : dragStart.h;
      const d = (axis === "h" ? start : start) - cur;
      resizePaneTo(found, want);
    }
  }
  if (e.preventDefault) e.preventDefault();
}

// Absolute resize for dragging: set the ratio from where the pointer is.
function resizePaneTo(found, want) {
  const p = found.parent;
  if (!p) return;
  const total = (p.axis === "h" ? p.rect.w : p.rect.h) - GAP;
  let a = found.node === p.a ? want - (p.axis === "h" ? p.rect.x : p.rect.y) : total - (want - (p.axis === "h" ? p.rect.x : p.rect.y));
  a = Math.max(40, Math.min(total - 40, a));
  p.ratio = a / total;
  relayout();
}

function onUp() { draggingPane = null; }

function onKey(e) {
  const mod = e.altKey ? "alt" : (e.ctrlKey || e.metaKey) ? "ctrl" : "";
  if (["Tab", "F1", "F5", "F10", "F12"].indexOf(e.key) >= 0 ||
      (mod && !e.metaKey) || e.key === " " ||
      (focusPane && focusPane.win)) {
    // keys the page must not act on itself
    if (e.key === "Tab" || e.key === " " || e.key.startsWith("Arrow") || e.key === "Backspace") e.preventDefault();
  }
  sendKey(e.key, { mod: mod, shift: e.shiftKey });
}

// ---------------------------------------------------------------- frame -----
function drawWallpaper(now) {
  // the desk hole, big and slow, behind everything
  fillRect(0, 0, SCRW, SCRH, BLACK);
  const hole = makeHole({
    cx: SCRW * (0.5 + 0.20 * Math.sin(now * 0.00006)),
    cy: SCRH * (0.52 + 0.06 * Math.cos(now * 0.00004)),
    rs: 104, tilt: 0.26, diskIn: 1.5, diskOut: 2.75, heat: 0.52,
    quality: 2, spin: 0.7, seed: 3, stars: 80,
  });
  drawHole(hole, now * 0.001, null);
  drawSky(now * 0.001, null);
  edgeVignette();          // only the wallpaper: panes are drawn after this
}

function frame(now) {
  // The loop must keep running before the desktop exists, or the splash never
  // draws and startDesktop() -- which is called from inside the splash branch
  // -- is never reached.  `running` gates the *desktop*, not the loop.
  if (stopped) return;
  requestAnimationFrame(frame);
  // boot splash, ~1.1s, so the machine looks like it starts
  if (boot.phase < 3) {
    drawBoot(now);
    blit();
    if (now - boot.at > 700) { boot.phase++; boot.at = now; boot.at = now; }
    if (boot.phase >= 3 && now - BOOT_AT > 1500) startDesktop();
    return;
  }
  // 30fps cap: the hole is the expensive thing and the eye does not need 60
  if (now - lastFrame < 33) return;
  const dt = now - lastFrame;
  lastFrame = now;
  FPS = FPS * 0.9 + (1000 / Math.max(1, dt)) * 0.1;
  if (ANIM) { cavaTick(now); if (focusPane && focusPane.win.kind === "music") focusPane.win.tick(now); }
  drawWallpaper(now);
  for (const leaf of leaves(trees[desk])) {
    const w = leaf.win;
    if (w && w.draw) w.draw(now);
  }
  drawPaneChrome(trees[desk], now);
  drawBar(now);
  if (mouse.in) { drawTrail(now, null); drawGlow(mouse.x, mouse.y, null); }
  if (CAVA.on) drawCavaOverlay(now);
  blit();
}

// cava lives on the desktop, bottom-right, when it is running -- the pane
// version is for when you want it inside a window.
function drawCavaOverlay(now) {
  const w = 180, h = 46;
  const r = { x: SCRW - w - 4, y: SCRH - h - 4, w: w, h: h };
  fillRect(r.x, r.y, r.w, r.h, BLACK);
  rect(r.x, r.y, r.w, r.h, BLUE);
  cavaDraw(r, now);
}

function blit() {
  ctx.putImageData(img, 0, 0);
}

function drawBoot(now) {
  fillRect(0, 0, SCRW, SCRH, BLACK);
  const lines = [
    "foxxyOS 3.0 (blackhole)  boot",
    "",
    "[ ok ] mount /       in-memory",
    "[ ok ] font          FontStd.HC 8x8",
    "[ ok ] palette       16 colours",
    "[ ok ] wm            bsp tiling, 3 desks",
    "[ ok ] hole          lensing online",
    boot.phase >= 2 ? "[ ok ] shell         cmd" : "[ .. ] shell         cmd",
  ];
  let y = 60;
  for (const l of lines) { drawText(40, y, l, l.startsWith("[ ok ]") ? GREEN : l.startsWith("[ ..") ? YELLOW : CYAN, -1); y += CH * 2; }
  // a small hole in the corner, so the wallpaper is visibly alive even here
  drawHole(makeHole({ cx: 500, cy: 340, rs: 44, diskIn: 1.6, diskOut: 3.4, heat: 0.8, quality: 2, spin: 1.1, seed: 5 }), now * 0.001, null);
}

function startDesktop() {
  boot.phase = 3;
  const t = spawnTerm();
  t.run("fastfetch");
  lastFrame = performance.now();
  running = true;
  requestAnimationFrame(frame);
}

// ---------------------------------------------------------------- palette --
// F12 and `theme` swap between foxxyOS's sixteen colours and the stock
// TempleOS set.  These were called from three places before they existed, so
// F12 and `theme toggle` threw a ReferenceError on the real desk; the palette
// plumbing (setPalette, deskMode) was always there, only the switch was not.

function FoxxyDesk() {
  deskMode = "foxxy";
  setPalette(DARK);
}

function TempleDesk() {
  deskMode = "stock";
  setPalette(STOCK);
}

function FoxxyToggle() {
  if (deskMode === "stock") FoxxyDesk(); else TempleDesk();
  // The next frame repaints every pixel from PACK, including when animation
  // effects are disabled with F10.
}

// ---------------------------------------------------------------- public --
function bootAll(c) {
  initCanvas(c);
  fillRect(0, 0, SCRW, SCRH, BLACK);
  blit();
  boot.at = performance.now();
  requestAnimationFrame(frame);
}

// The test/automation surface.  Everything here is a real entry point the UI
// itself uses; nothing is a test-only shortcut.
window.FOXY = {
  boot: bootAll,
  start: function (c) { if (c) initCanvas(c); startDesktop(); },  // tests skip the splash
  get tasks() { return leaves(trees[desk]).map(l => l.win.task); },
  get focus() { return focusPane && focusPane.win; },
  get panes() { return leaves(trees[desk]).map(l => l.rect); },
  get desk() { return desk; },
  get fps() { return FPS; },
  get anim() { return ANIM; },
  get violations() { return TEXT_VIOLATIONS.slice(); },
  get cava() { return { on: CAVA.on, demo: CAVA.demo, note: CAVA.note, source: CAVA.source, bars: CAVA.bars.slice() }; },
  sendKey: sendKey,
  pressKey: function (k) { return sendKey(k, {}); },
  tab: function () { return tabSpawn(); },
  typeText: function (s) {
    const fw = focusPane && focusPane.win;
    if (!fw || !fw.key) return false;
    for (const ch of s) fw.key({ key: ch });
    return true;
  },
  submit: function (line) {
    // a shell command always goes to a shell, not to whatever has focus
    let fw = focusPane && focusPane.win;
    if (!fw || fw.kind !== "term") {
      const leaf = leaves(trees[desk]).find(l => l.win && l.win.kind === "term");
      if (!leaf) fw = spawnTerm();
      else { fw = leaf.win; focusWin(fw); }
    }
    fw.run(line);
    return fw;
  },
  run: function (line) { return this.submit(line); },
  spawnTerm: spawnTerm,
  openEditor: function (p) { return openEditor(p, null); },
  music: function () { return openMusic(null); },
  cavaStart: cavaStart,
  cavaStop: cavaStop,
  switchDesk: switchDesk,
  get layout() { return leaves(trees[desk]).map(l => ({ x: l.rect.x, y: l.rect.y, w: l.rect.w, h: l.rect.h, title: l.win.title() })); },
  setDeskMode: function (m) { m === "stock" ? TempleDesk() : FoxxyDesk(); },
  redraw: function () { if (running) drawWallpaper(performance.now()); },
  // one frame on demand: the screenshot tool and the tests both need to
  // advance the machine without a browser's animation callback
  step: function (now) { frame(now === undefined ? performance.now() : now); },
  stop: function () { stopped = true; running = false; },
  get booted() { return boot.phase >= 3; },
};


// ---------------------------------------------------------------- boot -----
(function () {
  const c = document.getElementById("screen");
  if (!c) return;
  canvas = c;
  c.addEventListener("mousedown", onDown);
  c.addEventListener("mousemove", onMove);
  c.addEventListener("mouseup", onUp);
  c.addEventListener("mouseleave", onUp);
  c.addEventListener("touchstart", onDown, { passive: false });
  c.addEventListener("touchmove", onMove, { passive: false });
  c.addEventListener("touchend", onUp, { passive: false });
  window.addEventListener("keydown", onKey);
  bootAll(c);
})();
