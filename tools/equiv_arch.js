// Does the small build still *behave* like the readable one?
//
// Counting keywords does not work: a good minifier rewrites `while` into `for`
// and `if` into ternaries, so any textual metric drifts for honest reasons.
// What cannot drift is the machine.  This boots both bundles in identical fake
// browsers, drives the same script through both, and requires the same state
// and the same 307,200 pixels.
//
// Usage: node tools/equiv_arch.js        (exit 1 on any difference)
"use strict";
const fs = require("fs"), vm = require("vm"), path = require("path");
const ROOT = path.join(__dirname, "..");
const W = 640, H = 480;

function boot(bundlePath) {
  const sandbox = {};
  sandbox.window = sandbox;
  let T = 1000;
  sandbox.performance = { now: () => T };
  // Both canvases must see the same wall clock (the desk bar draws it).
  const epoch = Date.UTC(2026, 10, 28, 12);
  sandbox.Date = class extends Date {
    constructor(...args) { super(...(args.length ? args : [epoch + T])); }
    static now() { return epoch + T; }
    getHours() { return this.getUTCHours(); }
    getMinutes() { return this.getUTCMinutes(); }
  };
  let seed = 12345;
  sandbox.Math = Object.create(Math);
  sandbox.Math.random = () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296);
  sandbox.requestAnimationFrame = () => 0;
  sandbox.setInterval = () => 0;
  sandbox.setTimeout = (f) => 0;
  sandbox.addEventListener = () => {};
  sandbox.matchMedia = () => ({ matches: false });
  sandbox.navigator = { mediaDevices: undefined };
  const imageData = { data: new Uint8ClampedArray(W * H * 4), width: W, height: H };
  const canvas = {
    width: W, height: H,
    getContext: () => ({
      imageSmoothingEnabled: false,
      createImageData: () => imageData,
      putImageData: () => {},
    }),
    getBoundingClientRect: () => ({ left: 0, top: 0, width: W, height: H }),
    addEventListener() {}, dispatchEvent() {}, focus() {},
  };
  sandbox.document = {
    getElementById: () => canvas, querySelectorAll: () => [],
    addEventListener() {}, body: { classList: { add() {} } },
  };
  const ctx = vm.createContext(sandbox);
  vm.runInContext(fs.readFileSync(bundlePath, "utf8"), ctx, { filename: bundlePath });
  const F = ctx.FOXY;
  F.start(canvas);
  const tick = (n) => { for (let i = 0; i < (n || 1); i++) { T += 33; F.step(T); } };
  return { F, tick, pixels: () => imageData.data };
}

// the script both machines are driven through
const SCRIPT = [
  (s) => s.tick(10),
  (s) => s.F.tab(),               // split: two panes, 319 + 319
  (s) => s.F.submit("fastfetch"),
  (s) => s.tick(3),
  (s) => s.F.submit("ls"),
  (s) => s.tick(2),
  (s) => s.F.pressKey("F1"),      // help overlay
  (s) => s.tick(2),
  (s) => s.F.pressKey("F12"),     // palette
  (s) => s.tick(2),
  (s) => s.F.openEditor("hello.fx"),
  (s) => s.tick(2),
  (s) => s.F.typeText("print(\"hi\")"),
  (s) => s.tick(2),
  (s) => s.F.submit("theme toggle"),
  (s) => s.tick(3),
  (s) => s.F.submit("theme toggle"),
  (s) => s.tick(2),
  (s) => s.F.switchDesk(2),
  (s) => s.tick(3),
  (s) => s.F.switchDesk(1),
  (s) => s.tick(3),
  (s) => s.F.music(),
  (s) => s.tick(5),
];

function snapshot(s, label) {
  const F = s.F;
  const panes = F.panes.map((p) => [p.x, p.y, p.w, p.h].join(",")).join(" | ");
  const tasks = JSON.stringify(F.layout);
  const px = s.pixels();
  let hash = 0;
  for (let i = 0; i < px.length; i += 4) {
    hash = (hash * 31 + px[i] + px[i + 1] * 3 + px[i + 2] * 7) >>> 0;
  }
  let lit = 0;
  for (let i = 0; i < px.length; i += 4) if (px[i] || px[i + 1] || px[i + 2]) lit++;
  return {
    label, panes, tasks,
    focus: F.focus ? F.focus.kind + ":" + F.focus.title() : "none", desk: F.desk, fps: F.fps,
    violations: F.violations.length,
    lit, hash,
  };
}

const a = boot(path.join(ROOT, "site/arch/js/core.built.js"));
const b = boot(path.join(ROOT, "site/arch/js/core.min.js"));
const keys = ["panes", "tasks", "focus", "desk", "fps", "violations", "lit", "hash"];
let bad = 0;
for (let i = 0; i < SCRIPT.length; i++) {
  SCRIPT[i](a); SCRIPT[i](b);
  const A = snapshot(a, "readable"), B = snapshot(b, "terser");
  for (const k of keys) {
    if (A[k] !== B[k]) {
      console.log(`FAIL step ${i + 1} ${k}: ${A[k]} != ${B[k]}`);
      bad++;
    }
  }
  // A hash is helpful diagnostically, but byte comparison is the actual gate.
  if (!Buffer.from(a.pixels()).equals(Buffer.from(b.pixels()))) {
    console.log(`FAIL step ${i + 1}: rendered RGBA pixels differ`);
    bad++;
  }
}
if (snapshot(a).lit === 0) {
  console.log("FAIL the readable build painted nothing; the test is vacuous"); bad++;
}
if (bad) { console.log(`\n${bad} difference(s): the small build is not the same machine`); process.exit(1); }
console.log(`the small build matches all ${SCRIPT.length} steps, state and RGBA pixels`);
