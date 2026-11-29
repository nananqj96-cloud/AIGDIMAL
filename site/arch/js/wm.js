// ============================================================================
//  wm.js -- the tiling window manager.
//
//  You asked for one thing specifically: press Tab and another CMD appears,
//  spaced properly, two halves.  So this is a binary space partition, the way
//  i3 and dwm do it, not a set of floating windows:
//
//    - every press of Tab splits the focused pane along its longer edge and
//      spawns a new CMD in the new half,
//    - splits are exact: a is floor((W-gap)/2), b is the rest, so the panes
//      always add up to the screen with no rounding drift,
//    - clicking a pane focuses it; the borders say which has focus,
//    - the layout is a testable pure function of (tree, rect), which is why
//      there is a whole block of tests for the halves.
//
//  Desks are a 1..3 strip.  Switching desks switches the whole tree, so
//  Alt+1/2/3 are real workspaces rather than a redraw.
// ============================================================================

const GAP = 2;                 // pixels between panes
const BARH = 12;               // status bar height (12px = 1.5 cells)
const PANE_BAR = 9;            // per-pane title strip (glyph rows 0..7 + rule)

let root = null;               // BSP tree
let focusPane = null;
let desks = [1, 2, 3];
let desk = 1;
let trees = {};                // desk -> tree
let draggingPane = null, dragStart = null;

// ---------------------------------------------------------------- tree ------
// leaf:   {leaf:true, id, kind, win, rect}
// branch: {leaf:false, axis:"h"|"v", a, b, rect}
// axis "h" = children side by side (split vertically), "v" = stacked
function newBranch(axis, a, b) {
  return { leaf: false, axis: axis, a: a, b: b, rect: null };
}
function newLeaf(win) {
  return { leaf: true, id: ++nextPaneId, win: win, rect: null };
}
let nextPaneId = 0;

// The layout function.  Pure apart from writing rect onto nodes: give a node a
// rectangle and it hands out halves.  This is where "properly spaced" lives,
// so it is the part with tests.
// The one place a window learns where it is.  A pane draws from its own x/y/w/h;
// its task carries the same numbers because the title strip and the frame use
// them.  Keeping these in one function is what stops the two drifting apart --
// which is precisely the bug this replaced.
function placeWin(win, x, y, w, h) {
  if (!win) return;
  win.x = x; win.y = y; win.w = w; win.h = h;
  const t = win.task;
  if (t) { t.x = x; t.y = y; t.w = w; t.h = h; }
}

function layout(node, x, y, w, h) {
  if (!node) return;
  node.rect = { x: x, y: y, w: w, h: h };
  if (node.leaf) {
    placeWin(node.win, x, y + PANE_BAR, w, h - PANE_BAR);
    return;
  }
  if (node.axis === "h") {
    const inner = w - GAP;
    const a = Math.floor(inner / 2);
    const b = inner - a;
    layout(node.a, x, y, a, h);
    layout(node.b, x + a + GAP, y, b, h);
  } else {
    const inner = h - GAP;
    const a = Math.floor(inner / 2);
    const b = inner - a;
    layout(node.a, x, y, w, a);
    layout(node.b, x, y + a + GAP, w, b);
  }
}

function rootRect() {
  return { x: 0, y: BARH, w: SCRW, h: SCRH - BARH };
}

// Find the leaf holding a Win, and its parent branch.
function findLeaf(node, win, parent) {
  if (!node) return null;
  if (node.leaf) return node.win === win ? { node: node, parent: parent || null } : null;
  return findLeaf(node.a, win, node) || findLeaf(node.b, win, node);
}

function leaves(node, out) {
  out = out || [];
  if (!node) return out;
  if (node.leaf) { out.push(node); return out; }
  leaves(node.a, out); leaves(node.b, out);
  return out;
}

// Split the focused pane, or the largest pane if nothing is focused, and put
// `win` in the new half.  The new half is on the right/bottom, which is the
// direction the eye follows.
function splitWith(win) {
  const tree = trees[desk];
  const leaf = newLeaf(win);
  if (!tree) { trees[desk] = leaf; focusPane = leaf; relayout(); return leaf; }
  const target = focusPane && findLeaf(trees[desk], focusPane.win)
    ? findLeaf(trees[desk], focusPane.win).node
    : leaves(tree).sort((p, q) => (q.rect.w * q.rect.h) - (p.rect.w * p.rect.h))[0];
  const found = findLeaf(trees[desk], target.win);
  const parent = found.parent;
  const r = target.rect || rootRect();
  // split the long way: a wider pane splits into columns, a taller one into rows
  const axis = r.w >= r.h ? "h" : "v";
  const branch = newBranch(axis, target, leaf);
  if (!parent) {
    trees[desk] = branch;
  } else if (parent.a === target) {
    parent.a = branch;
  } else {
    parent.b = branch;
  }
  focusPane = leaf;
  relayout();
  return leaf;
}

// Remove a pane; its sibling takes the parent's place, so a closed window does
// not leave a hole in the tiling.
function removePane(win) {
  const tree = trees[desk];
  if (!tree) return;
  const found = findLeaf(tree, win);
  if (!found) return;
  if (!found.parent) { trees[desk] = null; focusPane = null; relayout(); return; }
  const p = found.parent;
  const sib = p.a === found.node ? p.b : p.a;
  // replace p with sib, wherever p lives
  const gpFound = parentOf(tree, p, null);
  if (!gpFound.parent) trees[desk] = sib;
  else if (gpFound.parent.a === p) gpFound.parent.a = sib;
  else gpFound.parent.b = sib;
  const rest = leaves(trees[desk]);
  focusPane = rest.length ? rest[0] : null;
  relayout();
}

function parentOf(node, target, parent) {
  if (!node) return { parent: parent, node: null };
  if (node === target) return { parent: parent, node: node };
  if (node.leaf) return { parent: null, node: null };
  return parentOf(node.a, target, node).node ? parentOf(node.a, target, node)
    : parentOf(node.b, target, node);
}

function relayout() {
  layoutWithRatio(trees[desk], 0, BARH, SCRW, SCRH - BARH);
}

// Pull the focused pane's crop up to be `d` pixels longer (negative = shorter)
// in its split direction.  This is mouse resize; keyboard resize uses the same
// path so both behave identically.
function resizePane(win, d, axisPref) {
  const found = findLeaf(trees[desk], win);
  if (!found || !found.parent) return false;
  const p = found.parent;
  const axis = axisPref || p.axis;
  if (p.axis !== axis) return false;
  // represent the split as a fraction of the parent's extent
  const total = p.rect[axis === "h" ? "w" : "h"] - GAP;
  const cur = found.node.rect[axis === "h" ? "w" : "h"];
  let next = cur + d;
  if (next < 40) next = 40;
  if (next > total - 40) next = total - 40;
  p.ratio = next / total;
  // re-layout from the root: the resize changes every descendant's rect
  relayout();
  return true;
}

// Honour ratio if a branch has one (after a mouse resize), else split evenly.
// layout() is kept pure-ish above for the common case; this wrapper applies
// ratios without complicating the even-split path.
function layoutWithRatio(node, x, y, w, h) {
  if (!node) return;
  node.rect = { x: x, y: y, w: w, h: h };
  if (node.leaf) {
    placeWin(node.win, x, y + PANE_BAR, w, h - PANE_BAR);
    return;
  }
  const horiz = node.axis === "h";
  const total = (horiz ? w : h) - GAP;
  const a = node.ratio === undefined ? Math.floor(total / 2) : Math.round(total * node.ratio);
  const b = total - a;
  if (horiz) {
    layoutWithRatio(node.a, x, y, a, h);
    layoutWithRatio(node.b, x + a + GAP, y, b, h);
  } else {
    layoutWithRatio(node.a, x, y, w, a);
    layoutWithRatio(node.b, x, y + a + GAP, w, b);
  }
}

// ---------------------------------------------------------------- focus -----
function paneAt(mx, my) {
  for (const leaf of leaves(trees[desk])) {
    const r = leaf.rect;
    if (r && mx >= r.x && my >= r.y && mx < r.x + r.w && my < r.y + r.h) return leaf;
  }
  return null;
}

function focusWin(win, t) {
  const found = findLeaf(trees[desk], win);
  if (found) focusPane = found.node;
  if (win && win.onFocus) win.onFocus();
  if (t) raise(t);
}

function nextPane(dir) {
  const all = leaves(trees[desk]);
  if (!all.length) return;
  let i = all.findIndex(l => focusPane && l === focusPane);
  if (i < 0) i = 0;
  const n = all.length;
  const step = dir < 0 ? -1 : 1;
  focusPane = all[(i + step + n) % n];
  if (focusPane.win && focusPane.win.task) raise(focusPane.win.task);
}

// ---------------------------------------------------------------- desks -----
function switchDesk(n) {
  if (n < 1 || n > desks.length) return false;
  desk = n;
  focusPane = leaves(trees[desk])[0] || null;
  relayout();
  return true;
}

// ---------------------------------------------------------------- drawing ---
function drawPaneChrome(node, now) {
  for (const leaf of leaves(node)) {
    const r = leaf.rect;
    if (!r) continue;
    const focused = leaf === focusPane;
    // border: bright on the focused pane, a surface colour elsewhere
    rect(r.x, r.y, r.w, r.h, focused ? LTCYAN : BLUE);
    // title strip
    fillRect(r.x + 1, r.y + 1, r.w - 2, PANE_BAR - 2, focused ? DKGRAY : BLACK);
    const title = leaf.win ? leaf.win.title() : "";
    const right = leaf.win && leaf.win.hint ? leaf.win.hint() : "";
    drawText(r.x + 2, r.y + 1, title.slice(0, Math.max(0, (r.w - 4) / CW | 0)), focused ? WHITE : LTGRAY, -1);
    if (right) {
      const room = Math.max(0, ((r.w - 4) / CW | 0) - right.length - title.length - 1);
      if (room > 0) drawText(r.x + r.w - 2 - right.length * CW, r.y + 1, right, focused ? CYAN : LTGRAY, -1);
    }
    // the focused pane gets a hairline under its title, so focus is visible
    // even in a screenshot with no colour
    if (focused) fillRect(r.x + 1, r.y + PANE_BAR - 1, r.w - 2, 1, LTCYAN);
  }
}

function drawBar(now) {
  fillRect(0, 0, SCRW, BARH, BLACK);
  fillRect(0, BARH - 1, SCRW, 1, BLUE);
  // left: the desk strip, like a small tiling wm's bar
  let x = 3;
  for (let i = 0; i < desks.length; i++) {
    const on = desks[i] === desk;
    const label = " " + desks[i] + " ";
    if (on) fillRect(x - 1, 1, label.length * CW + 2, BARH - 3, LTCYAN);
    drawText(x, 2, label, on ? BLACK : LTGRAY, on ? LTCYAN : -1);
    x += label.length * CW + 4;
  }
  // centre-left: what is focused
  const f = focusPane && focusPane.win ? focusPane.win.title() : "no pane";
  drawText(x + 4, 2, "| " + f, CYAN, -1);
  // right: Cava state, desk count, clock -- the Arch-bar furniture
  const clock = clockText(now);
  const cava = CAVA.on ? (CAVA.demo ? "cava:demo" : "cava:live") : "cava:off";
  drawText(SCRW - 3 - clock.length * CW, 2, clock, WHITE, -1);
  const cw2 = cava.length * CW;
  drawText(SCRW - 9 - clock.length * CW - cw2, 2, cava, CAVA.on ? GREEN : LTGRAY, -1);
  const panes = String(leaves(trees[desk]).length) + " panes";
  drawText(SCRW - 15 - clock.length * CW - cw2 - panes.length * CW, 2, panes, LTGRAY, -1);
}

function clockText(now) {
  const d = new Date();
  const p = n => (n < 10 ? "0" : "") + n;
  return p(d.getHours()) + ":" + p(d.getMinutes()) + ":" + p(d.getSeconds());
}
