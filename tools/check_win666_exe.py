"""Prove a Windows666.exe is the show and nothing else.

The point of this edition is a promise: it runs Windows 666 and it does not
touch the disk. Both halves of that are checked here, from the image itself,
because a missing string means a missing screen and an extra import means an
extra capability.

usage: python3 tools/check_win666_exe.py build/Windows666.exe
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
    "this program is malware",
    "this covers your whole screen",
    "this ends the show, not the machine",
    "last warning",
]

# the disk / crash API the DX edition uses. None of it may be linked here.
FORBIDDEN = [
    "CreateFileW", "WriteFile", "DeviceIoControl", "SetFilePointerEx",
    "NtRaiseHardError", "RtlAdjustPrivilege", "ExitWindowsEx",
    "InitiateSystemShutdownExW",
]


def imports(data):
    """Every DLL and function name in the import directory."""
    e = struct.unpack_from("<I", data, 0x3C)[0]
    opt = e + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    imp_rva, imp_size = struct.unpack_from("<II", data, dd + 8)
    if not imp_rva:
        return set(), []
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
            ent = struct.unpack_from("<Q", data, t)[0]
            if not ent:
                break
            if not (ent & (1 << 63)):          # by name, not by ordinal
                n2 = off(ent & 0x7FFFFFFF) + 2  # skip the hint word
                end2 = data.index(b"\0", n2)
                funcs.append(data[n2:end2].decode("ascii", "replace"))
            t += 8
        p += 20
    return set(dlls), funcs


def main(path):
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
    # the standalone edition must not carry the DX edition's disk claims: the
    # warning text is part of the promise this exe makes
    for claim in ("this overwrites your boot sector", "this machine will not start again"):
        if claim.encode("utf-16-le") in d:
            print("::error title=win666 warnings::%r is in the image" % claim)
            bad.append(claim)

    dlls, funcs = imports(d)
    print("\nimports: " + ", ".join(sorted(dlls)) + "\n")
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

    if not any(x.startswith("gdi32") for x in dlls):
        bad.append("no gdi32: the show cannot be drawn")

    if "requireAdministrator" in d:
        bad.append("the asInvoker manifest was replaced by requireAdministrator")

    print("\n%d bytes, %d imports" % (len(d), len(funcs)))
    if bad:
        for b in bad:
            print("::error title=win666::" + b)
        return 1
    print("::notice title=win666::the show is present and no disk or crash API is linked")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "build/Windows666.exe"))
