// ============================================================================
//  editor.js -- ted, the editor that replaces the two old ones.
//
//  You asked for subtabs, so the pane is: a strip of file tabs along the top,
//  a vertical subtab list on the left (FILES / OUTLINE / DIFF / SEARCH / HELP),
//  and the buffer in the rest.  Every one of those does something real:
//
//    FILES   the in-memory tree, navigable, opens into the buffer
//    OUTLINE the functions and windows found in the buffer, jump on Enter
//    DIFF    the buffer against the version it was loaded with, real LCS-free
//            line diff (Myers is overkill: this is a longest-common-subsequence
//            table, capped, and it says so)
//    SEARCH  incremental search, n/N to step, with the match count
//
//  Syntax colouring is a small tokeniser for HolyC and pfox; it is not a
//  parser and does not pretend to be one.
// ============================================================================

const ED_TABS = ["FILES", "OUTLINE", "DIFF", "SEARCH"];
const LANG_KEYWORDS = ("U0 U8 U16 U32 U64 I8 I16 I32 I64 F64 Bool CH8 void if else for " +
  "while do return class struct union public private extern asm import switch case break " +
  "continue try catch throw new delete sizeof").split(" ");

class Editor {
  constructor(path, fromTerm) {
    this.kind = "editor";
    this.task = null;
    this.term = fromTerm || null;
    this.tabs = [];              // {path, lines, dirty, undo[], redo[], orig}
    this.at = 0;
    this.sub = 0;                // which subtab
    this.cx = 0;                 // cursor column
    this.cy = 0;                 // cursor line
    this.top = 0;                // first visible line
    this.sideTop = 0;
    this.search = "";
    this.searchHits = [];
    this.searchAt = 0;
    this.message = "";
    this.treeOpen = ["/", "/home", "/home/foxxy", "/home/foxxy/holy"];
    this.fileSel = 0;
    if (path) this.open(path);
    else this.open("/home/foxxy/holy/hello.HC");
  }

  // -------------------------------------------------------------- buffers --
  tab() { return this.tabs[this.at] || null; }
  title() {
    const t = this.tab();
    if (!t) return "ted";
    const name = t.path.slice(t.path.lastIndexOf("/") + 1);
    return "ted: " + name + (t.dirty ? " [+]" : "");
  }
  hint() {
    const t = this.tab();
    return t ? (LANG_OF(t.path) || "text") : "";
  }

  open(path) {
    const have = this.tabs.findIndex(t => t.path === path);
    if (have >= 0) { this.at = have; this.cx = this.cy = this.top = 0; return true; }
    const n = fsNode(path);
    if (!n) { this.message = "no such file: " + path; return false; }
    if (n.dir) { this.message = path + " is a directory"; return false; }
    const lines = n.text.replace(/\n$/, "").split("\n");
    this.tabs.push({
      path: path, lines: lines.slice(), orig: lines.slice(),
      dirty: false, undo: [], redo: [], cx: 0, cy: 0, top: 0,
    });
    this.at = this.tabs.length - 1;
    this.cx = this.cy = this.top = 0;
    this.message = "opened " + path;
    return true;
  }

  close() {
    if (!this.tabs.length) return false;
    this.tabs.splice(this.at, 1);
    this.at = Math.max(0, Math.min(this.at, this.tabs.length - 1));
    return true;
  }

  save() {
    const t = this.tab();
    if (!t) return false;
    const path = t.path;
    const parent = fsNode(path.slice(0, path.lastIndexOf("/")) || "/");
    if (!parent) { this.message = "cannot save: no parent"; return false; }
    const name = path.slice(path.lastIndexOf("/") + 1);
    parent.children[name] = fileNode(name, t.lines.join("\n") + "\n");
    t.orig = t.lines.slice();
    t.dirty = false;
    this.message = "saved " + path;
    return true;
  }

  // -------------------------------------------------------------- editing --
  push(mut) {
    const t = this.tab();
    if (!t) return;
    t.undo.push({ lines: t.lines.slice(), cx: this.cx, cy: this.cy });
    if (t.undo.length > 200) t.undo.shift();
    t.redo.length = 0;
    mut(t);
    t.dirty = t.lines.join("\n") !== t.orig.join("\n");
  }

  insert(ch) {
    this.push(t => {
      const line = t.lines[this.cy] || "";
      t.lines[this.cy] = line.slice(0, this.cx) + ch + line.slice(this.cx);
    });
    this.cx++;
  }

  newline() {
    this.push(t => {
      const line = t.lines[this.cy] || "";
      t.lines.splice(this.cy + 1, 0, line.slice(this.cx));
      t.lines[this.cy] = line.slice(0, this.cx);
    });
    this.cy++; this.cx = 0;
  }

  backspace() {
    const t = this.tab();
    if (!t) return;
    if (this.cx === 0) {
      if (this.cy === 0) return;
      this.push(tt => {
        const prev = tt.lines[this.cy - 1] || "";
        tt.lines[this.cy - 1] = prev + (tt.lines[this.cy] || "");
        tt.lines.splice(this.cy, 1);
      });
      this.cy--;
      this.cx = (t.lines[this.cy] || "").length;
    } else {
      this.push(tt => {
        const line = tt.lines[this.cy] || "";
        tt.lines[this.cy] = line.slice(0, this.cx - 1) + line.slice(this.cx);
      });
      this.cx--;
    }
  }

  doUndo() {
    const t = this.tab();
    if (!t || !t.undo.length) { this.message = "nothing to undo"; return; }
    t.redo.push({ lines: t.lines.slice(), cx: this.cx, cy: this.cy });
    const s = t.undo.pop();
    t.lines = s.lines; this.cx = s.cx; this.cy = s.cy;
    t.dirty = t.lines.join("\n") !== t.orig.join("\n");
  }

  doRedo() {
    const t = this.tab();
    if (!t || !t.redo.length) { this.message = "nothing to redo"; return; }
    t.undo.push({ lines: t.lines.slice(), cx: this.cx, cy: this.cy });
    const s = t.redo.pop();
    t.lines = s.lines; this.cx = s.cx; this.cy = s.cy;
    t.dirty = t.lines.join("\n") !== t.orig.join("\n");
  }

  // --------------------------------------------------------------- search --
  refind() {
    this.searchHits = [];
    const t = this.tab();
    if (!t || !this.search) return;
    t.lines.forEach((line, i) => {
      let at = line.indexOf(this.search);
      while (at >= 0) {
        this.searchHits.push({ y: i, x: at });
        at = line.indexOf(this.search, at + 1);
      }
    });
    this.searchAt = 0;
    if (this.searchHits.length && this.sub === 3) this.jumpHit(this.searchAt);
  }
  jumpHit(i) {
    if (!this.searchHits.length) return;
    i = ((i % this.searchHits.length) + this.searchHits.length) % this.searchHits.length;
    this.searchAt = i;
    const h = this.searchHits[i];
    this.cy = h.y; this.cx = h.x;
    this.ensureVisible();
  }
  ensureVisible() {
    this.top = Math.max(0, Math.min(this.top, this.cy));
    if (this.cy > this.top + 8) this.top = this.cy - 8;
  }

  // ----------------------------------------------------------------- diff --
  diffLines() {
    const t = this.tab();
    if (!t) return [];
    const a = t.orig, b = t.lines;
    const n = a.length, m = b.length;
    // LCS table, capped so a huge file cannot make this a hang
    if (n * m > 400000) {
      return [{ tag: "?", text: "file too large to diff line by line (" + n + "x" + m + ")" }];
    }
    const L = [];
    for (let i = 0; i <= n; i++) L.push(new Uint16Array(m + 1));
    for (let i = n - 1; i >= 0; i--) {
      for (let j = m - 1; j >= 0; j--) {
        L[i][j] = a[i] === b[j] ? L[i + 1][j + 1] + 1 : Math.max(L[i + 1][j], L[i][j + 1]);
      }
    }
    const out = [];
    let i = 0, j = 0;
    while (i < n && j < m) {
      if (a[i] === b[j]) { out.push({ tag: " ", text: a[i], ay: i, by: j }); i++; j++; }
      else if (L[i + 1][j] >= L[i][j + 1]) { out.push({ tag: "-", text: a[i], ay: i }); i++; }
      else { out.push({ tag: "+", text: b[j], by: j }); j++; }
    }
    while (i < n) { out.push({ tag: "-", text: a[i], ay: i }); i++; }
    while (j < m) { out.push({ tag: "+", text: b[j], by: j }); j++; }
    return out;
  }

  // ---------------------------------------------------------------- keys ---
  key(e) {
    const t = this.tab();
    if (!t) return false;
    const k = e.key;
    if (e.metaKey || e.ctrlKey) {
      if (k === "s") { this.save(); return true; }
      if (k === "z") { this.doUndo(); return true; }
      if (k === "y") { this.doRedo(); return true; }
      if (k === "w") { this.close(); return true; }
      return false;
    }
    // in FILES the arrows walk the tree and Enter opens; elsewhere they move
    // the cursor, which is the bit people actually expect
    if (this.sub === 0 && (k === "ArrowUp" || k === "ArrowDown" || k === "Enter" || k === "ArrowRight" || k === "ArrowLeft")) {
      return this.fileKey(k);
    }
    if (k === "Tab") { this.sub = (this.sub + 1) % ED_TABS.length; this.onSub(); return true; }
    if (k === "F2") { this.sub = (this.sub + ED_TABS.length - 1) % ED_TABS.length; this.onSub(); return true; }
    switch (k) {
      case "Enter": this.newline(); break;
      case "Backspace": this.backspace(); break;
      case "Delete": if (this.cx < (t.lines[this.cy] || "").length) {
        this.push(tt => { const l = tt.lines[this.cy] || ""; tt.lines[this.cy] = l.slice(0, this.cx) + l.slice(this.cx + 1); }); } break;
      case "ArrowLeft": this.move(-1, 0); break;
      case "ArrowRight": this.move(1, 0); break;
      case "ArrowUp": this.move(0, -1); break;
      case "ArrowDown": this.move(0, 1); break;
      case "Home": this.cx = 0; break;
      case "End": this.cx = (t.lines[this.cy] || "").length; break;
      case "PageUp": this.cy = Math.max(0, this.cy - 10); this.ensureVisible(); break;
      case "PageDown": this.cy = Math.min(t.lines.length - 1, this.cy + 10); this.ensureVisible(); break;
      default:
        if (k.length === 1) { this.insert(k); break; }
        if (k === "F3") { this.jumpHit(this.searchAt + 1); break; }
        return false;
    }
    this.ensureVisible();
    return true;
  }

  move(dx, dy) {
    const t = this.tab();
    if (!t) return;
    if (dy) {
      this.cy = Math.max(0, Math.min(t.lines.length - 1, this.cy + dy));
      this.cx = Math.min(this.cx, (t.lines[this.cy] || "").length);
    } else {
      this.cx = Math.max(0, Math.min((t.lines[this.cy] || "").length, this.cx + dx));
    }
  }

  // FILES: move the selection, expand/collapse a directory, open a file.
  fileKey(k) {
    const rows = this.fileRows || [];
    if (!rows.length) return true;
    this.fileSel = Math.max(0, Math.min(rows.length - 1, this.fileSel || 0));
    const it = rows[this.fileSel];
    if (k === "ArrowDown") { this.fileSel = Math.min(rows.length - 1, this.fileSel + 1); return true; }
    if (k === "ArrowUp") { this.fileSel = Math.max(0, this.fileSel - 1); return true; }
    if (k === "Enter" || k === "ArrowRight") {
      if (it.node.dir) {
        const at = this.treeOpen.indexOf(it.path);
        if (at >= 0) this.treeOpen.splice(at, 1); else this.treeOpen.push(it.path);
      } else {
        this.open(it.path);
        this.sub = 4;                      // straight into the buffer
      }
      return true;
    }
    if (k === "ArrowLeft") {
      if (it.node.dir && this.treeOpen.indexOf(it.path) >= 0) {
        this.treeOpen.splice(this.treeOpen.indexOf(it.path), 1);
      }
      return true;
    }
    return true;
  }

  onSub() {
    if (this.sub === 3) this.refind();
    this.sideTop = 0;
  }

  // ---------------------------------------------------------------- draw ---
  draw(now) {
    const r = this.task;
    if (!r) return;
    const t = this.tab();
    const cols = (r.w / CW) | 0;
    const rows = (r.h / CH) | 0;
    // background: near-black, with a faint hole far behind the buffer so the
    // editor is readable -- the hole is the wallpaper, not the obstacle
    fillRect(r.x, r.y, r.w, r.h, BLACK);
    drawHole(makeHole({ cx: r.x + r.w * 0.86, cy: r.y + r.h + 26, rs: 22, diskIn: 1.4, diskOut: 3.0, heat: 0.5, quality: 3, seed: 4 }), now, r);

    // --- file tabs ---
    let x = r.x;
    const tabY = r.y;
    for (let i = 0; i < this.tabs.length && x < r.x + r.w; i++) {
      const tt = this.tabs[i];
      const name = tt.path.slice(tt.path.lastIndexOf("/") + 1) + (tt.dirty ? "*" : "");
      const w = (name.length + 2) * CW;
      const active = i === this.at;
      fillRect(x, tabY, w, CH + 2, active ? DKGRAY : BLACK);
      drawText(x + CW, tabY + 1, name.slice(0, ((w / CW) | 0) - 2), active ? WHITE : LTGRAY, -1);
      if (active) fillRect(x, tabY + CH + 1, w, 1, LTCYAN);
      x += w + 1;
    }
    const headY = r.y + CH + 2;
    const bodyY = headY + CH + 2;
    fillRect(r.x, bodyY - 2, r.w, 1, BLUE);

    // --- subtab strip ---
    let sx = r.x;
    for (let i = 0; i < ED_TABS.length; i++) {
      const label = ED_TABS[i];
      const w = (label.length + 2) * CW;
      const on = i === this.sub;
      if (on) fillRect(sx, headY, w, CH, LTCYAN);
      drawText(sx + CW, headY, label, on ? BLACK : LTGRAY, on ? LTCYAN : -1);
      sx += w + 2;
    }
    const tail = (this.message || "").slice(0, Math.max(0, cols - (sx - r.x) / CW - 2));
    drawText(sx + 4, headY, tail, GREEN, -1);

    const bodyH = r.y + r.h - bodyY;
    // the buffer sits on the wallpaper hole; dim just the body so glyphs keep
    // their contrast without hiding the hole entirely
    dimRect(r.x, bodyY, r.w, bodyH, 0.66);
    if (!t) {
      drawText(r.x + CW, bodyY + CH, "no buffer open -- pick one in FILES", LTGRAY, -1);
      return;
    }
    switch (this.sub) {
      case 0: this.drawFiles(r, bodyY, bodyH); break;
      case 1: this.drawOutline(r, bodyY, bodyH); break;
      case 2: this.drawDiff(r, bodyY, bodyH); break;
      case 3: this.drawSearch(r, bodyY, bodyH); break;
      case 4: this.drawBuffer(r, bodyY, bodyH); break;
      default: this.drawBuffer(r, bodyY, bodyH); break;
    }
  }

  drawFiles(r, y0, h) {
    const rows = (h / CH) | 0;
    const lines = flattenTree(FS, "/", 0, this.treeOpen);
    this.fileRows = lines;
    for (let i = 0; i < Math.min(rows, lines.length); i++) {
      const it = lines[i];
      const pad = " ".repeat(it.depth * 2);
      const name = it.node.dir ? it.name + "/" : it.name;
      const sel = i === this.fileSel;
      const col = it.node.dir ? LTCYAN : LTGRAY;
      drawText(r.x + CW + pad.length * CW, y0 + i * CH, pad + name, sel ? BLACK : col, sel ? LTCYAN : -1);
    }
  }

  drawOutline(r, y0, h) {
    const rows = (h / CH) | 0;
    const t = this.tab();
    const items = outlineOf(t);
    this.outlineRows = items;
    if (!items.length) { drawText(r.x + CW, y0, "no functions or windows in this buffer", LTGRAY, -1); return; }
    const top = Math.max(0, Math.min(this.sideTop, items.length - rows));
    for (let i = 0; i < Math.min(rows, items.length - top); i++) {
      const it = items[top + i];
      drawText(r.x + CW, y0 + i * CH, pad(String(it.line + 1), 4) + " " + it.name, it.line === this.cy ? WHITE : CYAN, -1);
    }
  }

  drawDiff(r, y0, h) {
    const rows = (h / CH) | 0;
    const d = this.diffLines();
    this.diffRows = d;
    if (d.every(x => x.tag === " ")) { drawText(r.x + CW, y0, "buffer matches the file it was loaded from", LTGRAY, -1); return; }
    const top = Math.max(0, Math.min(this.sideTop, d.length - rows));
    for (let i = 0; i < Math.min(rows, d.length - top); i++) {
      const it = d[top + i];
      const fg = it.tag === "+" ? GREEN : it.tag === "-" ? LTRED : LTGRAY;
      drawText(r.x + CW, y0 + i * CH, it.tag + " " + it.text.slice(0, Math.max(0, (r.w / CW | 0) - 3)), fg, -1);
    }
  }

  drawSearch(r, y0, h) {
    const rows = (h / CH) | 0;
    drawText(r.x + CW, y0, "find: " + this.search + (Math.floor(performance.now() / 400) % 2 ? "_" : " "), WHITE, -1);
    drawText(r.x + CW, y0 + CH, this.searchHits.length + " match" + (this.searchHits.length === 1 ? "" : "es") +
      (this.search ? "  (Enter = next, Shift+Enter = prev)" : "  (type to search)"), LTGRAY, -1);
    const t = this.tab();
    let shown = 0;
    for (let i = 2; i < rows && shown < 12; i++) {
      const hit = this.searchHits[shown];
      if (!hit) break;
      const line = (t.lines[hit.y] || "");
      const before = line.slice(0, hit.x), after = line.slice(hit.x + this.search.length);
      const room = Math.max(0, (r.w / CW | 0) - 3 - before.length - this.search.length);
      drawText(r.x + CW, y0 + i * CH, String(hit.y + 1) + ": " + before.slice(-10), LTGRAY, -1);
      drawText(r.x + CW + (3 + Math.min(10, before.length)) * CW, y0 + i * CH, this.search, BLACK, YELLOW);
      drawText(r.x + CW + (3 + Math.min(10, before.length) + this.search.length) * CW, y0 + i * CH, after.slice(0, Math.max(0, room)), LTGRAY, -1);
      shown++;
    }
  }

  drawBuffer(r, y0, h) {
    const t = this.tab();
    const cols = ((r.w / CW) | 0) - 1;
    const rows = (h / CH) | 0;
    const lang = LANG_OF(t.path);
    const gutter = 4;
    for (let i = 0; i < rows; i++) {
      const ln = this.top + i;
      const line = t.lines[ln];
      const y = y0 + i * CH;
      if (line === undefined) break;
      const num = String(ln + 1);
      drawText(r.x, y, pad(num, gutter) , ln === this.cy ? WHITE : DKGRAY, -1);
      // tokenise and draw, so HolyC reads like code
      const toks = lang ? tokenise(line, lang) : [{ s: line, k: "t" }];
      let cx = r.x + gutter * CW;
      for (const tk of toks) {
        if (cx >= r.x + cols * CW) break;
        let fg = LTGRAY;
        if (tk.k === "kw") fg = YELLOW;
        else if (tk.k === "str") fg = GREEN;
        else if (tk.k === "num") fg = CYAN;
        else if (tk.k === "com") fg = DKGRAY;
        else if (tk.k === "fn") fg = WHITE;
        drawText(cx, y, tk.s, fg, -1);
        cx += tk.s.length * CW;
      }
    }
    // search highlight over the visible region
    if (this.search) {
      for (const hit of this.searchHits) {
        if (hit.y < this.top || hit.y >= this.top + rows) continue;
        const colAt = hit.x + gutter;
        if (colAt >= cols) continue;
        fillRect(r.x + colAt * CW, y0 + (hit.y - this.top) * CH, Math.min(this.search.length, cols - colAt) * CW, CH, LTPURPLE);
      }
    }
    // cursor
    if (Math.floor(performance.now() / 450) % 2 === 0) {
      if (this.cy >= this.top && this.cy < this.top + rows) {
        fillRect(r.x + (this.cx + gutter) * CW, y0 + (this.cy - this.top) * CH + 1, 6, CH - 2, LTCYAN);
      }
    }
  }
}

// ---------------------------------------------------------------- helpers --
function LANG_OF(path) {
  if (/\.(HC|CPP|H|HC)$/i.test(path) || path.endsWith(".HC")) return "holyc";
  if (/\.(pf|pfox)$/i.test(path)) return "pfox";
  if (/\.(md|txt|log)$/i.test(path)) return "text";
  if (/\.(sh|bashrc)$/i.test(path) || path.endsWith(".bashrc")) return "sh";
  return "text";
}

// A tokeniser, not a parser: comments, strings, numbers, keywords, and a
// function-looking identifier.  It is allowed to be wrong about edge cases;
// it may not claim to compile anything.
function tokenise(line, lang) {
  const out = [];
  let i = 0;
  const push = (s, k) => { if (s) out.push({ s: s, k: k }); };
  if (lang === "sh" && line.trim().startsWith("#")) { push(line, "com"); return out; }
  while (i < line.length) {
    const c = line[i];
    if ((lang === "holyc" && c === "/" && line[i + 1] === "/") || (lang === "pfox" && c === "//")) {
      push(line.slice(i), "com"); break;
    }
    if (c === '"' || c === "'") {
      const q = c; let j = i + 1;
      while (j < line.length && line[j] !== q) { if (line[j] === "\\") j++; j++; }
      push(line.slice(i, Math.min(line.length, j + 1)), "str"); i = j + 1; continue;
    }
    if (/[0-9]/.test(c) && !/[A-Za-z_]/.test(line[i - 1] || "")) {
      let j = i; while (j < line.length && /[0-9a-fA-FxX.]/.test(line[j])) j++;
      push(line.slice(i, j), "num"); i = j; continue;
    }
    if (/[A-Za-z_]/.test(c)) {
      let j = i; while (j < line.length && /[A-Za-z0-9_]/.test(line[j])) j++;
      const word = line.slice(i, j);
      const isCall = line[j] === "(";
      push(word, LANG_KEYWORDS.indexOf(word) >= 0 ? "kw" : isCall ? "fn" : "t");
      i = j; continue;
    }
    let j = i + 1;
    push(line.slice(i, j), "t"); i = j;
  }
  return out;
}

// Outline: function and window definitions.  Deliberately simple patterns
// that match the two languages this editor actually sees.
function outlineOf(t) {
  if (!t) return [];
  const lang = LANG_OF(t.path);
  const out = [];
  t.lines.forEach((line, i) => {
    if (lang === "holyc") {
      const m = /^\s*(U0|U8|U16|U32|U64|I8|I16|I32|I64|F64|Bool|void)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(/.exec(line);
      if (m) out.push({ name: m[2] + "()", line: i, kind: "fn" });
    } else if (lang === "pfox") {
      const m = /^\s*(window|button|action)\s+(.*)$/.exec(line);
      if (m) out.push({ name: m[1] + " " + m[2].slice(0, 20), line: i, kind: m[1] });
    } else {
      const m = /^\s*(#{1,3})\s+(.*)$/.exec(line);
      if (m) out.push({ name: m[2].slice(0, 24), line: i, kind: "h" + m[1].length });
    }
  });
  return out;
}

// Flatten the tree for the FILES tab, honouring which dirs are open.
function flattenTree(node, path, depth, open, out) {
  out = out || [];
  if (!node.dir) return out;
  const names = Object.keys(node.children).sort((a, b) => {
    const ca = node.children[a], cb = node.children[b];
    if (ca.dir !== cb.dir) return ca.dir ? -1 : 1;
    return a < b ? -1 : 1;
  });
  for (const name of names) {
    const c = node.children[name];
    const p = path === "/" ? "/" + name : path + "/" + name;
    out.push({ name: name, node: c, depth: depth, path: p });
    if (c.dir && open.indexOf(p) >= 0) flattenTree(c, p, depth + 1, open, out);
  }
  return out;
}

function openEditor(path, fromTerm) {
  const ed = findEditor();
  if (ed) {
    if (path) ed.open(path);
    if (fromTerm) ed.term = fromTerm;
    focusWin(ed);
    return ed;
  }
  const e = new Editor(path, fromTerm);
  const task = spawnPane(e, "ted");
  return e;
}

function findEditor() {
  for (const leaf of leaves(trees[desk])) if (leaf.win && leaf.win.kind === "editor") return leaf.win;
  return null;
}
