// src/main_dx.cpp -- KIC8462852DX.exe
//
// the whole flow lives in app.h; this file only owns the entry point and the
// command line. -restore is the way back if a disk ever needs it, and it is
// the only thing that skips the gate.

#include "app.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmd, int)
{
    bool restore = cmd && (strstr(cmd, "-restore") != nullptr);
    return appMain(hInst, restore);
}
