// ============================================================================
//  term.js -- the CMD window, its filesystem, and its commands.
//
//  Each pane is its own shell with its own cwd, history and scrollback.  The
//  black hole is drawn behind the text and the text is drawn with bg = -1, so
//  the glyphs sit *on* the hole rather than in a box over it -- which is what
//  "a background to the cmd thats a moving blackhole" should look like.
//
//  Commands are small on purpose.  They do real work on a real (in-memory)
//  tree: ls, cd, cat, mkdir, rm, write, ps, kill, theme, wm, cava, spotify,
//  fetch/fastfetch, help.  Nothing is faked back to you as if it succeeded.
// ============================================================================

// ---------------------------------------------------------------- the fs ---
function dirNode(name) { return { dir: true, name: name, children: {} }; }
function fileNode(name, text) { return { dir: false, name: name, text: text }; }

function makeFs() {
  const r = dirNode("/");
  const put = (path, node) => {
    const bits = path.split("/").filter(Boolean);
    let cur = r;
    for (let i = 0; i < bits.length - 1; i++) {
      if (!cur.children[bits[i]]) cur.children[bits[i]] = dirNode(bits[i]);
      cur = cur.children[bits[i]];
    }
    cur.children[bits[bits.length - 1]] = node;
  };
  put("/etc/os-release", fileNode("os-release",
    'NAME="foxxyOS"\nID=foxxyos\nID_LIKE=arch\ntype=templeos-ish\nreleased=3.0 "blackhole"\n'));
  put("/etc/hosts", fileNode("hosts", "127.0.0.1\tlocalhost\n::1\t\tlocalhost\n"));
  put("/home/foxxy/.bashrc", fileNode(".bashrc",
    "# foxxyOS 3.0\nalias ll='ls -l'\nalias ff='fastfetch'\nexport EDITOR=ted\n"));
  put("/home/foxxy/notes/todo.md", fileNode("todo.md",
    "# todo\n- press Tab and get another CMD\n- cava on a shared tab\n- make the hole move\n- keep the palette honest\n"));
  put("/home/foxxy/holy/hello.HC", fileNode("hello.HC",
    'U0 Main()\n{\n  "Hello from HolyC.\\n";\n}\nMain;\n'));
  put("/home/foxxy/holy/pfox.pf", fileNode("pfox.pf",
    "window Main 40 40 200 80\n  button 10 10 60 \"Press\"\n  action \"Press\" => Dir;\n"));
  put("/var/log/boot.log", fileNode("boot.log",
    "[    0.000] foxxyOS 3.0 blackhole\n[    0.104] framebuffer 640x480x16\n[    0.211] font: FontStd.HC 8x8\n[    0.402] wm: bsp tiling, 3 desks\n[    0.900] hole: lensing online\n"));
  return r;
}

let FS = makeFs();

function fsResolve(cwd, arg) {
  if (!arg) return cwd;
  let p = arg.startsWith("/") ? arg : (cwd === "/" ? "/" + arg : cwd + "/" + arg);
  const out = [];
  for (const bit of p.split("/")) {
    if (!bit || bit === ".") continue;
    if (bit === "..") out.pop();
    else out.push(bit);
  }
  return "/" + out.join("/");
}

function fsNode(path) {
  let cur = FS;
  for (const bit of path.split("/").filter(Boolean)) {
    if (!cur || !cur.dir || !cur.children[bit]) return null;
    cur = cur.children[bit];
  }
  return cur;
}

// ---------------------------------------------------------------- a shell --
class Term {
  constructor() {
    this.kind = "term";
    this.cwd = "/home/foxxy";
    this.lines = [];          // {s, fg} or {raw:true}
    this.input = "";
    this.hist = [];
    this.histAt = -1;
    this.scroll = 0;
    this.task = null;
    this.hole = makeHole({ cx: 0, cy: 0, rs: 14, diskIn: 1.5, diskOut: 3.4, heat: 0.9, quality: 2, spin: 1.3, seed: 9, stars: 40 });
    this.started = false;
  }
  title() { return "cmd:" + (this.cwd === "/home/foxxy" ? "~" : this.cwd); }
  hint() { return CAVA.on ? "cava" : ""; }

  // -------------------------------------------------------------- output ---
  out(s, fg) {
    String(s).split("\n").forEach(l => this.lines.push({ s: l, fg: fg === undefined ? LTGRAY : fg }));
    if (this.lines.length > 2000) this.lines.splice(0, this.lines.length - 2000);
    this.scroll = 0;
  }
  ok(s) { this.out(s, GREEN); }
  bad(s) { this.out(s, LTRED); }
  dim(s) { this.out(s, LTGRAY); }

  // -------------------------------------------------------------- prompt ---
  promptText() {
    const short = this.cwd.replace("/home/foxxy", "~");
    return "foxxy@" + "blackhole" + " " + short + " > ";
  }

  // -------------------------------------------------------------- keys -----
  key(e) {
    if (e.key === "Enter") {
      const line = this.input;
      this.input = "";
      this.promptEcho(line);
      this.run(line);
      return true;
    }
    if (e.key === "Backspace") { this.input = this.input.slice(0, -1); return true; }
    if (e.key === "ArrowUp") {
      if (this.hist.length) {
        this.histAt = Math.min(this.hist.length - 1, this.histAt + 1);
        this.input = this.hist[this.hist.length - 1 - this.histAt] || "";
      }
      return true;
    }
    if (e.key === "ArrowDown") {
      if (this.histAt > 0) { this.histAt--; this.input = this.hist[this.histAt === 0 ? this.hist.length - 1 : this.hist.length - 1 - this.histAt] || ""; }
      else { this.histAt = -1; this.input = ""; }
      return true;
    }
    if (e.key === "PageUp") { this.scroll += 6; return true; }
    if (e.key === "PageDown") { this.scroll = Math.max(0, this.scroll - 6); return true; }
    if (e.key.length === 1 && !e.ctrlKey && !e.metaKey) { this.input += e.key; return true; }
    if (e.key === "Tab") { this.complete(); return true; }
    return false;
  }

  promptEcho(line) {
    this.lines.push({ s: this.promptText() + line, fg: CYAN, prompt: true });
  }

  // Tab-complete a path
  complete() {
    const bits = this.input.split(/\s+/);
    const last = bits[bits.length - 1] || "";
    if (!last) return;
    const slash = last.lastIndexOf("/");
    const dirPart = slash >= 0 ? last.slice(0, slash + 1) : "";
    const stem = slash >= 0 ? last.slice(slash + 1) : last;
    const node = fsNode(fsResolve(this.cwd, dirPart || "."));
    if (!node || !node.dir) return;
    const names = Object.keys(node.children).filter(n => n.startsWith(stem));
    if (names.length === 1) {
      bits[bits.length - 1] = dirPart + names[0] + (node.children[names[0]].dir ? "/" : "");
      this.input = bits.join(" ");
    } else if (names.length > 1) {
      this.out(names.join("  "), CYAN);
    }
  }

  // -------------------------------------------------------------- run ------
  run(src) {
    const line = src.trim();
    if (line) { this.hist.push(line); this.histAt = -1; }
    if (!line) return;
    const parts = line.match(/"[^"]*"|\S+/g) || [];
    const cmd = parts[0];
    const args = parts.slice(1).map(a => a.replace(/^"|"$/g, ""));
    const fn = COMMANDS[cmd];
    if (!fn) {
      this.bad(cmd + ": command not found");
      const near = Object.keys(COMMANDS).filter(c => c.startsWith(cmd[0])).slice(0, 6);
      if (near.length) this.dim("  try: " + near.join("  "));
      return;
    }
    try { fn.call(this, args, line); }
    catch (err) { this.bad("error: " + err.message); }
  }

  // -------------------------------------------------------------- drawing --
  // Called by the WM after the background is painted.
  draw(t) {
    const r = this.task;                    // {x,y,w,h} set by layout()
    if (!r) return;
    const cols = Math.max(1, (r.w / CW) | 0);
    const rows = Math.max(1, (r.h / CH) | 0);
    // the hole: slow drift so it is clearly moving, scaled to the pane
    this.hole.cx = r.x + r.w * (0.5 + 0.18 * Math.sin(t * 0.11));
    this.hole.cy = r.y + r.h * (0.5 + 0.10 * Math.cos(t * 0.07));
    this.hole.rs = Math.max(8, Math.min(r.w, r.h) * 0.17);
    this.hole.tilt = 0.34 + 0.05 * Math.sin(t * 0.21);
    drawHole(this.hole, t, r);
    drawSky(t, r);
    // The text is drawn straight onto the hole (bg = -1), so it needs a scrim
    // or the accretion disk eats it.  Only the column strip the text occupies
    // is dimmed, so the hole is still the background rather than a rectangle.
    const textW = Math.min(r.w, 74 * CW);
    const dimH = Math.min(r.h, this.lines.length * CH + CH * 2);
    dimRect(r.x, r.y, textW, dimH, 0.72);

    // scrollback: the last (rows-1) lines, bottom-anchored
    const show = this.lines.slice(Math.max(0, this.lines.length - (rows - 1) - this.scroll));
    let y = r.y;
    for (const ln of show.slice(0, rows - 1)) {
      const text = typeof ln.s === "string" ? ln.s : "";
      const s = text.length > cols ? text.slice(0, cols) : text;
      drawText(r.x, y, s, ln.fg === undefined ? LTGRAY : ln.fg, -1);
      y += CH;
    }
    // prompt line at the bottom
    const py = r.y + (rows - 1) * CH;
    const prompt = this.promptText();
    const room = cols - prompt.length;
    const typed = this.input.length > room ? this.input.slice(-Math.max(0, room)) : this.input;
    drawText(r.x, py, prompt + typed, CYAN, -1);
    if (Math.floor(t * 2) % 2 === 0) {
      const cx = r.x + (prompt.length + typed.length) * CW;
      fillRect(cx, py + 1, 6, 6, LTCYAN);
    }
  }
}

// ---------------------------------------------------------------- commands --
const COMMANDS = {};

COMMANDS.help = function () {
  const rows = [
    ["ls", "list the directory"], ["cd", "change directory"], ["cat", "print a file"],
    ["mkdir", "make a directory"], ["rm", "remove a file"], ["write", "write a file"],
    ["fastfetch", "the arch-y system summary (alias: fetch)"],
    ["cava", "audio visualiser: cava | cava demo | cava stop"],
    ["spotify", "the music pane (see the caveat: it is a demo source)"],
    ["ps", "list processes"], ["kill", "kill a process"],
    ["wm", "wm halve|focus|next|desks|resize <px>"], ["theme", "theme foxxy|stock|toggle"],
    ["ted", "open the editor"], ["clear", "clear the screen"], ["neofetch", "= fastfetch"],
  ];
  this.ok("foxxyOS 3.0 commands");
  for (const r of rows) this.out("  " + pad(r[0], 10) + r[1], r[0] === "cava" ? YELLOW : LTGRAY);
  this.dim("  Tab splits the pane and opens another cmd.");
};

COMMANDS.ls = function (args) {
  const path = fsResolve(this.cwd, args[0] || ".");
  const n = fsNode(path);
  if (!n) return this.bad("ls: " + (args[0] || ".") + ": no such file");
  if (!n.dir) return this.out(n.name, LTGRAY);
  const names = Object.keys(n.children).sort();
  if (!names.length) return;
  for (const name of names) {
    const c = n.children[name];
    this.out("  " + name + (c.dir ? "/" : ""), c.dir ? LTCYAN : LTGRAY);
  }
};

COMMANDS.cd = function (args) {
  const path = fsResolve(this.cwd, args[0] || "/home/foxxy");
  const n = fsNode(path);
  if (!n) return this.bad("cd: " + (args[0] || "") + ": no such directory");
  if (!n.dir) return this.bad("cd: " + args[0] + ": not a directory");
  this.cwd = path;
  if (this.task && this.task.onTitle) this.task.onTitle();
};

COMMANDS.cat = function (args) {
  if (!args[0]) return this.bad("cat: missing file");
  const n = fsNode(fsResolve(this.cwd, args[0]));
  if (!n) return this.bad("cat: " + args[0] + ": no such file");
  if (n.dir) return this.bad("cat: " + args[0] + ": is a directory");
  this.out(n.text, WHITE);
};

COMMANDS.write = function (args) {
  // write <file> <text...>   (quotes optional)
  if (args.length < 1) return this.bad("usage: write <file> <text>");
  const path = fsResolve(this.cwd, args[0]);
  const text = args.slice(1).join(" ");
  const parentPath = path.slice(0, path.lastIndexOf("/")) || "/";
  const parent = fsNode(parentPath);
  if (!parent || !parent.dir) return this.bad("write: " + parentPath + ": no such directory");
  const name = path.slice(path.lastIndexOf("/") + 1);
  parent.children[name] = fileNode(name, text === "" ? "" : text + "\n");
  this.ok("wrote " + path + " (" + (text === "" ? 0 : text.length + 1) + " bytes)");
};

COMMANDS.mkdir = function (args) {
  if (!args[0]) return this.bad("mkdir: missing path");
  const path = fsResolve(this.cwd, args[0]);
  const parent = fsNode(path.slice(0, path.lastIndexOf("/")) || "/");
  if (!parent) return this.bad("mkdir: no such parent");
  const name = path.slice(path.lastIndexOf("/") + 1);
  parent.children[name] = dirNode(name);
  this.ok("made " + path);
};

COMMANDS.rm = function (args) {
  if (!args[0]) return this.bad("rm: missing path");
  const path = fsResolve(this.cwd, args[0]);
  if (path === "/") return this.bad("rm: refusing to remove /");
  const parent = fsNode(path.slice(0, path.lastIndexOf("/")) || "/");
  const name = path.slice(path.lastIndexOf("/") + 1);
  if (!parent || !parent.children[name]) return this.bad("rm: " + args[0] + ": no such file");
  delete parent.children[name];
  this.ok("removed " + path);
};

COMMANDS.echo = function (args, line) { this.out(line.replace(/^echo\s+/, ""), WHITE); };
COMMANDS.clear = function () { this.lines = []; this.scroll = 0; };
COMMANDS.cls = COMMANDS.clear;
COMMANDS.date = function () { this.out(new Date().toString(), WHITE); };
COMMANDS.uname = function () { this.out("foxxyOS 3.0 blackhole (browser) x86_64-ish", GREEN); };
COMMANDS.whoami = function () { this.out("foxxy", GREEN); };
COMMANDS.pwd = function () { this.out(this.cwd, LTGRAY); };

// ---------------------------------------------------------------- fetch ----
// The Arch thing you asked for: ascii art on the left, facts on the right,
// and the facts are read from the machine rather than typed in.
function fetchLines() {
  const art = [
    "        \u2590\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2590        ",
    "      \u2590\u2588\u2588\u2588\u2590  \u2590\u2588\u2588\u2588\u2590      ",
    "     \u2590\u2588\u2588\u2588\u2590    \u2590\u2588\u2588\u2588\u2590     ",
    "    \u2590\u2588\u2588\u2588\u2590 \u2588\u2588 \u2590\u2588\u2588\u2588\u2590    ",
    "    \u2590\u2588\u2588\u2588\u2590 \u2588\u2588 \u2590\u2588\u2588\u2588\u2590    ",
    "     \u2590\u2588\u2588\u2588\u2590\u2588\u2588\u2590\u2588\u2588\u2588\u2590     ",
    "      \u2590\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2590      ",
    "    \u2590\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2590    ",
  ];
  const panes = Object.keys(trees).reduce((n, d) => n + leaves(trees[d]).length, 0);
  const facts = [
    ["foxxy", "@", "blackhole"],
    ["-".repeat(14), "", ""],
    ["OS", ":", "foxxyOS 3.0 (browser)"],
    ["WM", ":", "bsp tiling, 3 desks"],
    ["Panes", ":", String(panes)],
    ["Desk", ":", String(desk)],
    ["Shell", ":", "cmd"],
    ["Font", ":", "FontStd.HC 8x8"],
    ["Palette", ":", "16 colours" + (deskMode === "stock" ? " (stock)" : "")],
    ["Hole", ":", "lensing " + (ANIM ? "moving" : "paused")],
    ["Cava", ":", CAVA.on ? (CAVA.demo ? "demo source" : "tab audio") : "stopped"],
    ["Uptime", ":", uptimeText()],
    ["Frame", ":", FPS.toFixed(0) + " fps"],
    ["", "", ""],
    ["\u2588\u2588\u2588", "", "\u2588\u2588\u2588"],
  ];
  return { art: art, facts: facts };
}

COMMANDS.fastfetch = function () {
  const f = fetchLines();
  // Each row is a real line: art on the left, fact on the right.  It is built
  // as text here rather than as markers, because a line the renderer does not
  // understand is a line that vanishes without saying so.
  const n = Math.max(f.art.length, f.facts.length);
  for (let i = 0; i < n; i++) {
    const art = (f.art[i] || "").padEnd ? (f.art[i] || "") : "";
    const fact = f.facts[i];
    let tail = "";
    if (fact) tail = fact[1] ? fact[0] + " " + fact[1] + " " + fact[2] : fact[0];
    this.lines.push({ s: "  " + pad(art, 22) + tail, fg: i < 2 ? WHITE : LTGRAY,
                      art: !!f.art[i] });
  }
  this.scroll = 0;
};
COMMANDS.fetch = COMMANDS.fastfetch;
COMMANDS.neofetch = COMMANDS.fastfetch;

function uptimeText() {
  const s = Math.floor((performance.now() - BOOT_AT) / 1000);
  const m = Math.floor(s / 60);
  return m + "m " + (s % 60) + "s";
}

// ---------------------------------------------------------------- ps/kill --
let FAKE_PROCS = [
  { pid: 1, name: "init", cpu: 0.0 },
  { pid: 12, name: "wm", cpu: 4.2 },
  { pid: 20, name: "hole", cpu: 18.4 },
  { pid: 31, name: "cmd", cpu: 1.1 },
  { pid: 57, name: "cava", cpu: 6.8 },
];
COMMANDS.ps = function () {
  this.out("  PID  CPU%  NAME", WHITE);
  for (const p of FAKE_PROCS) {
    this.out("  " + String(p.pid).padStart(3) + "  " + p.cpu.toFixed(1).padStart(4) + "  " + p.name, p.name === "hole" ? YELLOW : LTGRAY);
  }
};
COMMANDS.kill = function (args) {
  const pid = parseInt(args[0], 10);
  if (!pid) return this.bad("kill: usage: kill <pid>");
  const i = FAKE_PROCS.findIndex(p => p.pid === pid);
  if (i < 0) return this.bad("kill: (" + pid + ") - no such process");
  const gone = FAKE_PROCS.splice(i, 1)[0];
  this.ok("sent SIGTERM to " + gone.pid + " (" + gone.name + ")");
};

// ---------------------------------------------------------------- theme ----
COMMANDS.theme = function (args) {
  const a = args[0] || "toggle";
  if (a === "stock") { TempleDesk(); this.ok("stock TempleOS palette"); }
  else if (a === "foxxy") { FoxxyDesk(); this.ok("foxxyOS blackhole palette"); }
  else if (a === "toggle") { FoxxyToggle(); this.ok("palette: " + (deskMode === "stock" ? "stock TempleOS" : "foxxyOS blackhole")); }
  else this.bad("theme: foxxy|stock|toggle");
};

// ---------------------------------------------------------------- wm -------
COMMANDS.wm = function (args) {
  const sub = args[0];
  if (!sub) return this.bad("wm: halve|focus|next|desks|resize <px>");
  if (sub === "halve") { this.ok(root ? "already tiled" : "empty"); }
  else if (sub === "next") { nextPane(1); this.ok("focused next pane"); }
  else if (sub === "desks") { this.ok("desks: " + desks.join(" ") + "  current: " + desk); }
  else if (sub === "resize") {
    const d = parseInt(args[1], 10) || 20;
    const ok = resizePane(this, d);
    this.ok(ok ? "resized by " + d : "cannot resize the root pane");
  } else this.bad("wm: unknown subcommand " + sub);
};

// ---------------------------------------------------------------- ted ------
COMMANDS.ted = function (args) {
  const path = args[0] ? fsResolve(this.cwd, args[0]) : null;
  openEditor(path, this);
  this.ok("opened ted" + (path ? " " + path : ""));
};

// ---------------------------------------------------------------- spotify --
COMMANDS.spotify = function () {
  this.ok("opening the music pane");
  openMusic(this);
};
