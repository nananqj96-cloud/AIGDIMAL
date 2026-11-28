// ============================================================================
//  tools/win666preview.cpp -- watch the whole show without Windows.
//
//  This drives the same step.h the exe drives: it clicks the same buttons in the
//  same order, waits for the same timers, and renders each frame with the same
//  show.h. The only substituted piece is text (a 5x7 bitmap font here, real GDI
//  in the exe) and the pixel backend (softrender.h does both).
//
//  That means a frame here is a frame the exe can draw, and a transition here is
//  the transition the exe will make.
//
//  usage: win666preview <outdir>
// ============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include <cwchar>

#include "win666/canvas.h"
#include "win666/show.h"
#include "win666/step.h"
#include "win666/softrender.h"
#include "win666/art.h"

extern void pngWrite(const char* path, int w, int h, const unsigned char* rgb);

#include <sys/stat.h>
#include <sys/types.h>

// make the output directory, and any of its parents: the tool is run from CI
// and from a bare checkout, where build/win666 does not exist yet
static void makeDirs(const char* path)
{
    std::string p(path);
    for (size_t i = 1; i < p.size(); ++i)
    {
        if (p[i] != '/' && p[i] != '\\') continue;
        std::string sub = p.substr(0, i);
#ifdef _WIN32
        _mkdir(sub.c_str());
#else
        mkdir(sub.c_str(), 0777);
#endif
    }
#ifdef _WIN32
    _mkdir(p.c_str());
#else
    mkdir(p.c_str(), 0777);
#endif
}

// --- a tiny font: 5x7 glyphs for the characters the UI uses. Not pretty, but
// it is only used by the offline preview; the exe draws real GDI fonts.
struct SoftFont
{
    static const unsigned char* glyph(wchar_t ch)
    {
        static unsigned char blank[7] = { 0, 0, 0, 0, 0, 0, 0 };
        static const struct { wchar_t c; unsigned char r[7]; } g[] = {
            { L'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11} },
            { L'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E} },
            { L'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E} },
            { L'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E} },
            { L'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F} },
            { L'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10} },
            { L'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F} },
            { L'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11} },
            { L'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E} },
            { L'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C} },
            { L'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11} },
            { L'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F} },
            { L'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11} },
            { L'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11} },
            { L'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E} },
            { L'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10} },
            { L'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D} },
            { L'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11} },
            { L'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E} },
            { L'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04} },
            { L'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E} },
            { L'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04} },
            { L'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11} },
            { L'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11} },
            { L'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04} },
            { L'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F} },
            { L'a', {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F} },
            { L'b', {0x10,0x10,0x1E,0x11,0x11,0x11,0x1E} },
            { L'c', {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E} },
            { L'd', {0x01,0x01,0x0F,0x11,0x11,0x11,0x0F} },
            { L'e', {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E} },
            { L'f', {0x06,0x09,0x08,0x1C,0x08,0x08,0x08} },
            { L'g', {0x00,0x0F,0x11,0x11,0x0F,0x01,0x0E} },
            { L'h', {0x10,0x10,0x1E,0x11,0x11,0x11,0x11} },
            { L'i', {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E} },
            { L'j', {0x02,0x00,0x06,0x02,0x02,0x12,0x0C} },
            { L'k', {0x10,0x10,0x12,0x14,0x18,0x14,0x12} },
            { L'l', {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E} },
            { L'm', {0x00,0x00,0x1A,0x15,0x15,0x15,0x15} },
            { L'n', {0x00,0x00,0x1E,0x11,0x11,0x11,0x11} },
            { L'o', {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E} },
            { L'p', {0x00,0x1E,0x11,0x11,0x1E,0x10,0x10} },
            { L'q', {0x00,0x0F,0x11,0x11,0x0F,0x01,0x01} },
            { L'r', {0x00,0x00,0x16,0x19,0x10,0x10,0x10} },
            { L's', {0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E} },
            { L't', {0x08,0x08,0x1C,0x08,0x08,0x09,0x06} },
            { L'u', {0x00,0x00,0x11,0x11,0x11,0x13,0x0D} },
            { L'v', {0x00,0x00,0x11,0x11,0x11,0x0A,0x04} },
            { L'w', {0x00,0x00,0x11,0x11,0x15,0x15,0x0A} },
            { L'x', {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11} },
            { L'y', {0x00,0x11,0x11,0x11,0x0F,0x01,0x0E} },
            { L'z', {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F} },
            { L'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E} },
            { L'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E} },
            { L'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F} },
            { L'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E} },
            { L'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02} },
            { L'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E} },
            { L'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E} },
            { L'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08} },
            { L'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E} },
            { L'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C} },
            { L'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C} },
            { L',', {0x00,0x00,0x00,0x00,0x0C,0x04,0x08} },
            { L' ', {0x00,0x00,0x00,0x00,0x00,0x00,0x00} },
            { L'?', {0x0E,0x11,0x01,0x02,0x04,0x00,0x04} },
            { L'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04} },
            { L'"', {0x0A,0x0A,0x00,0x00,0x00,0x00,0x00} },
            { L'\'',{0x04,0x04,0x00,0x00,0x00,0x00,0x00} },
            { L':', {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00} },
            { L';', {0x00,0x0C,0x0C,0x00,0x0C,0x04,0x08} },
            { L'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00} },
            { L'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F} },
            { L'%', {0x18,0x19,0x02,0x04,0x08,0x13,0x03} },
            { L'*', {0x00,0x0A,0x04,0x1F,0x04,0x0A,0x00} },
            { L'/', {0x01,0x02,0x02,0x04,0x08,0x08,0x10} },
            { L'\\',{0x10,0x08,0x08,0x04,0x02,0x02,0x01} },
            { L'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02} },
            { L')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08} },
            { L'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00} },
            { L'=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00} },
        };
        for (auto& e : g) if (e.c == ch) return e.r;
        return blank;
    }
};

// ---------------------------------------------------------------------------
//  the only platform-specific thing: text. 5x7 glyphs, scaled by font kind.
// ---------------------------------------------------------------------------
static int fontScale(FontKind k)
{
    switch (k)
    {
    case FONT_TITLE: return 3;
    case FONT_BIG:   return 5;
    case FONT_MONO:  return 1;
    case FONT_UI_BOLD: return 2;
    default: return 2;
    }
}

static int softTextW(void*, const wchar_t* str, FontKind k)
{
    return (int)wcslen(str) * 6 * fontScale(k);
}

static void softText(void* impl, int x, int y, const wchar_t* str, Px c,
                     FontKind k, int align)
{
    Surface* s = (Surface*)impl;
    int scale = fontScale(k);
    int len = (int)wcslen(str);
    int tw = len * 6 * scale;
    if (align == 1) x -= tw / 2;
    if (align == 2) x -= tw;
    for (int i = 0; i < len; ++i)
    {
        const unsigned char* g = SoftFont::glyph(str[i]);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (g[row] & (0x10 >> col))
                    for (int sy = 0; sy < scale; ++sy)
                        for (int sx = 0; sx < scale; ++sx)
                            s->set(x + (i * 6 + col) * scale + sx,
                                   y + row * scale + sy, c);
    }
}

static void bindCanvas(Canvas& c, Surface& s)
{
    bindSurface(c, s);
    c.text = softText;
    c.textWidth = softTextW;
}

static void writePng(const char* path, const Surface& s)
{
    std::vector<unsigned char> rgb((size_t)s.w * s.h * 3);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x)
        {
            Px c = s.get(x, y);
            size_t o = ((size_t)y * s.w + x) * 3;
            rgb[o]     = (unsigned char)pxR(c);
            rgb[o + 1] = (unsigned char)pxG(c);
            rgb[o + 2] = (unsigned char)pxB(c);
        }
    pngWrite(path, s.w, s.h, rgb.data());
}

// ---------------------------------------------------------------------------
//  driving the story
// ---------------------------------------------------------------------------
struct Show
{
    W666 s;
    W666Assets art;
    Surface surf;
    Canvas c;
    const char* out = "build/win666";
    int shot = 0;

    void start(int W, int H)
    {
        s.W = W; s.H = H;
        surf.init(W, H);
        bindCanvas(c, surf);
        art.face = Art{ ART_FACE, ART_FACE_W, ART_FACE_H, 0 };
        art.hall = Art{ ART_HALL, ART_HALL_W, ART_HALL_H, 0 };
        art.eyes = Art{ ART_EYES, ART_EYES_W, ART_EYES_H, 0 };
        art.room = Art{ ART_ROOM, ART_ROOM_W, ART_ROOM_H, 0 };
    }

    // advance the real state machine, exactly as the message loop does
    void run(int ms)
    {
        StepOut o;
        for (int t = 0; t < ms; t += 16)
        {
            o.cue = CUE_NONE;
            w666Step(s, 16, o);
        }
    }

    void click(int x, int y)
    {
        StepOut o;
        o.cue = CUE_NONE;
        w666Click(s, x, y, o);
    }

    void snap(const char* name)
    {
        c.width = surf.w; c.height = surf.h;
        w666Frame(c, s, art);
        char path[512];
        snprintf(path, sizeof(path), "%s/%02d_%s.png", out, ++shot, name);
        writePng(path, surf);
        printf("%-28s stage=%-2d %5.1fs wall\n", name, s.stage, s.totalMs / 1000.0);
    }
};

int main(int argc, char** argv)
{
    Show sh;
    sh.out = argc > 1 ? argv[1] : "build/win666";
    makeDirs(sh.out);
    sh.start(1024, 768);

    // ---- the first question: Install Windows 666?
    sh.run(600);
    sh.snap("install_prompt");
    {
        Dialog pd;
        installPromptBox(sh.s, pd);
        int yx, nx;
        dialogLayout(pd, yx, nx);
        sh.click(yx + 10, pd.y + pd.h - 30);
    }

    // ---- installer: 20 % and then the red half with the missing-file dialog
    sh.run(4800);
    sh.snap("install_20");
    sh.run(9200);
    sh.snap("install_60_red_dialog");

    // answer NO (it deletes itself), then YES
    {
        Dialog d;
        d.x = sh.s.W / 2 - 280; d.y = sh.s.H / 2 - 80; d.w = 560; d.h = 190;
        int yx, nx;
        dialogLayout(d, yx, nx);
        sh.click(nx + 10, d.y + d.h - 30);
        sh.snap("install_no_deleted");
        sh.click(yx + 10, d.y + d.h - 30);
    }
    sh.run(12600);

    // ---- the desktop, its wallpaper, the start menu with the door
    sh.snap("desktop");
    sh.click(20, sh.s.H - 20);
    sh.snap("startmenu_door");
    sh.click(20, sh.s.H - 20);            // close it again

    // ---- notes.exe and the story
    sh.click(NOTES_ICON_X + 10, NOTES_ICON_Y + 10);
    sh.snap("notes_question");
    {
        Dialog nd;
        notesDialogBox(sh.s, nd);
        int x, y, w, h;
        notesWindowBox(sh.s, x, y, w, h);
        nd.x = x + 24; nd.y = y + h - nd.h - 20; nd.w = w - 48;
        int yx, nx;
        dialogLayout(nd, yx, nx);
        sh.click(yx + 10, nd.y + nd.h - 30);
    }
    // the story is 14 s: four log lines type on, then the face climbs in
    sh.run(8200);                          // 0.82 s per frame: all four lines are up
    sh.snap("story_text");
    sh.run(3000);                          // ~11.2 s in: the face is on screen
    sh.snap("story_face");
    sh.run(3200);                          // past 14 s, back to the desktop

    // ---- the door: knocking, the words, the scream, the line
    {
        StartMenuBox b = startMenuBox(sh.s);
        sh.click(20, sh.s.H - 20);            // start menu
        sh.click(100, b.doorY + 10);          // the door
    }
    sh.run(800);
    sh.snap("door_knocking");
    sh.run(5600);
    sh.snap("door_open_the_door");
    sh.run(3400);
    sh.snap("door_scream");
    sh.run(3200);
    if (sh.s.scareIsBehind)
    {
        sh.snap("scare_look_behind");
        sh.run(5600);
        sh.snap("buzz_mosaic");
        sh.run(6200);
    }
    else
    {
        sh.snap("scare_sleep_tonight");
        sh.run(5600);
    }

    // ---- clickme.exe, the crawl, the last scream
    sh.click(CLICKME_ICON_X + 10, CLICKME_ICON_Y + 10);
    sh.snap("trash_question");
    {
        Dialog td;
        trashDialogBox(sh.s, td);
        int yx, nx;
        dialogLayout(td, yx, nx);
        sh.click(yx + 10, td.y + td.h - 30);
    }
    sh.run(1600);
    sh.snap("trash_crawl");
    sh.run(1800);
    sh.snap("end_scream");

    printf("\n%d frames written to %s\n", sh.shot, sh.out);
    return 0;
}
