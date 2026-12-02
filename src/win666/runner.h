// ============================================================================
//  src/win666/runner.h -- the Win32 side of Windows 666.
//
//  The payload covers the desktop with a full-screen, borderless, always-on-top
//  window that owns the whole screen. It is still the real desktop being drawn
//  over -- GetDC(NULL) is not used, because this payload is a fake operating
//  system, not a graffiti pass, and a window is what lets the scenes be clicked.
//
//  Audio runs on its own thread feeding waveOut with the stream from sfx.h.
//  The story runs on the message loop timer at 60 Hz, and every frame is drawn
//  into a DIB and blitted in one go, so nothing tears.
// ============================================================================
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstring>

#include "art.h"
#include "softrender.h"
#include "step.h"
#include "sfx.h"
#include "../bsod.h"

static const wchar_t* W6_CLASS = L"Windows666Desktop";

// the one place a frame is produced: clock delta -> step.h -> show.h -> cues ->
// present. The message loop calls it, and so can an off-screen renderer, so the
// order of operations exists once. W6App is defined below; these declarations
// are all the header needs before that.
struct W6App;
static void w6StepAndDraw(W6App& app);

// the ending of the show, decided by the translation unit that includes this
// header: the real bugcheck in app.h, nothing at all in player.h
static bool (*w6Ending)() = nullptr;

// ---------------------------------------------------------------------------
//  the DIB the scenes are drawn into
//
//  One canonical pixel format on purpose. The canvas is 0x00RRGGBB, and a
//  32-bit DIB is B,G,R,X in memory, so the copy to the DIB swaps red and blue
//  once per frame instead of every primitive having to care. Text cannot use
//  the same trick: GDI writes its own BGRA and antialiases with ClearType, so
//  text is rendered into a scratch DIB as a white-on-black coverage mask and
//  blended into the surface as a mask. That keeps antialiasing, keeps the
//  requested colour exact, and leaves one format for everything else.
// ---------------------------------------------------------------------------
struct Screen
{
    HDC     mem = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ oldBmp = nullptr;
    Px*     bits = nullptr;
    int W = 0, H = 0;
    Surface surf;                  // the canvas's pixels (0x00RRGGBB)

    // the text mask
    HDC     tdc = nullptr;
    HBITMAP tbmp = nullptr;
    HGDIOBJ toldBmp = nullptr;
    Px*     tbits = nullptr;
    int     tw = 0, th = 0;

    bool init(int w, int h)
    {
        W = w; H = h;
        HDC screen = GetDC(nullptr);
        mem = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        if (!mem) return false;

        bmp = makeDib(mem, w, h, &bits, &oldBmp);
        if (!bmp) return false;

        surf.init(w, h);

        tw = w; th = 96;
        tdc = CreateCompatibleDC(mem);
        tbmp = makeDib(tdc, tw, th, &tbits, &toldBmp);
        return tbmp != nullptr;
    }

    static HBITMAP makeDib(HDC dc, int w, int h, Px** out, HGDIOBJ* old)
    {
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;          // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* p = nullptr;
        HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
        if (!b || !p) return nullptr;
        *old = SelectObject(dc, b);
        *out = (Px*)p;
        ZeroMemory(p, (size_t)w * h * 4);
        return b;
    }

    void present(const Surface& surf)
    {
        if (!bits || surf.mem == nullptr) return;
        const Px* src = surf.mem;
        Px* dst = bits;
        int n = W * H;
        // RRGGBB -> the DIB's BGRX
        for (int i = 0; i < n; ++i)
        {
            Px v = src[i];
            dst[i] = (v & 0x0000FF00u) | ((v & 0x000000FFu) << 16) | ((v & 0x00FF0000u) >> 16);
        }
    }

    void destroy()
    {
        if (tdc && toldBmp) SelectObject(tdc, toldBmp);
        if (tbmp) DeleteObject(tbmp);
        if (tdc) DeleteDC(tdc);
        if (mem && oldBmp) SelectObject(mem, oldBmp);
        if (bmp) DeleteObject(bmp);
        if (mem) DeleteDC(mem);
        mem = nullptr; bmp = nullptr; bits = nullptr;
        tdc = nullptr; tbmp = nullptr; tbits = nullptr;
    }
};

// ---------------------------------------------------------------------------
//  fonts
// ---------------------------------------------------------------------------
struct Fonts
{
    HFONT ui = nullptr, uiBold = nullptr, title = nullptr, mono = nullptr, big = nullptr;

    void init()
    {
        ui     = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Tahoma");
        uiBold = CreateFontW(-16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Tahoma");
        title  = CreateFontW(-24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Trebuchet MS");
        mono   = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Courier New");
        big    = CreateFontW(-44, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Trebuchet MS");
    }
    HFONT pick(FontKind k)
    {
        switch (k)
        {
        case FONT_UI_BOLD: return uiBold ? uiBold : ui;
        case FONT_TITLE:   return title ? title : ui;
        case FONT_MONO:    return mono ? mono : ui;
        case FONT_BIG:     return big ? big : ui;
        default:           return ui;
        }
    }
    void destroy()
    {
        if (ui) DeleteObject(ui);
        if (uiBold) DeleteObject(uiBold);
        if (title) DeleteObject(title);
        if (mono) DeleteObject(mono);
        if (big) DeleteObject(big);
    }
};

// ---------------------------------------------------------------------------
//  the audio thread
// ---------------------------------------------------------------------------
struct Audio
{
    HWAVEOUT wo = nullptr;
    HANDLE ev = nullptr;
    static const int BUFS = 6;
    WAVEHDR hdr[BUFS] = {};
    short pcm[BUFS][1024] = {};
    SfxState st;
    volatile LONG running = 0;
    volatile LONG live = 0;

    bool start()
    {
        WAVEFORMATEX wf = {};
        wf.wFormatTag = WAVE_FORMAT_PCM;
        wf.nChannels = 1;
        wf.nSamplesPerSec = SFX_RATE;
        wf.wBitsPerSample = 16;
        wf.nBlockAlign = 2;
        wf.nAvgBytesPerSec = SFX_RATE * 2;
        ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (waveOutOpen(&wo, WAVE_MAPPER, &wf, (DWORD_PTR)ev, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
        {
            wo = nullptr;
            return false;                    // the show runs silently, not late
        }
        InterlockedExchange(&running, 1);
        return true;
    }

    void fill(short* out, int n)
    {
        for (int i = 0; i < n; ++i) out[i] = sfxSample(st);
    }

    void pump()                              // called from the audio thread
    {
        for (int i = 0; i < BUFS; ++i)
        {
            if (!(hdr[i].dwFlags & WHDR_DONE) && hdr[i].dwFlags != 0) continue;
            fill(pcm[i], 1024);
            hdr[i].lpData = (LPSTR)pcm[i];
            hdr[i].dwBufferLength = 1024 * 2;
            hdr[i].dwFlags = 0;
            if (!(hdr[i].dwFlags & WHDR_PREPARED))
            {
                if (waveOutPrepareHeader(wo, &hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) continue;
            }
            waveOutWrite(wo, &hdr[i], sizeof(WAVEHDR));
        }
    }

    void cue(int c)
    {
        switch (c)
        {
        case CUE_KNOCK:        st.knockAt = st.t; st.knockCount = 3; break;
        case CUE_SCREAM:       st.screamAt = st.t; break;
        case CUE_BUZZ:         st.buzzAt = st.t; break;
        case CUE_CHIME:        st.chimeAt = st.t; break;
        case CUE_THEME_START:  if (st.themeAt == 0xFFFFFFFF) st.themeAt = st.t; break;
        case CUE_THEME_STOP:   st.themeAt = 0xFFFFFFFF; break;
        default: break;
        }
    }

    void stop()
    {
        InterlockedExchange(&running, 0);
        if (wo) { waveOutReset(wo); for (int i = 0; i < BUFS; ++i) waveOutUnprepareHeader(wo, &hdr[i], sizeof(WAVEHDR)); waveOutClose(wo); wo = nullptr; }
        if (ev) { CloseHandle(ev); ev = nullptr; }
    }
};

static DWORD WINAPI w6AudioThread(LPVOID p)
{
    Audio* a = (Audio*)p;
    while (a->running)
    {
        a->pump();
        WaitForSingleObject(a->ev, 20);
    }
    return 0;
}

// ---------------------------------------------------------------------------
//  the window
// ---------------------------------------------------------------------------
struct W6App
{
    W666 s;
    Screen scr;
    Fonts fonts;
    Audio audio;
    HWND hwnd = nullptr;
    W666Assets art;
    Canvas canvas;            // bound once in w6Run, drawn by w6StepAndDraw
    DWORD lastTick = 0;
    bool bugcheckPending = false;

    // ---- Canvas text: draw a white-on-black mask into the scratch DIB, then
    // blend it into the surface with the colour the caller asked for. Metrics
    // come from the real font, so the fake Windows 7 has real Windows text.
    static W6App* fromSurface(void* impl)
    {
        return (W6App*)((Surface*)impl)->owner;
    }

    static void gdiText(void* impl, int x, int y, const wchar_t* str, Px c,
                        FontKind k, int align)
    {
        W6App* app = fromSurface(impl);
        Screen& sc = app->scr;
        if (!sc.tdc || !str || !*str) return;

        int len = (int)wcslen(str);
        HGDIOBJ oldFont = SelectObject(sc.tdc, app->fonts.pick(k));
        SIZE sz = {};
        GetTextExtentPoint32W(sc.tdc, str, len, &sz);
        if (sz.cx <= 0 || sz.cy <= 0) { SelectObject(sc.tdc, oldFont); return; }
        if (sz.cx > sc.tw) sz.cx = sc.tw;
        int w = sz.cx, h = sz.cy > sc.th ? sc.th : sz.cy;
        if (align == 1) x -= w / 2;
        else if (align == 2) x -= w;

        RECT r = { 0, 0, w, h };
        HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
        FillRect(sc.tdc, &r, black);
        SetBkMode(sc.tdc, OPAQUE);
        SetBkColor(sc.tdc, RGB(0, 0, 0));
        SetTextColor(sc.tdc, RGB(255, 255, 255));
        TextOutW(sc.tdc, 0, 0, str, len);
        SelectObject(sc.tdc, oldFont);

        Surface& sf = app->scr.surf;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
            {
                // white on black: any channel is the coverage
                int cov = (int)(sc.tbits[(size_t)j * sc.tw + i] & 0xFF);
                if (!cov) continue;
                int px_ = x + i, py = y + j;
                if (px_ < sf.clipX0 || py < sf.clipY0 || px_ >= sf.clipX1 || py >= sf.clipY1)
                    continue;
                sf.set(px_, py, pxBlend(sf.get(px_, py), c, cov));
            }
    }

    static int gdiTextW(void* impl, const wchar_t* str, FontKind k)
    {
        W6App* app = fromSurface(impl);
        if (!app->scr.tdc || !str) return 0;
        HGDIOBJ oldFont = SelectObject(app->scr.tdc, app->fonts.pick(k));
        SIZE sz = {};
        GetTextExtentPoint32W(app->scr.tdc, str, (int)wcslen(str), &sz);
        SelectObject(app->scr.tdc, oldFont);
        return sz.cx;
    }
};

// ---------------------------------------------------------------------------
//  the binding and the frame
// ---------------------------------------------------------------------------
static void w6Bind(Canvas& c, W6App& app)
{
    bindSurface(c, app.scr.surf);
    app.scr.surf.owner = &app;
    c.text = W6App::gdiText;
    c.textWidth = W6App::gdiTextW;
    c.width = app.s.W;
    c.height = app.s.H;
}
static LRESULT CALLBACK w6Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    static W6App* app = nullptr;
    switch (msg)
    {
    case WM_CREATE:
        app = (W6App*)((CREATESTRUCTW*)lp)->lpCreateParams;
        break;
    case WM_ERASEBKGND:
        return 1;                       // no flicker: the frame covers it
    case WM_TIMER:
        if (app)
        {
            w6StepAndDraw(*app);
            if (app->s.stage == W6_DONE && app->bugcheckPending)
            {
                // the last scream has played; leave the loop so w6Run can raise
                PostQuitMessage(0);
            }
        }
        break;
    case WM_LBUTTONDOWN:
        if (app)
        {
            StepOut o;
            w666Click(app->s, (int)(short)LOWORD(lp), (int)(short)HIWORD(lp), o);
            if (o.cue != CUE_NONE && app->audio.running) app->audio.cue(o.cue);
        }
        break;
    case WM_CLOSE:
        // the escape hatch for a machine that is genuinely stuck: there is no
        // way out except this, and the payload never draws a close button
        DestroyWindow(hwnd);
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

// ---------------------------------------------------------------------------
//  entry: full screen, up front, on the primary monitor
// ---------------------------------------------------------------------------
// One instance, defined once at namespace scope. It used to be a function-local
// static, which is the one construct that makes a mingw C++ program depend on
// thread-safe static initialisation -- and libstdc++'s Win32 guard for that is
// built on condition variables, which do not exist before Vista. That is what
// produced "The procedure entry point InitializeConditionVariable could not be
// located in the dynamic link library KERNEL32.dll" on XP.
static W6App g_app;

// The presentation at the end of a frame. Win32 blits the DIB to the window;
// w6StepAndDraw() below shares this call so an off-screen renderer presents the
// same frame the exe does, instead of re-implementing the order of operations.
static void w6Present(W6App& app)
{
    HDC dc = GetDC(app.hwnd);
    BitBlt(dc, 0, 0, app.scr.W, app.scr.H, app.scr.mem, 0, 0, SRCCOPY);
    ReleaseDC(app.hwnd, dc);
}

// One frame: the clock's delta, the state machine, the screen, the cues and the
// present. This is the only place a frame is produced, and both the exe and the
// off-screen renderer (tools/win666_shot.cpp) call it.
static void w6StepAndDraw(W6App& app)
{
    StepOut o;
    DWORD now = GetTickCount();
    int dt = (int)(DWORD)(now - app.lastTick);       // unsigned: survives the wrap
    app.lastTick = now;
    if (dt > 200) dt = 200;
    w666Step(app.s, dt, o);

    w666Frame(app.canvas, app.s, app.art);

    if (o.cue != CUE_NONE && app.audio.running) app.audio.cue(o.cue);
    if (o.wantBugcheck) app.bugcheckPending = true;

    app.scr.present(app.scr.surf);
    w6Present(app);
}

bool w6Run(HINSTANCE hInst)
{
    W6App& app = g_app;
    app.lastTick = GetTickCount();

    int W = GetSystemMetrics(SM_CXSCREEN);
    int H = GetSystemMetrics(SM_CYSCREEN);
    app.s.W = W;
    app.s.H = H;

    app.art.face = Art{ ART_FACE, ART_FACE_W, ART_FACE_H, 0 };
    app.art.hall = Art{ ART_HALL, ART_HALL_W, ART_HALL_H, 0 };
    app.art.eyes = Art{ ART_EYES, ART_EYES_W, ART_EYES_H, 0 };
    app.art.room = Art{ ART_ROOM, ART_ROOM_W, ART_ROOM_H, 0 };

    if (!app.scr.init(W, H)) return false;
    app.fonts.init();

    bool audioOk = app.audio.start();
    if (audioOk)
    {
        HANDLE th = CreateThread(nullptr, 0, w6AudioThread, &app.audio, 0, nullptr);
        if (th) CloseHandle(th);
    }

    w6Bind(app.canvas, app);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = w6Proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = W6_CLASS;
    RegisterClassExW(&wc);

    app.hwnd = CreateWindowExW(WS_EX_TOPMOST, W6_CLASS, L"Windows 666",
                               WS_POPUP | WS_VISIBLE, 0, 0, W, H,
                               nullptr, nullptr, hInst, &app);
    if (!app.hwnd) return false;

    ShowWindow(app.hwnd, SW_SHOW);
    SetForegroundWindow(app.hwnd);
    SetFocus(app.hwnd);

    // WM_TIMER is only a heartbeat: the real delta comes from the clock, so a
    // stalled frame can never fast-forward the story
    SetTimer(app.hwnd, 1, 16, nullptr);
    app.audio.cue(CUE_THEME_START);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    KillTimer(app.hwnd, 1);
    app.audio.stop();
    app.scr.destroy();
    app.fonts.destroy();

    // The ending is the caller's decision. app.h (the DX edition) defines
    // w6Ending() as the real bugcheck; player.h (Windows666.exe) defines it as
    // "nothing", because that build promises not to touch the machine. The
    // declaration is below with a null default, so a translation unit that
    // forgets to define it still cannot compile one by accident.
    if (app.bugcheckPending && w6Ending) w6Ending();

    return true;
}
