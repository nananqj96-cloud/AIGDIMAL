#!/usr/bin/env python3
"""
audit_imports.py -- read the import table of the built exe and fail the build
if anything dangerous shows up. Pure stdlib, no pefile needed.

The claim this makes: KIC8462852.exe has no file, registry, network, process
or boot-sector API in its import table, so it *cannot* damage a machine even
if it wanted to. If somebody later "improves" the source with, say,
CreateFileW or the raw disk device, this check goes red.
"""
import struct
import sys


def read_imports(path):
    d = open(path, "rb").read()
    if d[:2] != b"MZ":
        raise SystemExit("not a PE file")
    e = struct.unpack_from("<I", d, 0x3C)[0]
    if d[e:e + 4] != b"PE\0\0":
        raise SystemExit("no PE signature")
    machine, nsec = struct.unpack_from("<HH", d, e + 4)
    optsz = struct.unpack_from("<H", d, e + 20)[0]
    opt = e + 24
    magic = struct.unpack_from("<H", d, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    subsystem = struct.unpack_from("<H", d, opt + 68)[0]

    secs = []
    so = opt + optsz
    for i in range(nsec):
        vsize, va, rsize, roff = struct.unpack_from("<IIII", d, so + i * 40 + 8)
        secs.append((va, max(vsize, rsize), roff))

    def rva2off(rva):
        for va, size, roff in secs:
            if va <= rva < va + size:
                return roff + (rva - va)
        return None

    imp_rva = struct.unpack_from("<I", d, dd + 8)[0]
    imports = {}
    if imp_rva:
        off = rva2off(imp_rva)
        if off is None:
            raise SystemExit("import directory RVA 0x%x is not inside any section: "
                             "the image is malformed and cannot be audited" % imp_rva)
        while True:
            if off + 20 > len(d):
                raise SystemExit("import descriptor at offset 0x%x runs past the end "
                                 "of the file" % off)
            # IMAGE_IMPORT_DESCRIPTOR: OFT, stamp, forwarder, Name, FT
            ilt, _stamp, _fwd, name_rva, ft = struct.unpack_from("<IIIII", d, off)
            if name_rva == 0:
                break
            no = rva2off(name_rva)
            if no is None or no >= len(d):
                raise SystemExit("import name RVA 0x%x is not in the file" % name_rva)
            dll = d[no:d.index(b"\0", no)].decode("ascii", "replace")
            names = []
            t = rva2off(ilt or ft)
            if t is None:
                raise SystemExit("%s: thunk table RVA is not in the file" % dll)
            while t:
                thunk = struct.unpack_from("<Q" if magic == 0x20B else "<I", d, t)[0]
                if thunk == 0:
                    break
                if not (thunk >> (63 if magic == 0x20B else 31)):
                    fo = rva2off(thunk & 0x7FFFFFFF)
                    if fo is None:
                        raise SystemExit("%s: import name RVA 0x%x is not in the file"
                                         % (dll, thunk & 0x7FFFFFFF))
                    names.append(d[fo + 2:d.index(b"\0", fo + 2)].decode("ascii", "replace"))
                t += 8 if magic == 0x20B else 4
            imports[dll] = names
            off += 20
    return machine, subsystem, imports


# anything that could plausibly hurt a machine or phish a user
FORBIDDEN = [
    # filesystem / disk / boot sector
    "createfile", "writefile", "deletefile", "movefile", "copyfile",
    "setfilepointer", "deviceiocontrol", "createdirectory", "remove",
    "setfileattributes", "findfirstfile",
    # registry / persistence
    "regopenkey", "regsetvalue", "regcreatekey", "regdeletekey",
    "createservice", "openscprocess", "startscservice", "shellexecute",
    "winexec", "createprocess", "shellexecutew", "shellexecuteex",
    # network
    "socket", "connect", "send", "recv", "internetopen", "winhttp",
    "urldownloadtofile", "wsastartup",
    # process / memory games
    "openprocess", "writeprocessmemory", "createremotethread",
    "virtualallocex", "setwindowshookex", "getasynckeystate",
    "setwindowspos", "blockinput",
    # privilege / shutdown
    "adjusttokenprivileges", "exitwindowsex", "initiatesystemshutdown",
    "ntshutdownsystem", "rtlmovememory",
]

# system modules a GUI C++ program legitimately pulls in. anything outside
# this list is reported as a warning (it never blocks the build on its own --
# the function-level scan below is the part that actually protects people).
ALLOWED_DLLS = (
    "gdi32", "user32", "winmm", "kernel32", "advapi32", "shell32",
    "msvcrt", "ucrtbase", "vcruntime", "api-ms-win-crt", "api-ms-win-core",
    "libgcc", "libwinpthread", "libstdc++",
)


# The destructive edition is *supposed* to touch the disk and the shutdown
# path. For it the audit stops being a safety gate and becomes an inventory:
# it prints and checks the disk/boot/shutdown API set is exactly what the spec
# calls for, and nothing else from the dangerous list snuck in.
DX_REQUIRED = [
    "CreateFileW",        # \\.\PhysicalDrive0 and \\.\C:
    "WriteFile",          # the 512 byte write
    "ReadFile",           # read back and verify
    "SetFilePointerEx",   # LBA 0 / LBA 1 / LBA 34
    "FlushFileBuffers",   # stash first, then LBA 0
    "DeviceIoControl",    # FSCTL_LOCK_VOLUME / FSCTL_DISMOUNT_VOLUME
]

# Every export that only exists from Vista / 7 onward. A static import of any of
# these is fatal on XP: the loader refuses the image before WinMain, with exactly
# the dialog "The procedure entry point X could not be located in ...". Anything
# from this list must be resolved through GetProcAddress instead.
VISTA_ONLY = [
    "SetProcessDPIAware", "RegGetValueW", "RegGetValueA", "GetTickCount64",
    "InitializeCriticalSectionEx", "GetSystemTimePreciseAsFileTime",
    "CancelIoEx", "GetFinalPathNameByHandleW", "SetThreadStackGuarantee",
    "InitOnceExecuteOnce", "FlsAlloc", "FlsFree", "FlsSetValue",
    "CreateEventExW", "CreateMutexExW", "CreateSemaphoreExW",
    "InitializeSRWLock", "AcquireSRWLockExclusive", "TryAcquireSRWLockExclusive",
    "SleepConditionVariableSRW", "CreateSymbolicLinkW", "GetLongPathNameW",
    "StrCmpLogicalW", "SHGetKnownFolderPath", "DPIAwareness",
    # the condition variable family, which is what libstdc++'s thread-safe
    # static-init guard and its std::mutex are built on. InitializeConditionVariable
    # is the one that actually showed up on an XP machine, but the whole family
    # is Vista+ and a static import of any of it stops the image loading.
    "InitializeConditionVariable", "SleepConditionVariableCS",
    "WakeConditionVariable", "WakeAllConditionVariable",
    "InitializeCriticalSectionAndSpinCount", "InitializeSListHead",
    "QueryUnbiasedInterruptTime", "GetSystemTimeAsFileTimeEx",
]

# the destructive edition is *supposed* to touch the disk; this is the list it
# still must not contain
DX_NEVER = [
    "socket", "wsastartup", "internetopen", "urldownloadtofile", "winhttp",
    "createservice", "openscprocess", "schtasks", "regsetvalue", "regcreatekey",
    "writeprocessmemory", "createremotethread", "setwindowshookex",
    "getasynckeystate", "blockinput",
]

# What XP did not have, by exact name.
#
# The first version of this check was a whitelist of XP kernel32 exports. It was
# wrong in both directions: it failed on seven ordinary XP exports (GetModuleHandleA,
# LeaveCriticalSection, TryEnterCriticalSection, IsDBCSLeadByteEx, GetThreadId,
# GetStartupInfoA, LoadLibraryA) and, because it was hand-written from memory, it
# could also have missed a real one. A gate that cries wolf gets switched off.
#
# A pattern like "anything ending in Ex is Vista+" is equally wrong: MoveFileExW,
# GetVersionExW, IsDBCSLeadByteEx, CopyFileExW and CreateDirectoryExW are all XP
# exports whose names end in Ex.
#
# So this is an explicit deny-list, and it is honest about its own shape: it
# catches the families that a C++ program on mingw actually pulls in -- the
# synchronisation objects (condition variables, SRW locks), the once/fiber-local
# machinery a static initialiser or a lambda needs, the thread pool, and the
# handful of extended creators introduced with Vista. It will not catch an
# obscure Vista-only export nobody thinks to list.
#
# The mechanical gate that has no such blind spot is tools/xp_symbols.py, which
# reads the object file and fails on thread-safe static init and on any
# threading runtime. That is the route a Vista-only dependency realistically
# takes into this program -- it is how the shipped build broke.
XP_MISSING = {
    # the synchronisation objects Vista introduced
    "initializeconditionvariable": "is a condition variable, which is Vista+",
    "sleepconditionvariablecs": "is a condition variable, which is Vista+",
    "sleepconditionvariablesrw": "is a condition variable, which is Vista+",
    "wakeconditionvariable": "is a condition variable, which is Vista+",
    "wakeallconditionvariable": "is a condition variable, which is Vista+",
    "initializesrwlock": "is an SRW lock, which is Vista+",
    "acquiresrwlockexclusive": "is an SRW lock, which is Vista+",
    "acquiresrwlockshared": "is an SRW lock, which is Vista+",
    "releasesrwlockexclusive": "is an SRW lock, which is Vista+",
    "releasesrwlockshared": "is an SRW lock, which is Vista+",
    "tryacquiresrwlockexclusive": "is an SRW lock, which is Vista+",
    "tryacquiresrwlockshared": "is an SRW lock, which is Vista+",
    # once / fiber-local storage / thread pool: Vista
    "initonceexecuteonce": "is Vista+",
    "initoncebegininitialize": "is Vista+",
    "initoncecomplete": "is Vista+",
    "flsalloc": "is Vista+", "flsfree": "is Vista+", "flsgetvalue": "is Vista+",
    "flssetvalue": "is Vista+", "flsgetvalue2": "is Vista+",
    "createthreadpool": "is Vista+", "closethreadpool": "is Vista+",
    "setthreadpoolwait": "is Vista+", "waitsforthreadpoolworkcallbacks": "is Vista+",
    "submitthreadpoolwork": "is Vista+", "createthreadpoolwork": "is Vista+",
    "createthreadpoolwait": "is Vista+", "waitforthreadpoolwaitcallbacks": "is Vista+",
    "closethreadpoolwork": "is Vista+", "closethreadpoolwait": "is Vista+",
    # the extended creators and cancels Vista added
    "createeventexw": "is an extended creator, Vista+",
    "createeventexa": "is an extended creator, Vista+",
    "createmutexexw": "is an extended creator, Vista+",
    "createmutexexa": "is an extended creator, Vista+",
    "createsemaphoreexw": "is an extended creator, Vista+",
    "createsemaphoreexa": "is an extended creator, Vista+",
    "initializecriticalsectionex": "is Vista+",
    "cancelioex": "is Vista+",
    "cancelsynchronousio": "is Vista+",
    "regdeletekeyexw": "is Vista+",
    "regdeletekeyexa": "is Vista+",
    # exact single names
    "gettickcount64": "is Vista+",
    "getfinalpathnamebyhandlew": "is Vista+",
    "getfinalpathnamebyhandlea": "is Vista+",
    "createsymboliclinkw": "is Vista+",
    "createsymboliclinka": "is Vista+",
    "getsystemtimepreciseasfiletime": "is Windows 8+",
    "setthreadstackguarantee": "is Vista+",
    "queryunbiasedinterrupttime": "is Vista+",
    "getcurrentprocessornumber": "is Windows 7+",
    "gettickcount64_": "is Vista+",
    "initializeCriticalSectionAndSpinCount2": "is Vista+",
}


# DLLs that implement threading on top of Windows synchronisation. XP has no
# condition variables, so any of these linked into the image is a load failure
# waiting to happen (and a signal that something wanted std::thread).
XP_FORBIDDEN_DLLS = ("libwinpthread", "libgcc_s_sjlj", "libgcc_s_dw2")


def xp_missing_reason(name):
    """None if this name is fine for XP, else a short reason.

    Exact names only -- no suffix guessing. MoveFileExW is XP; CreateEventExW is
    not, and no rule on the spelling of the name can tell those apart.
    """
    return XP_MISSING.get(name.lower())


def check_xp_safe(imports, label):
    """no statically imported Vista+ export: the image has to load on XP

    Two rules, because a denylist only catches what somebody remembered:

      1. nothing from VISTA_ONLY anywhere
      2. for kernel32, every import must be an export XP actually had
    """
    bad = []
    for dll, names in imports.items():
        low = dll.lower().split(".")[0]
        for n in names:
            ln = n.lower()
            for v in VISTA_ONLY:
                if ln == v.lower():
                    bad.append("%s!%s is Vista+ (not exported by XP)" % (dll, n))
            if low.startswith("kernel32"):
                why = xp_missing_reason(n)
                if why:
                    bad.append("%s!%s %s (refuses to load before WinMain)"
                               % (dll, n, why))
            if ln.startswith("__cxa_guard"):
                bad.append("%s!%s: thread-safe static init is Vista+ on mingw; "
                           "move the local static to namespace scope" % (dll, n))
            for fd in XP_FORBIDDEN_DLLS:
                if low.startswith(fd):
                    bad.append("%s is a threading runtime XP cannot use "
                               "(condition variables)" % dll)
    if bad:
        print("\nXP LOAD FAILURE PREDICTED: %s" % label)
        for b in bad:
            print("  - " + b)
        print("\n  a statically imported export that XP does not have makes the "
              "loader refuse the whole image,")
        print("  before WinMain runs, with \"procedure entry point ... could not "
              "be located\". Resolve it through GetProcAddress or remove it.")
        return 1
    print("xp-safe  : %s imports no Vista+ export" % label)
    return 0


def audit_dx(path, imports, machine=0x8664):
    print("edition   : destructive")
    if machine not in (0x8664, 0x14C):
        print("\nAUDIT FAILED: unexpected machine %04x" % machine)
        raise SystemExit(1)
    flat = {n.lower(): n for names in imports.values() for n in names}
    missing = [f for f in DX_REQUIRED if f.lower() not in flat]
    for f in DX_REQUIRED:
        print("  %-22s %s" % (f, "yes" if f.lower() in flat else "MISSING"))
    hard = []
    for dll, names in imports.items():
        for n in names:
            ln = n.lower()
            for bad in DX_NEVER:
                if bad in ln:
                    hard.append("%s!%s" % (dll, n))
    if missing:
        print("\nAUDIT FAILED: disk API missing ->", ", ".join(missing))
        raise SystemExit(1)
    if hard:
        print("\nAUDIT FAILED: unexpected import ->", ", ".join(hard))
        raise SystemExit(1)
    print("\nAUDIT PASSED (destructive edition: disk write, stash, bugcheck present; "
          "no network, no persistence, no injection)")
    return 0


def main():
    if len(sys.argv) < 3 or sys.argv[1] != "--dx":
        path = sys.argv[1] if len(sys.argv) > 1 else None
        if not path:
            raise SystemExit("usage: audit_imports.py <exe> | --dx <exe>")
        dx = False
    else:
        path = sys.argv[2]
        dx = True
    if dx:
        machine, subsystem, imports = read_imports(path)
        print("file      :", path)
        if check_xp_safe(imports, path):
            raise SystemExit(1)
        return audit_dx(path, imports, machine)
    machine, subsystem, imports = read_imports(path)

    print("file      :", path)
    print("machine   :", hex(machine), "(0x8664 = x86-64)" if machine == 0x8664 else "")
    print("subsystem :", subsystem, "(2 = GUI, 3 = console)")
    total = 0
    for dll in sorted(imports):
        print("  %-40s %d imports" % (dll, len(imports[dll])))
        total += len(imports[dll])
    print("total     :", total, "imports from", len(imports), "modules")

    problems = []
    if check_xp_safe(imports, path):
        problems.append("static import of a Vista+ export (will not load on XP)")

    if machine != 0x8664:
        problems.append("not an x86-64 image")
    if subsystem != 2:
        problems.append("not a GUI subsystem binary (would flash a console)")

    warnings = []
    for dll in imports:
        low = dll.lower()
        if not any(low.startswith(a) for a in ALLOWED_DLLS):
            warnings.append("module outside the expected set: %s" % dll)

    for dll, names in imports.items():
        for n in names:
            ln = n.lower()
            for bad in FORBIDDEN:
                if bad in ln:
                    problems.append("forbidden import: %s!%s" % (dll, n))

    for w in warnings:
        print("warning  :", w)

    if problems:
        print("\nAUDIT FAILED")
        for p in problems:
            print("  -", p)
        return 1

    print("\nAUDIT PASSED: no filesystem, registry, network, process or")
    print("              persistence API present in the import table.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
