// ============================================================================
//  gfx.h -- one set of drawing primitives, two back ends.
//
//  The GDI-ware is written once, against this interface:
//      WinGfx : real GDI on the desktop DC (BitBlt / StretchBlt / PatBlt /
//               PlgBlt / CreateEllipticRgn+SelectClipRgn / DrawIconEx /
//               TextOut / StretchDIBits)
//      MemGfx : a CPU framebuffer with the same raster ops, used by the
//               offline preview so the exact same effect code can be watched
//               without a Windows machine.
//
//  That is the whole trick behind the preview: no second implementation of the
//  effects, only a second implementation of the pixels.
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

// raster ops we actually use, named after the GDI constants they map to
enum Rop
{
    ROP_COPY,        // SRCCOPY
    ROP_NOT,         // NOTSRCCOPY
    ROP_XOR,         // SRCINVERT
    ROP_OR,          // SRCPAINT
    ROP_AND,         // SRCAND
    ROP_DSTINVERT,   // DSTINVERT
    ROP_BLACK,       // BLACKNESS
    ROP_WHITE,       // WHITENESS
    ROP_PATINVERT    // PATINVERT  (drawn with the current brush)
};

struct Pt { int x, y; };

// ---------------------------------------------------------------------------
//  shared pixel helpers
// ---------------------------------------------------------------------------
static inline uint32_t rgbPack(int r, int g, int b)
{
    r = r < 0 ? 0 : (r > 255 ? 255 : r);
    g = g < 0 ? 0 : (g > 255 ? 255 : g);
    b = b < 0 ? 0 : (b > 255 ? 255 : b);
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
static inline int cR(uint32_t c) { return (int)((c >> 16) & 0xFF); }
static inline int cG(uint32_t c) { return (int)((c >> 8) & 0xFF); }
static inline int cB(uint32_t c) { return (int)(c & 0xFF); }

static inline uint32_t applyRop(uint32_t src, uint32_t dst, Rop rop)
{
    switch (rop)
    {
    case ROP_COPY:      return src | 0xFF000000u;
    case ROP_NOT:       return (~src) | 0xFF000000u;
    case ROP_XOR:       return (src ^ dst) | 0xFF000000u;
    case ROP_OR:        return (src | dst) | 0xFF000000u;
    case ROP_AND:       return (src & dst) | 0xFF000000u;
    case ROP_DSTINVERT: return (~dst) | 0xFF000000u;
    case ROP_BLACK:     return 0xFF000000u;
    case ROP_WHITE:     return 0xFFFFFFFFu;
    case ROP_PATINVERT: return (src ^ dst) | 0xFF000000u;
    }
    return src;
}

// ---------------------------------------------------------------------------
//  MemGfx -- CPU desktop, used by tools/preview.cpp
// ---------------------------------------------------------------------------
struct MemGfx
{
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    uint32_t brush = 0xFFFFFFFFu;
    std::vector<std::pair<std::vector<Pt>, Pt>> clipStack;

    void init(int width, int height)
    {
        w = width; h = height;
        px.assign((size_t)w * h, 0xFF101018u);
    }
    int width()  const { return w; }
    int height() const { return h; }
    void setBrush(uint32_t c) { brush = c; }

    uint32_t get(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0xFF000000u;
        return px[(size_t)y * w + x];
    }
    void put(int x, int y, uint32_t c)
    {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        px[(size_t)y * w + x] = c;
    }

    void blit(int dx, int dy, int bw, int bh, int sx, int sy, Rop rop)
    {
        for (int y = 0; y < bh; ++y)
            for (int x = 0; x < bw; ++x)
            {
                uint32_t s = (rop == ROP_BLACK || rop == ROP_WHITE || rop == ROP_DSTINVERT)
                           ? 0 : get(sx + x, sy + y);
                uint32_t d = get(dx + x, dy + y);
                put(dx + x, dy + y, applyRop(s, d, rop));
            }
    }

    void stretch(int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, Rop rop)
    {
        if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
        for (int y = 0; y < dh; ++y)
        {
            int syy = sy + (int)((int64_t)y * sh / dh);
            for (int x = 0; x < dw; ++x)
            {
                int sxx = sx + (int)((int64_t)x * sw / dw);
                uint32_t s = get(sxx, syy);
                uint32_t d = get(dx + x, dy + y);
                put(dx + x, dy + y, applyRop(s, d, rop));
            }
        }
    }

    void pat(int x, int y, int pw, int ph, Rop rop, uint32_t color)
    {
        for (int yy = 0; yy < ph; ++yy)
            for (int xx = 0; xx < pw; ++xx)
            {
                uint32_t d = get(x + xx, y + yy);
                put(x + xx, y + yy, applyRop(color, d, rop));
            }
    }

    // parallelogram: three points define where the source rect lands
    void plg(Pt p0, Pt p1, Pt p2, int sx, int sy, int sw, int sh)
    {
        // edges: p0->p1 is the top edge, p0->p2 the left edge
        for (int yy = 0; yy < sh; ++yy)
        {
            float v = (float)yy / (sh > 1 ? sh - 1 : 1);
            float ax = (float)p0.x + ((float)p2.x - p0.x) * v;
            float ay = (float)p0.y + ((float)p2.y - p0.y) * v;
            float bx = (float)p1.x + ((float)p2.x - p0.x) * v;
            float by = (float)p1.y + ((float)p2.y - p0.y) * v;
            int span = (int)fabsf(bx - ax);
            for (int i = 0; i < span; ++i)
            {
                float u = span > 1 ? (float)i / (span - 1) : 0.0f;
                uint32_t s = get(sx + (int)(u * sw), sy + yy);
                int dxp = (int)(ax + (bx - ax) * u);
                int dyp = (int)(ay + (by - ay) * u);
                put(dxp, dyp, applyRop(s, get(dxp, dyp), ROP_COPY));
            }
        }
    }

    void disc(int cx, int cy, int r, uint32_t color)
    {
        for (int y = cy - r; y <= cy + r; ++y)
            for (int x = cx - r; x <= cx + r; ++x)
            {
                int dx = x - cx, dy = y - cy;
                if (dx * dx + dy * dy <= r * r) put(x, y, color | 0xFF000000u);
            }
    }

    void invertEllipse(int cx, int cy, int rx, int ry)
    {
        for (int y = cy - ry; y <= cy + ry; ++y)
            for (int x = cx - rx; x <= cx + rx; ++x)
            {
                float u = (float)(x - cx) / (rx ? rx : 1);
                float v = (float)(y - cy) / (ry ? ry : 1);
                if (u * u + v * v <= 1.0f)
                    put(x, y, (~get(x, y)) | 0xFF000000u);
            }
    }

    void icon(int cx, int cy, int size)
    {
        int r = size / 2;
        disc(cx, cy, r, 0x00C02020u);
        // a white X, like the old "illegal operation" logo
        for (int i = -r; i <= r; ++i)
        {
            put(cx + i, cy + i, 0xFFFFFFFFu);
            put(cx + i, cy - i, 0xFFFFFFFFu);
        }
    }

    void text(int x, int y, const wchar_t* s, int px, uint32_t color)
    {
        // crude glyph blocks: enough to judge placement and density
        int adv = px * 3 / 5, hgt = px;
        int cx = x;
        for (const wchar_t* c = s; *c; ++c)
        {
            if (*c != L' ')
                for (int yy = 0; yy < hgt; ++yy)
                    for (int xx = 0; xx < adv - 2; ++xx)
                        if (((xx * 7 + yy * 3 + (int)(*c)) % 11) > 3)
                            put(cx + xx, y - hgt + yy, color | 0xFF000000u);
            cx += adv;
        }
    }

    // scripted cursor: the preview drives it in a circle so the "icon under
    // the cursor" and "eye follows the pointer" effects are visible offline
    void cursor(int& x, int& y) const
    {
        static int tick = 0;
        float a = (float)(tick++) * 0.05f;
        x = (int)(w * 0.5f + cosf(a) * w * 0.32f);
        y = (int)(h * 0.5f + sinf(a * 0.7f) * h * 0.30f);
    }

    void restore() { /* desktop image is supplied by the preview harness */ }

    void captureDesktop(uint32_t* dst, int cw, int ch)
    {
        for (int y = 0; y < ch; ++y)
            for (int x = 0; x < cw; ++x) dst[(size_t)y * cw + x] = get(x, y);
    }

    void dib(int dx, int dy, int dw, int dh, const uint32_t* src, int sw, int sh)
    {
        if (dw <= 0 || dh <= 0) return;
        for (int y = 0; y < dh; ++y)
        {
            int syy = (int)((int64_t)y * sh / dh);
            for (int x = 0; x < dw; ++x)
            {
                int sxx = (int)((int64_t)x * sw / dw);
                put(dx + x, dy + y, src[(size_t)syy * sw + sxx] | 0xFF000000u);
            }
        }
    }
};

// ---------------------------------------------------------------------------
//  WinGfx -- the real thing, straight to the desktop DC
// ---------------------------------------------------------------------------
#ifdef _WIN32
struct WinGfx
{
    HDC dc = nullptr;
    HBRUSH brush = nullptr;
    int w = 0, h = 0;
    POINT oldOrg{ 0, 0 };
    int oldStretch = 0;

    void attach()
    {
        dc = GetDC(nullptr);                 // the whole screen, like the genre
        w  = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        h  = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        // remember the DC's state: we are borrowing it, not owning it
        SetWindowOrgEx(dc, x, y, &oldOrg);
        oldStretch = SetStretchBltMode(dc, COLORONCOLOR);
    }
    void detach()
    {
        if (brush) { DeleteObject(brush); brush = nullptr; }
        if (dc)
        {
            SetStretchBltMode(dc, oldStretch);
            SetWindowOrgEx(dc, oldOrg.x, oldOrg.y, nullptr);
            ReleaseDC(nullptr, dc);
            dc = nullptr;
        }
    }
    int width()  const { return w; }
    int height() const { return h; }
    void setBrush(uint32_t c)
    {
        if (brush) DeleteObject(brush);
        brush = CreateSolidBrush(RGB(cR(c), cG(c), cB(c)));
    }

    static DWORD op(Rop r)
    {
        switch (r)
        {
        case ROP_COPY:      return SRCCOPY;
        case ROP_NOT:       return NOTSRCCOPY;
        case ROP_XOR:       return SRCINVERT;
        case ROP_OR:        return SRCPAINT;
        case ROP_AND:       return SRCAND;
        case ROP_DSTINVERT: return DSTINVERT;
        case ROP_BLACK:     return BLACKNESS;
        case ROP_WHITE:     return WHITENESS;
        case ROP_PATINVERT: return PATINVERT;
        }
        return SRCCOPY;
    }

    void blit(int dx, int dy, int bw, int bh, int sx, int sy, Rop rop)
    {
        BitBlt(dc, dx, dy, bw, bh, dc, sx, sy, op(rop));
    }

    void stretch(int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, Rop rop)
    {
        StretchBlt(dc, dx, dy, dw, dh, dc, sx, sy, sw, sh, op(rop));
    }

    void pat(int x, int y, int pw, int ph, Rop rop, uint32_t color)
    {
        setBrush(color);
        HBRUSH old = (HBRUSH)SelectObject(dc, brush);
        PatBlt(dc, x, y, pw, ph, op(rop));
        SelectObject(dc, old);
    }

    void plg(Pt p0, Pt p1, Pt p2, int sx, int sy, int sw, int sh)
    {
        POINT pts[3] = { { p0.x, p0.y }, { p1.x, p1.y }, { p2.x, p2.y } };
        PlgBlt(dc, pts, dc, sx, sy, sw, sh, nullptr, 0, 0);
    }

    void disc(int cx, int cy, int r, uint32_t color)
    {
        setBrush(color);
        HBRUSH old = (HBRUSH)SelectObject(dc, brush);
        HPEN pen = CreatePen(PS_NULL, 0, 0);
        HPEN oldp = (HPEN)SelectObject(dc, pen);
        Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
        SelectObject(dc, oldp); DeleteObject(pen);
        SelectObject(dc, old);
    }

    // HE0450-2958 payload 5, exactly: PatBlt inside an elliptic region
    void invertEllipse(int cx, int cy, int rx, int ry)
    {
        HRGN rgn = CreateEllipticRgn(cx - rx, cy - ry, cx + rx, cy + ry);
        SelectClipRgn(dc, rgn);
        setBrush(0x00FFFFFFu);
        HBRUSH old = (HBRUSH)SelectObject(dc, brush);
        PatBlt(dc, cx - rx, cy - ry, rx * 2, ry * 2, PATINVERT);
        SelectObject(dc, old);
        SelectClipRgn(dc, nullptr);
        DeleteObject(rgn);
    }

    void icon(int cx, int cy, int size)
    {
        static HICON ic = nullptr;
        if (!ic)
        {
            ic = (HICON)LoadImageW(nullptr, (LPCWSTR)IDI_ERROR, IMAGE_ICON,
                                   (int)GetSystemMetrics(SM_CXICON),
                                   (int)GetSystemMetrics(SM_CYICON), LR_SHARED);
            if (!ic) ic = LoadIconW(nullptr, (LPCWSTR)IDI_ERROR);
        }
        if (ic) DrawIconEx(dc, cx - size / 2, cy - size / 2, ic, size, size, 0, nullptr, DI_NORMAL);
    }

    void text(int x, int y, const wchar_t* s, int px, uint32_t color)
    {
        HFONT f = CreateFontW(-px, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                              L"Consolas");
        HFONT old = (HFONT)SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(cR(color), cG(color), cB(color)));
        TextOutW(dc, x, y - px, s, (int)wcslen(s));
        SelectObject(dc, old);
        DeleteObject(f);
    }

    // wipe our graffiti: ask Windows to repaint everything from its own
    // backing store, which is what makes this non-destructive
    // Wipe our graffiti by asking the desktop window to repaint itself. Only
    // the desktop: repainting every window on the system every second would
    // flicker the user's applications and cost far more than it is worth.
    void restore()
    {
        // RDW_ALLCHILDREN matters here: the desktop's child windows are the
        // shell's icon layer. Without them the wallpaper comes back and the
        // shortcuts look deleted, which is not a thing this program does.
        HWND desk = GetDesktopWindow();
        RedrawWindow(desk, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    }

    void cursor(int& x, int& y) const
    {
        POINT p; GetCursorPos(&p);
        x = p.x - GetSystemMetrics(SM_XVIRTUALSCREEN);
        y = p.y - GetSystemMetrics(SM_YVIRTUALSCREEN);
    }

    // grab the desktop into a caller-supplied buffer through a cached
    // DIBSection. this is the "shader" step: read the screen, mangle, blit back
    void captureDesktop(uint32_t* dst, int cw, int ch)
    {
        static HDC     memDC  = nullptr;
        static HBITMAP dib    = nullptr;
        static uint32_t* bits = nullptr;
        static int     bw = 0, bh = 0;

        if (!memDC || bw != cw || bh != ch)
        {
            if (dib)  { DeleteObject(dib); dib = nullptr; }
            if (memDC) DeleteDC(memDC);
            BITMAPINFO bi;
            ZeroMemory(&bi, sizeof(bi));
            bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth       = cw;
            bi.bmiHeader.biHeight      = -ch;
            bi.bmiHeader.biPlanes      = 1;
            bi.bmiHeader.biBitCount    = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            memDC = CreateCompatibleDC(dc);
            dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, nullptr, 0);
            SelectObject(memDC, dib);
            bw = cw; bh = ch;
        }
        BitBlt(memDC, 0, 0, cw, ch, dc, 0, 0, SRCCOPY);
        GdiFlush();
        memcpy(dst, bits, (size_t)cw * ch * 4);
    }

    void dib(int dx, int dy, int dw, int dh, const uint32_t* src, int sw, int sh)
    {
        static BITMAPINFO bmi;
        ZeroMemory(&bmi, sizeof(bmi));
        bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth       = sw;
        bmi.bmiHeader.biHeight      = -sh;
        bmi.bmiHeader.biPlanes      = 1;
        bmi.bmiHeader.biBitCount    = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        StretchDIBits(dc, dx, dy, dw, dh, 0, 0, sw, sh,
                      src, &bmi, DIB_RGB_COLORS, SRCCOPY);
    }
};
#endif
