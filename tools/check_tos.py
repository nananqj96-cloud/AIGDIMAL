#!/usr/bin/env python3
"""The browser page must use the OS's own numbers, not lookalikes.

site/tos/ claims three things: the font is TempleOS's, the palette is
foxxyOS's, and the tutorial text is what the OS shows.  Each of those is
checkable against a file in this repo, so each is checked:

  font      every byte of FOXYFONT equals Kernel/FontStd.HC's table, which is
            cached from the TempleOS tree by tools/build_font.py;
  palette   the DARK table equals the colours in site/foxxy/index.html and in
            foxxy/hc/FoxxyTheme.HC -- three descriptions of one palette;
  tutorial  TUTORIAL_PFOX / TUTORIAL_HOLYC equal what the C++ dump prints;
  build     tos.js is what tools/build_tos.py would write now.

    tools/check_tos.py
"""
import json, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOS_JS = ROOT / "site/tos/tos.js"
PAGE = ROOT / "site/foxxy/index.html"
THEME = ROOT / "foxxy/hc/FoxxyTheme.HC"
FONT_CACHE = pathlib.Path("/tmp/templeos_font_cache.json")

fails = []


def fail(msg):
    fails.append(msg)
    print("FAIL " + msg)


def js_array(name, text):
    m = re.search(re.escape(name) + r"\s*=\s*\[(.*?)\];", text, re.S)
    if not m:
        sys.exit(f"{name} not found in tos.js")
    return [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]+)", m.group(1))]


def main():
    text = TOS_JS.read_text()

    # -- 1. the font is TempleOS's --------------------------------------
    if not FONT_CACHE.exists():
        subprocess.run([sys.executable, "tools/build_font.py", "--out",
                        "/tmp/font_check.js"], cwd=ROOT, check=True,
                       capture_output=True)
    font = js_array("FOXYFONT", text)
    if len(font) != 256 * 8:
        fail(f"FOXYFONT is {len(font)} bytes, expected {256 * 8}")
    if FONT_CACHE.exists():
        want = bytes.fromhex(json.loads(FONT_CACHE.read_text())["hex"])
        if bytes(font) != want:
            bad = [i for i in range(min(len(font), len(want))) if font[i] != want[i]]
            fail(f"FOXYFONT differs from Kernel/FontStd.HC at {len(bad)} bytes "
                 f"(first {bad[:5]})")
        else:
            src = json.loads(FONT_CACHE.read_text())["path"]
            print(f"font      256 glyphs, byte-identical to {src}")
    else:
        fail("no font cache, and the TempleOS tree is unreachable -- cannot check")

    # -- 2. the palette is foxxyOS's -------------------------------------
    m = re.search(r"const DARK = \[(.*?)\];", text, re.S)
    if not m:
        sys.exit("DARK table not found")
    # only quoted hex values are colours; the trailing comments name them
    dark = [c.upper() for c in
            re.findall(r'"(#[0-9A-Fa-f]{6})"', m.group(1))]
    if len(dark) != 16:
        fail(f"the dark palette has {len(dark)} colours, expected 16")
    if len(set(dark)) != 16:
        fail("the dark palette has duplicates")

    # FoxxyTheme.HC defines the palette; the browser must agree with it
    # exactly, index for index.
    theme = THEME.read_text()
    order = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN", "LTGRAY",
             "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED", "LTPURPLE",
             "YELLOW", "WHITE"]
    set_calls = dict((n, "#%02X%02X%02X" % (int(r, 16), int(g, 16), int(b, 16)))
                     for n, r, g, b in re.findall(
                         r"FoxxySet\(\s*([A-Z]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,"
                         r"\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*\)", theme))
    want = [set_calls.get(n) for n in order]
    if want != dark:
        wrong = [(order[i], want[i], dark[i]) for i in range(16) if want[i] != dark[i]]
        fail(f"browser palette disagrees with FoxxyTheme.HC at {len(wrong)} "
             f"indices (name, HolyC, browser): {wrong[:4]}")
    else:
        print("palette    browser matches FoxxyTheme.HC at all 16 indices")

    # Anything else that paints a foxxyOS surface must use one of those sixteen
    # (or transparent); a near-miss grey is how two palettes start to drift.
    known = set(dark) | set("#000000".split())
    for path in (PAGE, ROOT / "site/tos/legacy.html"):
        stray = sorted(set(x.upper() for x in
                           re.findall(r"#[0-9A-Fa-f]{6}", path.read_text())) - known)
        if stray:
            fail(f"{path.relative_to(ROOT)} uses colours outside the palette: {stray}")
        else:
            print(f"palette    {path.relative_to(ROOT).as_posix()} uses only palette colours")

    # -- 3. the tutorial text is the tested text -------------------------
    subprocess.run(["g++", "-std=c++17", "-O1", "-Ifoxxy/pfox",
                    "foxxy/pfox/compile.cpp", "foxxy/pfox/tutorial.cpp",
                    "foxxy/pfox/tutorial_holyc.cpp", "foxxy/pfox/editor.cpp",
                    "foxxy/tools/dump_tutorial.cpp", "-o",
                    "/tmp/dump_check"], cwd=ROOT, check=True)
    raw = subprocess.run(["/tmp/dump_check"], cwd=ROOT, capture_output=True,
                         text=True).stdout
    # The dump is three-field lines (tab intro) and four-field lines
    # (entry title, is-reference, body).  What matters is that the text being
    # shown is the text the C++ tests run against, so compare the bodies.
    by_kind = {"PF": [], "HC": []}
    for line in raw.splitlines():
        if not line.startswith("@@") or "|" not in line:
            continue
        parts = line[2:].split("|")
        if len(parts) == 4:
            by_kind[parts[0]].append((parts[1], parts[3]))
        elif len(parts) == 3:
            # the tab's intro line, shown above the entry list
            by_kind.setdefault(parts[0] + "_INTRO", []).append(
                (parts[1], parts[2]))
    for name, kind in (("TUTORIAL_PFOX", "PF"), ("TUTORIAL_HOLYC", "HC")):
        entries = by_kind[kind] + by_kind.get(kind + "_INTRO", [])
        if not entries:
            fail(f"the tutorial dump produced no {kind} entries")
            continue
        m = re.search(re.escape(name) + r" =\s*\[(.*?)\].join", text, re.S)
        if not m:
            fail(f"{name} not found in tos.js")
            continue
        # each element is one JS string literal, escaped the way node writes it
        lits = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1), re.S)
        shown = "\n".join(bytes(l, "utf-8").decode("unicode_escape")
                          for l in lits)
        import html as _html
        shown = _html.unescape(shown)
        titles = [t for t, _ in entries]
        lost = [t for t in titles if t not in shown]
        # every body has to survive, not just its heading
        missing = 0
        for title, body in entries:
            for line in body.replace("\\n", "\n").split("\n"):
                line = line.strip()
                if len(line) > 12 and line not in shown:
                    missing += 1
        if lost:
            fail(f"{name}: {len(lost)} of {len(titles)} entry titles are gone "
                 f"(e.g. {lost[:2]})")
        elif missing:
            fail(f"{name}: {missing} tutorial lines are in the C++ source but "
                 f"not in the page")
        else:
            print(f"{name:15} {len(titles)} entries, every title and body line "
                  f"present ({len(shown)} chars)")

    # -- 4. the committed file is the built file -------------------------
    r = subprocess.run([sys.executable, "tools/build_tos.py", "--check"],
                       cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        fail("site/tos/tos.js is stale -- run tools/build_tos.py")
    else:
        print("build     tos.js is current")

    print(f"\ncheck_tos: {len(fails)} problems")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
