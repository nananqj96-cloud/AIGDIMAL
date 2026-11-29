#!/usr/bin/env python3
"""Static gates for foxxyOS 3.0 in the browser.

The 2.x build had gates that caught the two ways this kind of page rots: the
palette quietly gaining a colour of its own, and the font quietly becoming a
different font.  Both are still checked here, plus two new ones that matter for
the black hole:

  * every colour literal in the page and scripts is one of the sixteen (or the
    stock set F12 switches to), so the wallpaper cannot invent a grey;
  * the dither ramps are monotonic in luminance -- a ramp that folds back on
    itself draws stripes instead of a gradient, which is exactly how the first
    version of the accretion disk looked.

Usage: python3 tools/check_arch.py
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
JS = ROOT / "site/arch/js"
PAGE = ROOT / "site/arch/index.html"
SINGLE = ROOT / "site/arch/foxxyos3.html"
THEME = ROOT / "foxxy/hc/FoxxyTheme.HC"
FONT_CACHE = ROOT / "build/tos/font.js"

problems = []


def fail(msg):
    problems.append(msg)


def check_palette():
    text = (JS / "core.built.js").read_text()
    m = re.search(r"const DARK = \[(.*?)\];", text, re.S)
    if not m:
        return fail("DARK table not found in core.built.js")
    dark = [c.upper() for c in re.findall(r'"(#[0-9A-Fa-f]{6})"', m.group(1))]
    if len(dark) != 16:
        return fail(f"the dark palette has {len(dark)} colours, expected 16")
    if len(set(dark)) != 16:
        return fail("the dark palette has duplicates")

    theme = THEME.read_text()
    order = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN", "LTGRAY",
             "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED", "LTPURPLE",
             "YELLOW", "WHITE"]
    calls = dict((n, "#%02X%02X%02X" % (int(r, 16), int(g, 16), int(b, 16)))
                 for n, r, g, b in re.findall(
                     r"FoxxySet\(\s*([A-Z]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,"
                     r"\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*\)", theme))
    want = [calls.get(n) for n in order]
    if want != dark:
        wrong = [(order[i], want[i], dark[i]) for i in range(16) if want[i] != dark[i]]
        return fail(f"browser palette disagrees with FoxxyTheme.HC at {len(wrong)} "
                    f"indices (name, HolyC, browser): {wrong[:4]}")
    print("palette    browser matches FoxxyTheme.HC at all 16 indices")
    return dark


def check_font():
    """The glyph data in the bundle must be FontStd.HC's, byte for byte.

    Since the font is shipped base64 (see build_arch.font_literal) this decodes
    it exactly the way core.js does -- including the '=' padding rule, which is
    where a naive decoder quietly corrupts the last byte -- and compares against
    the font the builder read out of the TempleOS tree.
    """
    if not FONT_CACHE.exists():
        return fail("no font cache; run tools/build_arch.py first")
    truth = bytes(int(x, 16) for x in
                  re.findall(r"0x([0-9A-Fa-f]{2})", FONT_CACHE.read_text()))
    if len(truth) != 256 * 8:
        return fail(f"the cached font is {len(truth)} bytes, expected {2048}")
    text = (JS / "core.built.js").read_text()
    m = re.search(r'const FOXYFONT = \(function \(b64\) \{.*?\}\)\("([^"]+)"\);',
                  text, re.S)
    if not m:
        return fail("the base64 FOXYFONT literal is not in the bundle")
    b64 = m.group(1)
    alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    bad = sorted(set(b64) - set(alphabet) - {"="})
    if bad:
        return fail(f"the font literal has characters outside base64: {bad}")
    if len(b64) % 4:
        return fail(f"the font literal is {len(b64)} chars, not a multiple of 4")
    at = lambda i: alphabet.index(b64[i]) if (i < len(b64) and b64[i] != "=") else 0
    got = bytearray()
    for i in range(0, len(b64), 4):
        a, b, c, d = at(i), at(i + 1), at(i + 2), at(i + 3)
        got.append((a << 2) | (b >> 4))
        if len(got) < 2048:
            got.append(((b & 15) << 4) | (c >> 2))
        if len(got) < 2048:
            got.append(((c & 3) << 6) | d)
    if len(got) != 2048:
        return fail(f"the font decodes to {len(got)} bytes, expected 2048")
    if bytes(got) != truth:
        diff = [i for i in range(2048) if got[i] != truth[i]]
        return fail(f"the baked font differs from FontStd.HC in {len(diff)} bytes "
                    f"(first at {diff[:4]})")
    print(f"font       {len(got)} bytes decoded from base64, identical to FontStd.HC")


def check_colours(dark):
    stock = ["#000000", "#0000AA", "#00AA00", "#00AAAA", "#AA0000", "#AA00AA",
             "#AA5500", "#AAAAAA", "#555555", "#5555FF", "#55FF55", "#55FFFF",
             "#FF5555", "#FF55FF", "#FFFF55", "#FFFFFF"]
    known = set(dark) | set(stock)
    for path in [PAGE] + sorted(JS.glob("*.js")):
        if path.name in ("core.built.js", "core.gen.js"):
            continue
        stray = sorted(set(x.upper() for x in
                           re.findall(r"#[0-9A-Fa-f]{6}\b", path.read_text())) - known)
        # the dev page has CSS that uses the same sixteen via variables, so a
        # stray here is a real one
        if stray:
            fail(f"{path.relative_to(ROOT)} uses colours outside the palette: {stray}")
    print("colours    every literal is one of the sixteen (or the stock set)")


def check_ramps(dark):
    """A dither ramp must be sorted by luminance, or it draws stripes."""
    lum = [0.05, 0.30, 0.35, 0.62, 0.28, 0.20, 0.45, 0.55,
           0.37, 0.07, 0.09, 0.40, 0.55, 0.26, 0.72, 0.92]
    names = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN", "LTGRAY",
             "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED", "LTPURPLE",
             "YELLOW", "WHITE"]
    idx = {n: i for i, n in enumerate(names)}
    text = (JS / "core.built.js").read_text()
    for m in re.finditer(r"const (RAMP_[A-Z]+) = \[([^\]]*)\];", text):
        name, body = m.group(1), m.group(2)
        members = [x.strip() for x in body.split(",") if x.strip()]
        missing = [x for x in members if x not in idx]
        if missing:
            fail(f"{name} names colours that do not exist: {missing}")
            continue
        vals = [lum[idx[x]] for x in members]
        if any(vals[i] > vals[i + 1] for i in range(len(vals) - 1)):
            pairs = [(members[i], members[i + 1]) for i in range(len(vals) - 1)
                     if vals[i] > vals[i + 1]]
            fail(f"{name} is not monotonic in luminance at {pairs} -- it will "
                 f"dither into stripes instead of a gradient")
    # the LUM table in the browser must agree with the LUM here
    m = re.search(r"const LUM = \[(.*?)\];", text, re.S)
    if not m:
        fail("LUM table not found")
    else:
        got = [float(x) for x in re.findall(r"[0-9.]+", m.group(1))]
        if len(got) != 16:
            fail(f"LUM has {len(got)} entries, expected 16")
        elif any(abs(a - b) > 1e-9 for a, b in zip(got, lum)):
            fail("the browser's LUM table differs from this gate's -- one of them is stale")
    print("ramps      every dither ramp rises in luminance, and LUM agrees")


def check_single():
    if not SINGLE.exists():
        return fail("foxxyos3.html has not been built")
    html = SINGLE.read_text()
    bundle = (JS / "core.built.js").read_text()
    if bundle not in html:
        fail("foxxyos3.html does not contain the current bundle -- run tools/build_arch.py")
    if re.search(r"<script[^>]+src=", html):
        fail("foxxyos3.html loads an external script; it must be one file")
    if re.search(r'<link[^>]+href="(?!data:)', html):
        fail("foxxyos3.html loads an external stylesheet")
    if "__PALETTE__" in html or "__FONT__" in html:
        fail("foxxyos3.html ships an unfilled build placeholder")
    print(f"one file   {len(html)} bytes, no external references, no placeholders")


def main():
    dark = check_palette()
    check_font()
    if dark:
        check_colours(dark)
        check_ramps(dark)
    check_single()
    print()
    if problems:
        for p in problems:
            print("  " + p)
        sys.exit(f"check_arch: {len(problems)} problem(s)")
    print("check_arch: 0 problems")


if __name__ == "__main__":
    main()
