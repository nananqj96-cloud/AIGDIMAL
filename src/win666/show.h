// ============================================================================
//  src/win666/show.h -- Windows 666, the whole story, as one state machine.
//
//      installer   fake Windows setup, 24 s, flips red at 50 % and throws a
//                  "windowsinstaller.exe was not found" dialog whose No and X
//                  both delete themselves
//      desktop     a cursed Windows 7: horror wallpaper that changes every 9 s,
//                  icons, a start menu with a door in it, notes.exe
//      notes       "do you want to see my story?" -- No deletes itself, YES
//                  plays a story animation that cannot be skipped
//      door        black room, knocking, "open the door...", scream, then a
//                  50/50 line: "are you gonna sleep tonight?" or "look behind
//                  you", and the second one is followed by a mosaic-rainbow buzz
//      trash       clickme.exe offers to drag My Computer into the bin; the
//                  trek is animated, and the impact is a scream and a bugcheck
//
//  Everything is a function of elapsed milliseconds plus a click log, so the
//  same code can be driven by a real window (runner.h) or rasterised offline
//  (tools/win666preview.cpp). That is the only way this much UI gets checked.
// ============================================================================
#pragma once

#include "canvas.h"
#include "ui.h"
#include "sfx.h"

enum W666Stage
{
    W6_INSTALL = 0,
    W6_DESKTOP,
    W6_NOTES,
    W6_STORY,
    W6_DOOR,
    W6_SCARE_LINE,
    W6_BUZZ,
    W6_TRASH_ASK,
    W6_TRASH_MOVE,
    W6_END_SCREAM,
    W6_DONE,
};

enum W666Cue
{
    CUE_NONE = 0,
    CUE_KNOCK,          // three knocks
    CUE_SCREAM,
    CUE_BUZZ,
    CUE_CHIME,
    CUE_THEME_START,
    CUE_THEME_STOP,
    CUE_BUGCHECK,
};

static const wchar_t* W666_Y = L"YES";
static const wchar_t* W666_N = L"NO";

struct W666
{
    int      stage = W6_INSTALL;
    int      stageMs = 0;          // time in the current stage
    double   totalMs = 0;
    int      W = 1024, H = 768;
    uint32_t rng = 0x51ED270Bu;

    // installer
    int      installPct = 0;
    bool     installRed = false;
    bool     installAsked = false;      // the error dialog has appeared
    bool     installNoVisible = true;
    bool     installCloseVisible = true;
    bool     installDismissed = false;

    // the first question, before setup starts
    bool     installPromptDone = false;
    bool     installPromptNo = true;
    bool     installPromptClose = true;

    // desktop
    int      wallpaper = 0;             // index into the three backgrounds
    int      wallTimer = 0;
    bool     startOpen = false;
    bool     notesOpen = false;
    bool     notesDialog = false;
    bool     notesNoVisible = true;
    bool     notesCloseVisible = true;
    bool     storySeen = false;
    bool     doorEventSeen = false;
    bool     trashDone = false;

    // door
    int      doorPhase = 0;             // 0 knock, 1 text, 2 scream
    int      doorTimer = 0;
    bool     scareIsBehind = false;     // the 50/50

    // story
    int      storyFrame = 0;

    // trash
    bool     trashNoVisible = true;
    bool     trashCloseVisible = true;
    bool     trashAnswer = false;
    int      trashX = 0, trashY = 0, trashT = 0;   // animated position

    // effects
    int      shake = 0;
    int      flash = 0;
    int      mosaic = 0;

    int rnd(int n)
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return n > 0 ? (int)(rng % (uint32_t)n) : 0;
    }

    void go(int s) { stage = s; stageMs = 0; }
    void add(int ms) { stageMs += ms; totalMs += ms; }
};

// ---------------------------------------------------------------------------
//  hits: the click targets, in screen coordinates
// ---------------------------------------------------------------------------
static const int NOTES_ICON_X = 40, NOTES_ICON_Y = 40;
static const int CLICKME_ICON_X = 40, CLICKME_ICON_Y = 150;
static const int MYPC_ICON_X = 40, MYPC_ICON_Y = 260;
static const int BIN_X = 940, BIN_Y = 660;

// the start menu's geometry, in one place: the drawing, the hit test and the
// tests all read it from here. Two copies of these numbers is how the door
// ends up drawn in one place and clickable in another.
struct StartMenuBox { int x, y, w, h, doorY; };

static inline StartMenuBox startMenuBox(const W666& s)
{
    StartMenuBox b;
    b.w = 300;
    b.h = 330;
    b.x = 0;
    b.y = s.H - 40 - b.h;
    b.doorY = b.y + 64 + 5 * 34;
    return b;
}

static inline void installPromptBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 250; d.y = s.H / 2 - 95; d.w = 500; d.h = 190;
    d.title = L"Windows 666";
    d.body = L"Install Windows 666?";
    d.yes = W666_Y; d.no = W666_N;
    d.noVisible = s.installPromptNo;
    d.closeVisible = s.installPromptClose;
}

static inline void notesDialogBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 230; d.y = s.H / 2 - 90; d.w = 460; d.h = 180;
    d.title = L"notes.exe";
    d.body = L"do you want to see my story?";
    d.yes = W666_Y; d.no = W666_N;
    d.noVisible = s.notesNoVisible;
    d.closeVisible = s.notesCloseVisible;
}

static inline void trashDialogBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 250; d.y = s.H / 2 - 95; d.w = 500; d.h = 190;
    d.title = L"clickme.exe";
    d.body = L"do you want to trash \"my computer\"?";
    d.yes = W666_Y; d.no = W666_N;
    d.noVisible = s.trashNoVisible;
    d.closeVisible = s.trashCloseVisible;
}

// ---------------------------------------------------------------------------
//  the installer
// ---------------------------------------------------------------------------
static inline void drawInstaller(Canvas& c, W666& s)
{
    bool red = s.installRed;
    Px bg     = red ? px(0x26, 0x08, 0x08) : px(0xF4, 0xF4, 0xF4);
    Px panel  = red ? px(0x3A, 0x0C, 0x0C) : px(0xFF, 0xFF, 0xFF);
    Px band   = red ? BLOOD_DARK : W7_BLUE;
    Px ink    = red ? px(0xE8, 0xD8, 0xD8) : W7_TEXT;
    Px accent = red ? BLOOD : W7_BLUE;

    c.rect(0, 0, s.W, s.H, bg);
    c.grad(0, 0, s.W, 90, band, red ? px(0x2A, 0x04, 0x04) : px(0x1E, 0x45, 0x77), 1);
    c.put(46, 30, L"Windows 666 Setup", W7_WHITE, FONT_TITLE);
    c.put(48, 60, L"Installing Windows 666", red ? px(0xF0, 0xC0, 0xC0) : px(0xC8, 0xDA, 0xF0), FONT_UI);

    // the big panel
    c.rr(46, 120, s.W - 92, s.H - 210, 4, panel, red ? BLOOD : px(0xC8, 0xC8, 0xC8));
    c.put(76, 150, red ? L"copying files... please do not turn off your computer"
                       : L"copying files...", ink, FONT_UI_BOLD);

    progressBar(c, 76, 190, s.W - 152, 26, s.installPromptDone ? s.installPct : 0, accent,
                red ? px(0x55, 0x18, 0x18) : px(0xE0, 0xE0, 0xE0),
                red ? px(0x8A, 0x2A, 0x2A) : px(0x9A, 0x9A, 0x9A));
    wchar_t pct[8];
    int v = s.installPct;
    pct[0] = (wchar_t)(L'0' + (v / 100) % 10);
    pct[1] = (wchar_t)(L'0' + (v / 10) % 10);
    pct[2] = (wchar_t)(L'0' + v % 10);
    pct[3] = L'%';
    pct[4] = 0;
    int start = pct[0] == L'0' ? (pct[1] == L'0' ? 2 : 1) : 0;
    c.put(76, 226, pct + start, ink, FONT_UI_BOLD);

    // the file-by-file list: the line that is being copied moves down
    static const wchar_t* files[] = {
        L"expanding  windows666.wim",
        L"installing notes.exe",
        L"installing clickme.exe",
        L"registering door.dll",
        L"configuring horror",
    };
    int first = (s.installPct / 20) % 5;
    for (int i = 0; i < 4; ++i)
    {
        int idx = (first + i) % 5;
        c.put(76, 266 + i * 22, files[idx], red ? px(0xB0, 0x90, 0x90) : px(0x50, 0x50, 0x50), FONT_MONO);
    }

    // details block, up out of the way of the dialog that lands at the centre
    c.put(76, 510, red ? L"ERROR 666: the installer has stopped responding."
                       : L"installing features...", ink, FONT_UI_BOLD);
    c.put(76, 538, red ? L"windows666.wim is corrupt at offset 0x666."
                       : L"   Windows Media Player  (skipped)", red ? px(0xD0, 0x98, 0x98) : px(0x60, 0x60, 0x60), FONT_MONO);
    c.put(76, 560, red ? L"continuing anyway." : L"   Internet Explorer 8  (removed)", red ? px(0xD0, 0x98, 0x98) : px(0x60, 0x60, 0x60), FONT_MONO);
    c.put(76, 582, red ? L"the rest of the files are already installed."
                       : L"   games                 (removed)", red ? px(0xD0, 0x98, 0x98) : px(0x60, 0x60, 0x60), FONT_MONO);
    c.put(76, s.H - 160, red ? L"do not restart. do not look away." : L"estimated time remaining: 666 seconds",
          red ? px(0xC8, 0x50, 0x50) : px(0x80, 0x80, 0x80), FONT_UI);

    c.put(76, s.H - 70, red ? L"windowsinstaller.exe was not found."
                            : L"this will take a few minutes.", ink, FONT_UI);
    if (!red)
        c.put(76, s.H - 48, L"Windows 666 is not a real operating system.", px(0x80, 0x80, 0x80), FONT_UI);

    // the first question, over the setup screen
    if (!s.installPromptDone)
    {
        Dialog d;
        installPromptBox(s, d);
        drawDialog(c, d, true);
        return;
    }

    // the error dialog over the top
    if (s.installAsked)
    {
        Dialog d;
        d.x = s.W / 2 - 280; d.y = s.H / 2 - 80; d.w = 560; d.h = 190;
        d.title = L"Windows 666 Setup";
        d.body = L"windowsinstaller.exe was not found, continue using windows666.exe?";
        d.yes = W666_Y; d.no = W666_N;
        d.noVisible = s.installNoVisible;
        d.closeVisible = s.installCloseVisible;
        if (!s.installDismissed) drawDialog(c, d, true);
    }
}

// ---------------------------------------------------------------------------
//  the fake desktop
// ---------------------------------------------------------------------------
static inline void drawWallpaper(Canvas& c, W666& s, const Art& hall, const Art& eyes, const Art& room)
{
    const Art* a = &hall;
    if (s.wallpaper == 1) a = &eyes;
    if (s.wallpaper == 2) a = &room;
    // cover the screen, keeping the aspect
    double ar = (double)a->w / (double)a->h;
    int dw = s.W, dh = (int)(s.W / ar);
    if (dh < s.H) { dh = s.H; dw = (int)(s.H * ar); }
    c.image(*a, (s.W - dw) / 2, (s.H - dh) / 2, dw, dh);
    // darken so icons and text read
    c.rectA(0, 0, s.W, s.H, px(0, 0, 0), 70);
}

static inline void drawTaskbar(Canvas& c, W666& s)
{
    int y = s.H - 40;
    c.grad(0, y, s.W, 40, px(0x1E, 0x2A, 0x36), px(0x0E, 0x16, 0x1E), 1);
    c.rect(0, y, s.W, 1, px(0x3C, 0x4E, 0x60));
    // the orb
    c.disc(24, y + 20, 16, px(0x2C, 0x5F, 0x9E));
    c.disc(24, y + 20, 13, px(0x4A, 0x86, 0xC8));
    c.put(18, y + 11, L"*", W7_WHITE, FONT_TITLE);
    // clock
    c.put(s.W - 96, y + 12, L"6:66", px(0xC8, 0xD8, 0xE8), FONT_UI);
}

static inline void drawNotesWindow(Canvas& c, W666& s)
{
    // a torn page, not a text editor: this is the "story" window. the dialog is
    // docked below the body so it does not cover the words it is asking about.
    int w = 560, h = 380, x = s.W / 2 - w / 2, y = s.H / 2 - h / 2;
    windowShadow(c, x, y, w, h);
    c.rect(x, y, w, h, px(0xE8, 0xE0, 0xC8));
    titleBar(c, x, y, w, L"notes.exe", true, true);
    c.put(x + 26, y + 60,  L"I was here before you installed this.", px(0x2A, 0x1A, 0x14), FONT_UI);
    c.put(x + 26, y + 90,  L"I remember the shape of your room.", px(0x2A, 0x1A, 0x14), FONT_UI);
    c.put(x + 26, y + 120, L"you clicked yes.", px(0x8A, 0x0A, 0x0A), FONT_UI_BOLD);
    c.put(x + 26, y + 160, L"do you want to see my story?", px(0x2A, 0x1A, 0x14), FONT_UI_BOLD);

    Dialog d;
    notesDialogBox(s, d);
    d.x = x + 24; d.y = y + h - d.h - 20; d.w = w - 48;
    drawDialog(c, d, true);
}

static inline void drawStartMenu(Canvas& c, W666& s)
{
    StartMenuBox b = startMenuBox(s);
    int w = b.w, h = b.h, x = b.x, y = b.y;
    windowShadow(c, x, y, w, h);
    c.rect(x, y, w, h, px(0x1A, 0x1E, 0x24));
    c.frame(x, y, w, h, px(0x3C, 0x4E, 0x60));
    c.put(x + 20, y + 16, L"Windows 666", px(0xD8, 0xE0, 0xE8), FONT_UI_BOLD);
    c.rect(x + 12, y + 44, w - 24, 1, px(0x3C, 0x4E, 0x60));

    static const wchar_t* items[] = { L"notes.exe", L"clickme.exe", L"control panel", L"shut down" };
    for (int i = 0; i < 4; ++i)
        c.put(x + 28, y + 64 + i * 34, items[i], px(0xB8, 0xC4, 0xD0), FONT_UI);

    // the door: the one item that is not a program
    int dy = b.doorY;
    c.rr(x + 18, dy - 6, w - 36, 62, 4, px(0x2A, 0x0A, 0x0A), BLOOD);
    c.rect(x + 40, dy + 2, 40, 46, px(0x5A, 0x3A, 0x1A));       // the door
    c.frame(x + 40, dy + 2, 40, 46, px(0x2A, 0x18, 0x08), 3);
    c.disc(x + 72, dy + 26, 3, px(0xD8, 0xC0, 0x60));           // the handle
    c.put(x + 96, dy + 10, L"the door", px(0xE0, 0xC0, 0xC0), FONT_UI_BOLD);
    c.put(x + 96, dy + 32, L"do not open it", BLOOD, FONT_UI);
}

static inline void drawDesktop(Canvas& c, W666& s, const Art& hall, const Art& eyes, const Art& room)
{
    drawWallpaper(c, s, hall, eyes, room);

    DeskIcon notes{ NOTES_ICON_X, NOTES_ICON_Y, px(0xC8, 0xA4, 0x18), L"n", L"notes.exe" };
    DeskIcon click{ CLICKME_ICON_X, CLICKME_ICON_Y, px(0x8A, 0x1A, 0x1A), L"!", L"clickme.exe" };
    DeskIcon pc{ MYPC_ICON_X + s.trashX, MYPC_ICON_Y + s.trashY, px(0x2C, 0x6A, 0xB0), L"P", L"my computer" };
    DeskIcon bin{ BIN_X, BIN_Y - 60, px(0x60, 0x60, 0x68), L"T", L"trash" };
    bin.gone = s.trashDone;

    notes.gone = s.notesOpen;
    // clickme.exe is not on the desktop at all until the door event has happened
    click.gone = s.trashDone || !s.doorEventSeen;
    drawDeskIcon(c, notes);
    drawDeskIcon(c, click);
    if (!s.trashDone) drawDeskIcon(c, pc);
    drawDeskIcon(c, bin);

    drawTaskbar(c, s);
    if (s.startOpen) drawStartMenu(c, s);
    if (s.notesOpen) drawNotesWindow(c, s);
    if (s.stage == W6_TRASH_ASK)
    {
        Dialog d;
        trashDialogBox(s, d);
        drawDialog(c, d, true);
    }
}

// ---------------------------------------------------------------------------
//  the story animation: black frames, then the face, one line at a time
// ---------------------------------------------------------------------------
static inline void drawStory(Canvas& c, W666& s, const Art& face)
{
    c.rect(0, 0, s.W, s.H, px(0, 0, 0));
    int f = s.storyFrame;
    if (f < 40)
    {
        c.put(s.W / 2 - c.tw(L"it did not start tonight.", FONT_TITLE) / 2, s.H / 2 - 20,
              L"it did not start tonight.", px(0xB0, 0x20, 0x20), FONT_TITLE);
    }
    else if (f < 80)
    {
        c.put(s.W / 2 - c.tw(L"you let it in.", FONT_TITLE) / 2, s.H / 2 - 20,
              L"you let it in.", px(0xB0, 0x20, 0x20), FONT_TITLE);
    }
    else if (f < 130)
    {
        c.put(s.W / 2 - c.tw(L"i have been in the walls since 2009.", FONT_UI) / 2, s.H / 2 - 20,
              L"i have been in the walls since 2009.", px(0x90, 0x18, 0x18), FONT_UI);
    }
    else
    {
        // the face grows from a third of the screen to all of it. Height first,
        // width from the image's own aspect: the face is 4:3 and drawing it into
        // a square box squashes it.
        int hh = 240 + (f - 130) * 14;
        if (hh > s.H) hh = s.H;
        int ww = hh * face.w / face.h;
        if (ww > s.W) { ww = s.W; hh = ww * face.h / face.w; }
        int x = s.W / 2 - ww / 2 + ((f % 3) - 1) * 5;
        int y = s.H / 2 - hh / 2;
        c.image(face, x, y, ww, hh);
        // the line sits over the face, which is what a caption should do, and
        // out of the way of the eyes
        c.put(s.W / 2 - c.tw(L"look behind you", FONT_TITLE) / 2, s.H - 96,
              L"look behind you", px(0xC0, 0x10, 0x10), FONT_TITLE);
    }
}

// ---------------------------------------------------------------------------
//  the door room
// ---------------------------------------------------------------------------
static inline void drawDoorRoom(Canvas& c, W666& s, const Art& face)
{
    c.rect(0, 0, s.W, s.H, px(0, 0, 0));
    // a single cone of light from a bulb above the door: a triangle, because a
    // vertical gradient in a rectangle reads as a grey box, not a cone
    int cx = s.W / 2;
    int topH = 300, botH = s.H - 40;
    for (int y = 0; y < s.H; ++y)
    {
        int spread = 30 + y * 190 / (s.H > 1 ? s.H - 1 : 1);   // widens as it falls
        int fade = 255 - y * 235 / (s.H > 1 ? s.H - 1 : 1);    // and fades
        if (fade <= 0) continue;
        c.rectA(cx - spread, y, spread * 2, 1, px(0x3A, 0x32, 0x26), fade * 70 / 255);
    }
    (void)topH; (void)botH;

    // the door
    int dw = 220, dh = 360, dx = cx - dw / 2, dy = s.H / 2 - dh / 2;
    c.rect(dx, dy, dw, dh, px(0x4A, 0x30, 0x18));
    c.frame(dx, dy, dw, dh, px(0x1A, 0x10, 0x08), 6);
    c.frame(dx + 18, dy + 18, dw - 36, dh / 2 - 26, px(0x2A, 0x1A, 0x0C), 3);
    c.disc(dx + dw - 34, dy + dh / 2, 7, px(0xB0, 0x98, 0x40));

    if (s.doorPhase == 0)
    {
        // the knocking: the door shivers on each hit
        int shake = (s.doorTimer % 700) < 90 ? 4 : 0;
        if (shake) c.rectA(dx - shake, dy, dw + shake * 2, dh, px(0xFF, 0xFF, 0xFF), 18);
        c.put(cx - c.tw(L"...", FONT_TITLE) / 2, s.H - 110, L"...", px(0x88, 0x88, 0x88), FONT_TITLE);
    }
    else if (s.doorPhase == 1)
    {
        c.put(cx - c.tw(L"open the door...", FONT_TITLE) / 2, 80,
              L"open the door...", px(0xC8, 0x18, 0x18), FONT_TITLE);
        // the door pushed ajar: a lit edge and a black gap, not a plain slab
        c.rect(dx + dw - 30, dy, 30, dh, px(0, 0, 0));
        c.rect(dx + dw - 30, dy, 3, dh, px(0x7A, 0x58, 0x2E));
    }
    else
    {
        // the scream: the face fills the screen, shaking
        int jx = ((s.doorTimer / 40) % 3 - 1) * 6;
        int jy = ((s.doorTimer / 60) % 3 - 1) * 6;
        c.image(face, jx, jy, s.W, s.H);
        c.rectA(0, 0, s.W, s.H, px(0x40, 0x00, 0x00), 40 + (s.doorTimer % 120));
    }
}

// ---------------------------------------------------------------------------
//  the scare line, then the mosaic-rainbow buzz
// ---------------------------------------------------------------------------
static inline void drawScareLine(Canvas& c, W666& s)
{
    c.rect(0, 0, s.W, s.H, px(0, 0, 0));
    const wchar_t* line = s.scareIsBehind ? L"look behind you" : L"are you gonna sleep tonight?";
    c.put(s.W / 2 - c.tw(line, FONT_TITLE) / 2, s.H / 2 - 20, line, px(0x9A, 0x0A, 0x0A), FONT_TITLE);
}

static inline void drawMosaic(Canvas& c, W666& s)
{
    // a mosaic of hue-rotated blocks: the buzzing jumpscare
    int cell = 24 + (s.mosaic % 3) * 8;
    for (int y = 0; y < s.H; y += cell)
        for (int x = 0; x < s.W; x += cell)
        {
            int h = (int)(((x / cell) * 37 + (y / cell) * 17 + s.mosaic * 9) % 360);
            int r = 128 + (int)(127 * sinf(h * 3.14159f / 180.0f));
            int g = 128 + (int)(127 * sinf((h + 120) * 3.14159f / 180.0f));
            int b = 128 + (int)(127 * sinf((h + 240) * 3.14159f / 180.0f));
            c.rect(x, y, cell, cell, px(r, g, b));
        }
}

static inline void drawEndScream(Canvas& c, W666& s, const Art& face)
{
    // the same treatment as the door scream: full screen, dark red, a jitter
    // that gets worse as the bugcheck gets closer
    int t = s.stageMs;
    int jx = ((t / 50) % 3 - 1) * 5;
    int jy = ((t / 70) % 3 - 1) * 4;
    c.image(face, jx, jy, s.W, s.H);
    c.rectA(0, 0, s.W, s.H, px(0x50, 0x00, 0x00), 70 + (t % 90));
}

// ---------------------------------------------------------------------------
//  one frame
// ---------------------------------------------------------------------------
struct W666Assets
{
    Art face, hall, eyes, room;
};

static inline void w666Frame(Canvas& c, W666& s, const W666Assets& a)
{
    switch (s.stage)
    {
    case W6_INSTALL:      drawInstaller(c, s); break;
    case W6_DESKTOP:      drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_NOTES:        drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_STORY:        drawStory(c, s, a.face); break;
    case W6_DOOR:         drawDoorRoom(c, s, a.face); break;
    case W6_SCARE_LINE:   drawScareLine(c, s); break;
    case W6_BUZZ:         drawMosaic(c, s); break;
    case W6_TRASH_ASK:    drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_TRASH_MOVE:   drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_END_SCREAM:   drawEndScream(c, s, a.face); break;
    default:              c.rect(0, 0, s.W, s.H, px(0, 0, 0)); break;
    }

    if (s.flash > 0)
        c.rectA(0, 0, s.W, s.H, px(0xFF, 0xFF, 0xFF), s.flash);
}
