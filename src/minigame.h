// ============================================================================
//  src/minigame.h -- the gate.
//
//  Twenty smileys drift around a borderless always-on-top window. Click one
//  and it is gone for good and the counter goes up. Click all twenty and the
//  gate opens. Close the window, press Escape, or lose the window any other
//  way and the return value is false, which means nothing on disk is touched.
//
//  Drawn with Ellipse / Arc / SetPixel on the window DC, not with an image.
// ============================================================================
#pragma once

#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

struct Circle
{
    float x, y, vx, vy;
    float r;
    bool  alive;
    COLORREF face;
};

struct MiniState
{
    std::vector<Circle> circles;
    int  clicked = 0;
    int  total   = 20;
    bool done    = false;
    bool aborted = false;
    uint32_t seed = 0x9E3779B9u;
    float  t = 0.0f;

    float rnd()
    {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return (float)(seed & 0xFFFFFF) / (float)0xFFFFFF;
    }
};

static const wchar_t* MINI_CLASS = L"KIC8462852Gate";

static void miniSpawn(MiniState& s, int W, int H)
{
    s.circles.clear();
    COLORREF palette[6] = {
        RGB(255, 210, 40), RGB(80, 220, 255), RGB(255, 110, 160),
        RGB(140, 255, 120), RGB(200, 150, 255), RGB(255, 160, 60),
    };
    for (int i = 0; i < s.total; ++i)
    {
        Circle c;
        c.r = 26.0f + s.rnd() * 12.0f;
        c.x = 60.0f + s.rnd() * (W - 120.0f);
        c.y = 90.0f + s.rnd() * (H - 190.0f);
        float sp = 90.0f + s.rnd() * 160.0f;
        float an = s.rnd() * 6.2831853f;
        c.vx = cosf(an) * sp;
        c.vy = sinf(an) * sp;
        c.alive = true;
        c.face = palette[i % 6];
        s.circles.push_back(c);
    }
}

// a smiley, in GDI primitives only
static void miniFace(HDC dc, const Circle& c)
{
    int cx = (int)c.x, cy = (int)c.y, r = (int)c.r;

    HBRUSH fill = CreateSolidBrush(c.face);
    HBRUSH oldB = (HBRUSH)SelectObject(dc, fill);
    HPEN   pen  = CreatePen(PS_SOLID, 3, RGB(20, 20, 24));
    HPEN   oldP = (HPEN)SelectObject(dc, pen);
    Ellipse(dc, cx - r, cy - r, cx + r, cy + r);

    // eyes
    HBRUSH black = CreateSolidBrush(RGB(20, 20, 24));
    SelectObject(dc, black);
    int er = r / 7 > 2 ? r / 7 : 2;
    Ellipse(dc, cx - r / 3 - er, cy - r / 3 - er, cx - r / 3 + er, cy - r / 3 + er);
    Ellipse(dc, cx + r / 3 - er, cy - r / 3 - er, cx + r / 3 + er, cy - r / 3 + er);

    // mouth: a half arc, then two pixels to close the corners so it reads as
    // a grin even at 26 px
    HPEN mp = CreatePen(PS_SOLID, 3, RGB(20, 20, 24));
    SelectObject(dc, mp);
    Arc(dc, cx - r / 2, cy - r / 2, cx + r / 2, cy + r / 2,
        cx + r / 2, cy, cx - r / 2, cy);
    SetPixel(dc, cx - r / 2, cy, RGB(20, 20, 24));
    SetPixel(dc, cx + r / 2, cy, RGB(20, 20, 24));

    SelectObject(dc, oldP); DeleteObject(pen);
    SelectObject(dc, oldB); DeleteObject(fill);
    DeleteObject(black);    DeleteObject(mp);
}

static void miniPaint(MiniState& s, HWND hw, HDC dc, int W, int H)
{
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, W, H);
    HBITMAP old = (HBITMAP)SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(RGB(12, 12, 16));
    RECT all = { 0, 0, W, H };
    FillRect(mem, &all, bg);
    DeleteObject(bg);

    for (const Circle& c : s.circles)
        if (c.alive) miniFace(mem, c);

    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(255, 255, 255));
    HFONT f = CreateFontW(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                          ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT of = (HFONT)SelectObject(mem, f);

    RECT line = { 0, 18, W, 60 };
    DrawTextW(mem, L"click 20 circles to launch it", -1, &line,
              DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    wchar_t counter[32];
    wsprintfW(counter, L"%d / %d", s.clicked, s.total);
    SetTextColor(mem, RGB(120, 255, 140));
    HFONT f2 = CreateFontW(-34, 0, 0, 0, FW_BLACK, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SelectObject(mem, f2);
    RECT cl = { 0, H - 74, W, H - 30 };
    DrawTextW(mem, counter, -1, &cl, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    SetTextColor(mem, RGB(90, 90, 100));
    SelectObject(mem, f);
    HFONT f3 = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SelectObject(mem, f3);
    RECT hint = { 0, H - 28, W, H - 8 };
    DrawTextW(mem, L"closing this window cancels everything", -1, &hint,
              DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    SelectObject(mem, of);
    DeleteObject(f); DeleteObject(f2); DeleteObject(f3);

    BitBlt(dc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT CALLBACK miniProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp)
{
    MiniState* s = (MiniState*)GetWindowLongPtrW(hw, GWLP_USERDATA);

    switch (msg)
    {
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE:
        if (s) s->aborted = true;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && s) s->aborted = true;
        return 0;
    case WM_LBUTTONDOWN:
        if (s && !s->done)
        {
            float mx = (float)(short)LOWORD(lp), my = (float)(short)HIWORD(lp);
            for (Circle& c : s->circles)
            {
                if (!c.alive) continue;
                float dx = mx - c.x, dy = my - c.y;
                if (dx * dx + dy * dy <= c.r * c.r)
                {
                    c.alive = false;
                    ++s->clicked;
                    if (s->clicked >= s->total) s->done = true;
                    InvalidateRect(hw, nullptr, FALSE);
                    break;
                }
            }
        }
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

// returns true only if all twenty were clicked
static bool runMinigame(HINSTANCE hInst)
{
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = miniProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = MINI_CLASS;
    RegisterClassExW(&wc);

    int W = 900, H = 640;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;

    HWND hw = CreateWindowExW(WS_EX_TOPMOST | WS_EX_APPWINDOW, MINI_CLASS,
                              L"KIC 8462852",
                              WS_POPUP | WS_CAPTION | WS_SYSMENU,
                              sx, sy, W, H, nullptr, nullptr, hInst, nullptr);
    if (!hw) return false;

    MiniState s;
    SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)&s);
    miniSpawn(s, W, H);
    ShowWindow(hw, SW_SHOW);
    SetForegroundWindow(hw);

    LARGE_INTEGER f, t0, now;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    double prev = 0.0;

    MSG m;
    bool alive = true;
    while (alive && !s.done && !s.aborted)
    {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
        {
            if (m.message == WM_QUIT) { s.aborted = true; break; }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (s.aborted || s.done) break;

        QueryPerformanceCounter(&now);
        double t = (double)(now.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        float dt = (float)(t - prev);
        prev = t;
        if (dt > 0.1f) dt = 0.1f;

        for (Circle& c : s.circles)
        {
            if (!c.alive) continue;
            c.x += c.vx * dt;
            c.y += c.vy * dt;
            if (c.x < c.r + 8)            { c.x = c.r + 8;            c.vx = fabsf(c.vx); }
            if (c.x > W - c.r - 8)        { c.x = W - c.r - 8;        c.vx = -fabsf(c.vx); }
            if (c.y < c.r + 70)           { c.y = c.r + 70;           c.vy = fabsf(c.vy); }
            if (c.y > H - c.r - 90)       { c.y = H - c.r - 90;       c.vy = -fabsf(c.vy); }
        }

        HDC dc = GetDC(hw);
        miniPaint(s, hw, dc, W, H);
        ReleaseDC(hw, dc);

        Sleep(15);
    }

    DestroyWindow(hw);
    return s.done && !s.aborted;
}
