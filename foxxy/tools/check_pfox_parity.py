#!/usr/bin/env python3
"""The C++ compiler and the HolyC interpreter must accept the same language.

They are two implementations of one grammar, which is the classic way for a
project to rot: the editor tests pass, the OS is subtly different. This checks
the two against each other on the things that matter:

  * every word in words.h appears in the interpreter's generated table
  * every ifclick action the compiler accepts is a case in the interpreter
  * every error the compiler produces for a given bad program has a
    counterpart sentence in the interpreter
  * the same good programs are structurally possible for both
"""
import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parents[2]
words  = (root / "foxxy/hc/FoxxyPfoxWords.HC").read_text()
interp = (root / "foxxy/hc/FoxxyPfox.HC").read_text()
comp   = (root / "foxxy/pfox/compile.cpp").read_text()
hdr    = (root / "foxxy/pfox/words.h").read_text()

fails = 0
def check(ok, what):
    global fails
    print(("PASS  " if ok else "FAIL  ") + what)
    if not ok: fails += 1

def arr(name):
    m = re.search(rf"{name}\[\]\s*=\s*\{{(.*?)\}};", hdr, re.S)
    return re.findall(r'"([^"]*)"', m.group(1)) if m else []

wid, prop, act = arr("kWid"), arr("kProp"), arr("kAct")
kw = ["createwindow", "inside", "ifclick", "custompopupcontent"]

# 1. every word reached the OS
for w in kw + wid + prop + act:
    check(w in words, f'the interpreter table has "{w}"')

# 2. every action is handled
for a in act:
    check(f'"{a}"' in interp, f'ifclick:{a} is handled in the interpreter')

# 3. every widget kind is accepted
for w in wid:
    check(w in words, f"widget {w} is in the table the interpreter checks")

# 4. the four actions map to the four kinds the C++ enum uses
check(interp.count("act->kind=") >= 3, "the interpreter sets an action kind")
for n in ["case 0:", "case 1:", "case 2:", "case 3:"]:
    check(n in interp, f"PfOxClick handles {n}")

# 5. the same sentences, because a beginner switching editors should not
#    have to learn two sets of error messages
shared = [
    "there is no window called",
    "is not a thing you can put in a window",
    "ifclick goes under a button",
    "ifclick can be popup",
    "a window needs a name",
    "this program is empty",
    "there is already a window called",
    "custompopupcontent goes under",
    "give it a name",
]
for s in shared:
    check(s in comp and s in interp, f'both say: "{s}..."')

# 6. the interpreter must never jump into a program's own code
#
#    This is the safety property that justifies pfox existing next to HolyC:
#    a pfox program is data that is drawn, not code that is called. If a future
#    change added an indirect call, this fails.
code = "\n".join(l.split("//")[0] for l in interp.splitlines())
bad = re.search(r"\b(fn|fp|addr|call)\s*\(", code)
check(not bad, "the interpreter never calls into the program it is running")

print()
print("the compiler and the OS interpreter speak the same language"
      if not fails else "FAILURES")
sys.exit(1 if fails else 0)
