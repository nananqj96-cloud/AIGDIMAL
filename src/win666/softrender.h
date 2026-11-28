// ============================================================================
//  src/win666/softrender.h -- the pixel side of Canvas, in plain C++.
//
//  Windows 666 draws into a 32-bit DIB and blits it, rather than issuing GDI
//  calls per rectangle: a full-screen scene is ~5 ms this way and there is no
//  flicker on a desktop that is already full of windows. The same code renders
//  into a PNG offline, which is how the whole UI was checked without a VM.
//
//  Text is the one thing left to the platform: font metrics differ and a
//  hand-rolled bitmap font would make the fake Windows 7 look wrong.
// ============================================================================
#pragma once

#include "canvas.h"
#include <vector>

struct Surface
{
    int w = 0, h = 0;
    std::vector<Px> px;          // owned storage, when the surface owns it
    Px*  mem = nullptr;          // the pixels actually being drawn: owned or not
    int  stride = 0;             // pixels per row

    // point the surface at someone else's pixels -- the DIB in the exe. The
    // blob is BGRA and the canvas is XRGB in that same byte order, so the
    // pixels are written straight in and no per-pixel conversion is needed.
    void alias(Px* p, int W, int H)
    {
        w = W; h = H;
        mem = p; stride = W;
        clipX0 = 0; clipY0 = 0; clipX1 = W; clipY1 = H;
    }
    inline Px* row(int y) { return mem + (size_t)y * (size_t)stride; }
    inline const Px* row(int y) const { return mem + (size_t)y * (size_t)stride; }
    int clipX0 = 0, clipY0 = 0, clipX1 = 0, clipY1 = 0;
    std::vector<int> clipStack;
    void* owner = nullptr;        // the platform object, for text

    void init(int W, int H)
    {
        w = W; h = H;
        px.assign((size_t)W * H, 0);
        mem = px.data(); stride = W;
        clipX0 = 0; clipY0 = 0; clipX1 = W; clipY1 = H;
    }
    inline void set(int x, int y, Px c)
    {
        if (x < clipX0 || y < clipY0 || x >= clipX1 || y >= clipY1) return;
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        row(y)[x] = c;
    }
    inline Px get(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0;
        return row(y)[x];
    }
};

static inline void sfFill(void* impl, int x, int y, int w, int h, Px c)
{
    Surface* s = (Surface*)impl;
    int x0 = x < s->clipX0 ? s->clipX0 : x;
    int y0 = y < s->clipY0 ? s->clipY0 : y;
    int x1 = x + w > s->clipX1 ? s->clipX1 : x + w;
    int y1 = y + h > s->clipY1 ? s->clipY1 : y + h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s->w) x1 = s->w;
    if (y1 > s->h) y1 = s->h;
    for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i) s->row(j)[i] = c;
}

static inline void sfBlend(void* impl, int x, int y, int w, int h, Px c, int a)
{
    Surface* s = (Surface*)impl;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            s->set(x + i, y + j, pxBlend(s->get(x + i, y + j), c, a));
}

static inline void sfRound(void* impl, int x, int y, int w, int h, int r, Px fillc, Px line, int lw)
{
    Surface* s = (Surface*)impl;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
        {
            int dx = i < r ? r - i : (i >= w - r ? i - (w - r - 1) : 0);
            int dy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
            if (dx && dy && dx * dx + dy * dy > r * r) continue;
            bool edge = (i < lw || j < lw || i >= w - lw || j >= h - lw);
            s->set(x + i, y + j, edge ? line : fillc);
        }
}

static inline void sfGrad(void* impl, int x, int y, int w, int h, Px a, Px b, int vertical)
{
    Surface* s = (Surface*)impl;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
        {
            int t = vertical ? (h > 1 ? j * 255 / (h - 1) : 0) : (w > 1 ? i * 255 / (w - 1) : 0);
            s->set(x + i, y + j, pxBlend(a, b, t));
        }
}

static inline void sfDisc(void* impl, int cx, int cy, int r, Px c)
{
    Surface* s = (Surface*)impl;
    for (int j = -r; j <= r; ++j)
        for (int i = -r; i <= r; ++i)
            if (i * i + j * j <= r * r) s->set(cx + i, cy + j, c);
}

static inline void sfArt(void* impl, const Art& a, int x, int y, int w, int h)
{
    Surface* s = (Surface*)impl;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; ++j)
    {
        int sy = j * a.h / h;
        const unsigned char* row = a.bits + (size_t)sy * a.w;
        for (int i = 0; i < w; ++i)
        {
            int g = row[i * a.w / w];
            s->set(x + i, y + j, px(g, g, g));
        }
    }
}

// the jumpscare flash: the same picture, pushed towards red and washed out
static inline void sfArtFlash(void* impl, const Art& a, int x, int y, int w, int h, int amount)
{
    Surface* s = (Surface*)impl;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; ++j)
    {
        int sy = j * a.h / h;
        const unsigned char* row = a.bits + (size_t)sy * a.w;
        for (int i = 0; i < w; ++i)
        {
            int g = row[i * a.w / w];
            Px base = s->get(x + i, y + j);
            s->set(x + i, y + j, pxBlend(base, px(g, g * 3 / 4, g * 3 / 4), amount));
        }
    }
}

static inline void sfPushClip(void* impl, int x, int y, int w, int h)
{
    Surface* s = (Surface*)impl;
    s->clipStack.push_back(s->clipX0); s->clipStack.push_back(s->clipY0);
    s->clipStack.push_back(s->clipX1); s->clipStack.push_back(s->clipY1);
    s->clipX0 = x; s->clipY0 = y; s->clipX1 = x + w; s->clipY1 = y + h;
}

static inline void sfPopClip(void* impl)
{
    Surface* s = (Surface*)impl;
    if (s->clipStack.size() < 4) return;
    s->clipY1 = s->clipStack.back(); s->clipStack.pop_back();
    s->clipX1 = s->clipStack.back(); s->clipStack.pop_back();
    s->clipY0 = s->clipStack.back(); s->clipStack.pop_back();
    s->clipX0 = s->clipStack.back(); s->clipStack.pop_back();
}

// bind everything but text, which the platform supplies
static inline void bindSurface(Canvas& c, Surface& s)
{
    c.width = s.w; c.height = s.h; c.impl = &s;
    c.fill = sfFill; c.blend = sfBlend; c.roundRect = sfRound;
    c.gradient = sfGrad; c.discFn = sfDisc;
    c.art = sfArt; c.artFlash = sfArtFlash;
    c.pushClip = sfPushClip; c.popClip = sfPopClip;
}
