// src/xp/main_xp.exe -- KIC8462852DX-xp.exe
//
// 32-bit, subsystem 5.01, Windows XP / 2000. Same warnings, same boot sector,
// same Windows 666 payload. Two things are forced by the OS:
//
//   no UAC       -> the launcher checks for admin itself and says so instead of
//                   failing halfway through the disk write
//   no bugcheck  -> InitiateSystemShutdownExW with force, which produces the
//                   real "Windows is shutting down" and a restart into the
//                   sector that was just written
//
// This file is the entry point and nothing else: everything it does lives in
// app.h, so the XP edition and the Vista+ edition cannot drift apart.

#include "launch_xp.h"
#include "build_id.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmd, int)
{
    bool restore = cmd && (strstr(cmd, "-restore") != nullptr);
    bool diag    = cmd && (strstr(cmd, "-diag") != nullptr);
    if (diag)    return appMain(hInst, APP_DIAG);
    if (restore) return appMain(hInst, APP_RESTORE);

    g_bugcheck = xpBugcheck;

    // one dialog before the warnings, not after them: if there is a second disk
    // it is offered as a place to put a copy, and declining the copy does not
    // decline the run
    if (!offerDiskCopy()) return 0;

    return appMain(hInst, APP_RUN);
}
