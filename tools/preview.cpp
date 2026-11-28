// preview.cpp -- offline renderer for the KIC 8462852 shaders.
// Not part of the exe; it exists so the visuals can be checked (and shown)
// without a Windows box. It includes the exact same shaders.h as the payload.
//
// usage: preview <outdir> [W] [H]

#include "../src/shaders.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// ---------------------------------------------------------------- png writer
static unsigned long crcTable[256];
static void makeCrc()
{
    for (unsigned long n = 0; n < 256; n++)
    {
        unsigned long c = n;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        crcTable[n] = c;
    }
}
static unsigned long crc(const unsigned char* b, size_t n, unsigned long c = 0xFFFFFFFFUL)
{
    for (size_t i = 0; i < n; i++) c = crcTable[(c ^ b[i]) & 0xFF] ^ (c >> 8);
    return c;
}
static void be32(std::vector<unsigned char>& v, unsigned long x)
{
    v.push_back((unsigned char)(x >> 24)); v.push_back((unsigned char)(x >> 16));
    v.push_back((unsigned char)(x >> 8));  v.push_back((unsigned char)x);
}
static void chunk(std::vector<unsigned char>& out, const char* type,
                  const std::vector<unsigned char>& data)
{
    be32(out, data.size());
    std::vector<unsigned char> td(type, type + 4);
    td.insert(td.end(), data.begin(), data.end());
    out.insert(out.end(), td.begin(), td.end());
    be32(out, crc(td.data(), td.size()) ^ 0xFFFFFFFFUL);
}

static void writePng(const std::string& path, int w, int h,
                     const std::vector<unsigned char>& rgb)
{
    std::vector<unsigned char> raw;
    raw.reserve((size_t)h * (w * 3 + 1));
    for (int y = 0; y < h; ++y)
    {
        raw.push_back(0);
        raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3,
                   rgb.begin() + (size_t)(y + 1) * w * 3);
    }
    // deflate "stored" blocks -- no zlib dependency required
    std::vector<unsigned char> z;
    z.push_back(0x78); z.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size())
    {
        size_t n = raw.size() - pos; if (n > 65535) n = 65535;
        z.push_back(pos + n == raw.size());
        z.push_back((unsigned char)n); z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)(~n)); z.push_back((unsigned char)(~n >> 8));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    unsigned long a = 1, b = 0;
    for (size_t i = 0; i < raw.size(); ++i) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    be32(z, (b << 16) | a);

    std::vector<unsigned char> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<unsigned char> ihdr;
    be32(ihdr, w); be32(ihdr, h);
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0);
    ihdr.push_back(0); ihdr.push_back(0);
    chunk(out, "IHDR", ihdr);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path.c_str()); exit(1); }
    fwrite(out.data(), 1, out.size(), f);
    fclose(f);
}

// -------------------------------------------------------------- frame render
static void grab(std::vector<unsigned char>& rgb)
{
    rgb.resize((size_t)g_W * g_H * 3);
    for (int i = 0; i < g_W * g_H; ++i)
    {
        uint32_t c = g_prev[i];
        rgb[i * 3 + 0] = (unsigned char)((c >> 16) & 0xFF);
        rgb[i * 3 + 1] = (unsigned char)((c >> 8) & 0xFF);
        rgb[i * 3 + 2] = (unsigned char)(c & 0xFF);
    }
}

// ------------------------------------------------- overlay approximation
// The exe draws the bouncing ball and the error-icon swarm with real GDI
// (Ellipse / DrawIconEx). Here we fake the same geometry so the composition
// can be judged offline. The text spam is not simulated.
static void blendPixel(int x, int y, uint32_t c, float a)
{
    if (x < 0 || y < 0 || x >= g_W || y >= g_H) return;
    uint32_t& d = g_prev[(size_t)y * g_W + x];
    int r = (int)((d >> 16 & 0xFF) * (1 - a) + (c >> 16 & 0xFF) * a);
    int g = (int)((d >> 8 & 0xFF) * (1 - a) + (c >> 8 & 0xFF) * a);
    int b = (int)((d & 0xFF) * (1 - a) + (c & 0xFF) * a);
    d = 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void disc(float cx, float cy, float r, uint32_t c, float a)
{
    int x0 = (int)(cx - r), x1 = (int)(cx + r);
    int y0 = (int)(cy - r), y1 = (int)(cy + r);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
        {
            float dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) blendPixel(x, y, c, a);
        }
}

static void fakeBall(double T)
{
    const int N = 46;
    for (int i = N - 1; i >= 0; --i)
    {
        double Ti = T - i * 0.016;
        float f = 1.0f - (float)i / N;
        float bx = (float)(g_W * 0.5 + sin(Ti * 1.9) * g_W * 0.36);
        float by = (float)(g_H * 0.5 + cos(Ti * 2.7) * g_H * 0.34);
        float r  = (4 + 26 * f) * (float)g_W / 1280.0f * 1.6f;
        disc(bx, by, r, 0xFF000000u | ((uint32_t)(255 * f) << 16)
             | ((uint32_t)(90 * f + 60) << 8) | (uint32_t)(255 - 200 * f), 0.9f);
    }
}

static void fakeSwarm(double T)
{
    const int N = 34;
    float cx = g_W * 0.5f, cy = g_H * 0.5f;
    for (int i = 0; i < N; ++i)
    {
        float a = (float)i * 0.44f + (float)T * 1.7f;
        float r = 120.0f + 90.0f * sinf((float)T * 1.3f + i * 0.7f)
                + 260.0f * (0.5f + 0.5f * sinf((float)T * 0.6f + i));
        float x = cx + cosf(a) * r * 1.5f * (float)g_W / 1280.0f;
        float y = cy + sinf(a) * r * 0.7f * (float)g_W / 1280.0f;
        float sz = (40 + 26 * (0.5f + 0.5f * sinf((float)T * 3.0f + i)))
                 * (float)g_W / 1280.0f * 1.4f;
        disc(x, y, sz * 0.5f, 0xFFE02020u, 0.95f);           // red logo
        for (int k = 0; k < 2; ++k)                          // white X
            for (int s = 0; s < (int)sz; ++s)
            {
                float u = -sz * 0.35f + s;
                blendPixel((int)(x + u), (int)(y + u), 0xFFFFFFFFu, 0.8f);
                blendPixel((int)(x + u), (int)(y - u), 0xFFFFFFFFu, 0.8f);
            }
    }
}

static void renderAt(int sh, double t, int warmup)
{
    for (int f = 0; f < warmup; ++f)
    {
        float T = (float)(t + f * 0.016);
        int s = beatSample((uint32_t)(T * SAMPLE_RATE), styleFor(t));
        float beat = clampf((float)(s + 128) / 255.0f, 0.0f, 1.0f);
        renderShaders(sh, T, beat);
        std::swap(g_fb, g_prev);
        if (sh == 3) fakeBall(t + f * 0.016);
        if (sh == 6) fakeSwarm(t + f * 0.016);
    }
}

int main(int argc, char** argv)
{
    std::string outdir = argc > 1 ? argv[1] : "/tmp/frames";
    makeCrc();

    g_W = argc > 2 ? atoi(argv[2]) : 640;
    g_H = argc > 3 ? atoi(argv[3]) : 360;
    g_fb.assign((size_t)g_W * g_H, 0xFF000000u);
    g_prev.assign((size_t)g_W * g_H, 0xFF081018u);

    // 12 beats of the show, at the moment each is really on screen
    const double times[12] = { 1.0, 3.0, 7.0, 12.0, 18.0, 23.0,
                               30.0, 37.0, 43.0, 50.0, 56.0, 60.0 };
    const int    which[12] = { 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9 };

    const int cols = 4, rows = 3, gap = 6;
    int MW = cols * g_W + (cols + 1) * gap;
    int MH = rows * g_H + (rows + 1) * gap;
    std::vector<unsigned char> sheet((size_t)MW * MH * 3, 0x18);

    std::vector<unsigned char> rgb;
    for (int i = 0; i < 12; ++i)
    {
        char name[512];
        snprintf(name, sizeof(name), "%s/frame_%02d.png", outdir.c_str(), i);
        renderAt(which[i], times[i], 100);
        grab(rgb);
        writePng(name, g_W, g_H, rgb);
        printf("wrote %s  (shader %d, t=%.1fs)\n", name, which[i], times[i]);

        int ox = gap + (i % cols) * (g_W + gap);
        int oy = gap + (i / cols) * (g_H + gap);
        for (int y = 0; y < g_H; ++y)
            memcpy(&sheet[((size_t)(oy + y) * MW + ox) * 3],
                   &rgb[(size_t)y * g_W * 3], (size_t)g_W * 3);
    }
    writePng(outdir + "/contact_sheet.png", MW, MH, sheet);
    printf("wrote %s/contact_sheet.png\n", outdir.c_str());
    return 0;
}
