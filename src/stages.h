// ============================================================================
//  stages.h -- the payload, ported stage for stage from salinewin-safety.
//
//  Source: pankoza2-pl/salinewin.exe-Malware, salinewin1.5-sourcecode.7z,
//  file salinewin-safety/salinewin/salinewin-safety.cpp. The original runs
//
//      Sleep(5000)
//      thread(cur)                     -- error icon on the pointer, forever
//      for each stage: CreateThread(shaderN); soundN(); Sleep(30000);
//                      TerminateThread(shaderN); InvalidateRect(0,0,0);
//
//  Each stage is ONE continuous whole-screen transformation running at its own
//  speed, not a series of events. Note what is NOT there: no restore between
//  frames. The only InvalidateRect is at a stage boundary, which is exactly why
//  each stage degrades continuously -- the shader reads the screen, mangles it,
//  writes it back, and the next iteration eats its own output. That drift is
//  the escalation. Everything below keeps it.
//
//  Deliberately not ported: bootrec.h / PhysicalDrive0 / reg_add / the
//  NtRaiseHardError + ExitWindowsEx ending. Those are the parts that made the
//  original dangerous.
// ============================================================================
#pragma once

#include "gfx.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------------------------
//  stage 1 -- shader1: rgb += x + y
//  a diagonal rainbow gradient, one step per pixel per frame, in COLORREF
//  order so the red channel carries into green as it climbs.
// ---------------------------------------------------------------------------
template <class G>
static void stageAddXY(G& g, int step)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    for (int y = 0; y < H; ++y)
    {
        uint32_t rowAdd = (uint32_t)(y * step);
        for (int x = 0; x < W; ++x)
        {
            uint32_t& cr = g_shaderBuf[(size_t)y * W + x];
            cr = toCR(cr) + rowAdd + (uint32_t)(x * step);
        }
    }
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 2 -- shader2: rgb += 360
//  360 in COLORREF is 0x000168 -- mostly the green channel. Every pixel of the
//  desktop advances by the same amount each frame, so the whole screen cycles
//  hue together, very fast.
// ---------------------------------------------------------------------------
template <class G>
static void stageAddHue(G& g, int step)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    for (size_t i = 0; i < g_shaderBuf.size(); ++i)
        g_shaderBuf[i] = toCR(g_shaderBuf[i]) + (uint32_t)step;
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 3 -- shader3: rgb += x ^ y
//  XOR moire instead of a smooth ramp: the same drift, but with hard structure.
// ---------------------------------------------------------------------------
template <class G>
static void stageAddXor(G& g, int step)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    for (int y = 0; y < H; ++y)
    {
        uint32_t rowBase = (uint32_t)(y * step);
        for (int x = 0; x < W; ++x)
        {
            uint32_t& cr = g_shaderBuf[(size_t)y * W + x];
            cr = toCR(cr) + ((uint32_t)((x ^ y) * step) + rowBase) * 0u + (uint32_t)((x ^ y) * step);
        }
    }
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 3b -- balls: a 100x100 ellipse bouncing off the screen edges, coloured
//  by the hue wheel. Runs alongside stage 3 in the original, and the ball keeps
//  smearing because nothing clears the screen.
// ---------------------------------------------------------------------------
struct BallsState
{
    int x = 10, y = 10, sx = 1, sy = 1;
    HueWheel hue;
};

template <class G>
static void stageBalls(G& g, BallsState& s, int speed)
{
    int W = g.width(), H = g.height();
    int topX = s.x, topY = s.y;
    s.x += speed * s.sx;
    s.y += speed * s.sy;
    g.disc(topX + 50, topY + 50, 50, s.hue.next(239));
    if (s.y >= H) s.sy = -1;
    if (s.x >= W) s.sx = -1;
    if (s.y <= 0) s.sy = 1;
    if (s.x <= 0) s.sx = 1;
}

// ---------------------------------------------------------------------------
//  stage 4 -- sh / SRCINVERT jitter
//  BitBlt the desktop onto itself from a random offset with SRCINVERT, a few
//  pixels of jitter, and invalidate the whole screen about one frame in 67.
//  This is the one that makes the screen feel like it is buzzing.
// ---------------------------------------------------------------------------
template <class G, class P>
static void stageInvertJitter(G& g, P& rng, int strength)
{
    int jitter = strength > 2 ? 2 : strength;
    for (int i = 0; i < 2; ++i)
    {
        // offset 0 would be "XOR the screen with itself", which is black and
        // stays black, so the offset is never allowed to land on zero
        int off = rng.range(jitter * 2 + 1) - jitter;
        if (off == 0) off = 1;
        g.blit(off, off, g.width(), g.height(), 0, 0, ROP_XOR);
    }
    // the original throws in InvalidateRect() about one frame in 67, which is
    // what stops this effect from settling into a flat colour
    if (rng.range(100) < 2) g.restore();
}

// ---------------------------------------------------------------------------
//  stage 5 -- sines1: a sine wave warp held in a memory bitmap, blended onto the
//  desktop at 111/255 alpha so it drifts instead of snapping.
// ---------------------------------------------------------------------------
template <class G>
static void stageSine(G& g, int t, int amp)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);

    std::vector<uint32_t> out((size_t)W * H);
    for (int y = 0; y < H; ++y)
    {
        int off = (int)(sin((y + t) * (M_PI / 50.0)) * amp);
        for (int x = 0; x < W; ++x)
        {
            int sx = x + off;
            if (sx < 0) sx = 0;
            if (sx >= W) sx = W - 1;
            out[(size_t)y * W + x] = g_shaderBuf[(size_t)y * W + sx];
        }
    }
    g.alphaBlend(out.data(), 111);
}

// ---------------------------------------------------------------------------
//  stage 5b -- beziers: random 4-point curves on the desktop, 5px, hue-coloured
// ---------------------------------------------------------------------------
struct BezState { HueWheel hue; };

template <class G, class P>
static void stageBeziers(G& g, P& rng, BezState& s, int n)
{
    int W = g.width(), H = g.height();
    for (int i = 0; i < n; ++i)
    {
        Pt p[4] = { { rng.range(W), rng.range(H) }, { rng.range(W), rng.range(H) },
                    { rng.range(W), rng.range(H) }, { rng.range(W), rng.range(H) } };
        g.polyBezier(p, s.hue.next(3), 5);
    }
}

// ---------------------------------------------------------------------------
//  stage 6 -- shader4: rgb = (rgb * 2) % RGB(255,255,255), then four wrap blits
//  Copying the doubled bitmap back from four offsets, including wrapping round
//  the far edge, is what makes the screen look like it is folding in on itself.
// ---------------------------------------------------------------------------
template <class G>
static void stageDouble(G& g)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    const uint32_t mod = 0x00FFFFFFu;    // RGB(255,255,255) as a COLORREF
    for (size_t i = 0; i < g_shaderBuf.size(); ++i)
    {
        uint32_t cr = toCR(g_shaderBuf[i]);
        g_shaderBuf[i] = (cr * 2) % mod;
    }
    // the original's four edge blits: the same doubled bitmap drawn from
    // -30 and from W-30 / H-30, which wraps the screen round on itself
    const int d = 30;
    g.dib(-d, 0, W, H, g_shaderBuf.data(), W, H);
    g.dib(W - d, 0, W, H, g_shaderBuf.data(), W, H);
    g.dib(0, -d, W, H, g_shaderBuf.data(), W, H);
    g.dib(0, H - d, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 7 -- shader5: rgb += (t * i) % RGB(255,255,255)
//  i is the pixel index, so each pixel advances at its own rate: this is the
//  one that turns the screen into a smooth plasma smear that never settles.
// ---------------------------------------------------------------------------
template <class G>
static void stageIndexMod(G& g, uint32_t t)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    const uint32_t mod = 0x00FFFFFFu;
    // (t * i) with i = pixel index. feeding t in small steps keeps the bands
    // wide enough to read; the original walks it faster and turns to hash
    uint32_t step = t & 0x3FFu;
    for (size_t i = 0; i < g_shaderBuf.size(); ++i)
    {
        uint32_t cr = toCR(g_shaderBuf[i]);
        g_shaderBuf[i] = cr + (uint32_t)((uint64_t)step * (uint64_t)(i >> 2)) % mod;
    }
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 8 -- shader6: rgb = (t * i) % Hue(3)
//  Same index arithmetic, but the modulus is the hue wheel, so the result is a
//  rainbow interference pattern rather than a smear.
// ---------------------------------------------------------------------------
template <class G>
static void stageIndexHue(G& g, uint32_t t, uint32_t hue)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);
    uint32_t mod = (hue & 0x00FFFFFFu) * 977u + 65537u;
    uint32_t step = t & 0x1FFu;
    for (size_t i = 0; i < g_shaderBuf.size(); ++i)
        g_shaderBuf[i] = (uint32_t)((uint64_t)step * (uint64_t)i) % mod;
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}

// ---------------------------------------------------------------------------
//  stage 9 -- profect: four wrap blits plus a PATINVERT of the whole screen
//  The wrap blits alone make the desktop slide diagonally forever; the
//  PATINVERT with a random brush on top is the flicker.
// ---------------------------------------------------------------------------
template <class G, class P>
static void stageWrapBlit(G& g, P& rng)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    g.captureDesktop(g_shaderBuf.data(), W, H);

    // The original issues four blits from -30 and W-30 / H-30. Reading outside
    // the DC returns black, so its desktop erases itself within a frame or two
    // and only the PATINVERT flicker is left. Wrapping the shift instead keeps
    // the image, which is what everybody actually remembers seeing.
    const int d = 30;
    std::vector<uint32_t> tmp = g_shaderBuf;
    for (int y = 0; y < H; ++y)
    {
        int sy = (y + d) % H;
        for (int x = 0; x < W; ++x)
        {
            int sx = (x + d) % W;
            g_shaderBuf[(size_t)y * W + x] = tmp[(size_t)sy * W + sx];
        }
    }
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
    g.pat(0, 0, W, H, ROP_PATINVERT, rgbPack(rng.range(255), rng.range(255), rng.range(255)));
}

// ---------------------------------------------------------------------------
//  stage 10 -- shader7: rgb = rand()
//  Pure white noise across every pixel of the desktop, at whatever rate the
//  machine can manage. This is the strobe, and it is why the warnings exist.
// ---------------------------------------------------------------------------
template <class G, class P>
static void stageWhiteNoise(G& g, P& rng)
{
    ensureScratch(g);
    int W = g_shaderW, H = g_shaderH;
    for (size_t i = 0; i < g_shaderBuf.size(); ++i)
        g_shaderBuf[i] = rng.next() & 0x00FFFFFFu;
    g.dib(0, 0, W, H, g_shaderBuf.data(), W, H);
}
