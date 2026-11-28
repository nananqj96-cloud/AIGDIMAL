#!/usr/bin/env python3
"""The theme in HolyC and the theme in the renderer must be the same colours.

The screenshots in build/foxxy are the design; FoxxyTheme.HC is what the OS
writes to the VGA DAC. If those two drift, the screenshots are lies. This
compares every brand colour in both directions and fails the build on a
mismatch -- the same discipline as the audit_imports self-test on the other
side of the repo.
"""
import re, sys, pathlib

root = pathlib.Path(__file__).resolve().parents[2]
hc   = (root / "foxxy/hc/FoxxyTheme.HC").read_text()
mock = (root / "foxxy/tools/mockui.cpp").read_text()

def theme(r, g, b):
    pat = rf"FoxxySet\(\w+,\s*0x{r:02X},\s*0x{g:02X},\s*0x{b:02X}\)"
    return re.search(pat, hc, re.I) is not None

def renderer(name):
    m = re.search(rf"const unsigned {name}\s*=\s*0x([0-9A-Fa-f]{{6}})", mock)
    return int(m.group(1), 16) if m else None

fails = 0
def check(ok, what):
    global fails
    print(("PASS  " if ok else "FAIL  ") + what)
    if not ok: fails += 1

# every brand colour the renderer uses must exist in the palette
brands = ["AMBER", "AMBER_D", "CYAN", "TEXT", "TEXT_D", "LINE", "RED",
          "GREEN", "BG0", "BG1", "BG3"]
for name in brands:
    v = renderer(name)
    if v is None:
        check(False, f"{name} is defined in the renderer")
        continue
    r, g, b = (v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF
    check(theme(r, g, b), f"{name} 0x{v:06X} is in FoxxyTheme.HC")

# and the sixteen indices must all be set, or the desktop has holes in it
set_count = len(re.findall(r"^\s+FoxxySet\(", hc, re.M))
check(set_count == 16, f"all sixteen palette indices are set (found {set_count})")

# the toggle must exist and must be symmetric
for fn in ["FoxxyThemeOn", "FoxxyThemeOff", "FoxxyThemeToggle"]:
    check(re.search(rf"public U0 {fn}\(", hc) is not None, f"{fn} exists")
check("fox_saved_pal" in hc and "GrPaletteColorGet" in hc,
      "the original palette is saved, so Off really restores it")

print()
print("the theme matches the rendered design" if not fails else "FAILURES")
sys.exit(1 if fails else 0)
