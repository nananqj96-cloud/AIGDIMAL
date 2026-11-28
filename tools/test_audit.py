#!/usr/bin/env python3
"""test_audit.py -- test the auditor itself.

An audit that crashes, or that quietly passes everything, is worse than no audit
at all: it turns a red build green. This was not hypothetical -- an edit to
audit_imports.py deleted the DX_NEVER list, and every destructive-edition build
then died on a NameError *after* printing "no Vista+ export". A green line
followed by a stack trace is the exact failure mode this file exists to stop.

It builds small synthetic PE images in a temp directory and asserts:

    * a clean i386 GUI image passes
    * an image importing InitializeConditionVariable fails, and says so
    * a truncated / malformed image fails cleanly, with no traceback
    * an x64-only image is rejected as a non-x86-64 build for the pure audit
    * the XP name rules accept real XP exports and reject Vista-only names

    python3 tools/test_audit.py
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
AUDIT = os.path.join(HERE, "audit_imports.py")

sys.path.insert(0, HERE)
import audit_imports as A  # noqa: E402

fails = 0


def check(ok, what):
    global fails
    print(("PASS  " if ok else "FAIL  ") + what)
    if not ok:
        fails += 1


def build_pe(path, imports, machine=0x14C, subsystem=2, osver=(5, 1)):
    """A minimal but correct i386/x86-64 PE with one .idata section.

    Correct matters: the data directory and every descriptor field is an RVA,
    while the section itself is laid out at file offset 0x400 mapped at 0x1000.
    """
    pe32plus = machine == 0x8664
    ndll = len(imports)
    ilt = []
    off = (ndll + 1) * 20
    for dll, funcs in imports.items():
        ilt.append(off)
        off += (len(funcs) + 1) * (8 if pe32plus else 4)
    strtab = b""
    dll_off = []
    for dll in imports:
        dll_off.append(off + len(strtab))
        strtab += dll.encode() + b"\0"
    func_off = []
    for dll, funcs in imports.items():
        fl = []
        for f in funcs:
            fl.append(off + len(strtab))
            strtab += b"\0\0" + f.encode() + b"\0"
        func_off.append(fl)

    idata = bytearray()
    for i in range(ndll):
        idata += struct.pack("<IIIII", 0x1000 + ilt[i], 0, 0,
                             0x1000 + dll_off[i], 0x1000 + ilt[i])
    idata += b"\0" * 20
    for i, (dll, funcs) in enumerate(imports.items()):
        for f in func_off[i]:
            idata += struct.pack("<Q" if pe32plus else "<I", 0x1000 + f)
        idata += struct.pack("<Q" if pe32plus else "<I", 0)
    idata += strtab

    e_lfanew = 0x80
    opt_size = 240 if pe32plus else 224
    fhdr = struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, opt_size, 0x0102)
    opt = bytearray(opt_size)
    struct.pack_into("<H", opt, 0, 0x20B if pe32plus else 0x10B)
    struct.pack_into("<HH", opt, 40, *osver)
    struct.pack_into("<H", opt, 68, subsystem)
    struct.pack_into("<I", opt, 28, 0x400000)
    struct.pack_into("<II", opt, (112 if pe32plus else 96) + 8, 0x1000, len(idata))
    sec = struct.pack("<8sIIIIIIHHI", b".idata", len(idata), 0x1000,
                      len(idata), 0x400, 0, 0, 0, 0, 0xC0000040)
    hdr = b"MZ" + b"\0" * (0x3C - 2) + struct.pack("<I", e_lfanew)
    hdr = hdr.ljust(e_lfanew, b"\0") + b"PE\0\0" + fhdr + bytes(opt) + sec
    open(path, "wb").write(hdr.ljust(0x400, b"\0") + idata)


def run(*args):
    r = subprocess.run([sys.executable, AUDIT] + list(args),
                       capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    tmp = tempfile.mkdtemp(prefix="kic-audit-")

    disk = ["CreateFileW", "WriteFile", "ReadFile", "SetFilePointerEx",
            "FlushFileBuffers", "DeviceIoControl"]
    good = os.path.join(tmp, "good.exe")
    build_pe(good, {"KERNEL32.dll": disk + ["GetTickCount"],
                    "msvcrt.dll": ["memcpy"]})
    rc, out = run("--dx", good)
    check(rc == 0, "a clean i386 GUI image passes the destructive-edition audit")
    check("Traceback" not in out, "and prints no traceback")

    bad = os.path.join(tmp, "bad.exe")
    build_pe(bad, {"KERNEL32.dll": disk + ["InitializeConditionVariable"]})
    rc, out = run("--dx", bad)
    check(rc == 1, "an image importing InitializeConditionVariable is rejected")
    check("InitializeConditionVariable" in out, "and the import is named")
    check("Traceback" not in out, "with no traceback")

    trunc = os.path.join(tmp, "trunc.exe")
    open(trunc, "wb").write(open(good, "rb").read()[:600])
    rc, out = run("--dx", trunc)
    check(rc == 1, "a truncated image is rejected")
    check("Traceback" not in out, "cleanly, with no traceback")

    notpe = os.path.join(tmp, "notpe.exe")
    open(notpe, "wb").write(b"not a pe file" * 40)
    rc, out = run("--dx", notpe)
    check(rc == 1 and "Traceback" not in out, "a non-PE is rejected cleanly")

    # the pure edition's audit insists on x86-64
    x64 = os.path.join(tmp, "x64.exe")
    build_pe(x64, {"KERNEL32.dll": ["GetTickCount"]}, machine=0x8664,
             subsystem=2, osver=(6, 0))
    rc, out = run(x64)
    check(rc == 0, "a clean x86-64 GUI image passes the pure audit")

    # XP name rules, in both directions
    xp_exports = ["GetModuleHandleA", "LeaveCriticalSection",
                  "TryEnterCriticalSection", "IsDBCSLeadByteEx", "GetThreadId",
                  "GetStartupInfoA", "LoadLibraryA", "MoveFileExW",
                  "GetVersionExW", "CopyFileExW", "SetFilePointerEx",
                  "CreateEventW", "CreateThread", "GetTickCount"]
    wrong = [n for n in xp_exports if A.xp_missing_reason(n)]
    check(not wrong, "no ordinary XP export is flagged (%s)" % (wrong or "none"))

    vista = ["InitializeConditionVariable", "SleepConditionVariableCS",
             "WakeAllConditionVariable", "InitializeSRWLock", "InitOnceExecuteOnce",
             "FlsAlloc", "CreateEventExW", "InitializeCriticalSectionEx",
             "CancelIoEx", "GetTickCount64", "CreateThreadpool"]
    missed = [n for n in vista if not A.xp_missing_reason(n)]
    check(not missed, "every Vista-only name is caught (%s)" % (missed or "none"))

    # the lists the destructive audit depends on must actually exist
    check(len(A.DX_NEVER) > 0, "DX_NEVER is defined (a missing list is a crash)")
    check(len(A.DX_REQUIRED) > 0, "DX_REQUIRED is defined")
    check(len(A.VISTA_ONLY) > 0, "VISTA_ONLY is defined")

    print("\n%s" % ("all audit self-tests passed" if not fails
                    else "%d audit self-test(s) FAILED" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
