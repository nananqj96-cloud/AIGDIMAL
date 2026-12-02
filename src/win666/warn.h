// ============================================================================
//  src/win666/warn.h -- five warnings that are not jokes.
//
//  The DX edition's doors were written to be funny. These are not: they state
//  what happens, in order, and the last one says plainly that the machine will
//  not boot afterwards and that the only way back is a VM snapshot. Every one
//  defaults to NO, and any NO or close returns false and nothing is written.
// ============================================================================
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "build_id.h"

struct Door
{
    const wchar_t* title;
    const wchar_t* body;
};

static bool warnOne(const Door& d, int n)
{
    wchar_t title[128];
    wsprintfW(title, L"Windows 666  -  warning %d of 5   [%s]", n, KIC_BUILD_ID);
    // MB_DEFBUTTON2 on every one: the safe answer is the default, always
    int r = MessageBoxW(nullptr, d.body, title,
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_TOPMOST);
    return r == IDYES;
}

// The two doors that describe the boot sector are the DX edition's. The
// standalone Windows 666 (player.h) defines W6_STANDALONE_WARNINGS before
// including this header and gets the same five doors with the same answers,
// minus the claims about a disk write that edition does not do.
static bool warnFive()
{
#ifdef W6_STANDALONE_WARNINGS
    const Door doors[5] = {
        {
            L"this program is malware",
            L"This is not a joke, a demo, or a prank video. It is a fake operating "
            L"system: it will take over the entire screen, draw itself over your "
            L"desktop, and play loud sounds.\n\n"
            L"It shows flashing images and faces. It cannot be closed except by "
            L"ending the process.\n\n"
            L"It does not touch the disk, the registry, the network or your files. "
            L"The next warnings are about what it does to the screen.\n\n"
            L"Continue?"
        },
        {
            L"this covers your whole screen",
            L"It creates a borderless window the size of the primary monitor, "
            L"always on top, and draws every frame itself. The real desktop is "
            L"still behind it.\n\n"
            L"The escape hatch is Alt+F4, or ending the process from another "
            L"machine if this one is not yours.\n\n"
            L"Continue?"
        },
        {
            L"flashing images and loud sounds",
            L"There are jumpscares, a strobing flash and a scream. If you are "
            L"photosensitive or epileptic, do not run this.\n\n"
            L"Turn the volume down before you start.\n\n"
            L"Continue?"
        },
        {
            L"this ends the show, not the machine",
            L"At the end it plays a last scream and closes the window. There is "
            L"no bugcheck in this edition and no shutdown.\n\n"
            L"Nothing after that point is written anywhere.\n\n"
            L"Continue?"
        },
        {
            L"last warning",
            L"Everything above happens. This is the last question, and the "
            L"default is No.\n\n"
            L"Start the show?"
        },
    };
#else
    const Door doors[5] = {
        {
            L"this program is malware",
            L"It is not a joke, a demo, or a prank video. It is written to damage "
            L"the machine it runs on.\n\n"
            L"It will take over the entire screen, play loud sounds, show "
            L"flashing images and faces, and it cannot be closed except by "
            L"ending the process.\n\n"
            L"The next four warnings describe what it does to the disk.\n\n"
            L"Continue?"
        },
        {
            L"this overwrites your boot sector",
            L"Before anything is drawn, this program writes 512 bytes over the "
            L"first sector of PhysicalDrive0. That sector is what the BIOS reads "
            L"to start Windows.\n\n"
            L"It is written BEFORE the show starts, not after. The machine is "
            L"already unable to boot normally while the show is still playing.\n\n"
            L"The original sector is copied to another sector first, and it can "
            L"be restored with -restore from another system.\n\n"
            L"Continue?"
        },
        {
            L"this machine will not start again",
            L"If this is a physical computer, it will not boot after this. There "
            L"is no prompt, no countdown and no undo button. Recovery means a "
            L"Windows install disk and a repair, or removing the disk.\n\n"
            L"If this is a virtual machine, take a snapshot now. A snapshot is "
            L"the only fast way back.\n\n"
            L"Do you understand that this machine will not start again?"
        },
        {
            L"this ends in a forced crash",
            L"At the end of the show it calls NtRaiseHardError with "
            L"0xC000021A. That is the real bugcheck path: the machine will stop "
            L"with a blue screen and restart into the overwritten sector.\n\n"
            L"Nothing after that point returns to your desktop.\n\n"
            L"Continue?"
        },
        {
            L"last warning",
            L"Everything above happens. This is the last question, and the "
            L"default is No.\n\n"
            L"Every previous answer can still be undone by answering No here. "
            L"Nothing has been written yet: the disk is untouched until after "
            L"this dialog.\n\n"
            L"Overwrite the boot sector and start the show?"
        },
    };

#endif

    for (int i = 0; i < 5; ++i)
        if (!warnOne(doors[i], i + 1))
            return false;
    return true;
}
