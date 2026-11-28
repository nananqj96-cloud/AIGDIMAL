#!/usr/bin/env python3
"""Booting is one command, and it lands you on the dark desktop.

The claim on the site and in the README is:

    #include "::/Home/FoxxyMain.HC"
    FoxxyBoot;

...and you are on the dark desktop with the dark colours applied. That claim
is made of three separate things that can drift apart independently:

  1. FoxxyBoot exists and calls the dark desktop;
  2. the dark desktop applies the dark theme (not just spawns a taskbar);
  3. including FoxxyMain.HC does NOT itself boot -- a file that launches on
     include cannot be included from anywhere else.

None of those is visible to a compiler here, so they are checked as text.
"""
import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parents[1]          # foxxy/
main = (root / "hc/FoxxyMain.HC").read_text()
desk = (root / "hc/FoxxyDesk.HC").read_text()
readme = (root / "hc/README.md").read_text()

fail = []

def body(src, name):
    """The text of one U0 function, by brace matching."""
    m = re.search(r"^[^\n]*\b%s\s*\(\s*\)\s*\n?\{" % re.escape(name), src, re.M)
    if not m:
        return None
    i, depth = m.end() - 1, 0
    for j in range(i, len(src)):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[i:j + 1]
    return None

# 1. FoxxyBoot -> the dark desktop
boot = body(main, "FoxxyBoot")
if boot is None:
    fail.append("FoxxyMain.HC has no FoxxyBoot()")
elif "FoxxyDesk" not in boot:
    fail.append("FoxxyBoot does not call FoxxyDesk")

# 2. the dark desktop -> the dark theme
dark = body(desk, "FoxxyDesk")
if dark is None:
    fail.append("FoxxyDesk.HC has no FoxxyDesk()")
elif "FoxxyThemeOn" not in dark:
    fail.append("FoxxyDesk does not apply the theme (FoxxyThemeOn)")

# ...and the way back must really undo it, or the toggle is a one-way door.
temple = body(desk, "TempleDesk")
if temple is None:
    fail.append("FoxxyDesk.HC has no TempleDesk()")
elif "FoxxyThemeOff" not in temple:
    fail.append("TempleDesk does not restore the original colours")

# 3. a bare #include must be inert: no top-level statement outside a function.
# Strip comments and #include/#help lines, then look for a line at column 0
# that ends in ';' and is not part of a declaration.
lines = main.splitlines()
in_comment, code = False, []
for ln in lines:
    s = ln.strip()
    if in_comment:
        if "*/" in s:
            in_comment = False
        continue
    if s.startswith("/*"):
        if "*/" not in s:
            in_comment = True
        continue
    if s.startswith("//") or s.startswith("#"):
        continue
    code.append(ln)
# top-level = depth 0 at the start of the line. Two things may end in ';' at
# depth 0: a prototype ("...);") and a declaration ("U0 x=1;"). Anything else
# is a statement, and a statement at depth 0 runs when the file is included.
DECL = re.compile(r"^(public\s+|static\s+|extern\s+)*[A-Z][A-Za-z0-9_]*\s+\**\w+\s*[=;]")
depth = 0
for ln in code:
    stripped = ln.strip()
    if depth == 0 and stripped.endswith(";"):
        if not stripped.endswith(");") and not DECL.match(stripped):
            fail.append("FoxxyMain.HC runs code on include: %r" % stripped)
    depth += ln.count("{") - ln.count("}")

# 4. the README tells the truth about how to start it
if "FoxxyBoot;" not in readme:
    fail.append("README.md does not show the FoxxyBoot; line")

if fail:
    for f in fail:
        print("boot: " + f)
    sys.exit(1)
print("boot: include is inert, FoxxyBoot lands on the dark desktop, "
      "TempleDesk restores it")
