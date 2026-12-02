"""Prove a Windows666.exe is the show and nothing else.

The point of this edition is a promise: it runs Windows 666 and it does not
touch the disk. Both halves of that are checked here, from the image itself,
because a missing string means a missing screen and an extra import means an
extra capability.

usage: python3 tools/check_win666_exe.py build/Windows666.exe          # standalone
       python3 tools/check_win666_exe.py --dx build/KIC8462852DX.exe   # DX
"""
import struct
import sys

# every one of these is drawn by the shipped code, so it is UTF-16LE in .rdata
PAYLOAD = [
    "Windows 666 Setup",
    "windowsinstaller.exe was not found",
    "continue using windows666.exe?",
    "do you want to trash",
    "do you want to see my story?",
    "open the door...",
    "are you gonna sleep tonight?",
    "look behind you",
    "clickme.exe",
    "notes.exe",
    "the door",
    "6:66",
    "my computer",
]

# the five doors, as each edition words its bodies.
#
# The *titles* are not checked, and cannot be: warn.h passes every dialog a body
# and a title, but warnOne() composes the real caption itself ("Windows 666 -
# warning N of 5"), so the title literal is never referenced and the compiler
# drops it. These strings come from the paragraphs that are drawn, which is the
# stronger check anyway.
WARNINGS_DX = [
    "It is written to damage",                          # 1, malware
    "this program writes 512 bytes",                    # 2, boot sector
    "it will not boot after this",                      # 3, no return
    "NtRaiseHardError",                                 # 4, the crash
    "Overwrite the boot sector and start the show?",    # 5, last
]
WARNINGS_STANDALONE = [
    "It is a fake operating system",                    # 1, malware
    "The escape hatch is Alt+F4",                       # 2, the screen
    "There are jumpscares, a strobing flash",           # 3, the strobe
    "There is no bugcheck in this edition",             # 4, the ending
    "Start the show?",                                  # 5, last
]

# the disk / crash API the DX edition uses. None of it may be linked here.
FORBIDDEN = [
    "CreateFileW", "WriteFile", "DeviceIoControl", "SetFilePointerEx",
    "NtRaiseHardError", "RtlAdjustPrivilege", "ExitWindowsEx",
    "InitiateSystemShutdownExW",
]


def imports(data):
    """Every DLL and function name in the import directory.

    Both bitnesses: PE32 (0x10b) has 4-byte thunks whose high bit is the ordinal
    flag, PE32+ (0x20b) has 8-byte ones. The section table starts after the
    optional header's declared size, not after sizeof() of either.
    """
    e = struct.unpack_from("<I", data, 0x3C)[0]
    opt = e + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    imp_rva, imp_size = struct.unpack_from("<II", data, dd + 8)
    if not imp_rva:
        return set(), []
    # the section table starts after the optional header, whose size is in the
    # COFF header -- not after sizeof(IMAGE_OPTIONAL_HEADER) of one bitness
    sec = e + 24 + struct.unpack_from("<H", data, e + 20)[0]
    nsec = struct.unpack_from("<H", data, e + 6)[0]
    sections = []
    for i in range(nsec):
        o = sec + i * 40
        va, vsize, raw, rsize = struct.unpack_from("<IIII", data, o + 12)
        sections.append((va, max(vsize, rsize), raw))

    def off(rva):
        for va, size, raw in sections:
            if va <= rva < va + size:
                return raw + (rva - va)
        raise ValueError("rva %#x is in no section" % rva)

    # 0x10b is PE32: the import thunks are 4 bytes, and the ordinal flag is bit
    # 31, not bit 63. Reading a 32-bit table as 64-bit walks out of the section.
    wide = magic == 0x20B
    fmt, ordinal = ("<Q", 1 << 63) if wide else ("<I", 1 << 31)
    mask = (1 << 31) - 1
    step = 8 if wide else 4

    dlls, funcs = [], []
    p = off(imp_rva)
    while True:
        ilt, ts, fc, name_rva, iat = struct.unpack_from("<IIIII", data, p)
        if not name_rva:
            break
        n = off(name_rva)
        end = data.index(b"\0", n)
        dlls.append(data[n:end].decode("ascii", "replace"))
        t = off(ilt or iat)
        while True:
            ent = struct.unpack_from(fmt, data, t)[0]
            if not ent:
                break
            if not (ent & ordinal):            # by name, not by ordinal
                n2 = off(ent & mask) + 2       # skip the hint word
                end2 = data.index(b"\0", n2)
                funcs.append(data[n2:end2].decode("ascii", "replace"))
            t += step
        p += 20
    return set(dlls), funcs


def main(path, dx=False, expect="standalone"):
    d = open(path, "rb").read()
    bad = []

    missing = [w for w in PAYLOAD if w.encode("utf-16-le") not in d]
    for w in PAYLOAD:
        print("  %-38s %s" % (w, "no" if w in missing else "yes"))
    if missing:
        for m in missing:
            print("::error title=win666 payload::%r is not in the exe" % m)
        bad.append("payload strings missing")

    # the warnings must be the DX warnings, not a shorter text
    # the five doors: the DX wording, the standalone wording, or both
    have_dx = [w for w in WARNINGS_DX if w.encode("utf-16-le") in d]
    have_sa = [w for w in WARNINGS_STANDALONE if w.encode("utf-16-le") in d]
    edition = "dx" if len(have_dx) == len(WARNINGS_DX) else (
        "standalone" if len(have_sa) == len(WARNINGS_STANDALONE) else "neither")
    print("  warnings: %s edition" % edition)
    if edition == "neither":
        bad.append("neither edition's five warnings are in the image")

    dlls, funcs = imports(d)
    print("\nimports: " + ", ".join(sorted(dlls)) + "\n")
    if dx:
        # the destructive edition must keep its disk and crash code, and its
        # elevation; the same list inverted is what makes the standalone safe
        for need in FORBIDDEN:
            if need not in funcs:
                print("::error title=win666 disk code::%s is missing from the DX build" % need)
                bad.append(need)
        if b"requireAdministrator" not in d:
            bad.append("the DX build has no requireAdministrator manifest")
        print("dx: disk and crash API present, elevation requested")
    elif expect == "standalone":
        for f in FORBIDDEN:
            if f in funcs:
                print("::error title=win666 disk code::%s is imported" % f)
                bad.append(f)
    for need in ("MessageBoxW", "waveOutOpen"):
        if need not in funcs:
            # waveOut is optional: the show runs silently without it
            if need == "MessageBoxW":
                bad.append("MessageBoxW is missing; the warnings cannot run")
            else:
                print("  (no %s: the show will be silent)" % need)

    if expect != "any":
        if not any(x.lower().startswith("gdi32") for x in dlls):
            bad.append("no gdi32: the show cannot be drawn")
        if not any(x.lower().startswith("user32") for x in dlls):
            bad.append("no user32: the window cannot be made")

    if expect == "standalone" and b"requireAdministrator" in d:
        bad.append("the asInvoker manifest was replaced by requireAdministrator")

    print("\n%d bytes, %d imports" % (len(d), len(funcs)))
    if bad:
        for b in bad:
            print("::error title=win666::" + b)
        return 1
    if expect == "standalone":
        print("::notice title=win666::the show is present and no disk or crash API is linked")
    else:
        print("::notice title=win666::the show is present")
    return 0


if __name__ == "__main__":
    args = sys.argv[1:]
    if args and args[0] == "--dx":
        sys.exit(main(args[1] if len(args) > 1 else "build/KIC8462852DX.exe", dx=True))
    expect = "standalone"
    if args and args[0] == "--payload-only":
        expect = "any"                      # the XP image: show, no promise audit
        args = args[1:]
    sys.exit(main(args[0] if args else "build/Windows666.exe", expect=expect))
