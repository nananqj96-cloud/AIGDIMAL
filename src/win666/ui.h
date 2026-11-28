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

    // close, maximise, minimise: the right-hand three, 7 style
    int bx = x + w - 30;
    c.rr(bx, y + 5, 22, 19, 3, px(0xC0, 0x30, 0x30), px(0x1A, 0x1A, 0x1A));
    c.put(bx + 7, y + 4, L"x", W7_WHITE, FONT_UI);
    c.rr(bx - 26, y + 5, 22, 19, 3, px(0xD8, 0xE0, 0xE8), px(0x1A, 0x1A, 0x1A));
    c.put(bx - 20, y + 4, L"o", W7_TEXT, FONT_UI);
    c.rr(bx - 52, y + 5, 22, 19, 3, px(0xD8, 0xE0, 0xE8), px(0x1A, 0x1A, 0x1A));
    c.put(bx - 47, y + 6, L"_", W7_TEXT, FONT_UI);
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
    Px colour;
    const wchar_t* glyph;
    const wchar_t* label;
    bool selected = false;
    bool gone = false;
};

static inline void drawDeskIcon(Canvas& c, const DeskIcon& i)
{
    if (i.gone) return;
    const int S = 48;
    if (i.selected)
    {
        c.rr(i.x - 6, i.y - 5, S + 12, S + 34, 4, px(0x5A, 0x8A, 0xC8), px(0x2A, 0x50, 0x7A));
    }
    c.rr(i.x, i.y, S, S, 3, i.colour, px(0x20, 0x20, 0x20));
    c.grad(i.x + 2, i.y + 2, S - 4, S - 4, pxBlend(i.colour, W7_WHITE, 70), i.colour, 1);
    c.put(i.x + S / 2 - 4, i.y + S / 2 - 10, i.glyph, W7_WHITE, FONT_TITLE);

    int tw = c.tw(i.label, FONT_UI);
    int lx = i.x + S / 2 - tw / 2;
    // the label needs to stay readable on a photograph
    c.rectA(lx - 3, i.y + S + 3, tw + 6, 16, px(0, 0, 0), 110);
    c.put(lx, i.y + S + 4, i.label, W7_WHITE, FONT_UI);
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

static inline void drawDialog(Canvas& c, const Dialog& d, bool horror)
{
    windowShadow(c, d.x, d.y, d.w, d.h);
    c.rr(d.x, d.y, d.w, d.h, 4, horror ? px(0x14, 0x12, 0x12) : AERO_FACE,
         horror ? BLOOD : AERO_BORDER, 1);
    titleBar(c, d.x + 1, d.y + 1, d.w - 2, d.title, true, horror);
    if (!d.closeVisible) c.rect(d.x + d.w - 31, d.y + 1, 24, 28, horror ? px(0x14, 0x12, 0x12) : AERO_FACE);

    // body text: the callers pass one line, and the installer's line is longer
    // than the dialog, so it is split on spaces here rather than in every caller
    drawWrapped(c, d.x + 18, d.y + TITLE_H + 26, d.w - 36, d.body,
                horror ? px(0xE0, 0xC0, 0xC0) : W7_TEXT, FONT_UI, 22);

    int yesX, noX;
    dialogLayout(d, yesX, noX);
    int by = d.y + d.h - 40;
    c.rr(yesX, by, 96, 28, 3, horror ? px(0x2A, 0x2A, 0x2A) : px(0xE4, 0xE4, 0xE4),
         horror ? BLOOD : px(0x8A, 0x8A, 0x8A));
    c.put(yesX + 48 - c.tw(d.yes, FONT_UI) / 2, by + 6, d.yes, horror ? px(0xE8, 0xE0, 0xE0) : W7_TEXT);
    if (d.noVisible)
    {
        c.rr(noX, by, 96, 28, 3, horror ? px(0x2A, 0x2A, 0x2A) : px(0xE4, 0xE4, 0xE4),
             horror ? BLOOD : px(0x8A, 0x8A, 0x8A));
        c.put(noX + 48 - c.tw(d.no, FONT_UI) / 2, by + 6, d.no, horror ? px(0xE8, 0xE0, 0xE0) : W7_TEXT);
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
