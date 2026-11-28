// ============================================================================
//  src/win666/ui.h -- the pieces the fake Windows 7 is assembled from.
//
//  A window with a title bar, three buttons and a drop shadow; an icon with a
//  label; a dialog with the two buttons the spec insists on (No removes itself,
//  X removes itself); a progress bar. All of it is drawn, including the fonts
//  they are drawn with, because the fake desktop has to look like a different
//  operating system, not like the real one with a picture over it.
// ============================================================================
#pragma once

#include "canvas.h"

// ---- palette, sampled from Windows 7 Basic
static const Px AERO_TITLE      = px(0x3C, 0x6E, 0xA5);
static const Px AERO_TITLE_DARK = px(0x2A, 0x50, 0x7A);
static const Px AERO_BORDER     = px(0x4A, 0x7A, 0xA8);
static const Px AERO_FACE       = px(0xF0, 0xF0, 0xF0);
static const Px AERO_SHADOW     = px(0x1A, 0x1A, 0x1A);
static const Px W7_BLUE         = px(0x2C, 0x5F, 0x9E);
static const Px W7_TEXT         = px(0x1A, 0x1A, 0x1A);
static const Px W7_GREY         = px(0x7A, 0x7A, 0x7A);
static const Px W7_WHITE        = px(0xFF, 0xFF, 0xFF);
static const Px AERO_GLASS_TOP  = px(0x45, 0x6E, 0x94);
static const Px AERO_GLASS_BOT  = px(0x12, 0x1C, 0x26);
static const Px AERO_TASKBAR    = px(0x1B, 0x2B, 0x3A);
static const Px BLOOD           = px(0x8A, 0x0A, 0x0A);
static const Px BLOOD_DARK      = px(0x4A, 0x04, 0x04);

// ---- window chrome
static inline void windowShadow(Canvas& c, int x, int y, int w, int h)
{
    for (int i = 1; i <= 8; ++i)
        c.rectA(x - i, y + 4, w + i * 2, h + 4, AERO_SHADOW, 10);
}

// returns the height of the title bar so callers know where the body starts
static const int TITLE_H = 30;

static inline void titleBar(Canvas& c, int x, int y, int w, const wchar_t* title,
                            bool active = true, bool horror = false)
{
    Px top = horror ? px(0x34, 0x06, 0x06) : (active ? AERO_TITLE : px(0x9A, 0xA6, 0xB2));
    Px bot = horror ? BLOOD_DARK : (active ? AERO_TITLE_DARK : px(0x84, 0x90, 0x9C));
    c.grad(x, y, w, TITLE_H, top, bot, 1);
    c.rect(x, y, w, 1, pxBlend(top, W7_WHITE, 90));
    c.put(x + 12, y + 7, title, W7_WHITE, FONT_UI);

    // close, maximise, minimise: the right-hand three, 7 style. The glyphs are
    // drawn, not typed -- a letter on a button is the tell of a fake window.
    int bx = x + w - 30;
    // close
    c.rr(bx, y + 5, 20, 19, 3, horror ? px(0x8A, 0x10, 0x10) : px(0xB0, 0x3A, 0x34),
         px(0x24, 0x24, 0x24));
    c.grad(bx + 2, y + 6, 16, 8, px(0xE0, 0x6A, 0x60), px(0xB0, 0x3A, 0x34), 1);
    for (int i = 0; i < 7; ++i)
    {
        c.rect(bx + 6 + i, y + 8 + i, 2, 2, W7_WHITE);
        c.rect(bx + 12 - i, y + 8 + i, 2, 2, W7_WHITE);
    }
    // maximise
    c.rr(bx - 24, y + 5, 20, 19, 3, px(0xD6, 0xDE, 0xE6), px(0x7A, 0x86, 0x92));
    c.grad(bx - 22, y + 6, 16, 7, px(0xFF, 0xFF, 0xFF), px(0xD6, 0xDE, 0xE6), 1);
    c.frame(bx - 18, y + 9, 9, 9, px(0x30, 0x38, 0x40));
    c.rect(bx - 18, y + 9, 9, 2, px(0x30, 0x38, 0x40));
    // minimise
    c.rr(bx - 48, y + 5, 20, 19, 3, px(0xD6, 0xDE, 0xE6), px(0x7A, 0x86, 0x92));
    c.grad(bx - 46, y + 6, 16, 7, px(0xFF, 0xFF, 0xFF), px(0xD6, 0xDE, 0xE6), 1);
    c.rect(bx - 43, y + 18, 10, 2, px(0x30, 0x38, 0x40));
}

static inline void windowBody(Canvas& c, int x, int y, int w, int h, bool horror = false)
{
    Px face = horror ? px(0x12, 0x10, 0x10) : AERO_FACE;
    c.rect(x, y, w, h, face);
    c.frame(x, y, w, h, horror ? BLOOD : AERO_BORDER, 1);
}

// an icon on the fake desktop: a coloured tile with a glyph, and a label
struct DeskIcon
{
    int x, y;
    int kind;                   // 0 note, 1 execute, 2 monitor, 3 bin
    const wchar_t* label;
    bool full = false;          // the bin has something in it
    bool selected = false;
    bool gone = false;
};

// ---- pictograms -----------------------------------------------------------
// Every size below is relative to S, so the same routine draws a 48 px desktop
// icon and a 16 px taskbar button.

// a sheet of paper with a folded corner and four ruled lines
static inline void iconNote(Canvas& c, int x, int y, int S)
{
    int m = S / 8;
    int w = S - m * 2, h = S - m;
    c.rect(x + m + 1, y + m + 1, w, h, px(0, 0, 0));                 // drop
    c.rect(x + m, y + m, w, h, px(0xE6, 0xDE, 0xC4));
    c.frame(x + m, y + m, w, h, px(0x8A, 0x7E, 0x62));
    int fold = w / 3;
    c.rect(x + m + w - fold, y + m + 1, fold, fold, px(0xB8, 0xAC, 0x8E));
    c.rect(x + m + w - fold, y + m + 1, fold, 1, px(0x6E, 0x64, 0x4E));
    for (int i = 0; i < 4; ++i)
    {
        int ly = y + m + fold + (h - fold) * (i + 1) / 5;
        c.rect(x + m + 3, ly, w - 6 - (i == 3 ? w / 3 : 0), 1, px(0x6E, 0x64, 0x4E));
    }
    // and it is not a blank page
    c.rect(x + m + 3, y + m + h - 5, w / 2, 1, px(0x8A, 0x1A, 0x1A));
}

// a monitor with a blue screen and a stand
static inline void iconMonitor(Canvas& c, int x, int y, int S)
{
    int m = S / 10;
    int w = S - m * 2, h = (S - m * 2) * 3 / 4;
    c.rect(x + m, y + m + 1, w, h, px(0, 0, 0));
    c.rect(x + m, y + m, w, h, px(0xB8, 0xB8, 0xB0));       // bezel
    c.grad(x + m + 2, y + m + 2, w - 4, h - 4, px(0x6A, 0xA4, 0xD8), px(0x1E, 0x40, 0x74), 1);
    c.rect(x + m + 2, y + m + 2, w - 4, 1, px(0x9A, 0xC8, 0xE8));
    // stand
    c.rect(x + S / 2 - 3, y + m + h, 6, S / 8, px(0x8E, 0x8E, 0x88));
    c.rect(x + S / 2 - S / 6, y + m + h + S / 8, S / 3, 2, px(0x8E, 0x8E, 0x88));
}

// a dark folder with a warning triangle on it
static inline void iconExecute(Canvas& c, int x, int y, int S)
{
    int m = S / 9;
    int w = S - m * 2, h = (S - m * 2) * 2 / 3;
    int ty = y + S - m - h;
    // tab
    c.rect(x + m, ty - h / 5, w / 2, h / 5 + 2, px(0x4A, 0x2A, 0x10));
    c.rect(x + m, ty - h / 5, w / 2, 1, px(0x6A, 0x40, 0x1A));
    c.grad(x + m, ty, w, h, px(0x5A, 0x34, 0x16), px(0x2E, 0x18, 0x08), 1);
    c.frame(x + m, ty, w, h, px(0x1A, 0x0C, 0x04));
    // the triangle
    int tx = x + S / 2, tyy = ty + h / 2 + 2, tr = S / 4;
    for (int r = tr; r > 0; --r)
    {
        int half = r;
        c.rect(tx - half, tyy - tr + (tr - r), half * 2, 1,
               px(0xE0, 0xB0, 0x18));
    }
    c.rect(tx - 1, tyy - tr / 2, 2, tr / 2 + 1, px(0x20, 0x14, 0x04));
    c.rect(tx - 1, tyy + tr / 4, 2, 2, px(0x20, 0x14, 0x04));
}

// the recycle bin: a wire basket with a lid, empty
static inline void iconBin(Canvas& c, int x, int y, int S, bool full)
{
    int m = S / 8;
    int w = (S - m * 2) * 4 / 5, h = (S - m * 2) * 3 / 4;
    int bx = x + (S - w) / 2, by = y + S - m - h;
    // lid
    c.rect(bx - 2, by - 5, w + 4, 4, px(0x8E, 0x96, 0x9E));
    c.rect(bx - 2, by - 5, w + 4, 1, px(0xC0, 0xC8, 0xD0));
    c.rect(bx + w / 2 - 5, by - 8, 10, 3, px(0x8E, 0x96, 0x9E));   // handle
    // body, tapering
    for (int r = 0; r < h; ++r)
    {
        int inset = r * w / 12 / h * 4;
        Px col = r < h / 3 ? px(0x7A, 0x84, 0x8E) : px(0x62, 0x6C, 0x76);
        c.rect(bx + inset, by + r, w - inset * 2, 1, col);
    }
    // vertical ribs
    for (int i = 1; i < 4; ++i)
    {
        int rx = bx + w * i / 4;
        c.rectA(rx, by + 2, 1, h - 4, px(0x2A, 0x32, 0x3A), 120);
    }
    if (full)
    {
        // something is in it, and it is looking back out
        c.rect(bx + 2, by - 1, w - 4, 3, px(0x6A, 0x14, 0x14));
    }
}

static inline void iconPictogram(Canvas& c, int kind, int x, int y, int S, bool full = false)
{
    switch (kind)
    {
    case 0: iconNote(c, x, y, S); break;
    case 1: iconExecute(c, x, y, S); break;
    case 2: iconMonitor(c, x, y, S); break;
    default: iconBin(c, x, y, S, full); break;
    }
}

static inline void drawDeskIcon(Canvas& c, const DeskIcon& i)
{
    if (i.gone) return;
    const int S = 48;
    if (i.selected)
    {
        c.rr(i.x - 8, i.y - 7, S + 16, S + 38, 4, px(0x5A, 0x8A, 0xC8), px(0x2A, 0x50, 0x7A));
    }
    iconPictogram(c, i.kind, i.x, i.y, S, i.full);

    int tw = c.tw(i.label, FONT_UI);
    int lx = i.x + S / 2 - tw / 2;
    if (lx < 4) lx = 4;                 // the left column sits on the screen edge
    // the label needs to stay readable on a photograph: a soft pill, not a
    // black box that reads as a rendering bug
    for (int k = 3; k >= 0; --k)
        c.rectA(lx - 5 - k, i.y + S + 2 - k, tw + 10 + k * 2, 17 + k * 2,
                px(0, 0, 0), 34);
    c.put(lx, i.y + S + 3, i.label, W7_WHITE, FONT_UI);
}

// word wrap for dialog bodies; split() lives in show.h's callers otherwise
static inline void drawWrapped(Canvas& c, int x, int y, int maxw, const wchar_t* text,
                               Px col, FontKind f, int lineh, int maxLines = 3)
{
    wchar_t line[512];
    int n = 0, lines = 0, cx = x, cy = y;
    for (int i = 0;; ++i)
    {
        wchar_t ch = text[i];
        if (ch == 0 || ch == L' ')
        {
            if (n > 0)
            {
                line[n] = 0;
                int w = c.tw(line, f);
                if (cx + w > x + maxw && n > 0)
                {
                    cy += lineh;
                    cx = x;
                    if (++lines >= maxLines) return;
                }
                c.put(cx, cy, line, col, f);
                cx += w + c.tw(L" ", f);
                n = 0;
            }
            if (ch == 0) return;
            continue;
        }
        if (n < 500) line[n++] = ch;
    }
}

// ---- a Windows 7 style dialog
struct Dialog
{
    int x, y, w, h;
    const wchar_t* title;
    const wchar_t* body;        // one line; the callers keep it short
    const wchar_t* yes;
    const wchar_t* no;
    bool noVisible = true;
    bool closeVisible = true;
};

static inline void dialogLayout(const Dialog& d, int& yesX, int& noX)
{
    int bw = 96, bh = 30;
    yesX = d.x + d.w - bw * 2 - 34;
    noX  = d.x + d.w - bw - 22;
    (void)bh;
}

// a warning triangle with a red scribble in it, for the horror dialogs
static inline void dialogIcon(Canvas& c, int x, int y, int S, bool horror)
{
    int cx = x + S / 2;
    if (!horror)
    {
        c.disc(cx, y + S / 2, S / 2, px(0x2C, 0x6A, 0xB0));
        c.put(cx - 3, y + S / 2 - 11, L"i", W7_WHITE, FONT_TITLE);
        return;
    }
    for (int r = 0; r < S / 2; ++r)
        c.rect(cx - r, y + r * 2, r * 2 + 1, 1, px(0xD8, 0xB0, 0x28));
    c.rect(cx - 1, y + S / 4, 3, S / 3, px(0x1A, 0x12, 0x04));
    c.rect(cx - 1, y + S / 4 + S / 3 + 2, 3, 3, px(0x1A, 0x12, 0x04));
}

static inline void drawDialog(Canvas& c, const Dialog& d, bool horror)
{
    windowShadow(c, d.x, d.y, d.w, d.h);

    // The face stays light. A black dialog reads as a rendering fault; a
    // correct Windows dialog with the wrong words in it reads as the machine
    // being wrong. That is the whole trick.
    Px face  = horror ? px(0xEF, 0xE9, 0xE4) : AERO_FACE;
    Px ink   = horror ? px(0x1A, 0x14, 0x14) : W7_TEXT;
    Px line  = horror ? px(0x8A, 0x0A, 0x0A) : AERO_BORDER;

    c.rr(d.x, d.y, d.w, d.h, 4, face, line, 1);
    if (horror)
    {
        // the sunken client edge a message box has
        c.frame(d.x + 1, d.y + TITLE_H + 1, d.w - 2, d.h - TITLE_H - 2,
                px(0xC8, 0xBE, 0xB6), 1);
        c.rect(d.x + 1, d.y + TITLE_H + 1, d.w - 2, 1, px(0xB0, 0xA6, 0x9E));
    }
    titleBar(c, d.x + 1, d.y + 1, d.w - 2, d.title, true, horror);
    if (!d.closeVisible)
        c.rect(d.x + d.w - 31, d.y + 1, 24, 28, horror ? px(0x34, 0x06, 0x06) : AERO_FACE);

    // an icon, then the words beside it
    const int IS = 32;
    dialogIcon(c, d.x + 20, d.y + TITLE_H + 18, IS, horror);
    drawWrapped(c, d.x + 22 + IS + 14, d.y + TITLE_H + 22,
                d.w - 36 - IS - 14, d.body, ink, FONT_UI, 22, 4);

    // buttons: a raised face, a hard edge, and the default one ringed
    int yesX, noX;
    dialogLayout(d, yesX, noX);
    int by = d.y + d.h - 40;
    struct B { int x; const wchar_t* t; bool def; };
    B bs[2] = { { yesX, d.yes, true }, { noX, d.no, false } };
    for (int i = 0; i < 2; ++i)
    {
        if (i == 1 && !d.noVisible) continue;
        if (i == 0 && d.yes == nullptr) continue;
        Px bf = horror ? px(0xE4, 0xDC, 0xD6) : px(0xE4, 0xE4, 0xE4);
        Px be = px(0x8A, 0x86, 0x82);
        c.rr(bs[i].x, by, 96, 28, 3, bf, be);
        c.grad(bs[i].x + 1, by + 1, 94, 13, pxBlend(bf, W7_WHITE, 120), bf, 1);
        c.rect(bs[i].x + 1, by + 1, 94, 1, px(0xFA, 0xFA, 0xFA));
        if (bs[i].def)
        {
            // the default button is ringed: real Win7 behaviour, and it tells
            // the player which one the machine wants them to press
            c.frame(bs[i].x - 2, by - 2, 100, 32, horror ? px(0x8A, 0x0A, 0x0A)
                                                          : px(0x3C, 0x6E, 0xA5), 1);
            c.frame(bs[i].x - 3, by - 3, 102, 34, horror ? px(0x5A, 0x04, 0x04)
                                                          : px(0x8A, 0xAE, 0xD0), 1);
        }
        c.put(bs[i].x + 48 - c.tw(bs[i].t, FONT_UI) / 2, by + 6, bs[i].t, ink, FONT_UI);
    }
}

static inline bool dialogHitYes(const Dialog& d, int mx, int my)
{
    int yesX, noX;
    dialogLayout(d, yesX, noX);
    int by = d.y + d.h - 40;
    return mx >= yesX && mx < yesX + 96 && my >= by && my < by + 28;
}

static inline bool dialogHitNo(const Dialog& d, int mx, int my)
{
    if (!d.noVisible) return false;
    int yesX, noX;
    dialogLayout(d, yesX, noX);
    int by = d.y + d.h - 40;
    return mx >= noX && mx < noX + 96 && my >= by && my < by + 28;
}

static inline bool dialogHitClose(const Dialog& d, int mx, int my)
{
    if (!d.closeVisible) return false;
    return mx >= d.x + d.w - 30 && mx < d.x + d.w - 8 && my >= d.y + 5 && my < d.y + 24;
}

// ---- progress bar, Windows 7 style
// the track is a parameter: on the red installer a light grey track reads as a
// bright white bar next to the blood fill
static inline void progressBar(Canvas& c, int x, int y, int w, int h, int pct, Px col,
                               Px track = px(0xE0, 0xE0, 0xE0),
                               Px edge  = px(0x9A, 0x9A, 0x9A))
{
    c.rr(x, y, w, h, 3, track, edge);
    int inner = w - 4;
    int fillw = inner * pct / 100;
    for (int i = 0; i < fillw; i += 3)
    {
        int seg = fillw - i < 3 ? fillw - i : 3;
        c.rect(x + 2 + i, y + 2, seg, h - 4, col);
    }
    c.rect(x + 2, y + 2, fillw, 1, pxBlend(col, W7_WHITE, 140));
}

// ---- the taskbar's own furniture ------------------------------------------
// the Windows flag in the orb: four panes, slightly warm when it is pressed
static inline void aeroOrb(Canvas& c, int cx, int cy, int r, bool hot)
{
    c.disc(cx, cy, r, px(0x0A, 0x14, 0x1E));
    c.disc(cx, cy, r - 1, px(0x1C, 0x3E, 0x5E));
    c.disc(cx, cy, r - 2, px(0x3A, 0x6E, 0xA4));
    c.disc(cx, cy, r - 4, px(0x2A, 0x54, 0x84));
    c.disc(cx, cy - r / 3, r / 2, px(0x5A, 0x92, 0xC8));
    c.disc(cx, cy - r / 3, r / 3, px(0x7A, 0xAE, 0xDE));

    int q = r / 2;
    int gap = 1 + r / 14;
    Px f = hot ? px(0xFF, 0xFF, 0xC8) : px(0xF0, 0xF4, 0xF8);
    c.rect(cx - q, cy - q, q - gap, q - gap, f);
    c.rect(cx + gap, cy - q, q - gap, q - gap, f);
    c.rect(cx - q, cy + gap, q - gap, q - gap, f);
    c.rect(cx + gap, cy + gap, q - gap, q - gap, f);
    c.rectA(cx - q, cy + gap, (q - gap) * 2 + gap, q - gap, px(0x8A, 0xA8, 0xC8), 60);
}

// one running application on the taskbar: a glass cell with its pictogram
static inline void taskButton(Canvas& c, int x, int y, int w, int h, int kind,
                              const wchar_t* label, bool active)
{
    Px top = active ? px(0x4A, 0x6E, 0x92) : px(0x2C, 0x42, 0x56);
    Px bot = active ? px(0x1E, 0x30, 0x42) : px(0x14, 0x22, 0x30);
    c.rr(x, y, w, h, 3, bot, px(0x3C, 0x54, 0x6C));
    c.grad(x + 1, y + 1, w - 2, h - 2, top, bot, 1);
    c.rect(x + 2, y + 1, w - 4, 1, pxBlend(top, W7_WHITE, 70));
    iconPictogram(c, kind, x + 4, y + (h - 16) / 2, 16);
    if (label)
        c.put(x + 26, y + (h - 15) / 2, label, px(0xE4, 0xEE, 0xF6), FONT_UI);
    if (active)
        c.rect(x + 1, y + h - 2, w - 2, 2, px(0x7A, 0xAA, 0xD8));
}

// ---- the start menu's left-hand list --------------------------------------
