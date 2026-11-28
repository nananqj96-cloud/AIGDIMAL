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
#include "scare.h"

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
    bool     notesOpened = false;       // has it ever appeared in the taskbar
    bool     clickmeOpened = false;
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
    int      blackout = 0;      // 0..255, his BlackoutForm: a layer, not a fade
    int      blackoutTarget = 0;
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
    b.h = 400;
    b.x = 0;
    b.y = s.H - 40 - b.h;
    b.doorY = b.y + 56 + 5 * 34 + 4;
    return b;
}

static inline void installPromptBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 260; d.y = s.H / 2 - 80; d.w = 520; d.h = 170;
    d.title = L"Windows 666";
    d.body = L"Install Windows 666?";
    d.yes = W666_Y; d.no = W666_N;
    d.noVisible = s.installPromptNo;
    d.closeVisible = s.installPromptClose;
}

static inline void notesDialogBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 230; d.y = s.H / 2 - 80; d.w = 460; d.h = 170;
    d.title = L"notes.exe";
    d.body = L"do you want to see my story?";
    d.yes = W666_Y; d.no = W666_N;
    d.noVisible = s.notesNoVisible;
    d.closeVisible = s.notesCloseVisible;
}

static inline void trashDialogBox(W666& s, Dialog& d)
{
    d.x = s.W / 2 - 280; d.y = s.H / 2 - 80; d.w = 560; d.h = 170;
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
        d.x = s.W / 2 - 290; d.y = s.H / 2 - 80; d.w = 580; d.h = 170;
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
    // darken so icons and text read, and darken the corners harder: a vignette
    // is what makes a photograph look lit from one place instead of flat
    c.rectA(0, 0, s.W, s.H, px(0, 0, 0), 74);
    for (int i = 0; i < 10; ++i)
    {
        int m = i * 14;
        c.rectA(m, m, s.W - m * 2, 14, px(0, 0, 0), 9);
        c.rectA(m, s.H - m - 14, s.W - m * 2, 14, px(0, 0, 0), 9);
        c.rectA(m, m, 14, s.H - m * 2, px(0, 0, 0), 9);
        c.rectA(s.W - m - 14, m, 14, s.H - m * 2, px(0, 0, 0), 9);
    }
}

static inline void drawTaskbar(Canvas& c, W666& s)
{
    int y = s.H - 44;
    // the glass: dark, with a lighter top edge and a bright one-pixel line
    c.grad(0, y, s.W, 44, px(0x22, 0x32, 0x42), px(0x08, 0x0E, 0x14), 1);
    c.rect(0, y, s.W, 1, px(0x2E, 0x44, 0x5A));
    c.rectA(0, y + 1, s.W, 12, px(0x4A, 0x66, 0x84), 46);

    aeroOrb(c, 30, y + 22, 17, s.startOpen);

    // running applications, left to right, in the order they were opened
    int bx = 60;
    const int BW = 190, BH = 32, BY = y + 6;
    if (s.trashDone)      { taskButton(c, bx, BY, BW, BH, 2, L"my computer", true);  bx += BW + 6; }
    if (s.notesOpened)    { taskButton(c, bx, BY, BW, BH, 0, L"notes.exe", false);   bx += BW + 6; }
    if (s.clickmeOpened)  { taskButton(c, bx, BY, BW, BH, 1, L"clickme.exe", true);  bx += BW + 6; }
    taskButton(c, bx, BY, 60, BH, 3, nullptr, false);

    // the tray: a hard divider, two little icons, then the clock
    int tx = s.W - 150;
    c.rect(tx - 10, y + 6, 1, 32, px(0x2A, 0x3C, 0x4E));
    c.rectA(tx - 9, y + 6, 1, 32, px(0, 0, 0), 90);
    for (int i = 0; i < 7; ++i)                      // a small volume speaker
    {
        int hh = 2 + i;
        c.rect(tx, y + 22 - hh, 2, hh * 2, px(0xB8, 0xC8, 0xD8));
    }
    c.frame(tx + 20, y + 15, 12, 12, px(0xB8, 0xC8, 0xD8));   // a network plug
    c.rectA(tx + 20, y + 15, 12, 5, px(0x40, 0x60, 0x80), 120);

    // a clock that is never a time
    c.put(s.W - 74, y + 7, L"6:66", px(0xDC, 0xE8, 0xF4), FONT_UI);
    c.put(s.W - 74, y + 25, L"66/6/66", px(0x9A, 0xAC, 0xBE), FONT_UI);
}

// one place that decides where the notes window is, so the hit test, the
// dialog and the frame can never disagree
static inline void notesWindowBox(W666& s, int& x, int& y, int& w, int& h)
{
    w = 600; h = 400;
    x = s.W / 2 - w / 2; y = s.H / 2 - h / 2;
}

static inline void drawNotesWindow(Canvas& c, W666& s)
{
    // a torn page, not a text editor: this is the "story" window. the dialog is
    // docked below the body so it does not cover the words it is asking about.
    int x, y, w, h;
    notesWindowBox(s, x, y, w, h);
    windowShadow(c, x, y, w, h);
    c.rect(x, y, w, h, px(0x1A, 0x1A, 0x1E));
    windowBody(c, x, y + TITLE_H, w, h - TITLE_H);
    // a single page, off-white, dropped on the window's grey
    int px_ = x + 22, py = y + TITLE_H + 18, pw = w - 44, ph = h - TITLE_H - 36;
    c.rect(px_ + 2, py + 2, pw, ph, px(0x0A, 0x0A, 0x0C));
    c.rect(px_, py, pw, ph, px(0xE8, 0xE0, 0xC8));
    c.rect(px_, py, pw, 1, px(0xF4, 0xEE, 0xDC));
    c.frame(px_, py, pw, ph, px(0xB8, 0xAC, 0x92));
    titleBar(c, x, y, w, L"notes.exe", true, true);

    // ruled lines, so it reads as a page torn out of something
    for (int ly = py + 46; ly < py + ph - 10; ly += 26)
        c.rect(px_ + 14, ly, pw - 28, 1, px(0xCE, 0xC2, 0xA6));
    c.rect(px_ + 34, py, 1, ph, px(0xC8, 0x8A, 0x8A));      // the margin rule

    c.put(px_ + 48, py + 22, L"I was here before you installed this.", px(0x2A, 0x1A, 0x14), FONT_UI);
    c.put(px_ + 48, py + 48, L"I remember the shape of your room.", px(0x2A, 0x1A, 0x14), FONT_UI);
    c.put(px_ + 48, py + 74, L"you clicked yes.", px(0x8A, 0x0A, 0x0A), FONT_UI_BOLD);
    c.put(px_ + 48, py + 100, L"so i started the install.", px(0x2A, 0x1A, 0x14), FONT_UI);

    Dialog d;
    notesDialogBox(s, d);
    d.x = x + 24; d.y = y + h - d.h - 20; d.w = w - 48;
    drawDialog(c, d, true);
}

// a wooden door seen straight on, used by both the start menu and the room
static inline void drawDoorPictogram(Canvas& c, int x, int y, int w, int h)
{
    c.rect(x, y, w, h, px(0x4A, 0x30, 0x18));
    c.grad(x + 3, y + 3, w - 6, h - 6, px(0x6A, 0x46, 0x24), px(0x33, 0x20, 0x0E), 1);
    // two sunk panels
    c.frame(x + 10, y + 12, w - 20, h / 2 - 20, px(0x2A, 0x1A, 0x0C), 2);
    c.rect(x + 10, y + 12, w - 20, 1, px(0x7A, 0x54, 0x2E));
    c.frame(x + 10, y + h / 2 + 6, w - 20, h / 2 - 20, px(0x2A, 0x1A, 0x0C), 2);
    // handle
    c.disc(x + w - 14, y + h / 2 + 4, 3, px(0xC8, 0xB4, 0x60));
    c.disc(x + w - 15, y + h / 2 + 3, 2, px(0xF0, 0xE0, 0x90));
    c.frame(x, y, w, h, px(0x1A, 0x10, 0x08), 2);
}

// the little pictograms in the start menu's left column
static inline void startMenuIcon(Canvas& c, int kind, int x, int y)
{
    if (kind < 3) { iconPictogram(c, kind, x, y, 18); return; }
    // control panel: a slider
    c.rect(x + 1, y + 2, 16, 14, px(0xD8, 0xDE, 0xE4));
    c.frame(x + 1, y + 2, 16, 14, px(0x6A, 0x74, 0x7E));
    for (int i = 0; i < 3; ++i)
    {
        int ly = y + 5 + i * 4;
        c.rect(x + 3, ly, 12, 1, px(0x8A, 0x94, 0x9E));
        c.rect(x + 6 + i * 3, ly - 1, 2, 3, px(0x2A, 0x54, 0x84));
    }
}

static inline void drawStartMenu(Canvas& c, W666& s)
{
    StartMenuBox b = startMenuBox(s);
    int w = b.w, h = b.h, x = b.x, y = b.y;

    windowShadow(c, x, y, w, h);
    // the menu is a light panel on Win7, with the programmes in a white well
    c.rr(x, y, w, h, 5, px(0xE8, 0xEC, 0xF0), px(0x6A, 0x7A, 0x8A));
    c.grad(x + 1, y + 1, w - 2, 40, px(0xFA, 0xFC, 0xFE), px(0xE0, 0xE6, 0xEC), 1);

    // the header: the flag, then the name of the machine
    aeroOrb(c, x + 24, y + 22, 12, false);
    c.put(x + 44, y + 6, L"Windows 666", px(0x1A, 0x1A, 0x1A), FONT_UI_BOLD);
    c.put(x + 44, y + 24, L"build 666.0", px(0x7A, 0x7A, 0x7A), FONT_MONO);
    c.rect(x + 10, y + 44, w - 20, 1, px(0xB0, 0xB8, 0xC0));
    c.rect(x + 10, y + 45, w - 20, 1, px(0xFF, 0xFF, 0xFF));

    // the programmes: a white well with a hairline border, as 7 draws it
    int wx = x + 8, wy = y + 52, ww = w - 16, wh = 5 * 34 + 8;
    c.rect(wx, wy, ww, wh, px(0xFF, 0xFF, 0xFF));
    c.frame(wx, wy, ww, wh, px(0xC0, 0xC8, 0xD0));

    static const wchar_t* items[] = { L"notes.exe", L"clickme.exe", L"control panel",
                                      L"shut down", L"the door" };
    for (int i = 0; i < 4; ++i)
    {
        int iy = wy + 4 + i * 34;
        startMenuIcon(c, i, wx + 8, iy + 8);
        bool hot = (i == 0);
        if (hot) c.rectA(wx + 1, iy, ww - 2, 32, px(0x3C, 0x6E, 0xA5), 40);
        if (i == 1) continue;                   // drawn greyed, below
        c.put(wx + 32, iy + 8, items[i], i == 0 ? px(0x8A, 0x0A, 0x0A) : px(0x1A, 0x1A, 0x1A),
              i == 0 ? FONT_UI_BOLD : FONT_UI);
    }
    // clickme.exe is not installed yet: the line is there and greyed, because a
    // menu that grows an entry later is more wrong than one that always had it
    c.rectA(wx + 1, wy + 4 + 34, ww - 2, 32, px(0xC0, 0xC0, 0xC0), 90);
    c.put(wx + 32, wy + 4 + 34 + 8, items[1], px(0x9A, 0x9A, 0x9A), FONT_UI);

    // the door: the one item that is not a program, and the only one that moves
    int dy = b.doorY;
    c.rr(x + 10, dy - 4, w - 20, 62, 3, px(0x2A, 0x0A, 0x0A), BLOOD);
    c.grad(x + 12, dy - 2, w - 24, 56, px(0x46, 0x10, 0x10), px(0x1E, 0x04, 0x04), 1);
    drawDoorPictogram(c, x + 22, dy + 4, 34, 46);
    c.put(x + 68, dy + 6, L"the door", px(0xF0, 0xD8, 0xD8), FONT_UI_BOLD);
    c.put(x + 68, dy + 28, L"do not open it", px(0xC8, 0x3A, 0x2A), FONT_UI);

    // the footer: shut down, and it will not
    int fy = y + h - 34;
    c.rect(x + 8, fy - 6, w - 16, 1, px(0xB0, 0xB8, 0xC0));
    c.put(x + 20, fy + 4, L"shut down", px(0x5A, 0x5A, 0x5A), FONT_UI);
    c.rr(x + w - 74, fy, 62, 22, 3, px(0xE0, 0xE4, 0xE8), px(0x8A, 0x94, 0x9E));
    c.put(x + w - 62, fy + 4, L"off", px(0x5A, 0x5A, 0x5A), FONT_UI);
}

static inline void drawDesktop(Canvas& c, W666& s, const Art& hall, const Art& eyes, const Art& room)
{
    drawWallpaper(c, s, hall, eyes, room);

    DeskIcon notes{ NOTES_ICON_X, NOTES_ICON_Y, 0, L"notes.exe" };
    DeskIcon click{ CLICKME_ICON_X, CLICKME_ICON_Y, 1, L"clickme.exe" };
    DeskIcon pc{ MYPC_ICON_X + s.trashX, MYPC_ICON_Y + s.trashY, 2, L"my computer" };
    DeskIcon bin{ BIN_X, BIN_Y - 60, 3, L"trash", !s.trashDone };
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
    // There is a real thing behind this: KIC 8462852 is a star whose light
    // drops by 22 % and does not come back on schedule. The payload is named
    // after it. So the story is not a ghost story, it is a log -- four lines
    // the machine writes about the star, and then the thing that was in the
    // light curve is on the screen looking at you.
    c.rect(0, 0, s.W, s.H, px(0, 0, 0));

    // a black screen is never black: give it a slow vertical wash and grain,
    // otherwise it reads as a dead monitor instead of a dark room
    c.grad(0, 0, s.W, s.H, px(0x08, 0x08, 0x0C), px(0x00, 0x00, 0x00), 1);
    int f = s.storyFrame;
    for (int i = 0; i < 900; ++i)
    {
        int h = i * 2654435761u + (unsigned)f * 40503u;
        int gx = (h >> 8) % s.W;
        int gy = (h >> 20) % s.H;
        int gv = 10 + ((h >> 3) & 7);
        c.rect(gx, gy, 1, 1, px(gv, gv, gv + 2));
    }

    // the four log lines, typed on one after another, in the register a machine
    // uses: no adjectives, no threats, only facts and a time
    struct Line { const wchar_t* t; int at; };
    static const Line lines[] = {
        { L"signal acquired: kic 8462852",        0   },
        { L"flux: 22 % of the star is missing",   34  },
        { L"it is not dust",                      68  },
        { L"it is not a comet",                   102 },
    };
    int lx = 80, ly = 150;
    for (int i = 0; i < 4; ++i)
    {
        int age = f - lines[i].at;
        if (age < 0) break;
        wchar_t buf[64];
        int n = 0;
        // the first 26 characters arrive one per frame, the rest at once
        for (int k = 0; lines[i].t[k] && k < 60; ++k)
        {
            if (k >= 26 && age < 26) break;
            if (k < 26 && k > age) break;
            buf[n++] = lines[i].t[k];
        }
        buf[n] = 0;
        int y = ly + i * 34;
        c.put(lx, y, L">", px(0x3A, 0x5A, 0x3A), FONT_MONO);
        // the shadow pass, so the text sits on the grain instead of floating
        c.put(lx + 20 + 2, y + 2, buf, px(0x06, 0x06, 0x06), FONT_MONO);
        c.put(lx + 20, y, buf, i == 3 ? px(0xD0, 0x28, 0x20) : px(0x8A, 0xC8, 0x8A), FONT_MONO);
    }

    // a caret that blinks on a slow clock, so the screen is alive while it waits
    if ((f / 18) % 2 == 0)
    {
        int n = 0;
        int shown = f < 34 ? 0 : f < 68 ? 1 : f < 102 ? 2 : 3;
        const wchar_t* t = lines[shown].t;
        int age = f - lines[shown].at;
        for (int k = 0; t[k] && k < 60; ++k)
        {
            if (k >= 26 && age < 26) break;
            if (k < 26 && k > age) break;
            ++n;
        }
        c.rect(lx + 20 + n * 8 + 2, ly + shown * 34 + 2, 8, 14, px(0x8A, 0xC8, 0x8A));
    }

    if (f < 136) return;

    // ---- and then the thing in the light curve ----
    // It comes up out of the bottom of the screen rather than fading in: a fade
    // is a picture arriving, this is something climbing into view.
    int age = f - 136;
    int hh = 300 + age * 16;
    if (hh > s.H) hh = s.H;
    int ww = hh * face.w / face.h;
    if (ww > s.W) { ww = s.W; hh = ww * face.h / face.w; }
    int x = s.W / 2 - ww / 2 + ((age % 5) - 2) * (age > 80 ? 6 : 2);
    int y = s.H - hh + (hh < s.H ? s.H / 2 - hh / 2 : 0);
    if (age < 40) y = s.H - hh + age * 3;      // still rising
    if (y < (s.H - hh) / 2) y = (s.H - hh) / 2;

    for (int yy = 0; yy < hh; ++yy)
    {
        int sy = yy * face.h / hh;
        const unsigned char* row = face.bits + (size_t)sy * face.w;
        for (int xx = 0; xx < ww; ++xx)
        {
            int sx = xx * face.w / ww;
            int g = row[sx];
            // a hard black point and a low exposure: this is a face in an unlit
            // room, not a pink mask. It brightens as the shot runs.
            g = g <= 58 ? 0 : (g - 58) * 255 / (255 - 58);
            int expo = 46 + age * 3;
            if (expo > 104) expo = 104;
            // feather the edges of the crop: a hard rectangle of photograph on
            // black reads as a pasted-in box, a soft one reads as something
            // standing in the dark
            int fe = 70;
            int dx = xx < ww - 1 - xx ? xx : ww - 1 - xx;
            int dy_ = yy;
            if (dy_ > 0 && dy_ < fe) g = g * dy_ / fe;
            if (dx < fe) g = g * dx / fe;
            g = g * expo / 100;
            if (g > 255) g = 255;
            // red-weighted, not desaturated: skin at low exposure goes pink if
            // the channels stay close together, and pink is not frightening
            c.rect(x + xx, y + yy, 1, 1, px(g, g * 42 / 100, g * 36 / 100));
        }
    }

    // and the last line, over it and clear of the mouth
    if (age > 30)
    {
        const wchar_t* t = L"look behind you";
        int tw = c.tw(t, FONT_TITLE);
        c.rectA(0, s.H - 62, s.W, 40, px(0, 0, 0), 150);
        c.put(s.W / 2 - tw / 2 + 2, s.H - 57, t, px(0x10, 0x00, 0x00), FONT_TITLE);
        c.put(s.W / 2 - tw / 2, s.H - 59, t, px(0xC8, 0x12, 0x12), FONT_TITLE);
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
        // the scream. Cover-cropped, black point restored, strobing, and
        // slamming in from 118 % so the first frame is a movement rather than
        // a picture that was already there.
        int t = s.doorTimer;
        int zoom = t < 260 ? 118 - t * 10 / 260 : 100;
        if (t > 900) zoom = 100 + (t - 900) / 28;       // and it keeps coming
        Scare::frame(c, face, s.W, s.H, t, zoom, 18, px(0xFF, 0x2A, 0x1E), 3);
    }
}

// ---------------------------------------------------------------------------
//  the scare line, then the mosaic-rainbow buzz
// ---------------------------------------------------------------------------
static inline void drawScareLine(Canvas& c, W666& s, const Art& hall, const Art& face)
{
    // The line after the scream used to be one sentence on black, which is a
    // slide, not a shot. Now it is the corridor, and something is standing at
    // the end of it while the sentence types itself on.
    int t = s.stageMs;

    // the corridor, cover-cropped and pushed in slowly
    int z = 100 + t / 260;
    int ih = s.H * z / 100;
    int iw = ih * hall.w / hall.h;
    if (iw < s.W) { iw = s.W * z / 100; ih = iw * hall.h / hall.w; }
    c.image(hall, (s.W - iw) / 2, (s.H - ih) * 45 / 100, iw, ih);
    // crush it: the corridor should be barely there
    c.rectA(0, 0, s.W, s.H, px(0x10, 0x02, 0x02), 168);
    c.rectA(0, 0, s.W, s.H, px(0, 0, 0), 60);

    // the figure at the end: the face, small, at the vanishing point, climbing
    int fh = 90 + t / 12;
    if (fh > 260) fh = 260;
    int fw = fh * face.w / face.h;
    int fx = s.W / 2 - fw / 2 + ((t / 90) % 3 - 1) * 3;
    int fy = s.H * 45 / 100 - fh * 55 / 100;
    for (int yy = 0; yy < fh; ++yy)
    {
        int sy = yy * face.h / fh;
        const unsigned char* row = face.bits + (size_t)sy * face.w;
        for (int xx = 0; xx < fw; ++xx)
        {
            int sx = xx * face.w / fw;
            int g = row[sx];
            g = g <= 52 ? 0 : (g - 52) * 255 / (255 - 52);
            // feather, so it is not a pasted rectangle
            int fe = 22;
            if (yy < fe) g = g * yy / fe;
            int edx = xx < fw - 1 - xx ? xx : fw - 1 - xx;
            if (edx < fe) g = g * edx / fe;
            g = g * (36 + t / 90 > 110 ? 110 : 36 + t / 90) / 100;
            // blended, not painted: the face has no rectangle behind it because
            // wherever the photograph is black nothing is drawn at all
            if (g > 0)
                c.rectA(fx + xx, fy + yy, 1, 1, px(0xFF, 0x3A, 0x2E), g * 200 / 255);
        }
    }

    // a vignette, because the light in that corridor is one bulb
    for (int i = 0; i < 10; ++i)
    {
        int m = i * 16;
        c.rectA(m, m, s.W - m * 2, 16, px(0, 0, 0), 10);
        c.rectA(m, s.H - m - 16, s.W - m * 2, 16, px(0, 0, 0), 10);
        c.rectA(m, m, 16, s.H - m * 2, px(0, 0, 0), 10);
        c.rectA(s.W - m - 16, m, 16, s.H - m * 2, px(0, 0, 0), 10);
    }

    // the sentence, typed on, one character every 45 ms
    const wchar_t* text = s.scareIsBehind ? L"look behind you"
                                          : L"are you gonna sleep tonight?";
    wchar_t buf[64];
    int n = 0, shown = t / 45;
    for (int i = 0; text[i] && n < 60; ++i)
    {
        if (i > shown) break;
        buf[n++] = text[i];
    }
    buf[n] = 0;
    int tw = c.tw(buf, FONT_TITLE);
    int tx = s.W / 2 - c.tw(text, FONT_TITLE) / 2;
    c.rectA(0, s.H - 132, s.W, 56, px(0, 0, 0), 130);
    Scare::line(c, s.W, s.H, L"", px(0, 0, 0), 0, FONT_TITLE);
    int y = s.H - 124;
    c.put(tx + 3, y + 3, buf, px(0, 0, 0), FONT_TITLE);
    c.put(tx + 2, y + 2, buf, px(0x22, 0x00, 0x00), FONT_TITLE);
    c.put(tx, y, buf, px(0xC4, 0x10, 0x10), FONT_TITLE);
    (void)tw;

    // and the caret, so it reads as being written rather than displayed
    if ((t / 300) % 2 == 0)
        c.rect(tx + c.tw(buf, FONT_TITLE) + 4, y + 4, 10, 22, px(0xC4, 0x10, 0x10));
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
    // closer than the door, and it never settles: the zoom keeps climbing and
    // the shake keeps getting worse, so the last second before the bugcheck is
    // the most violent one
    int t = s.stageMs;
    int zoom = 104 + t / 22;
    int shake = 16 + t / 90;
    if (shake > 34) shake = 34;
    Scare::frame(c, face, s.W, s.H, t, zoom, shake, px(0xFF, 0x24, 0x18), 7);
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
    case W6_SCARE_LINE:   drawScareLine(c, s, a.hall, a.face); break;
    case W6_BUZZ:         drawMosaic(c, s); break;
    case W6_TRASH_ASK:    drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_TRASH_MOVE:   drawDesktop(c, s, a.hall, a.eyes, a.room); break;
    case W6_END_SCREAM:   drawEndScream(c, s, a.face); break;
    default:              c.rect(0, 0, s.W, s.H, px(0, 0, 0)); break;
    }

    // the blackout: his BlackoutForm. It is a layer over everything, and it is
    // applied here so no scene has to remember it exists.
    if (s.blackout > 0)
        c.rectA(0, 0, s.W, s.H, px(0, 0, 0), s.blackout);

    if (s.flash > 0)
        c.rectA(0, 0, s.W, s.H, px(0xFF, 0xFF, 0xFF), s.flash);
}
