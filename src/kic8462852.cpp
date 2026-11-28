// ============================================================================
//  KIC 8462852  --  "Tabby's Star"
//  A GDI-ware for a YouTube video.  Windows x64, single exe, no dependencies.
//
//  WHAT THIS PROGRAM DOES
//    - shows two warnings (because that is the genre convention, and because
//      flashing lights are genuinely not for everybody)
//    - then borrows the screen and the speakers for ~62 seconds
//    - then closes itself and leaves
//
//  WHAT THIS PROGRAM DOES NOT DO (by design, on purpose, on principle)
//    - no files written, no registry keys, no services, no startup entries
//    - no MBR / boot sector / partition table touching (unlike its ancestors)
//    - no process injection, no elevation, no network, no persistence
//    - no painting on the desktop DC: every pixel is drawn inside our own
//      topmost window, so nothing can be left behind on the user's desktop
//    - no mouse/keyboard hijacking, no hiding of the taskbar buttons
//
//  Everything visual is classic GDI: StretchDIBits of a 32-bit DIB we fill
//  ourselves (the "shader"), plus BitBlt/PatBlt-free GDI vector overlays
//  (Ellipse, DrawIconEx, TextOut) exactly like Trihydridoarsenic, Salinewin
//  and HE0450-2958 did it.
//
//  Everything audible is bytebeat: an 8 kHz, 8-bit mono formula evaluated by
//  a sample counter, pushed through waveOut in a small ring of buffers.
// ============================================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <mmsystem.h>

#include "shaders.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

// ---------------------------------------------------------------------------
//  timing
// ---------------------------------------------------------------------------
static const double WATCHDOG    = 95.0;     // absolute "it cannot outlive this"
static const float  MASTER_GAIN = 0.40f;    // keep it polite for headphones

// ---------------------------------------------------------------------------
//  globals
// ---------------------------------------------------------------------------
static HWND    g_wnd   = nullptr;
static HDC     g_dc    = nullptr;

static int     g_scrnW = 0, g_scrnH = 0;    // virtual desktop
static int     g_scrnX = 0, g_scrnY = 0;

static BITMAPINFO g_bmi;

static volatile LONG g_running = 1;
static volatile LONG g_audioGain = 0;       // 0..1000, fade in/out lives here

static double  g_now  = 0.0;                // seconds since payload start

// ---------------------------------------------------------------------------
//  AUDIO  (waveOut + a ring of prepared headers, drained by an event)
//  8-bit, 8 kHz, mono: bytebeat pushed straight at the sound card.
// ---------------------------------------------------------------------------
#define AUD_BUFS     4
#define AUD_SAMPLES  800         // 100 ms per buffer at 8 kHz

static HWAVEOUT  g_wo       = nullptr;
static HANDLE    g_audEvent = nullptr;
static WAVEHDR   g_hdr[AUD_BUFS];
static uint8_t   g_pcm[AUD_BUFS][AUD_SAMPLES];
static uint32_t  g_audT     = 0;

static void audioFill(uint8_t* out, int n)
{
    float master = (float)g_audioGain / 1000.0f;
    for (int i = 0; i < n; ++i)
    {
        double sec = (double)g_audT / (double)SAMPLE_RATE;
        int    st  = styleFor(sec);
        float  env = envelopeFor(sec) * master * MASTER_GAIN;
        int    s   = beatSample(g_audT, st);
        out[i] = (uint8_t)clampi(128 + (int)(s * env), 0, 255);
        ++g_audT;
    }
}

static DWORD WINAPI audioThread(LPVOID)
{
    g_audEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_audEvent) return 0;

    WAVEFORMATEX fmt;
    ZeroMemory(&fmt, sizeof(fmt));
    fmt.wFormatTag      = WAVE_FORMAT_PCM;
    fmt.nChannels       = 1;
    fmt.nSamplesPerSec  = SAMPLE_RATE;
    fmt.wBitsPerSample  = 8;
    fmt.nBlockAlign     = 1;
    fmt.nAvgBytesPerSec = SAMPLE_RATE;

    if (waveOutOpen(&g_wo, WAVE_MAPPER, &fmt, (DWORD_PTR)g_audEvent, 0,
                    CALLBACK_EVENT) != MMSYSERR_NOERROR)
    {
        g_wo = nullptr;
        return 0;               // no sound card, no problem: the show goes on
    }

    for (int i = 0; i < AUD_BUFS; ++i)
    {
        ZeroMemory(&g_hdr[i], sizeof(WAVEHDR));
        audioFill(g_pcm[i], AUD_SAMPLES);
        g_hdr[i].lpData         = (LPSTR)g_pcm[i];
        g_hdr[i].dwBufferLength = AUD_SAMPLES;
        waveOutPrepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
        waveOutWrite(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    }

    int idx = 0;
    while (g_running && g_audT < (uint32_t)((SHOW_LENGTH - 1.0) * SAMPLE_RATE))
    {
        WaitForSingleObject(g_audEvent, 200);
        if (!g_running) break;
        audioFill(g_pcm[idx], AUD_SAMPLES);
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
//  GDI overlays: text, bouncing ball, error-icon swarm
// ---------------------------------------------------------------------------
static HFONT makeFont(int px, const wchar_t* face, int weight)
{
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void drawTextLine(HDC dc, const wchar_t* s, int cx, int y,
                         int px, COLORREF col, const wchar_t* face, int weight)
{
    HFONT f = makeFont(px, face, weight);
    HFONT old = (HFONT)SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextAlign(dc, TA_CENTER | TA_BASELINE);

    // cheap glow: the same line drawn a few times, offset and dark
    SetTextColor(dc, RGB(0, 0, 0));
    for (int d = 3; d >= 1; --d)
    {
        TextOutW(dc, cx - d, y + d, s, (int)wcslen(s));
        TextOutW(dc, cx + d, y - d, s, (int)wcslen(s));
    }
    SetTextColor(dc, col);
    TextOutW(dc, cx, y, s, (int)wcslen(s));

    SelectObject(dc, old);
    DeleteObject(f);
}

// bouncing ball with a rainbow trail (Salinewin payload 3 did exactly this)
static void drawBall(HDC dc, double T)
{
    const int N = 46;
    static float hx[N];
    static float hy[N];
    static int   init = 0;

    float bx = (float)(g_scrnW * 0.5 + sin(T * 1.9) * g_scrnW * 0.36);
    float by = (float)(g_scrnH * 0.5 + cos(T * 2.7) * g_scrnH * 0.34);

    if (!init) { for (int i = 0; i < N; ++i) { hx[i] = bx; hy[i] = by; } init = 1; }
    for (int i = N - 1; i > 0; --i) { hx[i] = hx[i - 1]; hy[i] = hy[i - 1]; }
    hx[0] = bx; hy[0] = by;

    for (int i = N - 1; i >= 0; --i)
    {
        float f = 1.0f - (float)i / N;
        int r = (int)(4 + 26 * f);
        HBRUSH br = CreateSolidBrush(RGB((int)(255 * f), (int)(90 * f + 60), (int)(255 - 200 * f)));
        HBRUSH oldb = (HBRUSH)SelectObject(dc, br);
        HPEN   pen  = CreatePen(PS_NULL, 0, 0);
        HPEN   oldp = (HPEN)SelectObject(dc, pen);
        Ellipse(dc, (int)(hx[i] - r), (int)(hy[i] - r), (int)(hx[i] + r), (int)(hy[i] + r));
        SelectObject(dc, oldp); DeleteObject(pen);
        SelectObject(dc, oldb); DeleteObject(br);
    }
}

static void drawErrorSwarm(HDC dc, double T)
{
    // one logo, drawn many times: an impossible amount of "this program has
    // performed an illegal operation" in the tradition of the genre
    static HICON ic = nullptr;
    if (!ic)
    {
        ic = (HICON)LoadImageW(nullptr, (LPCWSTR)IDI_ERROR, IMAGE_ICON, 64, 64, LR_SHARED);
        if (!ic) ic = LoadIconW(nullptr, (LPCWSTR)IDI_ERROR);
        if (!ic) ic = LoadIconW(nullptr, (LPCWSTR)IDI_HAND);
    }
    if (!ic) return;

    const int N = 34;
    float cx = (float)g_scrnW * 0.5f;
    float cy = (float)g_scrnH * 0.5f;
    for (int i = 0; i < N; ++i)
    {
        float a = (float)i * 0.44f + (float)T * 1.7f;
        float r = 120.0f + 90.0f * sinf((float)T * 1.3f + i * 0.7f)
                       + 260.0f * (0.5f + 0.5f * sinf((float)T * 0.6f + i));
        int x = (int)(cx + cosf(a) * r * 1.5f);
        int y = (int)(cy + sinf(a) * r * 0.7f);
        int sz = 40 + (int)(26 * (0.5f + 0.5f * sinf((float)T * 3.0f + i)));
        DrawIconEx(dc, x - sz / 2, y - sz / 2, ic, sz, sz, 0, nullptr, DI_NORMAL);
    }
}

// spammy little text payload
static void drawTextSpam(HDC dc, double T)
{
    static const wchar_t* lines[] = {
        L"0x0000000EYE",
        L"GDI HANDLE OVERFLOW",
        L"PLEASE STAND BY",
        L"salt levels: critical",
        L"this is fine.",
        L"ERROR: display driver is having a moment",
        L"your wallpaper is now abstract",
        L"KIC 8462852 SAYS HI",
    };
    const int n = (int)(sizeof(lines) / sizeof(lines[0]));
    int step = (int)(T * 5.0);
    uint32_t seed = (uint32_t)step * 2654435761u;
    for (int i = 0; i < 7; ++i)
    {
        uint32_t h = lfsrNoise(seed);
        int x = (int)(h % (uint32_t)g_scrnW);
        int y = (int)((h >> 8) % (uint32_t)g_scrnH);
        const wchar_t* s = lines[(h >> 4) % n];
        int px = 18 + (int)((h >> 16) % 46);
        drawTextLine(dc, s, x, y, px, RGB((int)(h & 0xFF), 255 - (int)(h & 0x7F),
                                          160 + (int)((h >> 12) & 0x5F)),
                     L"Consolas", FW_BOLD);
    }
}

// ---------------------------------------------------------------------------
//  window
// ---------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_ERASEBKGND:
        return 1;                       // we paint every frame ourselves
    case WM_CLOSE:
        return 0;                       // not yet. it ends on its own schedule.
    case WM_DESTROY:
        return 0;
    case WM_SETCURSOR:
        SetCursor(nullptr);
        return TRUE;
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
        return 0;                       // no keys, thanks
    }
    return DefWindowProcW(h, m, w, l);
}

static bool createOverlay()
{
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_OWNDC;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = nullptr;
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"KIC8462852Overlay";
    if (!RegisterClassExW(&wc)) return false;

    g_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"KIC 8462852",
                            WS_POPUP, g_scrnX, g_scrnY, g_scrnW, g_scrnH,
                            nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_wnd) return false;

    SetWindowPos(g_wnd, HWND_TOPMOST, g_scrnX, g_scrnY, g_scrnW, g_scrnH,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE);
    ShowWindow(g_wnd, SW_SHOW);
    UpdateWindow(g_wnd);
    SetForegroundWindow(g_wnd);
    SetFocus(g_wnd);
    g_dc = GetDC(g_wnd);
    return g_dc != nullptr;
}

static void destroyOverlay()
{
    if (g_dc) { ReleaseDC(g_wnd, g_dc); g_dc = nullptr; }
    if (g_wnd) { DestroyWindow(g_wnd); g_wnd = nullptr; }
}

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
//  payload loop
// ---------------------------------------------------------------------------
static void payload()
{
    g_scrnX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    g_scrnY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_scrnW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    g_scrnH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (g_scrnW <= 0 || g_scrnH <= 0) { g_scrnW = 1280; g_scrnH = 720; }

    // render a bit below native and let GDI stretch it: that softness is the
    // whole aesthetic (and it keeps the per-pixel shaders cheap on 4K panels)
    g_W = clampi(g_scrnW / 2, 480, 1024);
    g_H = (int)((double)g_W * g_scrnH / (double)g_scrnW);
    if (g_H < 240) g_H = 240;
    if (g_H > 720) g_H = 720;

    g_fb.assign((size_t)g_W * g_H, 0xFF000000u);
    g_prev.assign((size_t)g_W * g_H, 0xFF000000u);

    ZeroMemory(&g_bmi, sizeof(g_bmi));
    g_bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    g_bmi.bmiHeader.biWidth       = g_W;
    g_bmi.bmiHeader.biHeight      = -g_H;      // top-down
    g_bmi.bmiHeader.biPlanes      = 1;
    g_bmi.bmiHeader.biBitCount    = 32;
    g_bmi.bmiHeader.biCompression = BI_RGB;

    if (!createOverlay()) return;

    SetStretchBltMode(g_dc, COLORONCOLOR);      // nearest-neighbour, fast
    SetBrushOrgEx(g_dc, 0, 0, nullptr);

    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);

    LARGE_INTEGER freq, t0, frameStart;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    frameStart = t0;
    const double FRAME_BUDGET = 1.0 / 60.0;    // 60 fps: smooth for capture

    CreateThread(nullptr, 0, audioThread, nullptr, 0, nullptr);

    MSG msg;
    bool done = false;

    while (!done)
    {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT) { done = true; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (done) break;

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double sec = (double)(now.QuadPart - t0.QuadPart) / (double)freq.QuadPart;
        g_now = sec;

        if (sec >= SHOW_LENGTH || sec >= WATCHDOG) break;

        // audio gain: fade in / hold / fade out (the audio thread reads this)
        g_audioGain = (LONG)(clampf(envelopeFor(sec), 0.0f, 1.0f) * 1000.0f);

        // current bytebeat value -> drives brightness, so picture and sound
        // are literally the same signal
        int s = beatSample((uint32_t)(sec * SAMPLE_RATE), styleFor(sec));
        float beat = clampf((float)(s + 128) / 255.0f, 0.0f, 1.0f);

        int sh = shaderIndexFor(sec);
        // in the finale the shader has nothing to say after the burn-out
        float T = (float)sec;
        if (sh == 9)
        {
            shFinale(T, beat);
        }
        else
        {
            renderShaders(sh, T, beat);
        }

        // ---- blit the DIB, with a little shake on the louder moments
        int shake = 0;
        if (sh == 4 || sh == 7 || sh == 5)
            shake = (int)(6.0f * beat) + (int)(4.0f * sinf(T * 41.0f));
        int dW = g_scrnW + shake * 2;
        int dH = g_scrnH + shake * 2;

        StretchDIBits(g_dc, -shake + (int)(2.0f * sinf(T * 57.0f)), -shake,
                      dW, dH,
                      0, 0, g_W, g_H,
                      g_fb.data(), &g_bmi, DIB_RGB_COLORS, SRCCOPY);

        // ---- GDI vector overlays
        if (sh == 3)  drawBall(g_dc, T);
        if (sh == 6) { drawErrorSwarm(g_dc, T); drawTextSpam(g_dc, T); }
        if (sh == 2 && ((int)(T * 8) & 1)) drawTextSpam(g_dc, T);

        // ---- title / credits cards
        if (sec < 3.2)
        {
            int fade = (int)clampi((int)(sec * 90.0f), 0, 255);
            drawTextLine(g_dc, L"KIC 8462852", g_scrnW / 2, g_scrnH / 2,
                         g_scrnH / 8, RGB(fade, fade, 255), L"Impact", FW_BLACK);
            drawTextLine(g_dc, L"a GDI-ware in one act", g_scrnW / 2,
                         g_scrnH / 2 + g_scrnH / 12, g_scrnH / 32,
                         RGB(fade / 2, fade, fade), L"Consolas", FW_BOLD);
            drawTextLine(g_dc, L"it closes itself in about a minute - do nothing",
                         g_scrnW / 2, g_scrnH - g_scrnH / 12, g_scrnH / 46,
                         RGB(fade / 3, fade / 2, fade / 2), L"Consolas", FW_NORMAL);
        }
        else if (sec > 58.2)
        {
            int fade = (int)clampi((int)((sec - 58.2) * 90.0f), 0, 255);
            drawTextLine(g_dc, L"KIC 8462852", g_scrnW / 2, g_scrnH / 2 - g_scrnH / 14,
                         g_scrnH / 11, RGB(fade, fade, fade), L"Impact", FW_BLACK);
            drawTextLine(g_dc, L"thanks for lending me your screen",
                         g_scrnW / 2, g_scrnH / 2 + g_scrnH / 16, g_scrnH / 34,
                         RGB(fade * 3 / 4, fade * 3 / 4, fade), L"Consolas", FW_BOLD);
            drawTextLine(g_dc, L"nothing was damaged. see you in the video.",
                         g_scrnW / 2, g_scrnH / 2 + g_scrnH / 9, g_scrnH / 46,
                         RGB(fade / 2, fade / 2, fade / 2), L"Consolas", FW_NORMAL);
        }

        // swap: this frame becomes the feedback source for the next one
        std::swap(g_fb, g_prev);

        // hold the frame rate steady so screen recordings stay smooth
        LARGE_INTEGER frameEnd;
        QueryPerformanceCounter(&frameEnd);
        double spent = (double)(frameEnd.QuadPart - frameStart.QuadPart) / (double)freq.QuadPart;
        while (spent < FRAME_BUDGET)
        {
            DWORD ms = (DWORD)((FRAME_BUDGET - spent) * 1000.0);
            if (ms > 1) Sleep(ms - 1);
            else        Sleep(0);
            QueryPerformanceCounter(&frameEnd);
            spent = (double)(frameEnd.QuadPart - frameStart.QuadPart) / (double)freq.QuadPart;
        }
        frameStart = frameEnd;
    }

    g_running = 0;
    // let the audio thread notice and shut the device down politely
    for (int i = 0; i < 40 && g_wo; ++i) Sleep(5);

    destroyOverlay();
    SetThreadExecutionState(ES_CONTINUOUS);

    // even though we never painted on the desktop DC, ask Windows to repaint
    // the area we covered, so the desktop is pristine the instant we exit
    RECT covered;
    covered.left   = g_scrnX;
    covered.top    = g_scrnY;
    covered.right  = g_scrnX + g_scrnW;
    covered.bottom = g_scrnY + g_scrnH;
    RedrawWindow(nullptr, &covered, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

// ---------------------------------------------------------------------------
//  entry
// ---------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    SetProcessDPIAware();
    timeBeginPeriod(1);

    SetConsoleOutputCP(CP_UTF8);

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    const wchar_t* cap1 = L"KIC 8462852  -  warning 1 of 2";
    const wchar_t* msg1 =
        L"you just double clicked a GDI-ware. bold move. i respect it.\n"
        L"\n"
        L"good news first: this thing does not touch your files, your registry,\n"
        L"your boot sector or your MBR. it borrows your screen and your speakers\n"
        L"for about a minute, then it gets bored and leaves. no reboot, no\n"
        L"virtual machine, no \"your pc is now modern art\" moment.\n"
        L"\n"
        L"bad news: it flashes. a lot. it inverts, it strobes, it throws a few\n"
        L"million pixels around per second.\n"
        L"\n"
        L"IF YOU HAVE EPILEPSY OR PHOTOSENSITIVITY, DO NOT RUN THIS.\n"
        L"not being cute about it. flashing lights can trigger a seizure, and in\n"
        L"the genuinely bad cases that is how people end up blind. nobody should\n"
        L"lose their eyesight over a 60 second youtube bit.\n"
        L"\n"
        L"if you are staying: lights on, sit a bit further back, turn the\n"
        L"brightness down, and maybe keep a hand near the volume knob.\n"
        L"\n"
        L"it also makes music. the music is \"bytebeat\". the music is not good.\n"
        L"\n"
        L"send it?";

    const wchar_t* cap2 = L"KIC 8462852  -  warning 2 of 2";
    const wchar_t* msg2 =
        L"second warning. the same warning, but louder. this is the last door\n"
        L"out and it closes in about four seconds.\n"
        L"\n"
        L"the recap:\n"
        L"  - flashing lights. yes, still. that is the whole product.\n"
        L"  - epileptic? photosensitive? NO. that is what this box is for.\n"
        L"  - it closes itself when the minute is over. no final payload, no\n"
        L"    reboot, no \"surprise, your bootloader is anime now\".\n"
        L"  - if it starts and you hate it: ctrl+shift+esc, end KIC8462852.exe.\n"
        L"    no drama, no leftovers, nothing to clean up.\n"
        L"  - the whole thing is one window. it never paints on your desktop.\n"
        L"    everything you see is my window being rude, not your pc changing.\n"
        L"\n"
        L"about a minute of plasma, tunnels, error icons, a bouncing ball and\n"
        L"8 kHz bytebeat. that is the entire show.\n"
        L"\n"
        L"this was made by ai for a video.";

    if (!warn(cap1, msg1)) return 0;
    if (!warn(cap2, msg2)) return 0;

    payload();

    timeEndPeriod(1);
    return 0;
}
