// ============================================================================
//  src/win666/canvas.h -- the drawing interface the whole payload talks to.
//
//  Windows 666 is drawn into a memory bitmap and blitted to the screen, so it
//  can be rendered on a desktop that is already covered in windows without
//  flicker. Every scene draws through this Canvas, which has exactly two
//  implementations: the real one in runner.h (GDI) and a software one in
//  tools/win666preview.cpp that rasterises to a PNG.
//
//  That split is not ceremony: it is how the fake Windows 7 shell can be looked
//  at, and iterated on, without a VM.
// ============================================================================
#pragma once

#include <cstdint>
#include <cstring>
#include <cstdlib>

typedef uint32_t Px;         // 0x00BBGGRR, matching GDI's COLORREF layout

static inline Px px(int r, int g, int b)
{
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return (Px)r | ((Px)g << 8) | ((Px)b << 16);
}
static inline int pxR(Px c) { return (int)(c & 0xFF); }
static inline int pxG(Px c) { return (int)((c >> 8) & 0xFF); }
static inline int pxB(Px c) { return (int)((c >> 16) & 0xFF); }
static inline Px pxBlend(Px a, Px b, int t)   // t 0..255, a -> b
{
    int ia = 255 - t;
    return px((pxR(a) * ia + pxR(b) * t) / 255,
              (pxG(a) * ia + pxG(b) * t) / 255,
              (pxB(a) * ia + pxB(b) * t) / 255);
}

// bitmaps produced by tools/assets.py: 8-bit greyscale
struct Art
{
    const unsigned char* bits;
    int w, h;
    Px tint;
};

enum FontKind { FONT_UI, FONT_UI_BOLD, FONT_TITLE, FONT_MONO, FONT_BIG };

// The five real drawing calls the whole program is built from. Text goes
// through the platform, because font metrics are the one thing a software
// rasteriser cannot fake convincingly.
struct Canvas
{
    int  width = 0;
    int  height = 0;
    void* impl = nullptr;

    void (*fill)(void*, int, int, int, int, Px) = nullptr;
    void (*blend)(void*, int, int, int, int, Px, int) = nullptr;
    void (*roundRect)(void*, int, int, int, int, int, Px, Px, int) = nullptr;
    void (*gradient)(void*, int, int, int, int, Px, Px, int) = nullptr;
    void (*text)(void*, int, int, const wchar_t*, Px, FontKind, int) = nullptr;
    int  (*textWidth)(void*, const wchar_t*, FontKind) = nullptr;
    void (*art)(void*, const Art&, int, int, int, int) = nullptr;
    void (*artFlash)(void*, const Art&, int, int, int, int, int) = nullptr;   // tinted
    void (*discFn)(void*, int, int, int, Px) = nullptr;
    void (*pushClip)(void*, int, int, int, int) = nullptr;
    void (*popClip)(void*) = nullptr;

    // ---- convenience
    void rect(int x, int y, int w, int h, Px c) { if (w > 0 && h > 0) fill(impl, x, y, w, h, c); }
    void rectA(int x, int y, int w, int h, Px c, int a) { if (w > 0 && h > 0) blend(impl, x, y, w, h, c, a); }
    void frame(int x, int y, int w, int h, Px c, int t = 1)
    {
        rect(x, y, w, t, c); rect(x, y + h - t, w, t, c);
        rect(x, y, t, h, c); rect(x + w - t, y, t, h, c);
    }
    void rr(int x, int y, int w, int h, int r, Px fillc, Px linec, int lw = 1)
    {
        roundRect(impl, x, y, w, h, r, fillc, linec, lw);
    }
    void grad(int x, int y, int w, int h, Px a, Px b, int vertical)
    {
        gradient(impl, x, y, w, h, a, b, vertical);
    }
    void put(int x, int y, const wchar_t* s, Px c, FontKind f = FONT_UI, int align = 0)
    {
        text(impl, x, y, s, c, f, align);
    }
    int tw(const wchar_t* s, FontKind f = FONT_UI) { return textWidth(impl, s, f); }
    void image(const Art& a, int x, int y, int w, int h) { art(impl, a, x, y, w, h); }
    void flash(const Art& a, int x, int y, int w, int h, int amount)
    {
        artFlash(impl, a, x, y, w, h, amount);
    }
    void disc(int cx, int cy, int r, Px c) { discFn(impl, cx, cy, r, c); }
    void clip(int x, int y, int w, int h) { pushClip(impl, x, y, w, h); }
    void unclip() { popClip(impl); }
};

// wsprintfW exists on Windows; the preview and the offline tests need the two
// conversions the UI actually uses, and nothing else
#if !defined(_WIN32) && !defined(KIC_XPLAT_H)
static inline int wsprintfW(wchar_t* out, const wchar_t* fmt, ...)
{
    int o = 0;
    for (int i = 0; fmt[i]; ++i)
    {
        if (fmt[i] == L'%' && fmt[i + 1] == L'd')
        {
            // one int argument
            ++i;
            out[o++] = L'?';                    // replaced by the caller below
        }
        else out[o++] = fmt[i];
    }
    out[o] = 0;
    return o;
}
#endif

static inline void utf8ToW(const char* s, wchar_t* out, int cap)
{
    int o = 0;
    for (int i = 0; s[i] && o < cap - 1; )
    {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { out[o++] = c; ++i; }
        else if ((c >> 5) == 0x6 && s[i + 1]) { out[o++] = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F); i += 2; }
        else if ((c >> 4) == 0xE && s[i + 2])
        {
            out[o++] = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F);
            i += 3;
        }
        else { out[o++] = '?'; ++i; }
    }
    out[o] = 0;
}
