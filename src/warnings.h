// ============================================================================
//  src/warnings.h -- five doors, all of which have to open.
//
//  Each is MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2, so the default is No.
//  Any No, or closing the box, aborts the whole program: the caller gets false
//  and nothing is opened, written or drawn.
// ============================================================================
#pragma once

#include <windows.h>

static bool warnBox(const wchar_t* caption, const wchar_t* body)
{
    int r = MessageBoxW(nullptr, body, caption,
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 |
                        MB_TOPMOST | MB_SETFOREGROUND);
    return r == IDYES;
}

static bool warningsFive()
{
    const wchar_t* c1 = L"KIC 8462852 DX  -  warning 1 of 5";
    const wchar_t* m1 =
        L"this is the destructive one.\n"
        L"\n"
        L"not the one you ran before. that one painted on your desktop and\n"
        L"gave it back. this one writes a new boot sector over the one your\n"
        L"machine is using, and then it does not give anything back.\n"
        L"\n"
        L"if you press yes to all five of these, the next time this computer\n"
        L"starts it will not have an operating system on it. it will show a\n"
        L"logo and stop. the logo is arena.ai. that is the entire boot process.\n"
        L"\n"
        L"VIRTUAL MACHINE ONLY. a disposable one, with a snapshot taken, on a\n"
        L"host you do not care about. not your laptop. not your desktop. not\n"
        L"the machine you are reading this on.\n"
        L"\n"
        L"FLASHING LIGHTS WARNING, PART ONE.\n"
        L"the minute of visuals at the end is a strobe. seven movements, each\n"
        L"one violent, the last one flashing on every beat at two hertz, full\n"
        L"screen, no window, straight onto the desktop. if you have epilepsy\n"
        L"or any photosensitivity, this can take you out of the chair. a\n"
        L"seizure is not a small thing: it is the kind of thing that ends with\n"
        L"somebody on the floor and somebody else calling an ambulance, and in\n"
        L"the genuinely bad cases people have lost vision from repeated\n"
        L"exposure. not going blind watching a video is worth more than\n"
        L"watching a video.\n"
        L"\n"
        L"there is no cancel key once it starts. no escape, no alt-f4, no\n"
        L"task manager, because it ends itself in a bugcheck.\n"
        L"\n"
        L"first door, of five. send it?";

    const wchar_t* c2 = L"KIC 8462852 DX  -  warning 2 of 5";
    const wchar_t* m2 =
        L"door two.\n"
        L"\n"
        L"to be very clear about the sequence, because people skim:\n"
        L"  1  your MBR is overwritten silently, before a single pixel is\n"
        L"     drawn. no progress bar, no dialog, nothing to watch. it takes\n"
        L"     about a millisecond and it is not reversible from inside\n"
        L"     windows.\n"
        L"  2  the original is stashed on the disk and copied to\n"
        L"     mbr_backup.bin next to the exe, so there is a way back if you\n"
        L"     can boot from a usb stick and know what to do with it. most\n"
        L"     people will not.\n"
        L"  3  sixty seconds of GDI on the real desktop, bytebeat at 120 bpm.\n"
        L"  4  bugcheck 0xC000021A. the machine goes down where it stands.\n"
        L"\n"
        L"FLASHING LIGHTS WARNING, PART TWO, AND THEN I WILL STOP SAYING IT.\n"
        L"movement seven strobes. that is not a style choice, it is the\n"
        L"payload. photosensitive epilepsy is a real and common condition and\n"
        L"this program is built to be exactly the input that sets it off. the\n"
        L"eye damage warning is not a joke either: sustained full-screen\n"
        L"flashing at this rate is unpleasant for everyone and dangerous for\n"
        L"some, and the thing people actually risk is a seizure, which can\n"
        L"leave damage behind. sit back, lower the brightness, or stop here.\n"
        L"\n"
        L"if this window is the first one you read: you are about to destroy\n"
        L"the boot sector of the machine you are sitting at.\n"
        L"\n"
        L"second door, of five. this was made by ai for a video.";

    const wchar_t* c3 = L"KIC 8462852 DX  -  warning 3 of 5";
    const wchar_t* m3 =
        L"door three. the machine check.\n"
        L"\n"
        L"we looked for a hypervisor before showing you any of this. we found\n"
        L"one, or we would not be here. that is a heuristic, not a guarantee.\n"
        L"it is entirely possible to run a virtual machine that hides itself\n"
        L"well enough to fool it, and if that is what happened then this\n"
        L"program is now pointed at a physical disk.\n"
        L"\n"
        L"so: are you certain you are in a virtual machine?\n"
        L"  - not remote desktop. not a sandbox. not a container. not\n"
        L"    \"basically a vm\" because you have a second partition.\n"
        L"  - a virtual machine with a snapshot, so that when this is over\n"
        L"    you can roll the snapshot back and get the disk back.\n"
        L"  - a host machine that is not the one you would miss.\n"
        L"\n"
        L"if the answer is anything other than an immediate yes, press no.\n"
        L"pressing no costs you nothing. there is no partial run, no demo\n"
        L"mode, no safe version of door 4.\n"
        L"\n"
        L"door three, of five. send it?";

    const wchar_t* c4 = L"KIC 8462852 DX  -  warning 4 of 5";
    const wchar_t* m4 =
        L"door four. the backup door.\n"
        L"\n"
        L"here is where the original boot sector ends up:\n"
        L"  - LBA 1 of the disk, if the disk is MBR.\n"
        L"  - LBA 34, if the disk is GPT, because LBA 1 is the GPT header and\n"
        L"    LBA 2 through 33 are the partition entries. writing the stash\n"
        L"    there would destroy the partition table before the system ever\n"
        L"    got a chance to fail properly.\n"
        L"  - mbr_backup.bin, next to the exe, 512 bytes.\n"
        L"\n"
        L"to get the machine back you need to boot something that is not this\n"
        L"disk, copy those 512 bytes back to LBA 0, and hope the rest of the\n"
        L"disk is where you left it. that is a real procedure, with real ways\n"
        L"to get it wrong, and it is not something to attempt on a machine you\n"
        L"need this week.\n"
        L"\n"
        L"last chance to change your mind and lose nothing.\n"
        L"\n"
        L"door four, of five. send it?";

    const wchar_t* c5 = L"KIC 8462852 DX  -  warning 5 of 5";
    const wchar_t* m5 =
        L"door five. this is the one that counts.\n"
        L"\n"
        L"after this dialog closes there are no more dialogs. the disk write\n"
        L"starts immediately, the desktop starts tearing immediately, and the\n"
        L"only thing that ends it is the machine going down.\n"
        L"\n"
        L"  MBR        overwritten, silently, before anything is drawn\n"
        L"  STASH      LBA 1 (MBR) or LBA 34 (GPT), plus mbr_backup.bin\n"
        L"  VISUALS    60 seconds of GDI on the real desktop\n"
        L"  AUDIO      bytebeat, 120 bpm, every cut on a bar line\n"
        L"  ENDING     bugcheck 0xC000021A\n"
        L"\n"
        L"there is no exit key. window close is ignored. this is not a demo\n"
        L"and there is no undo in the running system.\n"
        L"\n"
        L"if you are in a virtual machine, with a snapshot, and you want the\n"
        L"footage: yes.\n"
        L"\n"
        L"if you are anywhere else: no, and then close this and go outside.\n"
        L"\n"
        L"final door, of five.";

    if (!warnBox(c1, m1)) return false;
    if (!warnBox(c2, m2)) return false;
    if (!warnBox(c3, m3)) return false;
    if (!warnBox(c4, m4)) return false;
    if (!warnBox(c5, m5)) return false;
    return true;
}
