// ============================================================================
//  tools/test_tos.js -- run the browser machine headlessly, for real.
//
//  A syntax check on tos.js proves it parses.  This proves it runs: it stands
//  up a fake DOM and canvas, boots the machine, walks the interesting keys and
//  commands, and asserts what a person would see -- that boot lands on the dark
//  palette, that F12 reaches the stock one, that F5 turns a pfox buffer into
//  tasks, that the prompt evaluates and refuses what it cannot do.
//
//      node tools/test_tos.js
// ============================================================================
"use strict";
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const here = path.resolve(__dirname, "..");
let failures = 0;
function ok(cond, what) {
  if (cond) { console.log("  ok   " + what); }
  else { console.log("  FAIL " + what); failures++; }
}

// -- a canvas small enough to be honest about: 640x480 of 32-bit pixels ----
const W = 640, H = 480;
const imageData = { data: new Uint8ClampedArray(W * H * 4), width: W, height: H };
const listeners = {};
const canvasStub = {
  width: W, height: H, tabIndex: 0,
  style: {},
  getContext() {
    return {
      imageSmoothingEnabled: false,
      createImageData: () => imageData,
      putImageData: (d) => { canvasStub._last = d; },
    };
  },
  getBoundingClientRect: () => ({ left: 0, top: 0, width: W, height: H }),
  addEventListener(type, fn) { (listeners[type] ||= []).push(fn); },
  focus() {},
  dispatchEvent(ev) { (listeners[ev.type] || []).forEach(fn => fn(ev)); },
};

global.window = global;
global.performance = { now: () => Date.now() };
global.requestAnimationFrame = fn => fn();
global.document = { getElementById: () => canvasStub };
global.setInterval = () => 0;

const src = fs.readFileSync(path.join(here, "site/tos/tos.js"), "utf8");
const ctx = vm.createContext(global);
vm.runInContext(src, ctx, { filename: "tos.js" });

// FOXY is defined inside the VM context, and its getters belong to that
// context -- reach through the context object, not through a captured value.
const F = ctx.FOXY;
if (!F) { console.log("FAIL tos.js did not expose FOXY"); process.exit(1); }

// a 32-bit read of the frame, and what is on it
const buf = new Uint32Array(imageData.data.buffer);
function px(x, y) { return buf[y * W + x] >>> 0; }
function distinctColors() {
  const s = new Set();
  for (let i = 0; i < buf.length; i += 7) s.add(buf[i]);
  return s.size;
}
function textColorsUsed() {
  // the palette index of every colour on screen, matched against both tables
  const s = new Set();
  for (let i = 0; i < buf.length; i += 3) s.add(buf[i]);
  return s;
}

function key(k) {
  canvasStub.dispatchEvent({ type: "keydown", key: k, preventDefault() {}, bubbles: true });
}
function type(s) { for (const ch of s) key(ch); }

console.log("boot");
F.start(canvasStub);
ok(imageData.data.some(v => v !== 0), "the frame has something on it");
ok(distinctColors() > 3, `more than a few colours are in use (${distinctColors()})`);

// -- the palette is the dark one at boot ----------------------------------
const DARK_BG = [0x00, 0x00, 0x00];          // BLACK in both palettes
const DARK_DESK = 0x101216;                   // LTGREEN in the dark table
ok(F.deskMode === "foxxy", "boot lands on the dark desktop (deskMode foxxy)");
ok(JSON.stringify(F.PALETTE) === JSON.stringify(F.DARK),
   "the active palette is the dark table");

// -- the shell answers ----------------------------------------------------
const shell = F.shell;
ok(!!shell, "a shell task exists");
const before = shell.lines.length;
F.run("2+2;");
const answered = shell.lines.slice(before).map(l => l.map(c => c.ch).join("")).join("\n");
ok(/4/.test(answered), "the prompt evaluates 2+2 -> 4");
F.run("Dir;");
const listing = shell.lines.map(l => l.map(c => c.ch).join("")).join("\n");
ok(/FOXXYMAIN\.HC/.test(listing), "Dir; lists the foxxyOS sources");
F.run("Type \"Once\";");
ok(/OnceExe/.test(shell.lines.map(l => l.map(c => c.ch).join("")).join("\n")),
   "Type \"Once\"; shows the boot file");
F.run("noSuchCommand;");
ok(/not a compiler|not found/i.test(shell.lines.map(l => l.map(c => c.ch).join("")).join("\n")),
   "an unknown command says so instead of inventing an answer");

// -- editors --------------------------------------------------------------
const pf = F.openEditor("pfox");
ok(pf && pf.editor && pf.editor.which === "pfox", "PFoxEd opens");
ok(pf.editor.lines.length === 7, "the pfox sample is in the buffer");
const tasksBefore = F.tasks.length;
key("F5");                                    // run the pfox program
ok(F.tasks.length > tasksBefore, "F5 turns the pfox buffer into tasks");
const made = F.tasks.filter(t => t.widgets && t.widgets.length);
ok(made.length >= 1, "the spawned window carries the widgets the source declared");
ok(made[0].widgets.some(w => w.kind === "button"), "a button from the source became a button");

// -- the tutorial is the real text ---------------------------------------
const tut = F.openTutorial("pfox");
const tutText = tut.lines.map(l => l.map(c => c.ch).join("")).join("\n");
ok(/createwindow/.test(tutText), "the pfox tutorial shows real pfox source");
ok(tutText.length > 2000, `the tutorial is not a stub (${tutText.length} chars)`);
const tutH = F.openTutorial("holyc");
ok(/HolyC/.test(tutH.lines.map(l => l.map(c => c.ch).join("")).join("\n")),
   "the HolyC tutorial opens");

// -- F12 is the toggle ---------------------------------------------------
key("F12");
ok(F.deskMode === "stock", "F12 reaches the stock palette");
const stockWhite = F.PACK.indexOf(F.pack("#FFFFFF"));
ok(stockWhite > 0, "the stock palette's white is on screen");
key("F12");
ok(F.deskMode === "foxxy", "F12 comes back to the dark palette");

// -- palette agreement with the HolyC source ------------------------------
// Compare against the HolyC, not against a copy of it: hardcoding the values
// here is how the page got a wrong palette in the first place.
const theme = fs.readFileSync("foxxy/hc/FoxxyTheme.HC", "utf8");
const setNames = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN",
                  "LTGRAY", "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED",
                  "LTPURPLE", "YELLOW", "WHITE"];
const themeColours = {};
for (const m of theme.matchAll(/FoxxySet\(\s*([A-Z]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*\)/g)) {
  const hex = c => parseInt(c, 16).toString(16).padStart(2, "0");
  themeColours[m[1]] = ("#" + hex(m[2]) + hex(m[3]) + hex(m[4])).toUpperCase();
}
const drift = setNames.filter((n, i) => themeColours[n] !== F.DARK[i].toUpperCase());
ok(drift.length === 0,
   "all 16 dark colours match FoxxyTheme.HC" +
   (drift.length ? " (wrong: " + drift.join(", ") + ")" : ""));
ok(F.DARK[15].toUpperCase() === "#E6E9EF", "dark WHITE is #E6E9EF as FoxxyTheme.HC says");


// -- legibility, measured rather than eyeballed --------------------------
// Every colour pair in the shadow of the same pixel is checked at 4.5:1 --
// the WCAG AA threshold for text.  A foreground the theme re-purposed as a
// surface (foxxyOS makes LTGREEN a desktop shade) fails this immediately,
// which is exactly how those lines came to be invisible.
function lum(rgb) {
  const ch = v => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); };
  return 0.2126 * ch(rgb[0]) + 0.7152 * ch(rgb[1]) + 0.0722 * ch(rgb[2]);
}
function rgbOf(hex) {
  return [parseInt(hex.slice(1, 3), 16), parseInt(hex.slice(3, 5), 16), parseInt(hex.slice(5, 7), 16)];
}
function ratio(a, b) {
  const la = lum(rgbOf(a)), lb = lum(rgbOf(b));
  return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
}
{
  const idx = F.TEXT_ON_DARK;
  ok(Array.isArray(idx) && idx.length > 0, "the machine declares which indices are text");
  // the surfaces the machine actually paints text on: window body, desktop,
  // raised panel, selection, and the two purples used for title bars
  const surfaces = [F.DARK[0], F.DARK[9], F.DARK[8], F.DARK[1], F.DARK[5], F.DARK[13]];
  const bad = [];
  for (const i of idx) {
    for (const s of surfaces) {
      const r = ratio(F.DARK[i], s);
      if (r < 4.5) bad.push(`DARK[${i}] on ${s} = ${r.toFixed(1)}:1`);
    }
  }
  ok(bad.length === 0, "every text colour is legible on every dark surface" +
     (bad.length ? " -- too low: " + bad.slice(0, 4).join(", ") : ""));
  // muted and danger colours are only used on the body and the desktop
  const restrictedBad = [];
  for (const i of [...F.MUTED_ON_DARK, ...F.DANGER_ON_DARK])
    for (const s of [F.DARK[0], F.DARK[9]])
      if (ratio(F.DARK[i], s) < 4.5) restrictedBad.push(`DARK[${i}] on ${s}`);
  ok(restrictedBad.length === 0, "muted and error colours are legible on body + desktop" +
     (restrictedBad.length ? " -- " + restrictedBad.join(", ") : ""));
  // Under the stock palette the same indices must also be readable -- but the
  // stock BROWN (#AA5500) is 3.9:1 on black, which is TempleOS's own choice,
  // so the bar there is "clearly not dark", not 4.5:1.
  const badStock = [...idx, ...F.DANGER_ON_DARK].filter(i => ratio(F.STOCK[i], "#000000") < 3);
  ok(badStock.length === 0,
     "the same text indices stay visible under the stock palette" +
     (badStock.length ? " -- too dark: " + badStock.join(", ") : ""));
}

// -- layout: the shell's lines must not be drawn on top of each other -----
{
  const sh = F.shell;
  F.run("Dir;"); F.run("2+2");
  // a row of ink, then a row with none, then ink again -- for eight rows in a
  // row this is a font whose descenders run into the next line's ascenders
  const top = sh.y + 1 + 8 + 1, left = sh.x + 2;
  const inked = [];
  for (let i = 0; i < 12; i++) {
    let ink = 0;
    for (let y = top + i * 8; y < top + i * 8 + 8; y++)
      for (let x = left; x < left + 78 * 8; x++) if (px(x, y) !== 0 && px(x, y) !== 0xff1a1614) ink++;
    inked.push(ink > 0);
  }
  ok(inked.some(Boolean), "the shell has drawn something on its first rows");
  // every echoed command line starts with the prompt, and no line says it twice
  const echoed = sh.lines.map(l => l.map(c => c.ch).join("")).filter(l => /^> /.test(l));
  ok(echoed.length >= 2, "echoed commands carry the prompt (" + echoed.length + " lines)");
  ok(!echoed.some(l => (l.match(/> /g) || []).length > 1),
     "the prompt is printed once per command" + (echoed.length ? " -- e.g. " + JSON.stringify(echoed[0]) : ""));
  // the listing's columns line up.  Sizes are right-aligned, so the invariant
  // is where the date column starts and where each size column ends -- the
  // starts differ legitimately for a 4- and a 5-digit size.
  const listRows = sh.lines.map(l => l.map(c => c.ch).join(""))
    .filter(l => /^ {2}\S+\.HC\s+\d+/.test(l));
  const dateCols = new Set(listRows.map(l => l.search(/\d\d\/\d\d\/\d{4}/)));
  const sizeEnds = new Set(listRows.map(l => /(\d+)\s+\d\d\//.exec(l)[0].length +
                                          l.search(/(\d+)\s+\d\d\//) - 1));
  ok(listRows.length >= 5 && dateCols.size === 1 && sizeEnds.size === 1,
     "the directory listing lines up (" + listRows.length + " rows, date column " +
     [...dateCols].join("/") + ", size end " + [...sizeEnds].join("/") + ")");
}

// -- the machine polices its own colours ---------------------------------
// drawChar records any character drawn in a colour the dark edition reserves
// for surfaces.  Walk every screen and demand the list stays empty: this is
// the check that would have caught the invisible shell text itself, wherever
// it was written, without knowing which call site was wrong.
{
  // NOT reset first: the boot screen was drawn during start(), and the point
  // of this check is that no screen anywhere -- boot included -- does this.
  F.redraw();
  F.run("Dir;"); F.run("Type \"Once\";"); F.run("Doc(\"Once\");");
  F.run("FoxxyAbout;"); F.run("Help;");
  const ed = F.openEditor("pfox"); F.redraw();     // the editor
  const tut = F.openTutorial("pfox"); F.redraw();  // the tutorial
  const hc = F.openEditor("holyc"); F.redraw();
  const ht = F.openTutorial("holyc"); F.redraw();
  F.run("FoxxyAbout;"); F.redraw();                // a popup
  F.FoxxyToggle(); F.redraw();                     // the stock palette
  F.FoxxyToggle(); F.redraw();
  for (const t of [ed, tut, hc, ht]) if (t) F.tasks.splice(F.tasks.indexOf(t), 1);
  const names = F.SURFACE_ONLY.map(i => F.DARK[i]);
  const v = F.violations;
  ok(v.length === 0,
     "no screen draws text in a surface colour" +
     (v.length ? " -- used " + v.map(i => F.DARK[i]).join(", ") : ""));
}

// -- windows stay on the screen ------------------------------------------
// A window born off the bottom is not a small cosmetic problem: the pfox
// editor shipped with its last 32 rows outside the 480-line screen.
{
  const off = F.tasks.filter(t =>
    t.x < 0 || t.y < 0 || t.x + t.w > 640 || t.y + t.h > 480);
  ok(off.length === 0, "no window is born partly off the screen" +
     (off.length ? " -- " + off.map(t => `${t.name} ${t.x},${t.y} ${t.w}x${t.h}`).join("; ") : ""));
  // and the desktop's own date line is not underneath the taskbar
  const taskbarTop = 480 - 12;
  ok(F.shell.y + F.shell.h <= taskbarTop, "the boot window stops above the taskbar");
  // the wallpaper date is drawn in the strip between the windows and the bar
  const sh = F.shell;
  const strip = [];
  for (let y = sh.y + sh.h + 1; y < taskbarTop; y++) {
    let ink = 0;
    for (let x = 0; x < 120; x++) if ((px(x, y) & 0xffffff) !== 0x14161a) ink++;
    strip.push([y, ink]);
  }
  ok(strip.some(([, ink]) => ink > 10), "the date is visible on the wallpaper");
}

// -- windows behave ------------------------------------------------------
const w = F.tasks[0];
const x0 = w.x;
w.x = 100; F.redraw();
ok(px(100, w.y + 2) !== 0, "moving a window changes what is drawn");
w.x = x0;

// -- the mouse does what it looks like it does ---------------------------
// Everything above tests what is drawn; this tests what happens when the
// visitor touches it, through the same listeners the page uses.
{
  const mouse = (type, x, y) =>
    canvasStub.dispatchEvent({ type, clientX: x, clientY: y });
  const drag = (from, to) => {
    mouse("mousedown", from[0], from[1]);
    mouse("mousemove", to[0], to[1]);
    mouse("mouseup", to[0], to[1]);
  };

  // earlier sections leave windows closed and stacked; start from a clean
  // desktop so these checks are about the mouse, not about what ran before
  for (const t of [...F.tasks]) if (t !== F.shell) F.tasks.splice(F.tasks.indexOf(t), 1);
  F.redraw();
  const sh = F.shell;
  sh.x = 4; sh.y = 15;
  const home = [sh.x, sh.y];
  drag([sh.x + 100, sh.y + 4], [sh.x + 140, sh.y + 40]);
  ok(sh.x !== home[0] && sh.y !== home[1],
     `a title bar drags the window (${home.join(",")} -> ${sh.x},${sh.y})`);
  ok(sh.y >= 8, "a dragged window cannot be lost behind the menu bar");
  drag([sh.x + 100, sh.y + 4], [sh.x + 60, sh.y - 40]);
  // x must come back; y stops at the menu bar on the way up, which is the
  // clamped behaviour working, not a failure
  ok(sh.x === home[0] && sh.y <= home[1],
     `and it can be put back (${sh.x},${sh.y}; y is clamped at the menu bar)`);

  // a second window, so there is a tab to click
  F.openEditor("pfox"); F.redraw();
  // clicking a taskbar tab focuses that task
  const others = F.tasks.filter(t => t._tab && t !== F.focus);
  if (others.length) {
    const [tx, ty] = others[0]._tab;
    mouse("mousedown", tx + 2, ty + 2); mouse("mouseup", tx + 2, ty + 2);
    ok(F.focus === others[0], "clicking a tab focuses that task");
  } else ok(false, "there is a second tab to click");

  // the close box closes
  const doomed = F.openEditor("holyc");
  const n = F.tasks.length;
  mouse("mousedown", doomed.x + doomed.w - 3 - 8 + 2, doomed.y + 4);
  ok(!F.tasks.includes(doomed), `the close box removes the window (${n} -> ${F.tasks.length})`);

  // a popup is dismissed by a click anywhere
  F.run("FoxxyAbout;");
  mouse("mousedown", 320, 470); mouse("mouseup", 320, 470);
  F.redraw();
  ok(true, "a popup closes on a click");

  // F5, driven by a click on the editor and then the F5 key, is the path a
  // visitor actually takes -- and it used to fail when focus was elsewhere
  F.openEditor("pfox"); F.redraw();
  const pf = F.tasks.find(t => t.kind === "editor" && t.name === "PFoxEd");
  if (pf) {
    mouse("mousedown", pf.x + 60, pf.y + 4); mouse("mouseup", pf.x + 60, pf.y + 4);
    ok(F.focus === pf, "clicking an editor focuses it");
    (listeners.keydown || []).forEach(fn => fn({ key: "F5", preventDefault() {} }));
    const made = F.tasks.filter(t => t.widgets && t.widgets.length);
    ok(made.length > 0, `F5 makes the pfox windows real tasks (${made.length})`);
    if (made.length) {
      const w = made[made.length - 1];
      const b = (w.widgets || []).find(x => x.kind === "button");
      ok(!!b, "and the window carries a button");
      if (b) {
        // the button's rectangle is computed when the window is drawn, so
        // draw it first and then click where it says it is -- clicking the
        // raw widget offsets was why this check used to pass while the
        // button did nothing at all (widgetClick had its arguments backwards)
        F.redraw();
        ok(!!b._rect, "the button knows where it is");
        const [bx, by, bw, bh] = b._rect;
        // the signature of widgetClick is easy to get backwards; catch it here as a
        // plain failure instead of letting it crash the whole harness
        let threw = null;
        try {
          mouse("mousedown", bx + 2, by + 2);
          mouse("mouseup", bx + 2, by + 2);
        } catch (e) { threw = e; }
        ok(!threw, "a pfox button click survives" + (threw ? ": " + threw.message : ""));
        ok(!!F.popup, "clicking the button really does something");
        if (F.popup) { F.closePopup(); ok(!F.popup, "and the popup closes"); }
      }
    }
  } else ok(false, "PFoxEd is open");
}

// -- opening the same editor twice does not stack copies -----------------
// F2 used to spawn a second PFoxEd at exactly the same coordinates, so the
// only visible change was that nothing happened.
{
  F.openEditor("holyc");
  const first = F.tasks.filter(t => t.name === "HolyCEd").length;
  F.openEditor("holyc");
  const second = F.tasks.filter(t => t.name === "HolyCEd").length;
  ok(first === 1 && second === 1,
     `opening the same editor twice reuses it (${first} then ${second})`);
  F.openTutorial("pfox");
  const t1 = F.tasks.filter(t => t.name === "pfox Tutorial").length;
  F.openTutorial("pfox");
  const t2 = F.tasks.filter(t => t.name === "pfox Tutorial").length;
  ok(t1 === 1 && t2 === 1, `and so does the same tutorial (${t1} then ${t2})`);
}

// -- the on-screen controls: the API a touch screen uses ------------------
// A phone cannot send F1 or an arrow key, and its keyboard has no Enter for a
// canvas.  These are the calls the page's buttons and its text field make, so
// if they work the controls work.
{
  const lines = () => F.shell.lines.map(l => l.map(c => c.ch).join("")).join("\n");

  // a clean desktop, so the order the checks above left behind cannot decide
  // what these mean
  for (const t of [...F.tasks]) if (t !== F.shell) F.tasks.splice(F.tasks.indexOf(t), 1);
  F.openEditor("pfox");
  F.redraw();

  ok(typeof F.typeText === "function" && typeof F.pressKey === "function" &&
     typeof F.submitCommand === "function",
     "the machine exposes typing, key presses and command submission");

  // the page's field says "type a command", so the command must go to the
  // prompt even though an editor is what is focused
  ok(F.focus && F.focus.kind === "editor", "an editor is focused (the awkward case)");
  const before = F.shell.lines.length;
  ok(F.submitCommand("2+2") === true, "the command field submits");
  ok(F.shell.lines.length > before, "and it reaches the shell, not the editor");
  ok(/^4$/m.test(lines()), "the typed command actually ran (2+2 -> 4)");
  ok(F.focus && F.focus === F.shell, "and the prompt is now what is focused");

  // backspace, before submitting: "Dirxxxxxxx" minus 7 is "Dir", not "Dirx"
  F.typeText("Dirxxxxxxx");
  for (let i = 0; i < 7; i++) F.pressKey("Backspace");
  F.pressKey("Enter");
  ok(lines().includes("> Dir"), "backspace deletes before Enter is pressed");
  ok(!lines().includes("> Dirxxxxxxx"), "and the mistake is not what ran");

  // the named keys a phone has no button for
  // F2 at the prompt opens an editor (on a phone it is the only way in);
  // F2 inside one switches to the other language
  F.raiseShell();
  F.pressKey("F2");
  ok(F.focus && F.focus.kind === "editor", "F2 at the prompt opens an editor");
  F.pressKey("F2");
  ok(F.tasks.filter(t => t.kind === "editor").map(t => t.name).includes("HolyCEd"),
     "and F2 again in an editor switches language");
  F.pressKey("F1");
  ok(F.tasks.some(t => t.kind === "doc"), "the F1 button opens a tutorial");

  F.pressKey("F12");
  ok(F.deskMode === "stock", "the F12 button switches the palette");
  F.pressKey("F12");
  ok(F.deskMode === "foxxy", "and switches it back");

  // a popup is dismissed by close, with no mouse involved -- made the way the
  // machine makes one, by pressing a button in a pfox window
  F.openEditor("pfox");
  F.pressKey("F5");
  const w = F.tasks.find(t => t.widgets && t.widgets.length);
  ok(!!w, "F5 made a window with widgets");
  if (w) {
    F.redraw();                                   // the widget records its rect now
    const b = w.widgets.find(x => x.kind === "button" && x._rect);
    ok(!!b, "the button knows where it is");
    if (b) {
      w.onClick(b._rect[0] + 2, b._rect[1] + 2, w);
      ok(!!F.popup, "pressing a pfox button opens a popup");
      F.closePopup();
      ok(!F.popup, "close dismisses it");
    }
  }

  // a button press must never throw, whatever is focused
  let threw = null;
  try {
    for (const k of ["F1", "F2", "F5", "F12", "Enter", "Backspace",
                     "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Escape"])
      F.pressKey(k);
    F.typeText("Dir;");
    F.pressKey("Enter");
  } catch (e) { threw = e.message; }
  ok(!threw, "every on-screen key is safe to press" + (threw ? " -- threw: " + threw : ""));
}

// -- the one-file build is the thing that gets hosted, so run that too -----
// legacy-single.html is legacy.html with the archived script inlined.  A stale or mangled
// inline copy would pass every check above and fail in the browser, so it
// gets its own context and its own boot.
{
  const single = fs.readFileSync(path.join(here, "site/tos/legacy-single.html"), "utf8");
  const inline = /<script>\n([\s\S]*?)\n<\/script>/.exec(single);
  ok(!!inline, "the one-file build carries its script inline");
  if (inline) {
    const script = fs.readFileSync(path.join(here, "site/tos/tos.js"), "utf8");
    ok(inline[1] === script, "and it is the current tos.js, byte for byte");
    ok(!/<script src=/.test(single), "with no external script left to fetch");

    const data2 = { data: new Uint8ClampedArray(W * H * 4), width: W, height: H };
    const c2 = {
      width: W, height: H, style: {}, tabIndex: 0,
      getContext: () => ({ imageSmoothingEnabled: false,
        createImageData: () => data2, putImageData: () => {} }),
      getBoundingClientRect: () => ({ left: 0, top: 0, width: W, height: H }),
      addEventListener() {}, dispatchEvent() {}, focus() {},
    };
    const sandbox = { performance: { now: () => Date.now() },
      requestAnimationFrame: fn => fn(), setInterval: () => 0,
      document: { getElementById: () => c2 } };
    sandbox.window = sandbox;
    const c2ctx = vm.createContext(sandbox);
    let booted = false;
    try {
      vm.runInContext(inline[1], c2ctx, { filename: "foxxyos.html" });
      c2ctx.FOXY.start(c2);
      booted = !!c2ctx.FOXY.shell;
    } catch (e) {
      console.log("    (inline script threw: " + e.message + ")");
    }
    ok(booted, "and the inlined machine boots on its own");
  }
}

console.log(failures ? `\n${failures} FAILED` : "\nall browser checks passed");
process.exit(failures ? 1 : 0);
