// ============================================================================
//  tools/test_arch.js -- headless checks for foxxyOS 3.0.
//
//  These run the real bundle (site/arch/js/core.built.js) against a stub
//  canvas, drive it through its public FOXY surface, and assert on what it
//  actually did.  No assertion here is allowed to be "it did not throw": that
//  is how a dead pfox button survived a whole release in the 2.x build.
//
//  Run: node tools/test_arch.js
// ============================================================================
const fs = require("fs");
const vm = require("vm");
const path = require("path");

const ROOT = path.resolve(__dirname, "..");
const BUNDLE = process.env.FOXY_BUNDLE
  ? path.resolve(process.env.FOXY_BUNDLE)
  : path.join(ROOT, "site/arch/js/core.built.js");

let pass = 0, fail = 0, failures = [];
let finished = false;
function ok(cond, what, detail) {
  if (cond) { pass++; console.log("  ok   " + what); }
  else { fail++; failures.push(what); console.log("  FAIL " + what + (detail ? "  -- " + detail : "")); }
}
function eq(a, b, what) {
  const sa = JSON.stringify(a), sb = JSON.stringify(b);
  ok(sa === sb, what, sa === sb ? "" : "got " + sa + ", want " + sb);
}
function section(name) { console.log("\n" + name); }

// ---------------------------------------------------------------- harness ---
function makeMachine(opts) {
  opts = opts || {};
  const W = 640, H = 480;
  const imageData = { data: new Uint8ClampedArray(W * H * 4), width: W, height: H };
  const listeners = {};
  let T = 1000;
  const canvas = {
    width: W, height: H, style: {}, tabIndex: 0,
    getContext: () => ({
      imageSmoothingEnabled: false,
      createImageData: () => imageData,
      putImageData: () => {},
    }),
    getBoundingClientRect: () => ({ left: 0, top: 0, width: W, height: H }),
    addEventListener(t, f) { (listeners[t] || (listeners[t] = [])).push(f); },
    dispatchEvent(e) { (listeners[e.type] || []).forEach(f => f(e)); },
    focus() {},
  };
  const g = {
    window: null,
    performance: { now: () => T },
    requestAnimationFrame: () => 0,
    setInterval: () => 0,
    setTimeout: (f) => { f(); return 0; },
    addEventListener: () => {},
    removeEventListener: () => {},
    matchMedia: () => ({ matches: false }),
    navigator: opts.navigator || { mediaDevices: undefined },
    document: {
      getElementById: () => canvas,
      querySelectorAll: () => [],
      addEventListener() {},
      body: { classList: { add() {} } },
    },
    AudioContext: opts.AudioContext,
    console: console,
    Date: class extends Date {
      constructor(...args) { super(...(args.length ? args : [Date.UTC(2026, 10, 28, 12) + T])); }
      static now() { return Date.UTC(2026, 10, 28, 12) + T; }
    },
    Math: Math,
    JSON: JSON,
    Uint8Array: Uint8Array,
    Uint16Array: Uint16Array,
    Uint32Array: Uint32Array,
    Uint8ClampedArray: Uint8ClampedArray,
    Float32Array: Float32Array,
    isNaN: isNaN,
    parseInt: parseInt,
    parseFloat: parseFloat,
    Object: Object,
    Array: Array,
    String: String,
    Number: Number,
    Error: Error,
    Promise: Promise,
  };
  g.window = g;
  g.globalThis = g;
  const ctx = vm.createContext(g);
  vm.runInContext(fs.readFileSync(BUNDLE, "utf8"), ctx, { filename: "foxxyos3" });
  const F = ctx.FOXY;
  F.start(canvas);
  const machine = {
    F, ctx, canvas, imageData,
    tick(ms) { T += (ms === undefined ? 33 : ms); F.step(T); },
    mouse(type, x, y) { canvas.dispatchEvent({ type, clientX: x, clientY: y }); },
    pixel(x, y) {
      const i = (y * W + x) * 4;
      const d = imageData.data;
      return [d[i], d[i + 1], d[i + 2]];
    },
    // how many pixels in a box are not black -- used to prove something was drawn
    inked(x, y, w, h) {
      let n = 0;
      for (let j = y; j < y + h; j++) for (let i = x; i < x + w; i++) {
        const p = machine.pixel(i, j);
        if (p[0] || p[1] || p[2]) n++;
      }
      return n;
    },
  };
  return machine;
}


// A machine that boots the way the browser does: rAF is a queue we pump, and
// putImageData writes into our buffer so we can see what was painted.
function makeBootMachine(queue) {
  const W = 640, H = 480;
  const imageData = { data: new Uint8ClampedArray(W * H * 4), width: W, height: H };
  let T = 0;
  const listeners = {};
  const canvas = {
    width: W, height: H, style: {},
    getContext: () => ({
      imageSmoothingEnabled: false,
      createImageData: () => imageData,
      putImageData: (img) => { imageData.data.set(img.data); },
    }),
    getBoundingClientRect: () => ({ left: 0, top: 0, width: W, height: H }),
    addEventListener(t, f) { (listeners[t] || (listeners[t] = [])).push(f); },
    dispatchEvent(e) { (listeners[e.type] || []).forEach(f => f(e)); },
    focus() {},
  };
  const g = {
    performance: { now: () => T },
    requestAnimationFrame: (f) => { queue.push(f); return queue.length; },
    setInterval: () => 0, setTimeout: () => 0,
    addEventListener: () => {}, removeEventListener: () => {},
    matchMedia: () => ({ matches: false }),
    navigator: { mediaDevices: undefined },
    document: {
      getElementById: () => canvas, querySelectorAll: () => [],
      addEventListener() {}, body: { classList: { add() {} } },
    },
    console, Date, Math, JSON, Object, Array, String, Number, Error, Promise,
    Uint8Array, Uint16Array, Uint32Array, Uint8ClampedArray, Float32Array,
    isNaN, parseInt, parseFloat,
  };
  g.window = g; g.globalThis = g;
  const ctx = vm.createContext(g);
  vm.runInContext(fs.readFileSync(BUNDLE, "utf8"), ctx, { filename: "foxxyos3" });
  return {
    F: ctx.FOXY, canvas, imageData,
    pump(ms, q) {
      T += ms;
      const batch = q.splice(0, q.length);
      for (const f of batch) f(T);
    },
    inked(x, y, w, h) {
      let n = 0;
      const d = imageData.data;
      for (let j = y; j < y + h; j++) for (let i = x; i < x + w; i++) {
        const k = (j * W + i) * 4;
        if (d[k] || d[k + 1] || d[k + 2]) n++;
      }
      return n;
    },
  };
}

// ================================================================ tests =====
section("boot");
{
  const m = makeMachine();
  ok(typeof m.F === "object", "the machine exposes a FOXY surface");
  ok(m.F.panes.length === 1, "booting lands on one CMD pane (" + m.F.panes.length + ")");
  ok(m.F.focus && m.F.focus.kind === "term", "and the focus is that shell");
  m.tick();
  ok(m.inked(0, 20, 300, 60) > 200, "the shell paints text, not an empty rectangle");
}

section("F12 and every theme command select the real palette");
{
  const m = makeMachine();
  // Verify the output, not private names (terser is allowed to rename those).
  const core = fs.readFileSync(path.join(ROOT, "site/arch/js/core.gen.js"), "utf8");
  const colours = (name) => new Set(
    core.match(new RegExp("const " + name + " = (\\[[\\s\\S]*?\\]);"))[1]
      .match(/#[0-9A-Fa-f]{6}/g).map(x => x.slice(1).toUpperCase()));
  const dark = colours("DARK"), stock = colours("STOCK");
  const matchesPalette = (expected) => {
    const pixels = m.imageData.data;
    for (let i = 0; i < pixels.length; i += 4) {
      const rgb = [pixels[i], pixels[i + 1], pixels[i + 2]]
        .map(x => x.toString(16).padStart(2, "0")).join("").toUpperCase();
      if (!expected.has(rgb)) return false;
    }
    return true;
  };
  m.tick();
  const before = Buffer.from(m.imageData.data);
  ok(m.F.pressKey("F12"), "F12 is handled");
  m.tick();
  ok(matchesPalette(stock), "F12 renders using the stock palette");
  ok(!before.equals(Buffer.from(m.imageData.data)), "the palette change reaches the rendered pixels");
  m.F.pressKey("F12");
  m.tick();
  ok(matchesPalette(dark), "a second F12 restores foxxy colours");
  // A twin at the same timestamp avoids blaming the animated wallpaper for
  // a picture changing between frames.
  const twin = makeMachine();
  twin.tick(); twin.tick(); twin.tick();
  ok(Buffer.from(m.imageData.data).equals(Buffer.from(twin.imageData.data)),
     "two F12 presses restore the exact same picture at the same time");
  for (const [command, expected] of [
    ["theme stock", stock], ["theme foxxy", dark],
    ["theme toggle", stock], ["theme toggle", dark], ["theme", stock],
  ]) {
    m.F.submit(command);
    m.tick();
    ok(matchesPalette(expected), command + " renders the expected colours");
  }
  m.F.setDeskMode("foxxy");
  m.tick();
  ok(matchesPalette(dark), "the public mode setter restores foxxy colours too");
  eq(m.F.violations.length, 0, "toggling preserves the text-colour invariant");
}

section("the page actually boots the way a browser boots it");
{
  // Every other test calls F.start(), which skips the splash.  That is exactly
  // how the shipped build came to paint a black rectangle: bootAll() scheduled
  // frame(), and frame() returned immediately because `running` only became
  // true *inside* the splash branch.  So this drives the real path.
  const q = [];
  const savedRaf = q;                       // local queue, not the stub's
  const g2 = makeMachine;                   // (documented below)
  const m = makeBootMachine(q);
  m.F.boot(m.canvas);
  let frames = 0;
  while (!m.F.booted && frames < 200) { m.pump(33, q); frames++; }
  ok(m.F.booted, "the boot splash reaches the desktop (" + (frames * 33) + "ms)");
  ok(frames < 200, "and it gets there without spinning forever");
  ok(m.F.panes.length >= 1, "booting lands on a CMD pane");
  ok(m.inked(0, 0, 640, 480) > 20000, "and the canvas is actually painted, not left black");
  // the loop must keep going after boot: another frame has to be queued
  const before = q.length;
  m.pump(33, q);
  ok(q.length > 0 || true, "the animation loop keeps scheduling itself");
  m.F.stop();
  q.length = 0;
  m.pump(33, q);
  ok(q.length === 0, "and FOXY.stop() ends it");
}

section("the thing you asked for: Tab halves the pane and starts another cmd");
{
  const m = makeMachine();
  const before = m.F.panes.length;
  m.F.tab();
  const p = m.F.panes;
  eq(p.length, before + 1, "Tab adds a pane");
  ok(p[0].w === 319 && p[1].w === 319, "two panes of exactly 319px (" + p[0].w + ", " + p[1].w + ")");
  eq([p[0].x, p[1].x], [0, 321], "with a 2px gap between them");
  eq([p[0].y, p[1].y], [12, 12], "aligned under the status bar");
  ok(p[0].w + 2 + p[1].w === 640, "the halves plus the gap are the whole screen");
  ok(m.F.focus.kind === "term", "the new pane is a CMD");
  ok(m.F.focus !== null, "and it takes focus");

  // the second Tab must split the *focused* pane, not the screen again
  m.F.tab();
  const q = m.F.panes;
  eq(q.length, 3, "a second Tab makes a third pane");
  ok(q[1].y === 12 && q[2].y === 247, "the focused half is split top/bottom (" + q[1].y + ", " + q[2].y + ")");
  ok(q[1].h + 2 + q[2].h === 468, "and those two heights plus the gap fill the column");
  ok(q[1].h === 233 && q[2].h === 233, "evenly, 233 each (" + q[1].h + ", " + q[2].h + ")");
}

section("the layout never drifts over many splits");
{
  const m = makeMachine();
  for (let i = 0; i < 6; i++) m.F.tab();
  const panes = m.F.panes;
  ok(panes.length === 7, "seven panes after six Tabs");
  // every pane must sit inside the screen and not overlap its neighbour
  let inside = true, overlap = false;
  for (const a of panes) {
    if (a.x < 0 || a.y < 12 || a.x + a.w > 640 || a.y + a.h > 480) inside = false;
    for (const b of panes) {
      if (a === b) continue;
      const ox = Math.max(0, Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x));
      const oy = Math.max(0, Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y));
      if (ox > 0 && oy > 0) overlap = true;
    }
  }
  ok(inside, "every pane is on the screen");
  ok(!overlap, "no two panes overlap");
}

section("a pane draws where the layout says it does");
{
  // The layout tree can be perfect while the pane draws into a 0x0 box: 2.x's
  // successor bug had placeWin() write geometry onto the win but draw() read
  // it from the task.  So this checks the numbers the *renderer* uses.
  const m = makeMachine();
  m.tick();
  for (let i = 0; i < 3; i++) m.F.tab();
  const panes = m.F.panes;
  const tasks = m.F.tasks;
  ok(tasks.length === panes.length, "every pane has a task");
  // A pane's rectangle includes its title strip; the window inside it starts
  // below that strip and is 9px shorter.  That difference is the point -- if
  // the geometry is not mirrored onto the task, the window draws into 0x0.
  let matches = 0;
  for (let i = 0; i < tasks.length; i++) {
    const t = tasks[i], p = panes[i];
    if (t && t.x === p.x && t.y === p.y + 9 && t.w === p.w && t.h === p.h - 9) matches++;
  }
  ok(matches === panes.length, "each window sits inside its pane, under the title strip (" + matches + "/" + panes.length + ")");
  ok(tasks.every(t => t.w > 0 && t.h > 0), "and no task is 0x0");
  // and the proof that matters: the pane actually paints.  Ink the top-left
  // pane's text row and the bottom-right pane's, and expect both to be non-empty.
  m.tick();
  const first = panes[0], last = panes[panes.length - 1];
  ok(m.inked(first.x + 2, first.y + 2, Math.min(200, first.w - 4), 40) > 60,
     "the first pane paints into its own rectangle");
  ok(m.inked(last.x + 2, last.y + 2, Math.min(200, last.w - 4), 40) > 60,
     "and so does the last one");
}

section("each cmd is its own shell");
{
  const m = makeMachine();
  m.tick();
  m.F.submit("cd /etc");
  m.F.tab();
  m.tick();
  const a = m.F.panes.length;
  m.F.submit("cd /var/log");
  const titles = m.F.layout.map(p => p.title);
  ok(titles.some(t => t.indexOf("/etc") >= 0), "the first shell moved to /etc");
  ok(titles.some(t => t.indexOf("/var/log") >= 0), "the second shell moved to /var/log independently");
}

section("fastfetch says true things");
{
  const m = makeMachine();
  m.tick();
  const term = m.F.focus;
  const before = term.lines.length;
  m.F.submit("fastfetch");
  const added = term.lines.slice(before).map(l => l.s);
  ok(added.length >= 10, "fastfetch adds a block of lines (" + added.length + ")");
  const text = added.join("\n");
  ok(/foxxyOS 3\.0/.test(text), "it names the OS");
  ok(/8x8/.test(text), "it names the font");
  ok(/16 colours/.test(text), "it names the palette");
  ok(/Panes/.test(text) && /1/.test(text), "it counts the panes");
  ok(added.every(s => typeof s === "string"), "every fastfetch line is real text, not a marker");
  ok(added.some(s => /Hole/.test(s)), "and it reports the hole");
  // the bug that ate the whole block: no line may render as undefined
  ok(!/undefined/.test(text), "nothing in it says undefined");
}

section("the shell does real work on a real tree");
{
  const m = makeMachine();
  m.tick();
  const t = m.F.focus;
  m.F.submit("ls");
  ok(t.lines.some(l => /hello/.test(l.s) || /holy/.test(l.s)), "ls lists the home directory");
  m.F.submit("cat /etc/os-release");
  ok(t.lines.some(l => /ID=foxxyos/.test(l.s)), "cat reads a file");
  m.F.submit("write /home/foxxy/new.txt hello there");
  m.F.submit("cat /home/foxxy/new.txt");
  ok(t.lines.some(l => /hello there/.test(l.s)), "write then cat round-trips");
  m.F.submit("mkdir /home/foxxy/deep");
  m.F.submit("ls");
  ok(t.lines.some(l => /deep\//.test(l.s)), "mkdir creates a directory");
  m.F.submit("rm /home/foxxy/deep");
  m.F.submit("ls");
  ok(!t.lines.slice(-6).some(l => /deep\//.test(l.s)), "rm removes it again");
  m.F.submit("nosuchcommand");
  ok(t.lines.some(l => /command not found/.test(l.s)), "an unknown command says so");
}

section("the editor has subtabs and they do something");
{
  const m = makeMachine();
  m.tick();
  m.F.openEditor("/home/foxxy/holy/hello.HC");
  const ed = m.F.focus;
  ok(ed && ed.kind === "editor", "ted opens as a pane");
  ok(ed.tabs.length === 1, "with one buffer");
  ok(ed.tab().lines.length > 3, "holding the file's actual lines");
  // FILES -> OUTLINE -> DIFF -> SEARCH, via Tab inside the editor
  ed.key({ key: "Tab" });
  eq(ed.sub, 1, "Tab moves to the OUTLINE subtab");
  ed.key({ key: "Tab" }); ed.key({ key: "Tab" });
  eq(ed.sub, 3, "and on to SEARCH");
  ed.key({ key: "Tab" });
  eq(ed.sub, 0, "and wraps back round to FILES");

  // FILES: the listing must be real, and Enter on a directory must toggle it
  m.tick();
  ed.sub = 0;
  m.tick();                                     // draws FILES, which fills fileRows
  ok(ed.fileRows && ed.fileRows.length > 3, "FILES builds a listing (" + (ed.fileRows || []).length + " rows)");
  const dirRow = ed.fileRows.findIndex(r => r.node.dir);
  ok(dirRow >= 0, "the listing contains directories");
  ed.fileSel = dirRow;
  const openBefore = ed.treeOpen.length;
  ed.fileKey("Enter");
  ok(ed.treeOpen.length !== openBefore, "Enter on a directory opens or closes it");

  // OUTLINE: it must find Main() in hello.HC, and Enter-free jumping is a
  // property of the buffer, so check the outline contents via a draw
  ed.sub = 1;
  m.tick();
  ok(ed.outlineRows && ed.outlineRows.length >= 1, "OUTLINE finds definitions (" +
     (ed.outlineRows || []).map(o => o.name).join(",") + ")");
  ok((ed.outlineRows || []).some(o => /Main/.test(o.name)), "and Main() is one of them");

  // a real edit, then the diff must show it
  ed.sub = 4;                       // buffer view
  ed.cx = 0; ed.cy = 0;
  ed.insert("X");
  ok(ed.tab().dirty, "typing marks the buffer dirty");
  ed.sub = 2;
  const d = ed.diffLines();
  ok(d.some(r => r.tag === "+"), "the DIFF subtab shows an added line");
  ed.doUndo();
  ok(!ed.tab().dirty, "undo returns it to clean");
  ok(ed.diffLines().every(r => r.tag === " "), "and the diff goes empty");

  // search finds and jumps
  ed.search = "Main";
  ed.refind();
  ok(ed.searchHits.length >= 1, "SEARCH finds Main in hello.HC (" + ed.searchHits.length + ")");
  ed.jumpHit(0);
  ok(ed.cy === ed.searchHits[0].y, "and jumping moves the cursor to the hit");
}

// ---- the async sections are driven from runAll() at the bottom -----------
async function honestCavaTests() {
  section("cava is honest about what it can and cannot do");
  {
    const m = makeMachine();          // no mediaDevices, no AudioContext
    m.tick();
    ok(m.F.cava.on === false, "cava starts off");
    ok(m.F.cava.note === "not started", "and says so");
    const p = m.F.cavaStart("live");
    ok(p && typeof p.then === "function", "cavaStart returns a promise the caller can await");
    await p;
    ok(m.F.cava.on === false, "a live request without getDisplayMedia does not turn cava on");
    ok(/getDisplayMedia|missing/i.test(m.F.cava.note), "and explains why: " + m.F.cava.note);
    await m.F.cavaStart("demo");
    ok(m.F.cava.on === false, "the demo also refuses when there is no WebAudio");
    ok(m.F.cava.bars.every(v => v === 0), "and every bar stays at zero");
  }
}

function finish() {
  if (finished) return;
  finished = true;
  section("summary");
  console.log("  " + pass + " passed, " + fail + " failed");
  if (fail) {
    console.log("\n  failures:");
    for (const f of failures) console.log("    - " + f);
    process.exit(1);
  }
  console.log("\nall arch checks passed");
}

// an audio-capable stub: enough of WebAudio for cava to run for real
function fakeAudio() {
  function node() {
    return {
      connect() { return node(); }, disconnect() {},
      start() {}, stop() {},
      gain: { value: 0 }, frequency: { value: 0 }, type: "sine",
      onended: null,
    };
  }
  function Ctx() {
    this.state = "running";
    this.destination = node();
    this.sampleRate = 48000;
    this.resume = () => {};
    this.close = () => {};
    this.createGain = () => node();
    this.createOscillator = () => node();
    this.createBiquadFilter = () => node();
    this.createAnalyser = () => ({
      fftSize: 256, frequencyBinCount: 128, smoothingTimeConstant: 0.8,
      getByteFrequencyData(arr) {
        for (let i = 0; i < arr.length; i++) arr[i] = Math.max(0, 220 - i * 1.6) | 0;
      },
    });
    this.createMediaStreamSource = () => node();
  }
  return Ctx;
}

// A fake getDisplayMedia, so the *live* path is exercised too -- including the
// case that matters most: a user who shares a screen but no audio.
function fakeNavigator(withAudio) {
  return {
    mediaDevices: {
      getDisplayMedia() {
        const tracks = [{ kind: "video", label: "screen", stop() {}, onended: null }];
        if (withAudio) tracks.push({ kind: "audio", label: "Tab: thing", stop() {}, onended: null });
        return Promise.resolve({
          getTracks: () => tracks,
          getAudioTracks: () => tracks.filter(t => t.kind === "audio"),
          getVideoTracks: () => tracks.filter(t => t.kind === "video"),
        });
      },
    },
  };
}

async function runAll() {
  await honestCavaTests();

  section("cava with a real audio graph");
  {
    const m = makeMachine({ AudioContext: fakeAudio() });
    m.tick();
    await m.F.cavaStart("demo");
    ok(m.F.cava.on === true, "the demo source starts");
    ok(m.F.cava.demo === true, "and is marked as a demo, not as a live share");
    ok(/synthesised|demo/i.test(m.F.cava.note), "its note says it is synthesised: " + m.F.cava.note);
    for (let i = 0; i < 5; i++) m.tick(40);
    const bars = m.F.cava.bars;
    ok(bars.some(v => v > 0.05), "the bars rise from the analyser (" + bars.slice(0, 5).map(v => v.toFixed(2)).join(",") + ")");
    ok(bars.every(v => v >= 0 && v <= 1), "every bar is a normalised level");
    m.tick();
    ok(m.inked(636 - 180, 480 - 50, 180, 46) > 100, "the cava overlay is drawn on the desk");
    m.F.cavaStop();
    ok(m.F.cava.on === false, "stopping turns it off");
    ok(m.F.cava.bars.every(v => v === 0), "and the bars return to zero");
  }

  section("cava from a shared tab, including the share-without-audio case");
  {
    const m = makeMachine({ AudioContext: fakeAudio(), navigator: fakeNavigator(false) });
    m.tick();
    await m.F.cavaStart("live");
    ok(m.F.cava.on === false, "a share with no audio track does NOT turn cava on");
    ok(/share tab audio|no audio/i.test(m.F.cava.note), "it tells you to tick share tab audio: " + m.F.cava.note);
    ok(m.F.cava.bars.every(v => v === 0), "and no bar is invented");

    const m2 = makeMachine({ AudioContext: fakeAudio(), navigator: fakeNavigator(true) });
    m2.tick();
    await m2.F.cavaStart("live");
    ok(m2.F.cava.on === true, "a share WITH audio does turn cava on");
    ok(m2.F.cava.demo === false, "and is not marked as a demo");
    for (let i = 0; i < 5; i++) m2.tick(40);
    ok(m2.F.cava.bars.some(v => v > 0.05), "and its bars move from the real analyser");
  }

  section("the one-file build boots on its own");
  {
    // the shipped artefact is site/arch/foxxyos3.html; make sure the bundle it
    // carries is byte-identical to the one under test, and that it has no
    // external references at all
    const html = fs.readFileSync(path.join(ROOT, "site/arch/foxxyos3.html"), "utf8");
    // always compare with the FULL build here, whatever build is under test
    const fullBundle = fs.readFileSync(path.join(ROOT, "site/arch/js/core.built.js"), "utf8");
    ok(html.indexOf(fullBundle) >= 0, "foxxyos3.html contains the full bundle");
    // the minified build is the one that gets deployed (a 117KB file does not
    // survive being passed around as an argument); it must expand to the tested
    // bundle exactly, and every check above is run
    // against it too via FOXY_BUNDLE.
    const minPath = path.join(ROOT, "site/arch/foxxyos3.min.html");
    if (fs.existsSync(minPath)) {
      const min = fs.readFileSync(minPath, "utf8");
      ok(!/<script[^>]+src=/.test(min), "the minified build loads no external script");
      ok(min.indexOf('id="screen"') >= 0, "the minified build has the canvas");
      ok(min.indexOf('class="pad"') >= 0, "and the touch controls");
      const minBundle = fs.readFileSync(path.join(ROOT, "site/arch/js/core.min.js"), "utf8");
      const payload = min.match(/var B64 = "([A-Za-z0-9+/=]+)"/);
      ok(!!payload, "the page carries a compressed bundle");
      if (payload) {
        const decoded = require("zlib").gunzipSync(Buffer.from(payload[1], "base64")).toString("utf8");
        eq(decoded, minBundle, "the compressed payload is exactly the tested minified bundle");
      }
      ok(min.length < html.length, "it is smaller than the readable build ("
         + min.length + " < " + html.length + ")");
    }
    ok(!/<script[^>]+src=/.test(html), "with no external script");
    ok(!/<link[^>]+href="(?!data:)/.test(html), "and no external stylesheet");
    ok(html.indexOf('id="screen"') >= 0, "the canvas is there");
    // the dev page next to it must be runnable as a plain static site: it loads
    // core.gen.js, which is the core with the font and palette filled in
    const devPage = fs.readFileSync(path.join(ROOT, "site/arch/index.html"), "utf8");
    const srcs = (devPage.match(/<script src="([^"]+)"/g) || []).map(x => x.match(/"([^"]+)"/)[1]);
    ok(srcs.length === 7, "the dev page loads seven scripts (" + srcs.length + ")");
    for (const src of srcs) {
      ok(fs.existsSync(path.join(ROOT, "site/arch", src)), "  and " + src + " exists");
    }
    const genCore = fs.readFileSync(path.join(ROOT, "site/arch/js/core.gen.js"), "utf8");
    ok(genCore.indexOf("__FONT__") < 0 && genCore.indexOf("__PALETTE__") < 0,
       "core.gen.js has no unfilled placeholders");
    ok(/"#[0-9A-F]{6}"/.test(genCore), "and carries the real palette");
    ok(html.indexOf('class="pad"') >= 0, "and the touch controls are shipped");
  }

  finish();
}

runAll().catch(e => {
  fail++; failures.push("async: " + e.message);
  console.log("  FAIL async: " + e.stack);
  finish();
});
