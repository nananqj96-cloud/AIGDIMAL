#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#define SECONDS 90
#define RATE 11025
static HDC buffer, snapshot;
static HBITMAP bufbmp, snapbmp, oldbuf, oldsnap;
static int sw, sh, frame;
static HWAVEOUT audio;
static WAVEHDR header;
static unsigned char *samples;
static ULONGLONG start;

static void start_audio(void) {
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, RATE, RATE, 1, 8, 0};
    unsigned int t;
    samples = (unsigned char*)malloc(RATE * SECONDS);
    if (!samples) return;
    for (t = 0; t < RATE * SECONDS; ++t) {
        unsigned int section = t / (RATE * 18), v;
        switch (section) {
        case 0: v = (t * ((t >> 5 | t >> 8) & (t >> 16 | 63))) >> 3; break;
        case 1: v = (t * ((t >> 9 | t >> 13) & 25 & (t >> 6))) >> 2; break;
        case 2: v = ((t * (t >> 11 & t >> 8 & 123 & t >> 3)) | (t >> 4)) >> 2; break;
        case 3: v = ((t * (5 + (t >> 14 & 3)) & (t >> 7)) | (t * 3 >> 8)) >> 1; break;
        default: v = (t * ((t >> 7 | t >> 9) & 31 & (t >> 12))) >> 2; break;
        }
        /* Keep the synthesized waveform at a modest amplitude. */
        samples[t] = (unsigned char)(96 + ((v & 255) >> 2));
    }
    if (waveOutOpen(&audio, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { free(samples); samples = NULL; return; }
    ZeroMemory(&header, sizeof(header));
    header.lpData = (LPSTR)samples; header.dwBufferLength = RATE * SECONDS;
    if (waveOutPrepareHeader(audio, &header, sizeof(header)) != MMSYSERR_NOERROR) { waveOutClose(audio); audio = NULL; free(samples); samples = NULL; return; }
    if (waveOutWrite(audio, &header, sizeof(header)) != MMSYSERR_NOERROR) { waveOutUnprepareHeader(audio, &header, sizeof(header)); waveOutClose(audio); audio = NULL; free(samples); samples = NULL; }
}
static void stop_audio(void) {
    if (audio) { waveOutReset(audio); waveOutUnprepareHeader(audio, &header, sizeof(header)); waveOutClose(audio); audio = NULL; }
    free(samples); samples = NULL;
}
static void draw(HWND hwnd) {
    int i, stage = (int)((GetTickCount64() - start) / 18000);
    HDC dc = GetDC(hwnd);
    HBRUSH brush;
    if (!dc || !buffer || !snapshot) { if (dc) ReleaseDC(hwnd, dc); return; }
    /* All feedback stays inside our own window and offscreen bitmaps. */
    if (stage == 0) {
        int dx = (int)(sin(frame * .065) * 12), dy = (int)(cos(frame * .047) * 8);
        BitBlt(buffer, 0, 0, sw, sh, snapshot, 0, 0, SRCCOPY);
        for (i = 0; i < sh; i += 32) BitBlt(buffer, dx * (i % 64 ? 1 : -1), i, sw, 22, snapshot, 0, i + dy, SRCCOPY);
        StretchBlt(buffer, sw/20, sh/20, sw*9/10, sh*9/10, buffer, 0, 0, sw, sh, SRCCOPY);
    } else if (stage == 1) {
        StretchBlt(buffer, 8, 6, sw-16, sh-12, buffer, 0, 0, sw, sh, SRCCOPY);
        if (frame % 5 == 0) BitBlt(buffer, rand()%sw, rand()%sh, 96, 64, snapshot, rand()%sw, rand()%sh, SRCCOPY);
    } else if (stage == 2) {
        for (i = 0; i < sh; i += 12) {
            int shift = (int)(24 * sin(i * .025 + frame * .12));
            BitBlt(buffer, shift, i, sw, 12, buffer, 0, i, SRCCOPY);
        }
        if (frame % 7 == 0) BitBlt(buffer, 0, 0, sw, sh, snapshot, 0, 0, SRCINVERT);
    } else if (stage == 3) {
        int x = rand()%sw, y = rand()%sh, w = 25 + rand()%180, h = 10 + rand()%80;
        BitBlt(buffer, x, y, w, h, buffer, (x + 30) % sw, (y + 10) % sh, SRCCOPY);
        brush = CreateSolidBrush(RGB(rand()%256, rand()%256, rand()%256));
        if (brush) { RECT r = {x,y,x+w,y+3}; FillRect(buffer, &r, brush); DeleteObject(brush); }
        if (frame % 10 == 0) StretchBlt(buffer, 10, 8, sw-20, sh-16, buffer, 0, 0, sw, sh, SRCCOPY);
    } else {
        StretchBlt(buffer, 12, 9, sw-24, sh-18, buffer, 0, 0, sw, sh, SRCCOPY);
        if (frame % 12 == 0) BitBlt(buffer, 0, 0, sw, sh, snapshot, 0, 0, SRCINVERT);
    }
    SetBkMode(buffer, TRANSPARENT); SetTextColor(buffer, RGB(255,255,255));
    TextOutA(buffer, 18, 16, "VITREX  //  ESC TO EXIT", 23);
    BitBlt(dc, 0, 0, sw, sh, buffer, 0, 0, SRCCOPY);
    ReleaseDC(hwnd, dc); ++frame;
}
static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_KEYDOWN: if (wp == VK_ESCAPE) DestroyWindow(hwnd); return 0;
    case WM_TIMER: if (GetTickCount64() - start >= SECONDS * 1000ULL) DestroyWindow(hwnd); else draw(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); draw(hwnd); return 0; }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY: KillTimer(hwnd, 1); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmd, int show) {
    HWND hwnd; HDC screen; WNDCLASSA wc; MSG msg;
    (void)prev; (void)cmd; (void)show;
    if (MessageBoxA(NULL, "WARNING: VITREX is about to turn your screen into a very confused kaleidoscope.\n\nThis demo contains flashing lights, rapid visual changes and sound. It may trigger seizures or cause eye strain, headaches or discomfort. If you have epilepsy, photosensitivity, or are sensitive to flashing images, DO NOT run or watch it. Stop immediately if you feel unwell.\n\nNothing here is worth fighting a disco with your eyeballs. Continue?", "VITREX.exe - eyeball safety department", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
    if (MessageBoxA(NULL, "One last warning from the Department of Extremely Questionable Screen Decorations: this will display intense flashing visuals and play synthesized audio for 90 seconds. Lower your volume first. Press Escape at any time to quit.\n\nNo files, boot sectors, registry settings or other applications are intentionally modified. Save your work before continuing, just in case.\n\nthis was made by ai for a video.", "VITREX.exe - are you REALLY sure?", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
    sw = GetSystemMetrics(SM_CXSCREEN); sh = GetSystemMetrics(SM_CYSCREEN);
    if (sw <= 0 || sh <= 0) return 1;
    screen = GetDC(NULL); if (!screen) return 1;
    buffer = CreateCompatibleDC(screen); snapshot = CreateCompatibleDC(screen);
    bufbmp = CreateCompatibleBitmap(screen, sw, sh); snapbmp = CreateCompatibleBitmap(screen, sw, sh);
    if (!buffer || !snapshot || !bufbmp || !snapbmp) { if (bufbmp) DeleteObject(bufbmp); if (snapbmp) DeleteObject(snapbmp); if (buffer) DeleteDC(buffer); if (snapshot) DeleteDC(snapshot); ReleaseDC(NULL, screen); return 1; }
    oldbuf = (HBITMAP)SelectObject(buffer, bufbmp); oldsnap = (HBITMAP)SelectObject(snapshot, snapbmp);
    BitBlt(snapshot, 0, 0, sw, sh, screen, 0, 0, SRCCOPY); BitBlt(buffer, 0, 0, sw, sh, snapshot, 0, 0, SRCCOPY); ReleaseDC(NULL, screen);
    ZeroMemory(&wc, sizeof(wc)); wc.lpfnWndProc = window_proc; wc.hInstance = instance; wc.lpszClassName = "VitrexDemo"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    if (!RegisterClassA(&wc)) goto cleanup;
    hwnd = CreateWindowExA(WS_EX_TOPMOST, wc.lpszClassName, "VITREX", WS_POPUP, 0, 0, sw, sh, NULL, NULL, instance, NULL);
    if (!hwnd) goto cleanup;
    start = GetTickCount64(); ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); start_audio();
    if (!SetTimer(hwnd, 1, 33, NULL)) { DestroyWindow(hwnd); goto cleanup; }
    while (GetMessage(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessage(&msg); }
cleanup:
    stop_audio(); SelectObject(buffer, oldbuf); SelectObject(snapshot, oldsnap); DeleteObject(bufbmp); DeleteObject(snapbmp); DeleteDC(buffer); DeleteDC(snapshot);
    return 0;
}
