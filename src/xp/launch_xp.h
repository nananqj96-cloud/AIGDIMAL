// ============================================================================
//  src/xp/launch_xp.h -- the XP entry, and the thing XP actually needs help
//  with: a virtual machine that is going to lose its boot sector should have
//  a snapshot, and XP has no such concept. So before anything is checked, the
//  launcher offers to copy the disk to the D: drive if there is one.
// ============================================================================
#pragma once

#include "app.h"

// XP has no VSS worth using and no built-in image tool, so the honest offer is
// a raw copy of the whole physical disk to a file the host shared in through
// VBox's shared folders or a second virtual disk.
static bool offerDiskCopy()
{
    wchar_t letter = 0;
    DWORD mask = GetLogicalDrives();
    for (wchar_t c = L'D'; c <= L'Z'; ++c)
        if (mask & (1 << (c - L'A')))
        {
            UINT t = GetDriveTypeW(L"D:\\");
            (void)t;
            letter = c;
            break;
        }
    if (!letter) return true;               // nothing to offer, carry on

    wchar_t q[1024];
    wsprintfW(q,
              L"a second drive exists (\\(%c:).\n\n"
              L"before anything happens, this can copy this machine's entire "
              L"physical disk to a file on that drive so the boot sector can "
              L"be put back afterwards.\n\n"
              L"it reads every sector, so on a 4 giB virtual disk it takes a "
              L"few minutes and needs 4 giB of free space on \\(%c:).\n\n"
              L"copy the disk first?",
              letter, letter);
    (void)0;
    int r = MessageBoxW(nullptr, q, L"KIC 8462852 DX (XP) - disk copy",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_TOPMOST);
    if (r != IDYES) return true;   // declined the copy, not the run

    wchar_t out[64];
    wsprintfW(out, L"%c:\\kic8462852_disk_backup.raw", letter);

    HANDLE src = CreateFileW(L"\\\\.\\PhysicalDrive0", GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, 0, nullptr);
    if (src == INVALID_HANDLE_VALUE) return true;

    DISK_GEOMETRY_EX geo = {};
    DWORD got = 0;
    LONGLONG total = 0;
    if (DeviceIoControl(src, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0,
                        &geo, sizeof(geo), &got, nullptr))
        total = geo.DiskSize.QuadPart;
    else
    {
        LARGE_INTEGER sz;
        if (GetFileSizeEx(src, &sz)) total = sz.QuadPart;
    }

    HANDLE dst = CreateFileW(out, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (dst == INVALID_HANDLE_VALUE) { CloseHandle(src); return true; }

    static char buf[1 << 20];
    LONGLONG done = 0;
    DWORD wrote = 0;
    while (done < total)
    {
        DWORD want = (DWORD)((total - done) < (LONGLONG)sizeof(buf)
                             ? (total - done) : (LONGLONG)sizeof(buf));
        DWORD n = 0;
        if (!ReadFile(src, buf, want, &n, nullptr) || n == 0) break;
        if (!WriteFile(dst, buf, n, &wrote, nullptr) || wrote != n) break;
        done += n;
    }
    FlushFileBuffers(dst);
    CloseHandle(dst);
    CloseHandle(src);

    wchar_t done_msg[512];
    wsprintfW(done_msg,
              L"copied %I64d of %I64d bytes to\n%s\n\ncontinuing.",
              done, total, out);
    MessageBoxW(nullptr, done_msg, L"KIC 8462852 DX (XP)",
                MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
    return true;
}

// XP bugcheck: SeShutdownPrivilege + InitiateSystemShutdownEx with force and
// reboot. $C000021A - the same code the machine would have bugchecked with.
static bool xpBugcheck()
{
    HANDLE tok = nullptr;
    bool ok = false;
    if (OpenProcessToken(GetCurrentProcess(),
                         TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok))
    {
        TOKEN_PRIVILEGES tp = {};
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege",
                                  &tp.Privileges[0].Luid))
        {
            AdjustTokenPrivileges(tok, FALSE, &tp, 0, nullptr, nullptr);
            // 0x00000000 -> immediate, force apps closed, reboot after
            wchar_t reason[] = L"KIC 8462852: $C000021A {Fatal System Error}";
            ok = InitiateSystemShutdownExW(nullptr, reason,
                                           0, TRUE, TRUE,
                                           SHTDN_REASON_MAJOR_SYSTEM |
                                           SHTDN_REASON_MINOR_HUNG |
                                           SHTDN_REASON_FLAG_PLANNED) != 0;
        }
        CloseHandle(tok);
    }
    if (!ok) ok = ExitWindowsEx(EWX_REBOOT | EWX_FORCE, 0) != 0;
    return ok;
}
