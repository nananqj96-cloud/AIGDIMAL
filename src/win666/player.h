// ============================================================================
//  src/win666/player.h -- Windows 666 as a programme that does not touch a disk.
//
//  Windows 666, the payload, as it was written: five warnings that say what
//  they mean, then the fake installer, the cursed desktop, notes.exe, the
//  door, the story, clickme.exe and the last scream.
//
//  This file is the whole product without the MBR write and without the
//  bugcheck: the same show.h, step.h, runner.h and sfx.h as the DX edition,
//  driven by the same message loop, and nothing from mbr.h.
//
//  What the DX edition does around the show, and this one does not:
//
//      DX                                       Windows666.exe
//      --                                       --------------
//      requireAdministrator manifest            asInvoker, no elevation
//      raw write to PhysicalDrive0 LBA 0        nothing; no disk handle
//      bugcheck / forced reboot at the end      the window closes
//
//  Everything else -- the warnings, the installation that turns red at 50 %,
//  the missing system.dll, the desktop, the start menu door, notes.exe, the
//  story, clickme.exe dragging My Computer into the Recycle Bin, the scream --
//  is the same code.
//
//  One difference that is not voluntary: the DX edition draws the show only
//  after it has written the boot sector, because that write is the point of it.
//  The last warning here says the same things and then starts the show.
// ============================================================================
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstring>

#define W6_STANDALONE_WARNINGS
#include "warn.h"              // the five doors, worded for an edition with no disk write
#include "show.h"
#include "softrender.h"
#include "step.h"
#include "runner.h"          // Screen, Fonts, Audio, W6App, w6Run

// ---------------------------------------------------------------------------
//  the one thing runner.h's timer calls at the end of a show
//
//  runner.h is shared with the DX edition, where the last scream asks for a
//  bugcheck (NtRaiseHardError, then ExitWindowsEx). A programme that promises
//  not to hurt the machine keeps the show and drops the crash, so the callback
//  is weak here: no bugcheck, no shutdown, just close the window.
// ---------------------------------------------------------------------------
static bool w6NoEnding()
{
    return false;             // "no bugcheck was raised; close normally"
}

static int w6PlayerMain(HINSTANCE hInst)
{
    w6Ending = w6NoEnding;    // the show closes; the machine is not touched

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    // the five doors, unchanged from the DX edition, text and defaults
    if (!warnFive()) return 0;

    if (!w6Run(hInst))
    {
        MessageBoxW(nullptr,
                    L"the window could not be created, so nothing was drawn.\n\n"
                    L"nothing on this machine was opened, written or changed.",
                    L"Windows 666", MB_OK | MB_ICONERROR | MB_TOPMOST);
        return 1;
    }
    return 0;
}
