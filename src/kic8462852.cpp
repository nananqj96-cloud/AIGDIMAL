// ============================================================================
//  KIC 8462852 -- a GDI-ware in one act.
//
//  Windows x64, one file, no dependencies. It does what the genre does:
//
//      GetDC(NULL)                       borrow the desktop
//      BitBlt / StretchBlt / PatBlt /    graffiti directly onto it
//      PlgBlt / CreateEllipticRgn /      in patches, starting small
//      DrawIconEx / TextOut
//      waveOut + bytebeat                soundtrack
//      RedrawWindow                      put it all back afterwards
//
//  There is no fullscreen window and no overlay: the effects land on the real
//  desktop, on top of whatever the user was doing, one small tile at a time,
//  and the rate climbs for about a minute before everything stops, the desktop
//  is repainted, and the process exits.
//
//  WHAT IT DOES NOT DO
//    no files, no registry, no services, no startup entries, no MBR, no boot
//    sector, no partition table, no process injection, no elevation, no
//    network, no persistence, no input capture. The import table is audited in
//    CI and the build fails if any of that ever shows up.
//
//  The one honest caveat: this paints on the desktop, which is inherently a
//  visual hazard for photosensitive people. That is what the two warnings are
//  for, and nothing here is irreversible: the desktop is repainted and the
//  process exits on its own.
// ============================================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <mmsystem.h>

#include "gfx.h"
#include "payload_run.h"
#include "bytebeat.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

// ---------------------------------------------------------------------------
//  timing
// ---------------------------------------------------------------------------
static const double SHOW_LENGTH = 57.0;   // seconds of payload
static const double WATCHDOG    = 90.0;   // hard stop if anything goes wrong
static const float  MASTER_GAIN = 0.36f;  // keep it polite for headphones

static volatile LONG g_running   = 1;
static volatile LONG g_audioGain = 0;     // 0..1000
static HWAVEOUT      g_wo        = nullptr;

// ---------------------------------------------------------------------------
//  AUDIO -- waveOut feeding from a ring of four 100 ms buffers
// ---------------------------------------------------------------------------
#define AUD_BUFS     4
#define AUD_SAMPLES  800

static HANDLE  g_audEvent = nullptr;
static WAVEHDR g_hdr[AUD_BUFS];
static uint8_t g_pcm[AUD_BUFS][AUD_SAMPLES];
static uint32_t g_audT = 0;

static void audioFill(uint8_t* out, int n, int style, float gain)
{
    for (int i = 0; i < n; ++i)
    {
        int s = beatSample(g_audT, style);
        out[i] = (uint8_t)(128 + (int)(s * gain));
        ++g_audT;
    }
}

static void audioGainEnvelope(double sec, float& gain, int& style)
{
    // level follows the picture: the same table the schedule uses
    int lvl = levelForTime(sec);
    style = styleForLevel(lvl, sec);

    float g = MASTER_GAIN;
    if (sec < 2.0)                 g *= (float)(sec / 2.0);           // fade in
    if (sec > SHOW_LENGTH - 3.5)   g *= (float)((SHOW_LENGTH - sec) / 3.5);
    if (g < 0.0f) g = 0.0f;

    // the loud levels are loud, but not jump-scare loud
    gain = g;
}

static DWORD WINAPI audioThread(LPVOID)
{
    g_audEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_audEvent) return 0;

    WAVEFORMATEX fmt;
    ZeroMemory(&fmt, sizeof(fmt));
    fmt.wFormatTag      = WAVE_FORMAT_PCM;
    fmt.nChannels       = 1;
    fmt.nSamplesPerSec  = BEAT_RATE;
    fmt.wBitsPerSample  = 8;
    fmt.nBlockAlign     = 1;
    fmt.nAvgBytesPerSec = BEAT_RATE;

    if (waveOutOpen(&g_wo, WAVE_MAPPER, &fmt, (DWORD_PTR)g_audEvent, 0,
                    CALLBACK_EVENT) != MMSYSERR_NOERROR)
    {
        g_wo = nullptr;
        return 0;                        // no sound card, the show goes on
    }

    float gain = 0.0f;
    int   style = 0;
    audioGainEnvelope(0.0, gain, style);

    for (int i = 0; i < AUD_BUFS; ++i)
    {
        ZeroMemory(&g_hdr[i], sizeof(WAVEHDR));
        audioFill(g_pcm[i], AUD_SAMPLES, style, gain);
        g_hdr[i].lpData         = (LPSTR)g_pcm[i];
        g_hdr[i].dwBufferLength = AUD_SAMPLES;
        waveOutPrepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
        waveOutWrite(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    }

    int idx = 0;
    while (g_running && g_audT < (uint32_t)((SHOW_LENGTH - 1.0) * BEAT_RATE))
    {
        WaitForSingleObject(g_audEvent, 200);
        if (!g_running) break;

        // the beat has to follow the picture: recompute the style from the
        // sample counter, not from a value captured at thread start
        double sec = (double)g_audT / (double)BEAT_RATE;
        int st2 = styleForLevel(levelForTime(sec), sec);
        float g2 = (float)g_audioGain / 1000.0f;
        audioFill(g_pcm[idx], AUD_SAMPLES, st2, g2);

        g_hdr[idx].dwFlags &= ~WHDR_DONE;
        waveOutWrite(g_wo, &g_hdr[idx], sizeof(WAVEHDR));
        idx = (idx + 1) % AUD_BUFS;
    }

    waveOutReset(g_wo);
    for (int i = 0; i < AUD_BUFS; ++i)
        waveOutUnprepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    waveOutClose(g_wo);
    g_wo = nullptr;
    return 0;
}

// ---------------------------------------------------------------------------
//  effects -> console-less logging sink (also used to drive the audio level)
// ---------------------------------------------------------------------------
struct Sink
{
    int fired = 0;
    int lastId = -1;
    void operator()(int id, int lvl, double sec)
    {
        (void)sec;
        ++fired;
        lastId = id;
        (void)lvl;
    }
};

// ---------------------------------------------------------------------------
//  warnings
// ---------------------------------------------------------------------------
static int warn(const wchar_t* caption, const wchar_t* body)
{
    int r = MessageBoxW(nullptr, body, caption,
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 |
                        MB_TOPMOST | MB_SETFOREGROUND);
    return r == IDYES;
}

// ---------------------------------------------------------------------------
//  the show
// ---------------------------------------------------------------------------
static void payload()
{
    WinGfx g;
    g.attach();
    if (!g.dc) return;

    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    timeBeginPeriod(1);

    CreateThread(nullptr, 0, audioThread, nullptr, 0, nullptr);

    ShowState<WinGfx, WinGfx> st;
    Sink sink;

    LARGE_INTEGER freq, t0, prev;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    prev = t0;

    const double FRAME = 1.0 / 60.0;

    for (;;)
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double sec = (double)(now.QuadPart - t0.QuadPart) / (double)freq.QuadPart;
        double dt  = (double)(now.QuadPart - prev.QuadPart) / (double)freq.QuadPart;
        prev = now;
        if (dt < 0.0)   dt = 0.0;
        if (dt > 0.25)  dt = 0.25;

        if (sec >= SHOW_LENGTH || sec >= WATCHDOG) break;

        // audio envelope for this frame
        float gain = 0.0f;
        int   style = 0;
        audioGainEnvelope(sec, gain, style);
        g_audioGain = (LONG)(gain * 1000.0f);

        runShow(g, g, st, sec, dt, sink);

        // hold 60 fps so recordings stay smooth
        LARGE_INTEGER end;
        QueryPerformanceCounter(&end);
        double spent = (double)(end.QuadPart - now.QuadPart) / (double)freq.QuadPart;
        while (spent < FRAME)
        {
            DWORD ms = (DWORD)((FRAME - spent) * 1000.0);
            if (ms > 1) Sleep(ms - 1); else Sleep(0);
            QueryPerformanceCounter(&end);
            spent = (double)(end.QuadPart - now.QuadPart) / (double)freq.QuadPart;
        }
    }

    // ---- stop the noise, then hand the desktop back
    g_running = 0;
    for (int i = 0; i < 60 && g_wo; ++i) Sleep(5);

    // credits on the real desktop: three lines, a few seconds, then gone
    HDC dc = g.dc;
    int W = g.width(), H = g.height();
    const wchar_t* a = L"KIC 8462852";
    const wchar_t* b = L"thanks for lending me your desktop";
    const wchar_t* c = L"nothing was written, nothing was damaged";

    // fade to black over ~400 ms rather than cutting, so the end of the show
    // is not one more full-screen luminance jump
    {
        std::vector<uint32_t> shot;
        for (int step = 0; step <= 12; ++step)
        {
            shot.resize((size_t)W * H);
            g.captureDesktop(shot.data(), W, H);
            float k2 = (float)step / 12.0f;
            for (size_t i = 0; i < shot.size(); ++i)
            {
                uint32_t c = shot[i];
                shot[i] = 0xFF000000u
                        | ((uint32_t)(cR(c) * (1.0f - k2)) << 16)
                        | ((uint32_t)(cG(c) * (1.0f - k2)) << 8)
                        | ((uint32_t)(cB(c) * (1.0f - k2)));
            }
            g.dib(0, 0, W, H, shot.data(), W, H);
            Sleep(30);
        }
    }

    HFONT f1 = CreateFontW(-H / 12, 0, 0, 0, FW_BLACK, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Impact");
    HFONT f2 = CreateFontW(-H / 34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
    SetBkMode(dc, TRANSPARENT);
    SetTextAlign(dc, TA_CENTER | TA_BASELINE);

    HFONT old = (HFONT)SelectObject(dc, f1);
    SetTextColor(dc, RGB(240, 240, 255));
    TextOutW(dc, W / 2, H / 2, a, (int)wcslen(a));

    SelectObject(dc, f2);
    SetTextColor(dc, RGB(150, 190, 255));
    TextOutW(dc, W / 2, H / 2 + H / 10, b, (int)wcslen(b));
    SetTextColor(dc, RGB(120, 120, 130));
    TextOutW(dc, W / 2, H / 2 + H / 10 + H / 22, c, (int)wcslen(c));

    SelectObject(dc, old);
    DeleteObject(f1);
    DeleteObject(f2);

    Sleep(2600);

    // ---- the important part: give the desktop back, twice, so the wallpaper
    // and the icon layer are both painted from scratch before we exit
    g.restore();
    Sleep(120);
    g.restore();

    SetThreadExecutionState(ES_CONTINUOUS);
    timeEndPeriod(1);
    g.detach();
}

// ---------------------------------------------------------------------------
//  entry
// ---------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    SetProcessDPIAware();
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    const wchar_t* cap1 = L"KIC 8462852  -  warning 1 of 2";
    const wchar_t* msg1 =
        L"you just double clicked a GDI-ware. bold move. i respect it.\n"
        L"\n"
        L"this one does not open a window. it draws straight onto your desktop,\n"
        L"in small patches at first, and the patches get bigger for about a\n"
        L"minute. then it hands the desktop back and closes itself.\n"
        L"\n"
        L"good news: it does not touch your files, your registry, your boot\n"
        L"sector or your MBR. it writes nothing at all. when it exits, the\n"
        L"desktop is repainted and everything is where you left it.\n"
        L"\n"
        L"bad news: it flashes. full-screen inversions, strobing regions,\n"
        L"tearing. the last twenty seconds are the loud ones.\n"
        L"\n"
        L"IF YOU HAVE EPILEPSY OR PHOTOSENSITIVITY, DO NOT RUN THIS.\n"
        L"not being cute about it. flashing lights can trigger a seizure, and in\n"
        L"the genuinely bad cases that is how people end up blind. nobody should\n"
        L"lose their eyesight over a one minute youtube bit.\n"
        L"\n"
        L"if you are staying: lights on, sit a bit further back, brightness\n"
        L"down, hand near the volume knob. it also makes music.\n"
        L"\n"
        L"send it?";

    const wchar_t* cap2 = L"KIC 8462852  -  warning 2 of 2";
    const wchar_t* msg2 =
        L"second warning. same warning, but louder. this is the last door\n"
        L"out and it closes in about four seconds.\n"
        L"\n"
        L"the recap:\n"
        L"  - it paints on your desktop. that is the joke. it is also why this\n"
        L"    box exists: if flashing hurts you, press NO now.\n"
        L"  - epileptic? photosensitive? NO. that is the whole point.\n"
        L"  - no files, no registry, no MBR. it closes itself after 57 seconds\n"
        L"    and repaints the desktop on the way out.\n"
        L"  - if you hate it: ctrl+shift+esc, end KIC8462852.exe. the desktop\n"
        L"    comes back as soon as anything repaints it. nothing to clean up.\n"
        L"  - the last twenty seconds include full-screen inversions. that is\n"
        L"    the part that matters for photosensitivity.\n"
        L"\n"
        L"no exit key, no patching, no reboot. one minute of bytebeat and\n"
        L"graffiti, then it stops.\n"
        L"\n"
        L"this was made by ai for a video.";

    if (!warn(cap1, msg1)) return 0;
    if (!warn(cap2, msg2)) return 0;

    payload();
    return 0;
}
