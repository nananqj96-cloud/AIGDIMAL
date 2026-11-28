// ============================================================================
//  foxxy/tools/mockui.cpp -- renders what foxxyOS looks like, off-target.
//
//  There is no libc, no window manager and no VBE in this program. It is a
//  software rasteriser over the same model the real OS draws: the palette, the
//  desk layout, the editor's colouring rules and the tutorial text all come from
//  the shared headers, so what you see here is what the OS will draw.
//
//  Writes uncompressed PNGs, so it needs nothing but libc.
// ============================================================================
#include "pfox.h"
#include "editor.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
//  foxxyOS palette. Amber, charcoal and one cyan accent -- the same three the
//  logo is made of. Every colour in the UI comes from this table so the system
//  cannot drift away from its own logo.
// ---------------------------------------------------------------------------
namespace pal
{
const unsigned BG0     = 0x0B0D10;   // behind everything
const unsigned BG1     = 0x14161A;   // window body
const unsigned BG2     = 0x1C1F25;   // raised
const unsigned BG3     = 0x272B33;   // hover / borders
const unsigned LINE    = 0x33383F;
const unsigned AMBER   = 0xFF9E3D;
const unsigned AMBER_D = 0xC07020;
const unsigned CYAN    = 0x63D8E8;
const unsigned TEXT    = 0xE6E9EF;
const unsigned TEXT_D  = 0x8A919C;
const unsigned RED     = 0xE86A5C;
const unsigned GREEN   = 0x9BD37F;
const unsigned VIOLET  = 0xC79BF0;
} // namespace pal

// ---------------------------------------------------------------------------
//  a tiny 5x7 font, uppercase + digits + punctuation, drawn into the raster
// ---------------------------------------------------------------------------
struct Font
{
    // each glyph is 7 rows of 5 bits, most significant bit left
    static const unsigned char* glyph(char c);
    static int width() { return 5; }
    static int height() { return 7; }
};

static const unsigned char G_A[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
static const unsigned char G_B[7] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
static const unsigned char G_C[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
static const unsigned char G_D[7] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E};
static const unsigned char G_E[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
static const unsigned char G_F[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
static const unsigned char G_G[7] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
static const unsigned char G_H[7] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
static const unsigned char G_I[7] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
static const unsigned char G_J[7] = {0x07,0x02,0x02,0x02,0x02,0x12,0x0C};
static const unsigned char G_K[7] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
static const unsigned char G_L[7] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
static const unsigned char G_M[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
static const unsigned char G_N[7] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
static const unsigned char G_O[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
static const unsigned char G_P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
static const unsigned char G_Q[7] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
static const unsigned char G_R[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
static const unsigned char G_S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
static const unsigned char G_T[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
static const unsigned char G_U[7] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
static const unsigned char G_V[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
static const unsigned char G_W[7] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
static const unsigned char G_X[7] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
static const unsigned char G_Y[7] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
static const unsigned char G_Z[7] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
static const unsigned char G_0[7] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
static const unsigned char G_1[7] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
static const unsigned char G_2[7] = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
static const unsigned char G_3[7] = {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E};
static const unsigned char G_4[7] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
static const unsigned char G_5[7] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
static const unsigned char G_6[7] = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
static const unsigned char G_7[7] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
static const unsigned char G_8[7] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
static const unsigned char G_9[7] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
static const unsigned char G_COLON[7] = {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
static const unsigned char G_DOT[7]   = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C};
static const unsigned char G_DASH[7]  = {0x00,0x00,0x00,0x0E,0x00,0x00,0x00};
static const unsigned char G_GT[7]    = {0x10,0x08,0x04,0x02,0x04,0x08,0x10};
static const unsigned char G_SLASH[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
static const unsigned char G_QUOTE[7] = {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00};
static const unsigned char G_BSLASH[7]= {0x10,0x08,0x08,0x04,0x02,0x02,0x01};
static const unsigned char G_EQ[7]    = {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00};
static const unsigned char G_COMMA[7] = {0x00,0x00,0x00,0x00,0x0C,0x04,0x08};
static const unsigned char G_LP[7]    = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
static const unsigned char G_RP[7]    = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
static const unsigned char G_PCT[7]   = {0x11,0x02,0x02,0x04,0x08,0x08,0x11};
static const unsigned char G_STAR[7]  = {0x00,0x04,0x15,0x0E,0x15,0x04,0x00};
static const unsigned char G_QM[7]    = {0x0E,0x11,0x01,0x02,0x04,0x00,0x04};
static const unsigned char G_PLUS[7]  = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00};
static const unsigned char G_BANG[7]  = {0x04,0x04,0x04,0x04,0x04,0x00,0x04};
static const unsigned char G_UNDER[7] = {0x00,0x00,0x00,0x00,0x00,0x00,0x1F};

const unsigned char* Font::glyph(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    switch (c)
    {
    case 'A': return G_A; case 'B': return G_B; case 'C': return G_C;
    case 'D': return G_D; case 'E': return G_E; case 'F': return G_F;
    case 'G': return G_G; case 'H': return G_H; case 'I': return G_I;
    case 'J': return G_J; case 'K': return G_K; case 'L': return G_L;
    case 'M': return G_M; case 'N': return G_N; case 'O': return G_O;
    case 'P': return G_P; case 'Q': return G_Q; case 'R': return G_R;
    case 'S': return G_S; case 'T': return G_T; case 'U': return G_U;
    case 'V': return G_V; case 'W': return G_W; case 'X': return G_X;
    case 'Y': return G_Y; case 'Z': return G_Z;
    case '0': return G_0; case '1': return G_1; case '2': return G_2;
    case '3': return G_3; case '4': return G_4; case '5': return G_5;
    case '6': return G_6; case '7': return G_7; case '8': return G_8;
    case '9': return G_9;
    case ':': return G_COLON; case '.': return G_DOT; case '-': return G_DASH;
    case '>': return G_GT;    case '/': return G_SLASH; case '"': return G_QUOTE;
    case '=': return G_EQ;    case ',': return G_COMMA; case '(': return G_LP;
    case ')': return G_RP;    case '%': return G_PCT;   case '*': return G_STAR;
    case '?': return G_QM;    case '+': return G_PLUS;  case '!': return G_BANG;
    case '_': return G_UNDER;  case '\\': return G_BSLASH;
    default: return nullptr;
    }
}

// ---------------------------------------------------------------------------
//  the raster
// ---------------------------------------------------------------------------
struct Image
{
    int W = 0, H = 0;
    std::vector<unsigned> px;

    Image(int w, int h) : W(w), H(h), px((size_t)w * h, pal::BG0) {}

    void put(int x, int y, unsigned rgb)
    {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        px[(size_t)y * W + x] = rgb;
    }
    void blend(int x, int y, unsigned rgb, int a)
    {
        if (a <= 0 || x < 0 || y < 0 || x >= W || y >= H) return;
        if (a >= 255) { put(x, y, rgb); return; }
        unsigned& d = px[(size_t)y * W + x];
        auto ch = [&](int sh) {
            int s = (rgb >> sh) & 0xFF, t = (d >> sh) & 0xFF;
            return ((s * a + t * (255 - a)) / 255) & 0xFF;
        };
        d = (ch(16) << 16) | (ch(8) << 8) | ch(0);
    }
    void rect(int x, int y, int w, int h, unsigned c)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) put(x + i, y + j, c);
    }
    void rectA(int x, int y, int w, int h, unsigned c, int a)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) blend(x + i, y + j, c, a);
    }
    void vgrad(int x, int y, int w, int h, unsigned a, unsigned b)
    {
        for (int j = 0; j < h; ++j)
        {
            int t = h > 1 ? j * 255 / (h - 1) : 0;
            unsigned c = 0;
            for (int sh = 0; sh <= 16; sh += 8)
            {
                int ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
                c |= (unsigned)((ca * (255 - t) + cb * t) / 255) << sh;
            }
            rect(x, y + j, w, 1, c);
        }
    }
    void frame(int x, int y, int w, int h, unsigned c, int t = 1)
    {
        rect(x, y, w, t, c); rect(x, y + h - t, w, t, c);
        rect(x, y, t, h, c); rect(x + w - t, y, t, h, c);
    }
    void roundRect(int x, int y, int w, int h, int r, unsigned fill, unsigned line)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
            {
                int dx = i < r ? r - i : (i >= w - r ? i - (w - r - 1) : 0);
                int dy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
                if (dx * dx + dy * dy > r * r) continue;
                put(x + i, y + j, fill);
            }
        // a one-pixel edge, drawn the same way so the corners agree
        for (int i = 0; i < w; ++i)
        {
            put(x + i, y, line);
            put(x + i, y + h - 1, line);
        }
        for (int j = 0; j < h; ++j)
        {
            put(x, y + j, line);
            put(x + w - 1, y + j, line);
        }
    }
    void disc(int cx, int cy, int r, unsigned c)
    {
        for (int j = -r; j <= r; ++j)
            for (int i = -r; i <= r; ++i)
                if (i * i + j * j <= r * r) put(cx + i, cy + j, c);
    }

    // text at a scale, 6 px per character at scale 1
    int textWidth(const std::string& s, int sc = 1) const
    {
        return (int)s.size() * (Font::width() + 1) * sc;
    }
    void text(int x, int y, const std::string& s, unsigned c, int sc = 1)
    {
        int cx = x;
        for (char ch : s)
        {
            const unsigned char* g = Font::glyph(ch);
            if (g)
            {
                for (int row = 0; row < 7; ++row)
                    for (int col = 0; col < 5; ++col)
                        if (g[row] & (0x10 >> col))
                            rect(cx + col * sc, y + row * sc, sc, sc, c);
            }
            cx += (Font::width() + 1) * sc;
        }
    }
};

// ---------------------------------------------------------------------------
//  PNG, uncompressed deflate blocks so libc is the only dependency
// ---------------------------------------------------------------------------
static unsigned crcTable[256];
static void initCrc()
{
    for (unsigned n = 0; n < 256; ++n)
    {
        unsigned c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crcTable[n] = c;
    }
}
static unsigned crcOf(const unsigned char* p, size_t n)
{
    unsigned c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = crcTable[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static void push32(std::vector<unsigned char>& v, unsigned x)
{
    v.push_back((unsigned char)(x >> 24)); v.push_back((unsigned char)(x >> 16));
    v.push_back((unsigned char)(x >> 8));  v.push_back((unsigned char)x);
}
static void chunk(std::vector<unsigned char>& out, const char* type,
                  const std::vector<unsigned char>& data)
{
    push32(out, (unsigned)data.size());
    std::vector<unsigned char> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    out.insert(out.end(), body.begin(), body.end());
    push32(out, crcOf(body.data(), body.size()));
}

static bool writePng(const Image& img, const char* path)
{
    initCrc();
    // raw scanlines, filter byte 0 on each
    std::vector<unsigned char> raw;
    raw.reserve((size_t)img.H * (img.W * 3 + 1));
    for (int y = 0; y < img.H; ++y)
    {
        raw.push_back(0);
        for (int x = 0; x < img.W; ++x)
        {
            unsigned c = img.px[(size_t)y * img.W + x];
            raw.push_back((unsigned char)(c >> 16));
            raw.push_back((unsigned char)(c >> 8));
            raw.push_back((unsigned char)c);
        }
    }

    // zlib wrapper + stored deflate blocks (max 65535 each)
    std::vector<unsigned char> z;
    z.push_back(0x78); z.push_back(0x01);
    size_t i = 0;
    while (i < raw.size())
    {
        unsigned n = (unsigned)((raw.size() - i) > 65535 ? 65535 : raw.size() - i);
        z.push_back((i + n >= raw.size()) ? 1 : 0);
        z.push_back((unsigned char)(n & 0xFF));
        z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)(~n & 0xFF));
        z.push_back((unsigned char)((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n);
        i += n;
    }
    unsigned a = 1, b = 0;
    for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    push32(z, (b << 16) | a);

    std::vector<unsigned char> out;
    const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    out.insert(out.end(), sig, sig + 8);

    std::vector<unsigned char> ihdr;
    push32(ihdr, (unsigned)img.W);
    push32(ihdr, (unsigned)img.H);
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0);
    ihdr.push_back(0); ihdr.push_back(0);
    chunk(out, "IHDR", ihdr);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});

    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fwrite(out.data(), 1, out.size(), f);
    std::fclose(f);
    return true;
}

// ---------------------------------------------------------------------------
//  shared chrome
// ---------------------------------------------------------------------------
static void wallpaper(Image& im)
{
    // a dark gradient with a warm glow behind where the logo sits
    im.vgrad(0, 0, im.W, im.H, 0x101216, 0x08090B);
    int cx = im.W * 42 / 100, cy = im.H * 40 / 100;
    for (int r = 260; r > 0; r -= 12)
    {
        int a = (260 - r) / 260;
        (void)a;
        for (int y = cy - r; y <= cy + r; ++y)
            for (int x = cx - r; x <= cx + r; ++x)
            {
                int dx = x - cx, dy = y - cy;
                int d2 = dx * dx + dy * dy;
                if (d2 > r * r || d2 < (r - 12) * (r - 12)) continue;
                im.blend(x, y, pal::AMBER_D, 7);
            }
    }
    // A scanned polygon: for each row, accumulate the crossings of every edge
    // and fill between pairs. Winding does not matter, which is why the ears no
    // longer came out as wireframe.
    struct Poly
    {
        std::vector<std::pair<int,int>> v;
        unsigned c;
    };
    auto poly = [&](const Poly& p) {
        int miny = p.v[0].second, maxy = p.v[0].second;
        for (auto& q : p.v) { miny = std::min(miny, q.second); maxy = std::max(maxy, q.second); }
        for (int y = miny; y <= maxy; ++y)
        {
            std::vector<double> xs;
            for (size_t i = 0; i < p.v.size(); ++i)
            {
                auto a = p.v[i], b = p.v[(i + 1) % p.v.size()];
                if (a.second == b.second) continue;
                if ((y >= a.second && y < b.second) || (y >= b.second && y < a.second))
                {
                    double t = (double)(y - a.second) / (double)(b.second - a.second);
                    xs.push_back(a.first + t * (b.first - a.first));
                }
            }
            std::sort(xs.begin(), xs.end());
            for (size_t i = 0; i + 1 < xs.size(); i += 2)
                for (int x = (int)std::ceil(xs[i]); x <= (int)std::floor(xs[i + 1]); ++x)
                    im.put(x, y, p.c);
        }
    };
    (void)0;
    const int S = 150;                       // half size
    int X = cx, Y = cy;
    // ---- the head, as one solid silhouette ---------------------------------
    // Outline in order, clockwise from the left ear tip. Two ears, two cheeks
    // and a chin: the shape is a fox because of the proportions, not detail.
    Poly head; head.c = pal::AMBER;
    head.v = {
        {X - S,          Y - S * 3 / 4},   // left ear tip
        {X - S * 2 / 5,  Y - S / 3},       // inner notch of the left ear
        {X + S * 2 / 5,  Y - S / 3},       // inner notch of the right ear
        {X + S,          Y - S * 3 / 4},   // right ear tip
        {X + S * 9 / 10, Y - S / 10},      // right cheek, out
        {X + S / 2,      Y + S / 2},       // right jaw
        {X,              Y + S},           // chin
        {X - S / 2,      Y + S / 2},       // left jaw
        {X - S * 9 / 10, Y - S / 10},      // left cheek, out
    };
    poly(head);

    // ---- the ear insides, darker, so the ears are not solid flags ----------
    Poly earL; earL.c = 0x1A1109;
    earL.v = { {X - S * 9 / 10, Y - S * 3 / 5}, {X - S * 2 / 5, Y - S / 3},
               {X - S / 2, Y + 0} };
    poly(earL);
    Poly earR; earR.c = 0x1A1109;
    earR.v = { {X + S * 9 / 10, Y - S * 3 / 5}, {X + S * 2 / 5, Y - S / 3},
               {X + S / 2, Y + 0} };
    poly(earR);

    // ---- the muzzle: a dark wedge from between the eyes to the chin --------
    Poly snout; snout.c = 0x14161A;
    snout.v = { {X - S / 3, Y + S / 10}, {X + S / 3, Y + S / 10},
                {X, Y + S}, {X, Y + S} };
    poly(snout);

    // ---- the brow, a darker band across, which is what makes it a face -----
    Poly brow; brow.c = 0x2A1A10;
    brow.v = { {X - S * 7 / 10, Y - S / 4}, {X + S * 7 / 10, Y - S / 4},
               {X + S * 5 / 10, Y - S / 12}, {X - S * 5 / 10, Y - S / 12} };
    poly(brow);

    // ---- the eyes: cyan, angled, the only high-chroma thing on the screen --
    Poly eyeL; eyeL.c = pal::CYAN;
    eyeL.v = { {X - S * 62 / 100, Y - S / 8}, {X - S * 20 / 100, Y - S / 6},
               {X - S * 26 / 100, Y + S / 14}, {X - S * 58 / 100, Y + S / 16} };
    poly(eyeL);
    Poly eyeR; eyeR.c = pal::CYAN;
    eyeR.v = { {X + S * 62 / 100, Y - S / 8}, {X + S * 20 / 100, Y - S / 6},
               {X + S * 26 / 100, Y + S / 14}, {X + S * 58 / 100, Y + S / 16} };
    poly(eyeR);

    // ---- the nose, and a one-pixel rim so it sits on the dark background ---
    im.rect(X - 5, Y + S * 32 / 100, 10, 5, 0x0A0B0D);
    im.rect(X - 3, Y + S * 32 / 100, 6, 2, 0x63D8E8);
}

static void taskbar(Image& im, const std::string& activeApp)
{
    int y = im.H - 34;
    im.vgrad(0, y, im.W, 34, 0x191C22, 0x101216);
    im.rect(0, y, im.W, 1, pal::LINE);

    // the start button: the fox eye, then the word
    im.roundRect(8, y + 4, 86, 26, 4, pal::BG2, pal::BG3);
    im.disc(24, y + 17, 7, pal::AMBER);
    im.disc(24, y + 17, 4, pal::BG1);
    im.disc(25, y + 16, 2, pal::CYAN);
    im.text(36, y + 14, "FOXXY", pal::AMBER);

    // running applications
    int bx = 104;
    if (!activeApp.empty())
    {
        int w = 12 + (int)activeApp.size() * 6 + 16;
        im.roundRect(bx, y + 4, w, 26, 4, pal::BG3, pal::LINE);
        im.rect(bx + 6, y + 12, 3, 10, pal::AMBER);
        im.text(bx + 14, y + 14, activeApp, pal::TEXT);
    }

    // clock: 6:66 is not a time
    im.text(im.W - 44, y + 8, "6:66", pal::TEXT);
    im.text(im.W - 56, y + 20, "66/6/66", pal::TEXT_D);
}

static void windowChrome(Image& im, int x, int y, int w, int h, const std::string& title,
                         bool focused = true)
{
    // shadow
    for (int i = 10; i >= 1; --i)
        im.rectA(x - i, y - i + 5, w + i * 2, h + i * 2, 0x000000, 12);
    im.roundRect(x, y, w, h, 6, pal::BG1, pal::LINE);
    // title bar
    im.vgrad(x + 1, y + 1, w - 2, 30, 0x22262D, 0x1A1D23);
    im.rect(x + 1, y + 31, w - 2, 1, pal::LINE);
    im.text(x + 12, y + 12, title, focused ? pal::AMBER : pal::TEXT_D);

    // close / minimise, drawn not typed
    im.roundRect(x + w - 26, y + 8, 16, 16, 3, pal::BG3, pal::LINE);
    for (int i = 0; i < 6; ++i) { im.put(x + w - 21 + i, y + 13 + i, pal::TEXT);
                                  im.put(x + w - 16 - i, y + 13 + i, pal::TEXT); }
    im.roundRect(x + w - 46, y + 8, 16, 16, 3, pal::BG3, pal::LINE);
    im.rect(x + w - 42, y + 18, 8, 2, pal::TEXT);
}

static void desktopIcons(Image& im)
{
    struct I { int kind; const char* name; };
    I items[] = { {0, "EDITOR"}, {1, "MY FILES"}, {2, "TUTORIAL"}, {3, "SETTINGS"} };
    int x = 28, y = 40;
    for (int i = 0; i < 4; ++i)
    {
        int iy = y + i * 92;
        // a drawn pictogram per kind
        if (items[i].kind == 0)            // the editor: a page with a caret
        {
            im.rect(x + 6, iy + 2, 36, 40, 0xE6E2D6);
            im.frame(x + 6, iy + 2, 36, 40, 0x8A8574);
            for (int k = 0; k < 4; ++k)
                im.rect(x + 12, iy + 10 + k * 7, 20 - (k == 3 ? 8 : 0), 2, 0x8A8574);
            im.rect(x + 12, iy + 31, 2, 7, pal::AMBER);
        }
        else if (items[i].kind == 1)       // files: a folder
        {
            im.rect(x + 6, iy + 8, 18, 8, pal::AMBER_D);
            im.vgrad(x + 6, iy + 14, 36, 28, pal::AMBER, pal::AMBER_D);
            im.frame(x + 6, iy + 14, 36, 28, 0x7A4A14);
        }
        else if (items[i].kind == 2)       // tutorial: an open book
        {
            im.rect(x + 4, iy + 8, 18, 30, 0xD8DCE4);
            im.rect(x + 24, iy + 8, 18, 30, 0xC8CCD4);
            im.frame(x + 4, iy + 8, 38, 30, 0x7A828E);
            for (int k = 0; k < 3; ++k)
            {
                im.rect(x + 8, iy + 15 + k * 7, 11, 1, 0x8A919C);
                im.rect(x + 28, iy + 15 + k * 7, 11, 1, 0x8A919C);
            }
        }
        else                               // settings: a gear, as a ring of teeth
        {
            for (int k = 0; k < 12; ++k)
            {
                double a = k * 3.14159 * 2 / 12;
                im.disc(x + 24 + (int)(14 * std::cos(a)),
                        iy + 22 + (int)(14 * std::sin(a)), 3, pal::TEXT_D);
            }
            im.disc(x + 24, iy + 22, 12, pal::TEXT_D);
            im.disc(x + 24, iy + 22, 5, pal::BG1);
        }
        int tw = im.textWidth(items[i].name);
        im.rectA(x + 24 - tw / 2 - 3, iy + 46, tw + 6, 11, 0x000000, 90);
        im.text(x + 24 - tw / 2, iy + 47, items[i].name, pal::TEXT);
    }
}

// ---------------------------------------------------------------------------
//  scene 1: the desktop
// ---------------------------------------------------------------------------
static void sceneDesktop(Image& im)
{
    wallpaper(im);
    desktopIcons(im);

    // the welcome card, bottom right, so the wallpaper is not empty
    int w = 320, h = 150, x = im.W - w - 40, y = im.H - h - 70;
    windowChrome(im, x, y, w, h, "FOXXYOS");
    im.text(x + 16, y + 46, "PFox is the language here.", pal::TEXT);
    im.text(x + 16, y + 62, "Open EDITOR and press F1.", pal::TEXT_D);
    im.roundRect(x + 16, y + 92, 120, 30, 4, pal::AMBER, pal::AMBER_D);
    im.text(x + 40, y + 103, "START", 0x14161A);

    taskbar(im, "");
}

static const char* kSampleHolyC =
    "// a first program\n"
    "U0 Hello()\n"
    "{\n"
    "  \"Hello from HolyC\\n\";\n"
    "}\n"
    "Hello;\n";

// ---------------------------------------------------------------------------
//  scene 2: the editor, with the tutorial open behind F1
// ---------------------------------------------------------------------------
static const char* kSampleProgram =
    "# my first program\n"
    "createwindow name:player w:640 h:400\n"
    "  inside:player label=greeting\n"
    "    text:Welcome to foxxyOS\n"
    "  inside:player button=press\n"
    "    at:20,60\n"
    "    ifclick:custompopup\n"
    "      custompopupcontent:name = \"Hello\"\n"
    "      custompopupcontent:insidetext = \"you clicked press.\"\n";

static void sceneEditor(Image& im, bool tutorial, bool holyc = false)
{
    wallpaper(im);
    im.rectA(0, 0, im.W, im.H, 0x000000, 120);

    int x = 40, y = 30, w = im.W - 80, h = im.H - 110;
    windowChrome(im, x, y, w, h,
                 holyc ? (tutorial ? "HOLYC EDITOR  -  F1 TUTORIAL"
                                   : "HOLYC EDITOR  -  UNTITLED.HC")
                       : (tutorial ? "PFOX EDITOR  -  F1 TUTORIAL"
                                   : "PFOX EDITOR  -  UNTITLED.PFOX"));

    // line numbers + gutter
    int codeX = x + 44, codeY = y + 46;
    im.rect(x + 1, y + 32, 36, h - 34, 0x0F1114);
    im.rect(x + 37, y + 32, 1, h - 34, pal::LINE);

    pfox::EditorDoc doc = pfox::EditorDoc::fromText(holyc ? kSampleHolyC
                                                          : kSampleProgram);
    pfox::Status st = pfox::compileStatus(doc);

    bool inBlock = false;
    int lineH = 13;
    int maxLines = (h - 60) / lineH;
    int shown = (int)doc.lines.size() < maxLines ? (int)doc.lines.size() : maxLines;
    for (int i = 0; i < shown; ++i)
    {
        int ly = codeY + i * lineH;
        // the caret sits on line 4 as if it had just been typed
        bool caretHere = (i == 3) && !tutorial;
        if (caretHere) im.rect(x + 38, ly - 2, w - 40, lineH, pal::BG2);
        // line number, dim
        char num[16];
        std::snprintf(num, sizeof num, "%d", i + 1);
        im.text(x + 30 - (int)std::strlen(num) * 6, ly, num, pal::TEXT_D);

        bool blk = inBlock;
        for (const auto& t : pfox::colourLineFor(holyc ? pfox::Lang::HolyC
                                                       : pfox::Lang::Pf,
                                                 doc.lines[i], blk))
        {
            // the token knows its own column, so spacing survives: drawing each
            // word at the previous word's end silently ate every space
            im.text(codeX + t.start * 6, ly, t.text, pfox::colourOf(t.kind));
        }
        if (caretHere) im.rect(codeX + 6 * 24, ly - 1, 1, 9, pal::AMBER);
    }

    // the running pane on the right
    int px_ = x + w * 62 / 100;
    im.rect(px_, y + 40, 1, h - 52, pal::LINE);
    im.text(px_ + 16, y + 46, "RUNNING", pal::TEXT_D);
    int ry = y + 68;
    for (const auto& win : pfox::compile(doc.text()).program.windows)
    {
        im.text(px_ + 16, ry, "WINDOW " + win.name, pal::AMBER);
        ry += 14;
        char buf[64];
        std::snprintf(buf, sizeof buf, "%dx%d", win.w, win.h);
        im.text(px_ + 26, ry, buf, pal::TEXT_D);
        ry += 18;
        for (const auto& g : win.widgets)
        {
            im.text(px_ + 26, ry, g.kind + " " + g.name, pal::TEXT);
            ry += 13;
        }
        ry += 8;
    }

    // the status bar: every pfox program says whether it is correct
    int sy = y + h - 26;
    im.rect(x + 1, sy, w - 2, 25, 0x0F1114);
    im.rect(x + 1, sy, w - 2, 1, pal::LINE);
    if (holyc)
    {
        // HolyC is compiled by TempleOS itself, so the bar reports that
        // honestly rather than pretending pfox ran
        im.disc(x + 18, sy + 12, 4, pal::CYAN);
        im.text(x + 30, sy + 9, "HOLYC  COMPILED BY TEMPLEOS", pal::CYAN);
    }
    else if (st.ok)
    {
        im.disc(x + 18, sy + 12, 4, pal::GREEN);
        char buf[96];
        std::snprintf(buf, sizeof buf, "OK  %d WINDOW%s  %d WIDGET%s",
                      st.windows, st.windows == 1 ? "" : "S",
                      st.widgets, st.widgets == 1 ? "" : "S");
        im.text(x + 30, sy + 9, buf, pal::GREEN);
    }
    else
    {
        im.disc(x + 18, sy + 12, 4, pal::RED);
        char buf[256];
        std::snprintf(buf, sizeof buf, "LINE %d   %s", st.errorLine, st.message.c_str());
        im.text(x + 30, sy + 9, buf, pal::RED);
    }
    im.roundRect(x + w - 150, sy + 4, 66, 18, 3, 0x2A3A22, 0x4A6A38);
    im.text(x + w - 136, sy + 9, "RUN", pal::GREEN);
    im.roundRect(x + w - 78, sy + 4, 66, 18, 3, pal::BG3, pal::LINE);
    im.text(x + w - 64, sy + 9, "F1 HELP", pal::AMBER);

    taskbar(im, "EDITOR");
}

// ---------------------------------------------------------------------------
//  scene 3: the tutorial
// ---------------------------------------------------------------------------
static void sceneTutorial(Image& im)
{
    wallpaper(im);
    im.rectA(0, 0, im.W, im.H, 0x000000, 120);

    int x = 60, y = 30, w = im.W - 120, h = im.H - 110;
    windowChrome(im, x, y, w, h, "TUTORIAL  -  7 TABS");

    const auto& tabs = pfox::tutorial();
    // tab strip
    int tx = x + 12, ty = y + 40;
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        int tw = im.textWidth(tabs[i].name) + 20;
        bool active = (i == 0);
        if (tw > 0)
        {
            im.roundRect(tx, ty, tw, 24, 4, active ? pal::AMBER : pal::BG2,
                         active ? pal::AMBER_D : pal::LINE);
            im.text(tx + 10, ty + 9, tabs[i].name, active ? 0x14161A : pal::TEXT_D);
            tx += tw + 6;
        }
    }
    im.rect(x + 1, ty + 30, w - 2, 1, pal::LINE);

    // the selected tab's text, wrapped exactly as the OS wraps it
    auto lines = pfox::tutorialRender(tabs[0], (w - 70) / 6);
    int ly = ty + 44;
    int limit = y + h - 20;
    for (size_t i = 0; i < lines.size() && ly < limit; ++i)
    {
        const pfox::RichLine& rl = lines[i];
        switch (rl.kind)
        {
        case pfox::LineKind::Blank:
            ly += 5;
            break;
        case pfox::LineKind::Intro:
            im.text(x + 26 + rl.indent * 6, ly, rl.text, pal::TEXT_D);
            ly += 12;
            break;
        case pfox::LineKind::Heading:
            im.text(x + 26, ly, rl.text, pal::AMBER);
            im.rect(x + 26, ly + 10, im.textWidth(rl.text), 1, pal::AMBER_D);
            ly += 16;
            break;
        case pfox::LineKind::Code:
            // a code line sits in a subtly darker band so it reads as code
            im.rect(x + 20, ly - 2, w - 46, 12, 0x15181C);
            im.text(x + 26 + rl.indent * 6, ly, rl.text, pal::CYAN);
            ly += 12;
            break;
        case pfox::LineKind::Prose:
            im.text(x + 26 + rl.indent * 6, ly, rl.text, pal::TEXT);
            ly += 12;
            break;
        }
    }

    // progress along the 7 tabs
    im.rect(x + 26, y + h - 30, w - 52, 2, pal::BG3);
    im.rect(x + 26, y + h - 30, (w - 52) / 7, 2, pal::AMBER);
    im.text(x + 26, y + h - 22, "TAB 1 OF 7   ABOUT 20 MINUTES", pal::TEXT_D);

    taskbar(im, "TUTORIAL");
}

// ---------------------------------------------------------------------------
//  scene 4: a pfox program running in a window
// ---------------------------------------------------------------------------
static void sceneProgram(Image& im)
{
    wallpaper(im);
    desktopIcons(im);

    // the window the sample program creates
    int w = 640, h = 400;
    int x = im.W / 2 - w / 2 + 40, y = im.H / 2 - h / 2 - 20;
    windowChrome(im, x, y, w, h, "HELLO  -  RUNNING");
    // body
    im.rect(x + 1, y + 32, w - 2, h - 33, pal::BG1);

    pfox::EditorDoc doc = pfox::EditorDoc::fromText(kSampleProgram);
    pfox::Result r = pfox::compile(doc.text());
    if (!r.program.windows.empty())
    {
        const auto& win = r.program.windows[0];
        int wy = y + 48;
        for (const auto& g : win.widgets)
        {
            if (g.kind == "label")
            {
                im.text(x + 20, wy, g.text, pal::TEXT);
                wy += 26;
            }
            else if (g.kind == "button")
            {
                int bx = x + (g.x > 0 ? g.x : 20), by = wy;
                im.roundRect(bx, by, 120, 30, 4, pal::AMBER, pal::AMBER_D);
                im.text(bx + 20, by + 11, g.name, 0x14161A);
                wy += 40;
            }
        }
    }

    // the custom popup the button raises, drawn on top
    pfox::ClickResult c = pfox::click(r.program, "player", "press");
    if (!c.popupTitle.empty())
    {
        int pw = 300, ph = 130;
        int pxx = x + w / 2 - pw / 2, pyy = y + h / 2 - ph / 2;
        windowChrome(im, pxx, pyy, pw, ph, c.popupTitle);
        im.rect(pxx + 1, pyy + 32, pw - 2, ph - 33, pal::BG2);
        im.text(pxx + 16, pyy + 50, c.popupText, pal::TEXT_D);
        im.roundRect(pxx + pw - 90, pyy + ph - 40, 74, 26, 4, pal::AMBER, pal::AMBER_D);
        im.text(pxx + pw - 70, pyy + ph - 31, "OK", 0x14161A);
    }

    taskbar(im, "HELLO");
}

// ---------------------------------------------------------------------------
//  scene 5: the toggle, as the start menu shows it
// ---------------------------------------------------------------------------
static void sceneToggle(Image& im)
{
    wallpaper(im);
    desktopIcons(im);

    int w = 300, h = 268;
    int x = 10, y = im.H - 44 - h;
    windowChrome(im, x, y, w, h, "SWITCH");
    im.rect(x + 1, y + 32, w - 2, h - 33, pal::BG1);
    const char* items[] = { "PFOX EDITOR", "HOLYC EDITOR", "PFOX TUTORIAL",
                            "HOLYC TUTORIAL", "DARK THEME  ON", "TEMPLEOS DESK" };
    for (int i = 0; i < 6; ++i)
    {
        int iy = y + 44 + i * 32;
        bool last = (i == 5);
        if (last)
        {
            im.roundRect(x + 8, iy - 4, w - 16, 28, 3, 0x2A1A10, pal::AMBER_D);
            im.rect(x + 8, iy - 4, 3, 28, pal::AMBER);
        }
        im.text(x + 20, iy + 4, items[i], last ? pal::AMBER : pal::TEXT);
    }
    // the note that makes the requirement explicit
    im.text(x + 20, y + h - 20, "F12 ANYWHERE", pal::TEXT_D);

    taskbar(im, "");
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv)
{
    const char* dir = argc > 1 ? argv[1] : "build/foxxy";
    char path[512];

    { Image im(1024, 768); sceneDesktop(im);
      std::snprintf(path, sizeof path, "%s/desktop.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    { Image im(1024, 768); sceneEditor(im, false, false);
      std::snprintf(path, sizeof path, "%s/editor.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    { Image im(1024, 768); sceneEditor(im, false, true);
      std::snprintf(path, sizeof path, "%s/editor_holyc.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    { Image im(1024, 768); sceneToggle(im);
      std::snprintf(path, sizeof path, "%s/toggle.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    { Image im(1024, 768); sceneTutorial(im);
      std::snprintf(path, sizeof path, "%s/tutorial.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    { Image im(1024, 768); sceneProgram(im);
      std::snprintf(path, sizeof path, "%s/program.png", dir);
      if (!writePng(im, path)) return 1;
      std::printf("  %s\n", path); }

    return 0;
}
