// ============================================================================
//  src/win666/step.h -- the story, advanced by time and clicks.
//
//  One function, called once per frame: it ages the current stage, fires the
//  cues, and handles the clicks that land in it. It is deliberately free of
//  Win32 so the same transitions can be replayed offline and checked (see
//  tools/win666story.cpp, which asserts the whole timeline).
//
//  The rules the spec fixes:
//    * No button never means "no" -- it deletes itself, every time
//    * the close box deletes itself too, where the spec says so
//    * notes.exe's story cannot be skipped once YES is pressed
//    * nothing happens on the desktop until notes.exe has been read
//    * clickme.exe only exists after the door event
//    * the trash animation ends in a scream and a bugcheck, never in a dialog
// ============================================================================
#pragma once

#include "show.h"

// durations in ms
static const int INSTALL_TAIL_MS = 10000;  // from YES to the desktop
static const int INSTALL_MIN_MS  = 22000;  // 50% + the tail: the floor on a real run
static const int INSTALL_ASK_MS  = 12000;
static const int STORY_MS        = 14000;
static const int DOOR_KNOCK_MS   = 6000;
static const int DOOR_TEXT_MS    = 3000;
static const int DOOR_SCREAM_MS  = 3000;
static const int SCARE_LINE_MS   = 5500;   // "look behind you" waits ~5 s
static const int BUZZ_MS         = 6000;
static const int TRASH_MOVE_MS   = 3200;
static const int END_SCREAM_MS   = 2500;
static const int WALLPAPER_MS    = 9000;

// cue returns are collected so the platform layer can start sounds
struct StepOut
{
    int  cue = CUE_NONE;
    bool wantBugcheck = false;
    bool done = false;
};

static inline void stepFire(StepOut& o, int cue)
{
    // one cue per frame is enough: every cue here is a start, not a toggle
    if (o.cue == CUE_NONE) o.cue = cue;
}

// ---- click dispatch -------------------------------------------------------
// (mx,my) is in screen coordinates. Returns true if the click was consumed.
static inline bool w666Click(W666& s, int mx, int my, StepOut& o)
{
    switch (s.stage)
    {
    case W6_INSTALL:
    {
        // the first question: Install Windows 666? NO deletes itself, and the
        // X deletes itself too, so the only way on is YES
        if (!s.installPromptDone)
        {
            Dialog d;
            installPromptBox(s, d);
            if (dialogHitNo(d, mx, my)) { s.installPromptNo = false; return true; }
            if (dialogHitClose(d, mx, my)) { s.installPromptClose = false; return true; }
            if (dialogHitYes(d, mx, my))
            {
                s.installPromptDone = true;
                s.stageMs = 0;
                return true;
            }
            return true;                    // the installer waits for an answer
        }
        if (!s.installAsked || s.installDismissed) return false;
        Dialog d;
        d.x = s.W / 2 - 280; d.y = s.H / 2 - 80; d.w = 560; d.h = 190;
        d.noVisible = s.installNoVisible;
        d.closeVisible = s.installCloseVisible;
        if (dialogHitNo(d, mx, my)) { s.installNoVisible = false; return true; }
        if (dialogHitClose(d, mx, my)) { s.installCloseVisible = false; return true; }
        if (dialogHitYes(d, mx, my)) { s.installDismissed = true; return true; }
        return false;
    }

    case W6_DESKTOP:
    {
        // start menu open: the door is the only interactive thing in it
        if (s.startOpen)
        {
            StartMenuBox b = startMenuBox(s);
            if (mx >= b.x + 18 && mx < b.x + b.w - 18 &&
                my >= b.doorY - 6 && my < b.doorY + 56)
            {
                s.startOpen = false;
                s.doorEventSeen = true;
                s.doorPhase = 0; s.doorTimer = 0;
                s.go(W6_DOOR);
                stepFire(o, CUE_KNOCK);
                return true;
            }
            // anything else closes it
            s.startOpen = false;
            return true;
        }

        // the orb
        if (my >= s.H - 40 && mx < 56)
        {
            s.startOpen = true;
            s.notesOpen = false;
            return true;
        }

        // notes.exe
        if (!s.notesOpen && mx >= NOTES_ICON_X && mx < NOTES_ICON_X + 50 &&
            my >= NOTES_ICON_Y && my < NOTES_ICON_Y + 70)
        {
            s.notesOpen = true;
        s.notesOpened = true;
            s.notesNoVisible = true;
            s.notesCloseVisible = true;
            s.go(W6_NOTES);
            return true;
        }

        // clickme.exe, only after the door
        if (s.doorEventSeen && !s.trashDone &&
            mx >= CLICKME_ICON_X && mx < CLICKME_ICON_X + 50 &&
            my >= CLICKME_ICON_Y && my < CLICKME_ICON_Y + 70)
        {
            s.trashNoVisible = true;
            s.trashCloseVisible = true;
            s.trashAnswer = false;
            s.clickmeOpened = true;
            s.go(W6_TRASH_ASK);
            return true;
        }
        return false;
    }

    case W6_NOTES:
    {
        Dialog d;
        notesDialogBox(s, d);
        int w = 560, h = 380, x = s.W / 2 - w / 2, y = s.H / 2 - h / 2;
        d.x = x + 24; d.y = y + h - d.h - 20; d.w = w - 48;

        if (dialogHitNo(d, mx, my)) { s.notesNoVisible = false; return true; }
        if (dialogHitClose(d, mx, my)) { s.notesCloseVisible = false; return true; }
        if (dialogHitYes(d, mx, my))
        {
            s.notesOpen = false;
            s.storyFrame = 0;
            s.storySeen = true;
            s.go(W6_STORY);
            stepFire(o, CUE_SCREAM);
            return true;
        }
        // the X on the notes window itself just closes the window
        if (mx >= x + w - 30 && mx < x + w - 8 && my >= y + 5 && my < y + 24)
        {
            s.notesOpen = false;
            s.go(W6_DESKTOP);
            return true;
        }
        return false;
    }

    case W6_TRASH_ASK:
    {
        Dialog d;
        trashDialogBox(s, d);
        if (dialogHitNo(d, mx, my)) { s.trashNoVisible = false; return true; }
        // clickme.exe is the one dialog whose X actually closes it: NO deletes
        // itself forever, but the X is a way out of this question
        if (dialogHitClose(d, mx, my))
        {
            s.trashCloseVisible = true;
            s.go(W6_DESKTOP);
            return true;
        }
        if (dialogHitYes(d, mx, my))
        {
            s.trashAnswer = true;
            s.trashX = 0; s.trashY = 0; s.trashT = 0;
            s.go(W6_TRASH_MOVE);
            stepFire(o, CUE_THEME_START);
            return true;
        }
        return false;
    }

    case W6_DOOR:
        // during the knock, a click on the door opens it early
        if (s.doorPhase == 0 && my > s.H / 2 - 180 && my < s.H / 2 + 180 &&
            mx > s.W / 2 - 110 && mx < s.W / 2 + 110)
        {
            s.doorTimer = DOOR_KNOCK_MS;
        }
        return true;

    case W6_DONE:
        // the last screen stays until it is dismissed by the caller
        return true;

    default:
        return true;    // a cutscene swallows clicks
    }
}

// ---- one tick --------------------------------------------------------------
static inline void w666Step(W666& s, int dtMs, StepOut& o)
{
    if (dtMs > 200) dtMs = 200;         // never skip a whole stage on a stall
    // add() ages both the stage and the total; doing it twice made every stage
    // run at double speed, which the story test caught ("installer still
    // running at 12 s" failing because it had already finished at 12 s)
    s.add(dtMs);

    switch (s.stage)
    {
    case W6_INSTALL:
    {
        // nothing is installed until the first question has been answered
        if (!s.installPromptDone) break;

        // 0-50 % over the first INSTALL_ASK_MS, then 50-99 % while the dialog is
        // up, then the tail after YES. The bar never reaches 100 before the
        // desktop, because 100 % is the joke this installer is not making.
        int pct;
        if (s.stageMs < INSTALL_ASK_MS)
            pct = s.stageMs * 50 / INSTALL_ASK_MS;
        else if (!s.installDismissed)
            pct = 50 + (s.stageMs - INSTALL_ASK_MS) * 49 / 40000;
        else
            pct = 50 + (s.stageMs - INSTALL_ASK_MS) * 49 / INSTALL_TAIL_MS;
        if (pct > 99) pct = 99;
        s.installPct = pct;
        if (s.installPct >= 50 && !s.installRed)
        {
            s.installRed = true;
            s.flash = 160;
            stepFire(o, CUE_CHIME);
        }
        if (s.installRed && !s.installAsked && s.stageMs >= INSTALL_ASK_MS)
        {
            s.installAsked = true;
            s.installNoVisible = true;
            s.installCloseVisible = true;
        }
        // the installer only finishes once the question has been answered
        if (s.installDismissed &&
            s.stageMs >= INSTALL_ASK_MS + INSTALL_TAIL_MS)
        {
            s.notesOpen = false;
            s.go(W6_DESKTOP);
            stepFire(o, CUE_THEME_START);
        }
        break;
    }

    case W6_NOTES:
        break;                          // waits for the click

    case W6_DESKTOP:
        s.wallTimer += dtMs;
        if (s.wallTimer >= WALLPAPER_MS)
        {
            s.wallTimer = 0;
            s.wallpaper = (s.wallpaper + 1) % 3;
        }
        break;

    case W6_STORY:
        s.storyFrame = s.stageMs / 60;
        if (s.stageMs >= STORY_MS)
        {
            s.storyFrame = 0;
            s.go(W6_DESKTOP);
            s.startOpen = false;
        }
        break;

    case W6_DOOR:
        s.doorTimer += dtMs;
        if (s.doorPhase == 0 && s.doorTimer >= DOOR_KNOCK_MS)
        {
            s.doorPhase = 1;
            s.doorTimer = 0;
        }
        else if (s.doorPhase == 1 && s.doorTimer >= DOOR_TEXT_MS)
        {
            // black out first. The face then arrives out of total darkness
            // rather than replacing a picture that was already on screen --
            // this is the step that makes it a scare instead of a transition.
            s.doorPhase = 2;
            s.doorTimer = 0;
            s.blackoutTarget = 255;
            stepFire(o, CUE_SCREAM);
        }
        else if (s.doorPhase == 2)
        {
            // 180 ms of black, then the face, then it holds
            if (s.doorTimer >= 180 && s.blackout > 0) s.blackoutTarget = 0;
            if (s.doorTimer >= DOOR_SCREAM_MS)
            {
                s.scareIsBehind = (s.rnd(2) == 0);
                s.blackoutTarget = 0;
                s.go(W6_SCARE_LINE);
            }
        }
        break;

    case W6_SCARE_LINE:
        if (s.scareIsBehind)
        {
            // "look behind you" waits, then buzzes
            if (s.stageMs >= SCARE_LINE_MS)
            {
                s.mosaic = 0;
                s.go(W6_BUZZ);
                stepFire(o, CUE_BUZZ);
            }
        }
        else if (s.stageMs >= SCARE_LINE_MS)
        {
            s.go(W6_DESKTOP);
        }
        break;

    case W6_BUZZ:
        s.mosaic = s.stageMs / 120;
        if (s.stageMs >= BUZZ_MS)
        {
            s.go(W6_DESKTOP);
            stepFire(o, CUE_THEME_START);
        }
        break;

    case W6_TRASH_ASK:
        break;                          // waits for the click

    case W6_TRASH_MOVE:
    {
        s.trashT = s.stageMs;
        // my computer crawls from the top left to the bin
        int tx = BIN_X - MYPC_ICON_X;
        int ty = BIN_Y - 60 - MYPC_ICON_Y;
        int t = s.stageMs > TRASH_MOVE_MS ? TRASH_MOVE_MS : s.stageMs;
        // ease in: slow start, then it lunges
        double u = (double)t / (double)TRASH_MOVE_MS;
        u = u * u;
        s.trashX = (int)(tx * u);
        s.trashY = (int)(ty * u);
        if (s.stageMs >= TRASH_MOVE_MS)
        {
            s.trashDone = true;
            s.go(W6_END_SCREAM);
            s.blackoutTarget = 255;
            s.shake = 12;
            stepFire(o, CUE_SCREAM);
        }
        break;
    }

    case W6_END_SCREAM:
        if (s.stageMs >= 160 && s.blackout > 0) s.blackoutTarget = 0;
        if (s.stageMs >= END_SCREAM_MS)
        {
            s.go(W6_DONE);
            o.wantBugcheck = true;
            stepFire(o, CUE_BUGCHECK);
        }
        break;

    case W6_DONE:
        o.done = true;
        break;

    default:
        break;
    }

    // the blackout moves towards its target at a fixed rate per millisecond, so
    // it takes the same time to come up and to go down however the frames land
    if (s.blackout != s.blackoutTarget)
    {
        int step = dtMs * 255 / 700;           // ~0.7 s for a full fade
        if (step < 1) step = 1;
        if (s.blackout < s.blackoutTarget)
            s.blackout = s.blackout + step > s.blackoutTarget
                       ? s.blackoutTarget : s.blackout + step;
        else
            s.blackout = s.blackout - step < s.blackoutTarget
                       ? s.blackoutTarget : s.blackout - step;
    }

    // effects decay on the clock, not per frame: a stall or a skipped frame must
    // not leave the screen washed out or shaking
    if (s.shake > 0) s.shake = s.shake > 2 ? s.shake - 2 : 0;
    // a jump-scare flash is a strobe, not a fade: two or three frames of white
    // and then gone. Fading it out over 1.5 s left the face washed pink on the
    // frame that the bugcheck arrives on.
    if (s.flash > 0) s.flash = s.flash > 55 ? s.flash - 55 : 0;
}
