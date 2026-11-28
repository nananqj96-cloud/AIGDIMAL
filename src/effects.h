// ============================================================================
//  effects.h -- the payload catalogue.
//
//  Every function here is one effect in the genre's vocabulary, written against
//  the thin interface in gfx.h. Anything that takes Gfx& compiles twice: once
//  for the desktop DC, once for the offline preview. No effect knows whether it
//  is looking at a real screen.
//
//  Lineage is noted per effect, because that is the point of the exercise:
//  the ramp follows MEMZ's payload/probability design (small, cheap, frequent
//  effects first; heavy, whole-screen effects last and rare), and the effect
//  vocabulary follows the pankoza GDI family (PatBlt / PlgBlt / StretchBlt /
//  elliptic regions / iconspam / bytebeat).
// ============================================================================
#pragma once

#include "gfx.h"

#include <cstdint>
#include <cstring>
#include <vector>

// ---------------------------------------------------------------------------
//  deterministic noise -- no rand(), no global state, previews reproduce exactly
// ---------------------------------------------------------------------------
static inline uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du;
    x ^= x >> 15; x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
static inline uint32_t h3(uint32_t a, uint32_t b, uint32_t c)
{
    return hash32(a * 0x9E3779B9u ^ hash32(b * 0x85EBCA6Bu ^ hash32(c + 0x165667B1u)));
}

struct Pcg
{
    uint32_t s;
    void seed(uint32_t v) { s = v ? v : 1u; }
    uint32_t next()
    {
        uint32_t x = s;
        s = s * 747796405u + 2891336453u;
        uint32_t w = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u;
        return (w >> 22) ^ w;
    }
    int range(int n) { return n > 0 ? (int)(next() % (uint32_t)n) : 0; }
};

// ---------------------------------------------------------------------------
//  shared scratch: one DIB the size of the screen, reused by every effect.
//  This is the "shader" buffer: capture desktop -> mangle in memory -> blit back
// ---------------------------------------------------------------------------
static std::vector<uint32_t> g_shaderBuf;
static int g_shaderW = 0, g_shaderH = 0;
static int g_frameNo = 0;

template <class G, class P>
static void ensureScratch(const G& g, P& gx)
{
    if (g_shaderW != g.width() || g_shaderH != g.height())
    {
        g_shaderW = g.width();
        g_shaderH = g.height();
        g_shaderBuf.assign((size_t)g_shaderW * g_shaderH, 0u);
        (void)gx;
    }
}

// ===========================================================================
//  LEVEL 0 -- the quiet stuff. single tiles, cursor tricks, text.
// ===========================================================================

// MEMZ "Screen glitches" (payloadPuzzle): copy a random rectangle over another
// random rectangle on the desktop. Small, fast, and the first thing you see.
template <class G, class P>
static void fxPuzzle(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int bw = 40 + rng.range(W / 4);
        int bh = 20 + rng.range(H / 4);
        int sx = rng.range(W - bw);
        int sy = rng.range(H - bh);
        int dx = rng.range(W - bw);
        int dy = rng.range(H - bh);
        g.blit(dx, dy, bw, bh, sx, sy, ROP_COPY);
    }
}

// MEMZ "Tunnel effect" (payloadPIP): StretchBlt the desktop into a slightly
// smaller rectangle. Left to run, this is what makes the endless tunnel.
template <class G, class P>
static void fxPip(G& g, P&, int intensity)
{
    int W = g.width(), H = g.height();
    int inset = 8 + intensity * 2;
    g.stretch(inset, inset, W - inset * 2, H - inset * 2, 0, 0, W, H, ROP_COPY);
}

// MEMZ "Flashing screen" (payloadBlink): full-screen NOTSRCCOPY.
// Deliberately NOT used until the last level: this is the effect that hurts.
template <class G, class P>
static void fxBlink(G& g, P&, int)
{
    g.blit(0, 0, g.width(), g.height(), 0, 0, ROP_NOT);
}

// old-school vertical bar, one colour, partial height
template <class G, class P>
static void fxBars(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 2 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int bw = 2 + rng.range(10);
        int x  = rng.range(W);
        int y0 = rng.range(H / 3);
        int bh = H / 3 + rng.range(H * 2 / 3);
        uint32_t c = rgbPack(rng.range(256), rng.range(256), rng.range(256));
        g.pat(x, y0, bw, bh, ROP_COPY, c);
    }
}

// error icons under the cursor (MEMZ payloadDrawErrors). Icon spam is the
// single most recognisable thing in the whole genre, so it starts early.
template <class G, class P>
static void fxIconCursor(G& g, P&, int)
{
    int cx, cy;
    g.cursor(cx, cy);
    g.icon(cx, cy, 32);
}

template <class G, class P>
static void fxIconRain(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 2 + intensity * 2;
    for (int i = 0; i < n; ++i)
    {
        int s = 24 + rng.range(48);
        g.icon(rng.range(W), rng.range(H), s);
    }
}

// HE0450-2958 payload 6: PatBlt + TextOut, straight onto the desktop
template <class G, class P>
static void fxText(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    static const wchar_t* lines[] = {
        L"you should not have done that",
        L"this is fine",
        L"0x0000000EYE",
        L"GDI HANDLE OVERFLOW",
        L"still using this computer?",
        L"salt levels: critical",
        L"KIC 8462852",
        L"error: display driver is having a moment",
        L"do not restart. nothing is broken. probably.",
    };
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        const wchar_t* s = lines[rng.range(9)];
        int px = 16 + rng.range(30);
        int x = rng.range(W - 200);
        int y = 20 + rng.range(H - 40);
        g.text(x, y, s, px, rgbPack(120 + rng.range(136), 255 - rng.range(120), 200 + rng.range(56)));
    }
}

// ---------------------------------------------------------------------------
//  Level 1 -- patblt vocabulary
// ---------------------------------------------------------------------------

// HE0450-2958 payload 1: random solid rectangles, PATCOPY
template <class G, class P>
static void fxPatRect(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int x = rng.range(W);
        int y = rng.range(H);
        int w = 20 + rng.range(W / 3);
        int h = 10 + rng.range(H / 3);
        g.pat(x, y, w, h, ROP_COPY, rgbPack(rng.range(256), rng.range(256), rng.range(256)));
    }
}

// PATINVERT rectangles: the classic "parts of my desktop are negative" look
template <class G, class P>
static void fxPatInvert(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int w = 30 + rng.range(W / 3);
        int h = 20 + rng.range(H / 3);
        g.pat(rng.range(W - w), rng.range(H - h), w, h, ROP_PATINVERT, 0);
    }
}

// HE0450-2958 payload 5: elliptic region + PatBlt. My favourite primitive in
// the genre: a soft-edged negative blob that walks across the desktop.
template <class G, class P>
static void fxEllipseInvert(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity / 2;
    for (int i = 0; i < n; ++i)
    {
        int rx = 40 + rng.range(W / 4);
        int ry = 30 + rng.range(H / 4);
        g.invertEllipse(rng.range(W), rng.range(H), rx, ry);
    }
}

// ---------------------------------------------------------------------------
//  Level 2 -- blt vocabulary
// ---------------------------------------------------------------------------

// HE0450-2958 payload 3: PlgBlt (shear) followed by StretchBlt (bloom)
template <class G, class P>
static void fxShear(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int bw = W / 4 + rng.range(W / 3);
        int bh = H / 4 + rng.range(H / 3);
        int x = rng.range(W - bw);
        int y = rng.range(H - bh);
        int slant = 10 + rng.range(60) * (rng.range(2) ? 1 : -1);
        Pt p0{ x + slant, y };
        Pt p1{ x + bw + slant, y };
        Pt p2{ x - slant, y + bh };
        g.plg(p0, p1, p2, x, y, bw, bh);
    }
    g.stretch(-8, -8, W + 16, H + 16, 0, 0, W, H, ROP_COPY);
}

// vertical melt: one column of pixels dragged down over everything below it
template <class G, class P>
static void fxMelt(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int cols = 6 + intensity * 6;
    for (int i = 0; i < cols; ++i)
    {
        int x = rng.range(W);
        int cw = 1 + rng.range(6);
        int y = rng.range(H / 2);
        int len = 30 + rng.range(H / 2);
        g.blit(x, y + 4, cw, len, x, y, ROP_COPY);
    }
}

// random horizontal band displacement with ROP churn
template <class G, class P>
static void fxBands(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    static const Rop rops[] = { ROP_COPY, ROP_XOR, ROP_OR, ROP_AND, ROP_NOT };
    int n = 4 + intensity * 6;
    for (int i = 0; i < n; ++i)
    {
        int bh = 4 + rng.range(H / 6);
        int y  = rng.range(H - bh);
        int off = rng.range(W / 2) - W / 4;
        g.blit(off, y, W, bh, 0, y, rops[rng.range(5)]);
    }
}

// zoom towards a random point, done in place (StretchBlt onto itself)
template <class G, class P>
static void fxZoom(G& g, P& rng, int intensity)
{
    int W = g.width(), H = g.height();
    int n = 1 + intensity;
    for (int i = 0; i < n; ++i)
    {
        int cx = rng.range(W), cy = rng.range(H);
        int z = 3 + rng.range(7);
        int sw = W - z * 8, sh = H - z * 8;
        if (sw < 64 || sh < 64) return;
        g.stretch(cx - sw / 2, cy - sh / 2, sw, sh, 0, 0, W, H, ROP_COPY);
    }
}

// ---------------------------------------------------------------------------
//  Level 3 -- shader vocabulary: capture the desktop, mangle the pixels, put
//  it back. This is the part that makes the screen unreadable.
// ---------------------------------------------------------------------------

template <class G, class P>
static void capture(G& g, P& gx)
{
    ensureScratch(g, gx);
    g.captureDesktop(g_shaderBuf.data(), g.width(), g.height());
}

template <class G, class P>
static void pushBack(G& g, P&)
{
    g.dib(0, 0, g.width(), g.height(), g_shaderBuf.data(), g_shaderW, g_shaderH);
}

// HE0450-2958 payload 2 -- RGB shader: channel rotate + offset
template <class G, class P>
static void fxRgb(G& g, P& gx, int intensity)
{
    capture(g, gx);
    int W = g_shaderW, H = g_shaderH;
    int off = 2 + intensity * 2;
    std::vector<uint32_t> tmp(g_shaderBuf);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            int sx = std::min(std::max(x + off, 0), W - 1);
            uint32_t c = tmp[(size_t)y * W + sx];
            uint32_t px = 0xFF000000u
                        | ((uint32_t)cG(c) << 16)     // R <- G
                        | ((uint32_t)cB(c) << 8)      // G <- B
                        | ((uint32_t)cR(c));          // B <- R
            g_shaderBuf[(size_t)y * W + x] = px;
        }
    pushBack(g, gx);
}

// full-desk inversion, but only inside a soft region: an "eye" that follows
// the pointer. gentler than fxBlink and reads better on camera.
template <class G, class P>
static void fxEye(G& g, P& gx, int intensity)
{
    (void)gx;
    int cx, cy;
    g.cursor(cx, cy);
    int rx = 120 + intensity * 30;
    g.invertEllipse(cx, cy, rx, rx * 3 / 4);
}

// darkening + scanlines: the "your GPU is dying" shader
static inline int rng_step(int intensity) { return intensity * 2 > 6 ? 6 : intensity * 2; }

template <class G, class P>
static void fxScan(G& g, P& gx, int intensity)
{
    capture(g, gx);
    int W = g_shaderW, H = g_shaderH;
    int step = 3 + rng_step(intensity);
    for (int y = 0; y < H; ++y)
    {
        int k = (y % step == 0) ? 128 : 226;      // /256
        for (int x = 0; x < W; ++x)
        {
            uint32_t c = g_shaderBuf[(size_t)y * W + x];
            g_shaderBuf[(size_t)y * W + x] =
                0xFF000000u | ((uint32_t)(cR(c) * k / 256) << 16)
                            | ((uint32_t)(cG(c) * k / 256) << 8)
                            | ((uint32_t)(cB(c) * k / 256));
        }
    }
    pushBack(g, gx);
}

// sine-wave slice warp: rows offset by a travelling wave
template <class G, class P>
static void fxWave(G& g, P& gx, int intensity)
{
    capture(g, gx);
    int W = g_shaderW, H = g_shaderH;
    std::vector<uint32_t> tmp(g_shaderBuf);
    float amp = 6.0f + intensity * 10.0f;
    float phase = (float)g_frameNo * 0.09f;
    for (int y = 0; y < H; ++y)
    {
        int off = (int)(amp * sinf(y * 0.02f + phase));
        for (int x = 0; x < W; ++x)
        {
            int sx = (x + off) % W;
            if (sx < 0) sx += W;
            g_shaderBuf[(size_t)y * W + x] = tmp[(size_t)y * W + sx];
        }
    }
    pushBack(g, gx);
}

// ---------------------------------------------------------------------------
//  bytebeat -- the soundtrack, same number as the picture
// ---------------------------------------------------------------------------
static void setFrame(int f) { g_frameNo = f; }

template <class G, class P>
static void fxBoil(G& g, P& gx, int intensity)
{
    capture(g, gx);
    int W = g_shaderW, H = g_shaderH;
    int s = 1 + intensity / 2;
    for (int y = 0; y < H; y += s)
        for (int x = 0; x < W; x += s)
        {
            int ox = x + (int)(h3((uint32_t)x, (uint32_t)y, (uint32_t)g_frameNo) % 5) - 2;
            int oy = y + (int)(h3((uint32_t)y, (uint32_t)x, (uint32_t)g_frameNo + 7) % 5) - 2;
            ox = ox < 0 ? 0 : (ox >= W ? W - 1 : ox);
            oy = oy < 0 ? 0 : (oy >= H ? H - 1 : oy);
            g_shaderBuf[(size_t)y * W + x] = g_shaderBuf[(size_t)oy * W + ox];
        }
    pushBack(g, gx);
}

// the tunnel, but drawn into the shader buffer instead of via StretchBlt
template <class G, class P>
static void fxTunnelDeep(G& g, P& gx, int intensity)
{
    (void)gx;
    int W = g.width(), H = g.height();
    int inset = 16 + intensity;
    g.stretch(inset, inset, W - inset * 2, H - inset * 2, 0, 0, W, H, ROP_COPY);
    g.stretch(inset + 14, inset + 14, W - (inset + 14) * 2, H - (inset + 14) * 2,
              0, 0, W, H, ROP_COPY);
}
