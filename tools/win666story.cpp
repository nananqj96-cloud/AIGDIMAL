// ============================================================================
//  tools/win666story.cpp -- replay the whole story headlessly and assert it.
//
//  This drives exactly the same step.h the exe uses, answers the dialogs the
//  way the spec says a user must be able to, and checks every transition. It
//  catches the class of bug that would otherwise need a VM: a stage that never
//  advances, a No button that does not delete itself, clickme.exe existing
//  before the door, a bugcheck that never fires.
// ============================================================================
#include <cstdio>
#include <cstring>
#include <vector>

#include "win666/show.h"
#include "win666/step.h"

static int failures = 0;
static void check(bool ok, const char* what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

// run a stage for n ms without clicking
static void runMs(W666& s, int ms, int& cueCount, bool& bugcheck)
{
    StepOut o;
    for (int t = 0; t < ms; t += 16)
    {
        o.cue = CUE_NONE; o.wantBugcheck = false;
        w666Step(s, 16, o);
        if (o.cue != CUE_NONE) ++cueCount;
        if (o.wantBugcheck) bugcheck = true;
    }
}

static void click(W666& s, int x, int y)
{
    StepOut o;
    o.cue = CUE_NONE;
    w666Click(s, x, y, o);
}

int main()
{
    W666 s;
    s.W = 1024; s.H = 768;
    int cues = 0;
    bool bug = false;

    // ---- the first question: Install Windows 666?
    // NO deletes itself, the X deletes itself, and only then does YES start
    // the installer. Nothing may be installed before this is answered.
    runMs(s, 2000, cues, bug);
    check(s.installPct == 0, "installer has not started while the question is up");
    {
        Dialog pd;
        installPromptBox(s, pd);
        int yx, nx;
        dialogLayout(pd, yx, nx);
        int py = pd.y + pd.h - 40;
        click(s, nx + 10, py + 10);
        check(!s.installPromptNo, "install prompt: NO removed itself");
        click(s, pd.x + pd.w - 20, pd.y + 15);
        check(!s.installPromptClose, "install prompt: X removed itself");
        check(!s.installPromptDone, "install prompt: clicks did not answer it");
        click(s, yx + 10, py + 10);
        check(s.installPromptDone, "install prompt: YES started the installer");
    }

    // ---- installer
    runMs(s, 12032, cues, bug);           // one tick past the 50% mark
    check(s.stage == W6_INSTALL, "installer still running at 12 s");
    check(s.installPct == 50, "installer is at 50% when it turns red");
    check(s.installRed, "installer has turned red by 12 s (past 50%)");
    check(s.installAsked, "installer has raised the missing-file dialog");

    // No deletes itself, then the X deletes itself, then YES dismisses
    Dialog d;
    d.x = s.W / 2 - 280; d.y = s.H / 2 - 80; d.w = 560; d.h = 190;
    int yesX, noX;
    dialogLayout(d, yesX, noX);
    int by = d.y + d.h - 40;
    click(s, noX + 10, by + 10);
    check(!s.installNoVisible, "installer: NO removed itself");
    click(s, d.x + d.w - 20, d.y + 15);
    check(!s.installCloseVisible, "installer: X removed itself");
    check(s.stage == W6_INSTALL, "installer: clicks did not dismiss it by accident");
    click(s, yesX + 10, by + 10);
    check(s.installDismissed, "installer: YES dismissed the dialog");

    // ---- desktop
    double atYes = s.totalMs;
    runMs(s, 12600, cues, bug);
    check(s.stage == W6_DESKTOP, "installer finished into the desktop");
    // the spec's 20-30 s: 50% at 12 s plus a 10 s tail is 22 s measured from
    // the first frame, and nothing may push it past 30
    double ran = s.totalMs - 0.0;
    printf("      installer ran %.1f s in total\n", ran / 1000.0);
    check(ran >= 20000.0, "installer took at least 20 s");
    check(ran <= 30000.0, "installer took at most 30 s");
    (void)atYes;
    int wallStart = s.wallpaper;
    runMs(s, 11000, cues, bug);           // wallpaper period is 9 s
    check(s.wallpaper != wallStart, "wallpaper changed once in 10 s");

    // clickme.exe must not work yet
    click(s, CLICKME_ICON_X + 10, CLICKME_ICON_Y + 10);
    check(s.stage == W6_DESKTOP, "clickme.exe does nothing before the door");

    // ---- notes.exe, NO removes itself, YES starts the story
    click(s, NOTES_ICON_X + 10, NOTES_ICON_Y + 10);
    check(s.stage == W6_NOTES, "notes.exe opened");
    {
        Dialog nd;
        notesDialogBox(s, nd);
        int w = 560, h = 380, x = s.W / 2 - w / 2, y = s.H / 2 - h / 2;
        nd.x = x + 24; nd.y = y + h - nd.h - 20; nd.w = w - 48;
        int yx, nx;
        dialogLayout(nd, yx, nx);
        int ny = nd.y + nd.h - 40;
        click(s, nx + 10, ny + 10);
        check(!s.notesNoVisible, "notes: NO removed itself");
        click(s, yx + 10, ny + 10);
    }
    check(s.stage == W6_STORY, "notes: YES started the story");

    // story cannot be skipped
    click(s, 500, 400);
    click(s, 10, 10);
    check(s.stage == W6_STORY, "story ignores clicks (cannot be skipped)");
    runMs(s, 9500, cues, bug);
    check(s.stage == W6_DESKTOP, "story ended back on the desktop");

    // ---- the door
    click(s, 20, s.H - 20);                  // open the start menu
    check(s.startOpen, "start menu opened");
    {
        StartMenuBox b = startMenuBox(s);
        click(s, 100, b.doorY + 10);
    }
    check(s.stage == W6_DOOR && s.doorEventSeen, "the door started the door event");
    runMs(s, 6200, cues, bug);
    check(s.doorPhase == 1, "knocking ended, the text is up");
    runMs(s, 3200, cues, bug);
    check(s.doorPhase == 2, "the door opened and the scream fired");
    runMs(s, 3200, cues, bug);
    check(s.stage == W6_SCARE_LINE, "after the scream, one of the two lines");
    bool behind = s.scareIsBehind;
    runMs(s, 6000, cues, bug);
    check(s.stage == (behind ? W6_BUZZ : W6_DESKTOP),
          behind ? "look behind you led to the buzz" : "are you gonna sleep led back to the desktop");
    if (behind)
    {
        runMs(s, 6200, cues, bug);
        check(s.stage == W6_DESKTOP, "the buzz ended back on the desktop");
    }

    // ---- clickme.exe, No removes itself, YES starts the crawl
    click(s, CLICKME_ICON_X + 10, CLICKME_ICON_Y + 10);
    check(s.stage == W6_TRASH_ASK, "clickme.exe opened after the door");
    {
        Dialog td;
        trashDialogBox(s, td);
        int yx, nx;
        dialogLayout(td, yx, nx);
        int ny = td.y + td.h - 40;
        click(s, nx + 10, ny + 10);
        check(!s.trashNoVisible, "trash: NO removed itself");
        // clickme.exe's X really does close the dialog
        click(s, td.x + td.w - 20, td.y + 15);
        check(s.stage == W6_DESKTOP, "trash: X closed the dialog");
        click(s, CLICKME_ICON_X + 10, CLICKME_ICON_Y + 10);   // reopen it
        check(s.stage == W6_TRASH_ASK, "trash: reopened after the X");
        click(s, yx + 10, ny + 10);
    }
    check(s.stage == W6_TRASH_MOVE, "trash: YES started the crawl");
    runMs(s, 3400, cues, bug);
    check(s.stage == W6_END_SCREAM, "the crawl ended in the last scream");
    runMs(s, 2600, cues, bug);
    check(s.stage == W6_DONE, "the story ended");
    check(bug, "a bugcheck was requested at the end");

    printf("\n%s (%d cues fired, bugcheck=%s)\n",
           failures ? "FAILURES" : "all story checks passed", cues, bug ? "yes" : "no");
    return failures ? 1 : 0;
}
