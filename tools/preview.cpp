// preview.cpp -- watch the payload without Windows.
//
// Draws a plausible desktop into a CPU framebuffer, then runs the exact same
// schedule + effects the exe runs (runShow, effects.h, schedule.h) against it.
// Every PNG here is a real frame of the show, produced by the same functions
// that will be calling BitBlt on somebody's monitor.
//
// usage: preview <outdir> [W] [H]

#include "../src/payload_run.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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

// ------------------------------------------------------------- fake desktop
static void rect(MemGfx& g, int x, int y, int w, int h, uint32_t c)
{
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) g.put(xx, yy, c);
}

static void fakeDesktop(MemGfx& g)
{
    int W = g.width(), H = g.height();
    // wallpaper: vertical gradient + a big glowing disc, like every desktop
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            float u = (float)x / W, v = (float)y / H;
            float d = sqrtf((u - 0.62f) * (u - 0.62f) + (v - 0.35f) * (v - 0.35f));
            float glow = std::max(0.0f, 1.0f - d * 2.2f);
            g.put(x, y, rgbPack((int)(18 + 90 * glow), (int)(24 + 70 * glow), (int)(48 + 120 * glow)));
        }

    // desktop icons, top left
    for (int i = 0; i < 7; ++i)
    {
        int y = 20 + i * (H / 9);
        rect(g, 24, y, 34, 30, rgbPack(210, 210, 220));
        rect(g, 24, y + 32, 60, 6, rgbPack(160, 170, 190));
    }
    // taskbar
    rect(g, 0, H - 36, W, 36, rgbPack(16, 18, 24));
    // a window with a title bar and text lines
    int wx = W / 4, wy = H / 5, ww = W / 2, wh = H / 2;
    rect(g, wx, wy, ww, wh, rgbPack(246, 246, 248));
    rect(g, wx, wy, ww, 26, rgbPack(62, 72, 92));
    for (int i = 0; i < 6; ++i)
        rect(g, wx + 18, wy + 48 + i * 22, ww - 60 - (i % 3) * 90, 8, rgbPack(120, 126, 138));
    // a second window
    int ax = W * 3 / 5, ay = H / 2 + 20, aw = W / 3, ah = H / 4;
    rect(g, ax, ay, aw, ah, rgbPack(250, 250, 252));
    rect(g, ax, ay, aw, 22, rgbPack(92, 62, 72));
    for (int i = 0; i < 4; ++i)
        rect(g, ax + 14, ay + 40 + i * 20, aw - 40, 7, rgbPack(130, 130, 140));
}

// ------------------------------------------------------------------- driver
struct Recorder
{
    int lastMove = -2;
    void operator()(int id, int lvl, double sec) { (void)id; (void)lvl; (void)sec; }
};

int main(int argc, char** argv)
{
    std::string outdir = argc > 1 ? argv[1] : "/tmp/frames";
    int W = argc > 2 ? atoi(argv[2]) : 640;
    int H = argc > 3 ? atoi(argv[3]) : 380;

    makeCrc();

    MemGfx g;
    g.init(W, H);
    fakeDesktop(g);
    g.snapshot();          // what "repainting the desktop" gets us back to

    ShowState st;
    Recorder rec;

    const int   frameMs = 25;                 // 40 fps of simulated time
    const double total  = SHOW_LENGTH;
    // one snap in the middle of the lead-in, then mid-movement for all seven
    const double snaps[] = { 2.0, 8.0, 16.0, 24.0, 32.0, 40.0, 48.0, 56.0 };
    const int nSnaps = (int)(sizeof(snaps) / sizeof(snaps[0]));

    int cols = 4, rows = 2, gap = 6;
    int MW = cols * W + (cols + 1) * gap;
    int MH = rows * H + (rows + 1) * gap;
    std::vector<unsigned char> sheet((size_t)MW * MH * 3, 0x14);

    int nextSnap = 0;
    double t = 0.0;
    while (t < total && nextSnap < nSnaps)
    {
        runShow(g, g, st, t, rec);
        t += frameMs / 1000.0;

        if (nextSnap < nSnaps && t >= snaps[nextSnap])
        {
            std::vector<unsigned char> rgb((size_t)W * H * 3);
            for (int i = 0; i < W * H; ++i)
            {
                uint32_t c = g.px[i];
                rgb[i * 3 + 0] = (unsigned char)cR(c);
                rgb[i * 3 + 1] = (unsigned char)cG(c);
                rgb[i * 3 + 2] = (unsigned char)cB(c);
            }
            char name[512];
            snprintf(name, sizeof(name), "%s/show_%02d_t%02d.png",
                     outdir.c_str(), nextSnap, (int)snaps[nextSnap]);
            writePng(name, W, H, rgb);
            printf("wrote %s\n", name);

            int ox = gap + (nextSnap % cols) * (W + gap);
            int oy = gap + (nextSnap / cols) * (H + gap);
            for (int y = 0; y < H; ++y)
                memcpy(&sheet[((size_t)(oy + y) * MW + ox) * 3],
                       &rgb[(size_t)y * W * 3], (size_t)W * 3);

            ++nextSnap;
            // keep painting over the debris, like the real thing does
        }
    }

    writePng(outdir + "/contact_sheet.png", MW, MH, sheet);
    printf("wrote %s/contact_sheet.png\n", outdir.c_str());

    // ---- audio report: which movement each sample belongs to, and the
    // waveform envelope, so the cut points can be checked against the pictures
    printf("\nsamples per movement at %d Hz (one bar = %d samples):\n",
           BEAT_RATE, SPBAR);
    printf("  lead-in  0 .. %u\n", LEAD);
    for (int i = 0; i < MOVE_COUNT; ++i)
        printf("  move %d   %u .. %u   %ls\n", i,
               LEAD + (uint32_t)i * SPMOVE, LEAD + (uint32_t)(i + 1) * SPMOVE,
               moveName(i));

    // envelope in 250 ms columns, printed as a bar chart
    const int wcols = 96;
    uint32_t totalS = SHOW_SAMPLES;
    printf("\nwaveform envelope (peak per column):\n");
    for (int c = 0; c < wcols; ++c)
    {
        uint32_t a = (uint32_t)((uint64_t)totalS * c / wcols);
        uint32_t b = (uint32_t)((uint64_t)totalS * (c + 1) / wcols);
        int peak = 0;
        for (uint32_t s = a; s < b; s += 7)
        {
            int v = trackSample(s);
            if (v < 0) v = -v;
            if (v > peak) peak = v;
        }
        int bars = peak * 40 / 128;
        char line[128];
        int n = snprintf(line, sizeof(line), "%5.1fs |", (double)a / BEAT_RATE);
        for (int i = 0; i < bars; ++i) line[n++] = '#';
        line[n] = 0;
        printf("%s\n", line);
    }
    return 0;
}
