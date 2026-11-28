// ============================================================================
//  src/xp/launch_xp.h -- the XP entry point. This file exists only so the XP
//  edition has its own translation unit; the work is in app.h.
// ============================================================================
#pragma once

#include "app.h"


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
