// src/xp/main_xp.cpp -- KIC8462852DX-xp.exe
//
// 32-bit, subsystem 5.01, Windows XP / 2000. Same gate, same five doors, same
// boot sector, same show. The two differences are forced by the OS:
//
//   no UAC  -> the launcher checks for admin and says so instead of failing
//              halfway through the disk write
//   no bugcheck -> InitiateSystemShutdownExW with force, which produces the
//              real "Windows is shutting down" and a restart with the new boot
//              sector already in place

#include "launch_xp.h"
#include "build_id.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmd, int)
{
    bool restore = cmd && (strstr(cmd, "-restore") != nullptr);
    bool diag    = cmd && (strstr(cmd, "-diag") != nullptr);
    if (diag) return appMain(hInst, APP_DIAG);
    if (restore) return appMain(hInst, APP_RESTORE);

    g_bugcheck = xpBugcheck;
    // one dialog before the gate, not two: the copy offer explains what it is
    // for, and only if the user says to go ahead do we reach the elevation
    // check. the other order asked for a 4 GiB copy and then refused to run.
    if (!offerDiskCopy()) return 0;
    return appMain(hInst, APP_RUN);
}
