#!/usr/bin/env python3
"""xp_symbols.py -- refuse an XP build that cannot load.

Two things are checked, and both are checkable before the exe is ever run:

  1. the import table has no export XP does not have (audit_imports.py --dx)
  2. the *object file* does not reference thread-safe static initialisation

The second one is the subtle one. A function-local static of a non-trivial type
makes libstdc++ emit __cxa_guard_acquire/__cxa_guard_release, and on mingw those
are built on condition variables, which are Vista+. Nothing warns you: it
compiles, it links, and on XP the loader refuses the image with

    The procedure entry point InitializeConditionVariable could not be
    located in the dynamic link library KERNEL32.dll.

So this reads the undefined symbols of every object file that goes into the XP
exe and fails if any of them come from the threading layer.

    python3 tools/xp_symbols.py build/xp/main_xp.o
"""
import re
import subprocess
import sys

# undefined symbols that mean "this code needs a threading implementation"
BAD = re.compile(
    r"^(__cxa_guard_(acquire|release|abort)"
    r"|__gthread_\w+"
    r"|_ZNSt(6thread|5mutex|18condition_variable)"
    r"|_ZN9__gnu_cxx\w*thread"
    r"|_ZSt9call_once"
    r"|pthread_\w+"
    r"|__once_proxy)$"
)


def undefined(path):
    r = subprocess.run(["nm", "-u", path], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit("nm failed on %s: %s" % (path, r.stderr.strip()))
    out = []
    for line in r.stdout.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[0] == "U":
            out.append(parts[1])
        elif len(parts) == 1:
            out.append(parts[0])
    return out


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: xp_symbols.py <object file> [...more]")

    bad = []
    for path in sys.argv[1:]:
        for sym in undefined(path):
            if BAD.match(sym):
                bad.append((path, sym))

    if bad:
        print("XP LOAD FAILURE PREDICTED: thread-safe static init / threading runtime")
        for path, sym in bad:
            print("  %s: %s" % (path, sym))
        print()
        print("libstdc++ implements __cxa_guard_* with condition variables on Win32,")
        print("and those are Vista+. Move the offending function-local static to")
        print("namespace scope -- that is the whole fix.")
        raise SystemExit(1)

    print("xp-safe  : no thread-safe static init, no threading runtime")


if __name__ == "__main__":
    main()
