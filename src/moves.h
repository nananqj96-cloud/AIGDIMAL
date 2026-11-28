// ============================================================================
//  moves.h -- seven movements, written for this program.
//
//  These are not salinewin's shaders. What they borrow is the vocabulary and
//  the knowledge of why it works:
//
//    * COLORREF is 0x00BBGGRR, so per-pixel addition carries out of red into
//      green and out of green into blue. Doing arithmetic in that order gives
//      the specific rainbow drift the genre has, which is impossible to get
//      with straight RGB arithmetic.
//    * a shader should read the desktop, mangle it, write it back, and never
//      be given a clean frame -- the drift is the effect
//    * SRCINVERT against your own offset screen is the cheapest way to make a
//      machine look like it is being electrocuted
//    * index arithmetic, (t * i) % mod, gives interference patterns for free
//    * pulling rectangles in from outside the screen wraps the desktop round
//      on itself; reading outside the DC instead just erases it
//
//  What is new is the timing: every movement reads a Clock and every visible
//  change is gated to a beat, a bar or a movement boundary, so the picture
//  changes exactly when the track does.
// ============================================================================
#pragma once

#include "gfx.h"
#include "clock.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------------------------
//  scratch + COLORREF conversion
//
//  The design decision that keeps this from turning into a grey noise field:
//  every movement draws from a BASE frame that is re-captured on the downbeat
//  (see payload_run.h), rather than eating its own output every frame. Inside a
//  bar the effect animates against the beat; on the bar line the desktop snaps
//  back and starts again. That is both what makes the picture read, and what
//  makes the visual change land exactly on the musical one.
// ---------------------------------------------------------------------------
static std::vector<uint32_t> g_buf, g_tmp;
static int g_bw = 0, g_bh = 0;

template <class G>
static uint32_t* scratch(G& g)
{
    if (g_bw != g.width() || g_bh != g.height())
    {
        g_bw = g.width();
        g_bh = g.height();
        g_buf.assign((size_t)g_bw * g_bh, 0u);
        g_tmp.assign((size_t)g_bw * g_bh, 0u);
    }
    return g_buf.data();
}

// hue wheel, the one the genre uses for its balls and lines
struct Hue
{
    int stage = 0, r = 0, g = 0, b = 0;
    uint32_t next(int shift)
    {
        switch (stage)
        {
        case 0: r = 255; b = 0; if (g < 255) g += shift; else ++stage; break;
        case 1: g = 255; b = 0; if (r > 0)   r -= shift; else ++stage; break;
        case 2: g = 255; r = 0; if (b < 255) b += shift; else ++stage; break;
        case 3: b = 255; r = 0; if (g > 0)   g -= shift; else ++stage; break;
        case 4: b = 255; g = 0; if (r < 255) r += shift; else ++stage; break;
        default: r = 255; g = 0; if (b > 0)   b -= shift; else stage = 0; break;
        }
        r = r < 0 ? 0 : (r > 255 ? 255 : r);
        g = g < 0 ? 0 : (g > 255 ? 255 : g);
        b = b < 0 ? 0 : (b > 255 ? 255 : b);
        return rgbPack(r, g, b);
    }
};

// ===========================================================================
//  mangle -- shared geometric damage.
//
//  Before any movement applies its own colour work, the base frame gets torn:
//  horizontal bands are displaced, some of them several times, and a handful
//  are scaled. This is the part that makes it read as damage rather than as a
//  filter, and it is driven by the clock, so the tearing gets worse as the
//  movement goes on and snaps hardest on the downbeat.
// ===========================================================================
template <class G, class P>
static const uint32_t* mangle(G& g, P& rng, const Clock& c,
                              const uint32_t* base, int severity)
{
    int W = g.width(), H = g.height();
    uint32_t* out = scratch(g);
    if (!base) return out;

    // start from the base, then displace bands in place
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            out[(size_t)y * W + x] = base[(size_t)y * W + x];

    int bands = 6 + severity * 3 + (int)(c.kick * 6.0f);
    int reach = 16 + severity * 22 + (int)(c.kick * 70.0f) + c.bar * 10;

    for (int i = 0; i < bands; ++i)
    {
        int bh = 6 + rng.range(H / (3 + severity));
        int y  = rng.range(H - bh);
        int off = rng.range(reach * 2 + 1) - reach;
        if (off == 0) off = 3;
        for (int yy = 0; yy < bh; ++yy)
        {
            int sy = y + yy;
            for (int x = 0; x < W; ++x)
            {
                int sx = x + off;
                if (sx < 0) sx += W;
                if (sx >= W) sx -= W;
                out[(size_t)sy * W + x] = base[(size_t)sy * W + sx];
            }
        }
    }

    // smear: grab a band and repeat it down the screen a few times
    for (int i = 0; i < 2 + severity / 2; ++i)
    {
        int bh = 10 + rng.range(H / 8);
        int y  = rng.range(H - bh * 4);
        int rep = 2 + rng.range(3);
        for (int r = 1; r <= rep; ++r)
            for (int yy = 0; yy < bh; ++yy)
            {
                int dy = y + yy + r * bh;
                if (dy >= H) break;
                for (int x = 0; x < W; ++x)
                    out[(size_t)dy * W + x] = out[(size_t)(y + yy) * W + x];
            }
    }

    // vertical tears from movement 2 onward, not just the loud ones
    if (severity >= 1)
    {
        for (int i = 0; i < 3 + severity; ++i)
        {
            int bw = 10 + rng.range(W / 4);
            int x  = rng.range(W - bw);
            int off = rng.range(reach) - reach / 2;
            for (int yy = 0; yy < H; ++yy)
            {
                int sy = yy + off;
                if (sy < 0) sy += H;
                if (sy >= H) sy -= H;
                for (int xx = 0; xx < bw; ++xx)
                    out[(size_t)yy * W + x + xx] = base[(size_t)sy * W + x + xx];
            }
        }
    }
    return out;
}

// ===========================================================================
//  MOVEMENT 0 -- drift
//  The opening movement: nothing flashes, nothing inverts. The desktop slides
//  by a fraction of the beat, its colour channels rotate a little further every
//  bar, and by the end of the movement it is visibly wrong but still completely
//  readable. This is the part that makes the later movements feel earned.
// ===========================================================================
template <class G, class P>
static void moveDrift(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    int slide = c.beat * 6 + (int)(c.beatPhase * 26.0f);
    int rot   = c.bar * 3;                       // channels advance per bar

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            int sx = x + slide;
            if (sx >= W) sx -= W;
            uint32_t cr = toCR(base[(size_t)y * W + sx]);

            int r = (int)(cr & 0xFF), gg = (int)((cr >> 8) & 0xFF), b = (int)((cr >> 16) & 0xFF);
            switch (rot % 3)
            {
            case 1: { int t2 = r; r = gg; gg = b; b = t2; } break;
            case 2: { int t2 = r; r = b; b = gg; gg = t2; } break;
            default: break;
            }
            // a slow diagonal wash on top
            int add = (y >> 2) + (x >> 3) + c.bar * 14;
            r += add; gg += add / 2; b += add / 3;

            buf[(size_t)y * W + x] = rgbPack(r, gg, b);
        }
    }
    g.dib(0, 0, W, H, buf, W, H);

    if (c.onBeat)
    {
        for (int i = 0; i < 2; ++i)
        {
            int bw = 110 + rng.range(90), bh = 70 + rng.range(60);
            int x = rng.range(W - bw);
            int y = rng.range(H - bh);
            g.blit(x, y, bw, bh, x + 18, y + 12, ROP_COPY);
        }
    }
}

// ===========================================================================
//  MOVEMENT 1 -- pulse
//  The whole desktop is pushed through a rotating HSL-style palette, one full
//  turn per beat, plus a diagonal ramp so the hue is not uniform across the
//  screen. Then the frame kicks -- expands out of centre -- on the kick drum.
//
//  Plain "rgb += n" was the obvious move here and it looked pastel: a light
//  window is already near the top of every channel, so adding a constant tips
//  it into grey-white. Remapping luminance onto a rotating hue keeps the darks
//  dark and cycles the picture through saturated colour instead.
// ===========================================================================
template <class G, class P>
static void movePulse(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    float turn = c.beatPhase + (float)c.bar * 0.25f;   // one rotation per beat

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            uint32_t s = base[(size_t)y * W + x];
            // luminance, with the diagonal ramp folded in so the whole screen
            // does not cycle as one flat colour
            int lum = (cR(s) * 30 + cG(s) * 59 + cB(s) * 11) / 100;
            float h = turn + (float)((x + y) & 511) / 511.0f * 0.5f;
            float k = (float)lum / 255.0f;

            // three phase-shifted cosines: cheap, and it stays saturated
            float a = 6.2831853f * h;
            int r = (int)((0.5f + 0.5f * cosf(a)) * 255.0f * k);
            int gg = (int)((0.5f + 0.5f * cosf(a + 2.0944f)) * 255.0f * k);
            int b = (int)((0.5f + 0.5f * cosf(a + 4.1888f)) * 255.0f * k);
            buf[(size_t)y * W + x] = rgbPack(r, gg, b);
        }
    }
    g.dib(0, 0, W, H, buf, W, H);

    // the kick: expand out of centre by up to a third of the screen height
    if (c.kick > 0.02f)
    {
        int z = (int)(150.0f * c.kick);
        g.stretch(-z, -z, W + z * 2, H + z * 2, 0, 0, W, H, ROP_COPY);
    }
}

// ===========================================================================
//  MOVEMENT 2 -- moire
//  XOR gradient: each pixel's value depends on x^y, so the desktop breaks into
//  hard triangular structure instead of a smooth ramp. A hue-coloured ball
//  jumps to a new position on every beat and leaves a trail, because nothing
//  ever clears the screen.
// ===========================================================================
struct Ball
{
    double x = 0.5, y = 0.5;
    Hue hue;
};

template <class G, class P>
static void moveMoire(G& g, P& rng, const Clock& c, Ball& ball, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // the XOR steps once per beat rather than once per frame, so the structure
    // visibly ticks with the track
    int step = 2 + c.beat * 4 + (int)(c.beatPhase * 6.0f);
    for (int y = 0; y < H; ++y)
    {
        uint32_t rowBase = (uint32_t)(y * step);
        for (int x = 0; x < W; ++x)
        {
            uint32_t& cr = buf[(size_t)y * W + x];
            cr = toCR(base[(size_t)y * W + x]) + (uint32_t)((x ^ y) * step) + rowBase;
        }
    }
    g.dib(0, 0, W, H, buf, W, H);

    // the ball teleports on the beat, and every teleport leaves a smear
    if (c.onBeat)
    {
        ball.x = (double)rng.range(W);
        ball.y = (double)rng.range(H);
    }
    int r = 70 + (int)(44.0f * c.kick);
    g.disc((int)ball.x, (int)ball.y, r, ball.hue.next(23));
    // three orbiters, because one ball is not a payload
    for (int i = 0; i < 3; ++i)
    {
        float a = c.t * 0.004f + (float)i * 2.09f;
        int ox = (int)(ball.x + cosf(a) * (r * 2.2f));
        int oy = (int)(ball.y + sinf(a * 1.3f) * (r * 1.6f));
        g.disc(ox, oy, 22 + (int)(16.0f * c.kick), ball.hue.next(31));
    }
}

// ===========================================================================
//  MOVEMENT 3 -- buzz
//  The screen fights itself: it is XORed against a wrapped copy of itself at an
//  offset that breathes with the kick, so the worst of it lands on the beat.
//  Done in memory rather than with live SRCINVERT because XORing two frames
//  that are nearly identical goes black in every flat area -- including the
//  desktop wallpaper -- and a black screen is not interesting. The wrapped copy
//  means no edges fall off the screen, and a small lift keeps the structure
//  visible instead of eating it.
// ===========================================================================
template <class G, class P>
static void moveBuzz(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    for (size_t i = 0; i < (size_t)W * H; ++i) buf[i] = base[i];

    int passes = 2 + (int)(c.kick * 4.0f);
    int reach  = 8 + (int)(c.kick * 30.0f) + c.bar * 9;

    for (int p = 0; p < passes; ++p)
    {
        int ox = rng.range(reach * 2 + 1) - reach;
        int oy = rng.range(reach * 2 + 1) - reach;
        if (ox == 0 && oy == 0) ox = 3;
        for (int y = 0; y < H; ++y)
        {
            int sy = (y + oy + H) % H;
            for (int x = 0; x < W; ++x)
            {
                int sx = (x + ox + W) % W;
                buf[(size_t)y * W + x] = toCR(buf[(size_t)y * W + x])
                                       ^ toCR(base[(size_t)sy * W + sx]);
            }
        }
    }

    // lift so flat areas read as scorched colour rather than black
    uint32_t lift = (uint32_t)(0x181818 * (1 + c.bar));
    for (size_t i = 0; i < (size_t)W * H; ++i) buf[i] = toCR(buf[i]) + lift;

    g.dib(0, 0, W, H, buf, W, H);

    // every bar, one column of the desktop is dragged down a little further
    if (c.onBeat)
    {
        int colW = 40 + rng.range(120);
        int x = rng.range(W - colW);
        g.blit(x, 3, colW, H - 3, x, 0, ROP_COPY);
    }
}

// ===========================================================================
//  MOVEMENT 4 -- fold
//  rgb = (rgb * 2) % RGB(255,255,255) makes the hard postcard colours, and then
//  the frame is folded: a handful of strips are pulled in from the edge, so the
//  desktop wraps round on itself instead of sliding off. Only strips are
//  written, so the mangle underneath survives and the screen stays damaged
//  rather than becoming one flat colour field.
// ===========================================================================
template <class G, class P>
static void moveFold(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    const uint32_t mod = 0x00FFFFFFu;
    for (size_t i = 0; i < (size_t)W * H; ++i)
        buf[i] = (toCR(base[i]) * 2u) % mod;

    // the fold direction steps round with the bar: the picture reorganises once
    // every two seconds, in time with the track
    int corner = c.bar & 3;
    const int d = 44 + c.beat * 22 + (int)(c.beatPhase * 60.0f);
    int sx = (corner == 0 || corner == 3) ? -d : W - d;
    int sy = (corner < 2) ? -d : H - d;

    // wrap one copy, then write back in bands so it reads as folded, not filled
    for (int y = 0; y < H; ++y)
    {
        int syy = ((y - sy) % H + H) % H;
        int band = (y / 26) % 4;
        if (band == 3) continue;                 // leave a quarter: keep the mangle
        for (int x = 0; x < W; ++x)
        {
            int wob = (int)(sinf((float)y * 0.05f + (float)c.beat) * (10.0f + c.bar * 6.0f));
            int sxx = ((x - sx + wob) % W + W) % W;
            buf[(size_t)y * W + x] = fromCR(buf[(size_t)syy * W + sxx]);
        }
    }
    g.dib(0, 0, W, H, buf, W, H);
}

// ===========================================================================
//  MOVEMENT 5 -- interference
//  (t * i) % mod with i = pixel index. Change the modulus and the pattern
//  restructures completely. The modulus is a different prime every bar, so the
//  image reorganises four times per movement, in time.
// ===========================================================================
template <class G, class P>
static void moveInterference(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    static const uint32_t primes[5] = { 65537u, 65539u, 65543u, 65551u, 65557u };
    uint32_t mod = primes[c.bar % 5] + (uint32_t)(primes[(c.bar + 2) % 5] >> 4);
    uint32_t step = (uint32_t)(2 + c.beat * 7 + (int)(c.beatPhase * 6.0f));

    for (size_t i = 0; i < (size_t)W * H; ++i)
    {
        uint32_t v = (uint32_t)((uint64_t)step * (uint64_t)(i >> 1)) % mod;
        // keep the desktop underneath, add the interference on top: readable
        // structure AND the rainbow interference the modulus gives
        buf[i] = toCR(base[i]) + v * 9u;
    }
    g.dib(0, 0, W, H, buf, W, H);

    // a bar-long horizontal tear sweeps down the screen, one band per beat
    int bandH = H / BEATS_PER_BAR;
    int y = c.beatInBar * bandH;
    g.stretch(0, y, W, bandH, 40 + c.bar * 22, y, W, bandH, ROP_COPY);
}

// ===========================================================================
//  MOVEMENT 6 -- static
//  The loudest movement, and the only one that strobes. Noise bursts open on
//  the beat and close again, and on alternate beats the frame is a mangled,
//  doubled desktop instead -- so the strobe has a rhythm, there is still
//  structure to look at, and a 6 Hz beat does not mean a free-running strobe.
// ===========================================================================
template <class G, class P>
static void moveStatic(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    bool noiseBeat = (c.beatPhase < 0.55f);

    if (noiseBeat && c.movePhase < 0.86f)
    {
        // the burst: full-frame noise, brightest on the downbeat
        for (size_t i = 0; i < (size_t)W * H; ++i)
            buf[i] = rng.next() & 0x00FFFFFFu;
        g.dib(0, 0, W, H, buf, W, H);
        return;
    }

    // between bursts: doubled, rolled and torn, which is still loud but keeps
    // the desktop recognisable
    const uint32_t mod = 0x00FFFFFFu;
    for (size_t i = 0; i < (size_t)W * H; ++i)
        buf[i] = (toCR(base[i]) * 2u + (uint32_t)(c.beat * 120)) % mod;

    int roll = 26 + c.beat * 18;
    for (int y = 0; y < H; ++y)
    {
        int sy = (y + roll) % H;
        for (int x = 0; x < W; ++x)
            g_tmp[(size_t)y * W + x] = fromCR(buf[(size_t)sy * W + x]);
    }
    g.dib(0, 0, W, H, g_tmp.data(), W, H);

    // the very end: the screen burns out to black over the last two beats
    if (c.movePhase > 0.94f)
    {
        float k = (c.movePhase - 0.94f) / 0.06f;
        for (size_t i = 0; i < (size_t)W * H; ++i)
        {
            uint32_t s = g_tmp[i];
            buf[i] = 0xFF000000u
                   | ((uint32_t)(cR(s) * (1.0f - k)) << 16)
                   | ((uint32_t)(cG(s) * (1.0f - k)) << 8)
                   | ((uint32_t)(cB(s) * (1.0f - k)));
        }
        g.dib(0, 0, W, H, buf, W, H);
    }
}

// ===========================================================================
//  lead-in: the icon that follows the pointer, plus a trickle of small tiles on
//  the beat. Quiet on purpose -- the first thing the screen does is not damage.
// ===========================================================================
template <class G, class P>
static void leadIn(G& g, P& rng, const Clock& c)
{
    // (the cursor icon is drawn by runShow, after whatever the move painted)
    if (c.onBeat && (c.beat % 2) == 0)
    {
        int W = g.width(), H = g.height();
        int bw = 40 + rng.range(60), bh = 30 + rng.range(40);
        g.blit(rng.range(W - bw), rng.range(H - bh), bw, bh,
               rng.range(W - bw), rng.range(H - bh), ROP_COPY);
    }
}
