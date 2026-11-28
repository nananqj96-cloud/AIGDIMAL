// ============================================================================
//  tools/xplat.h -- just enough Win32 to compile the payload on Linux.
//
//  This is a development shim, not part of the build. CI compiles the real
//  thing with i686-w64-mingw32-g++; this exists so the show logic can be
//  type-checked and dry-run in a sandbox that has no cross compiler, and so a
//  bug in the state machine is caught before it becomes a CI round trip.
//
//  Only the declarations the payload actually uses are here. Anything missing
//  is a genuine compile error, which is the point.
// ============================================================================
#pragma once
#ifndef _WIN32
#define KIC_XPLAT_H 1
static inline void __cpuid(int* r, int fn)
{
    // no CPUID on the host used for the syntax check; zeroes are enough for a
    // type check, and the real build uses <intrin.h>
    unsigned a = 0, b = 0, c = 0, d = 0;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d) : "0"((unsigned)fn));
    r[0] = (int)a; r[1] = (int)b; r[2] = (int)c; r[3] = (int)d;
}

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>

typedef unsigned long DWORD;
typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef int INT;
typedef unsigned int UINT;
typedef long LONG;
typedef void* HANDLE;
typedef void* HWND;
typedef void* HDC;
typedef void* HINSTANCE;
typedef void* HBITMAP;
typedef void* HBRUSH;
typedef void* HPEN;
typedef void* HFONT;
typedef void* HICON;
typedef void* HMENU;
typedef void* HGDIOBJ;
typedef const char* LPCSTR;
typedef char* LPSTR;
typedef const wchar_t* LPCWSTR;
typedef wchar_t* LPWSTR;
typedef uint32_t COLORREF;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef unsigned int UINT_PTR;
typedef const void* LPCVOID;

#define FALSE 0
#define TRUE 1
#define NULL 0
#define CALLBACK
#define WINAPI
#define APIENTRY
#define RGB(r,g,b) ((COLORREF)(((BYTE)(r))|(((BYTE)(g))<<8)|(((BYTE)(b))<<16)))
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)((c)>>8))
#define GetBValue(c) ((BYTE)((c)>>16))
#define MAKELONG(a,b) ((LONG)(((WORD)(a))|(((DWORD)((WORD)(b)))<<16)))
#define LOWORD(l) ((WORD)(l))
#define HIWORD(l) ((WORD)(((DWORD)(l)>>16)&0xFFFF))
#define MB_OK 0x0
#define MB_YESNO 0x4
#define MB_ICONWARNING 0x30
#define MB_ICONERROR 0x10
#define MB_ICONQUESTION 0x20
#define MB_DEFBUTTON1 0x0
#define MB_DEFBUTTON2 0x100
#define MB_TOPMOST 0x40000
#define MB_SETFOREGROUND 0x10000
#define IDYES 6
#define IDNO 7
#define IDOK 1

struct RECT { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };
struct SIZE { LONG cx, cy; };

// the only calls the payload layer makes; the platform layer implements them
int gdi_MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);

#endif

// ---------------------------------------------------------------------------
//  Everything below exists for one reason: to type-check src/app.h and
//  src/win666/runner.h on a machine with no cross compiler. Declarations only
//  -- any of these linked would be a stub, and a stub is exactly what the real
//  build must not have. g++ -fsyntax-only never links, so a missing declaration
//  here is a real compile error and a wrong one is caught by the real build.
// ---------------------------------------------------------------------------
#ifndef _WIN32

typedef void* HMODULE;
typedef void* HKEY;
typedef void* PVOID;
typedef void* LPVOID;
typedef void* HLOCAL;
typedef void* HGLOBAL;
typedef unsigned int ATOM;
typedef unsigned int MMRESULT;
typedef unsigned int UINT;
typedef uintptr_t DWORD_PTR;
typedef intptr_t LONG_PTR;
typedef unsigned short ATOM16;
typedef void* HWAVEOUT;
typedef void* PSID_T;
typedef void* LPHANDLE;

struct WNDCLASSEXW
{
    UINT cbSize; UINT style; LRESULT (*lpfnWndProc)(HWND, UINT, WPARAM, LPARAM);
    int cbClsExtra; int cbWndExtra; HINSTANCE hInstance; void* hIcon;
    void* hCursor; void* hbrBackground; LPCWSTR lpszMenuName; LPCWSTR lpszClassName;
    void* hIconSm;
};
struct CREATESTRUCTW
{
    LPVOID lpCreateParams; HINSTANCE hInstance; void* hMenu; HWND hwndParent;
    int cy; int cx; int y; int x; LONG style; LPCWSTR lpszName; LPCWSTR lpszClass;
    DWORD dwExStyle;
};
struct MSG
{
    HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time;
    POINT pt; DWORD lPrivate;
};
struct BITMAPINFOHEADER
{
    DWORD biSize; LONG biWidth; LONG biHeight;
    WORD biPlanes; WORD biBitCount; DWORD biCompression; DWORD biSizeImage;
    LONG biXPelsPerMeter; LONG biYPelsPerMeter; DWORD biClrUsed; DWORD biClrImportant;
};
struct BITMAPINFO
{
    BITMAPINFOHEADER bmiHeader; COLORREF bmiColors[1];
};
struct WAVEFORMATEX
{
    WORD wFormatTag; WORD nChannels; DWORD nSamplesPerSec; DWORD nAvgBytesPerSec;
    WORD nBlockAlign; WORD wBitsPerSample; WORD cbSize;
};
struct WAVEHDR
{
    LPSTR lpData; DWORD dwBufferLength; DWORD dwBytesRecorded; DWORD_PTR dwUser;
    DWORD dwFlags; DWORD dwLoops; WAVEHDR* lpNext; DWORD_PTR reserved;
};
struct SECURITY_ATTRIBUTES;
union LARGE_INTEGER_ { long long QuadPart; struct { DWORD LowPart; LONG HighPart; }; };
struct DISK_GEOMETRY_EX { char pad[64]; LARGE_INTEGER_ DiskSize; };
struct SID_AND_ATTRIBUTES { PVOID Sid; DWORD Attributes; };
struct TOKEN_GROUPS { DWORD GroupCount; SID_AND_ATTRIBUTES Groups[1]; };

#define HWND_TOP ((HWND)0)
#define SW_SHOW 5
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WS_EX_TOPMOST 0x00000008L
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_CLOSE 0x0010
#define WM_TIMER 0x0113
#define WM_LBUTTONDOWN 0x0201
#define WM_ERASEBKGND 0x0014
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define IDC_ARROW ((LPCWSTR)(uintptr_t)32512)
#define DIB_RGB_COLORS 0
#define SRCCOPY 0x00CC0020u
#define BI_RGB 0
#define WAVE_MAPPER ((UINT)-1)
#define WAVE_FORMAT_PCM 1
#define CALLBACK_EVENT 0x00050000
#define CALLBACK_NULL 0x00000000
#define WHDR_DONE 0x00000001
#define WHDR_PREPARED 0x00000002
#define MMSYSERR_NOERROR 0
#define TIME_MS 0x0001
#define DEFAULT_CHARSET 1
#define ANTIALIASED_QUALITY 4
#define CLEARTYPE_QUALITY 5
#define FW_NORMAL 400
#define FW_BOLD 700
#define TRANSPARENT 1
#define OPAQUE 2
#define BLACKNESS 0x00000042
#define WHITENESS 0x00FF0062
#define ES_CONTINUOUS 0x80000000
#define ES_SYSTEM_REQUIRED 0x00000001
#define ES_DISPLAY_REQUIRED 0x00000002
#define SEM_FAILCRITICALERRORS 0x0001
#define SEM_NOGPFAULTERRORBOX 0x0002
#define ERROR_ACCESS_DENIED 5L
#define ERROR_INVALID_PARAMETER 87L
#define ERROR_NOT_READY 21L
#define ERROR_CRC 23L
#define ERROR_WRITE_PROTECT 19L
#define TOKEN_QUERY 0x0008
#define TokenElevation 20
#define TokenGroups 2
#define SECURITY_BUILTIN_DOMAIN_RID 0x00000020L
#define DOMAIN_ALIAS_RID_ADMINS 0x00000220L
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x00000080
#define IOCTL_DISK_GET_DRIVE_GEOMETRY_EX 0x000700A0
#define DriveTypeFixed 3

// the calls runner.h and app.h make. declarations only: nothing here links.
HDC      GetDC(HWND);
int      ReleaseDC(HWND, HDC);
HDC      CreateCompatibleDC(HDC);
HBITMAP  CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD);
HGDIOBJ  SelectObject(HDC, HGDIOBJ);
BOOL     DeleteObject(HGDIOBJ);
BOOL     DeleteDC(HDC);
HFONT    CreateFontW(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD,
                     DWORD, DWORD, DWORD, DWORD, LPCWSTR);
int      SetBkMode(HDC, int);
COLORREF SetTextColor(HDC, COLORREF);
COLORREF SetBkColor(HDC, COLORREF);
BOOL     TextOutW(HDC, int, int, LPCWSTR, int);
BOOL     GetTextExtentPoint32W(HDC, LPCWSTR, int, SIZE*);
int      FillRect(HDC, const RECT*, HBRUSH);
HGDIOBJ  GetStockObject(int);
BOOL     BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD);
int      GetSystemMetrics(int);
ATOM     RegisterClassExW(const WNDCLASSEXW*);
HWND     CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int,
                         HWND, void*, HINSTANCE, LPVOID);
BOOL     ShowWindow(HWND, int);
BOOL     SetForegroundWindow(HWND);
HWND     SetFocus(HWND);
UINT_PTR SetTimer(HWND, UINT_PTR, UINT, void*);
BOOL     KillTimer(HWND, UINT_PTR);
BOOL     GetMessageW(MSG*, HWND, UINT, UINT);
BOOL     PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
BOOL     TranslateMessage(const MSG*);
LRESULT  DispatchMessageW(const MSG*);
void     PostQuitMessage(int);
LRESULT  DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
BOOL     DestroyWindow(HWND);
void*    LoadCursorW(HINSTANCE, LPCWSTR);
void*    LoadCursor(HINSTANCE, LPCWSTR);
unsigned long long GetTickCount64(void);
DWORD    GetTickCount(void);
HANDLE   CreateThread(SECURITY_ATTRIBUTES*, size_t, DWORD (*)(LPVOID), LPVOID, DWORD, DWORD*);
BOOL     CloseHandle(HANDLE);
HANDLE   CreateEventW(SECURITY_ATTRIBUTES*, BOOL, BOOL, LPCWSTR);
DWORD    WaitForSingleObject(HANDLE, DWORD);
LONG     InterlockedExchange(LONG volatile*, LONG);
MMRESULT waveOutOpen(HWAVEOUT*, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD);
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutWrite(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutReset(HWAVEOUT);
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutClose(HWAVEOUT);
MMRESULT waveOutSetVolume(HWAVEOUT, DWORD);
void     timeBeginPeriod(UINT);
void     timeEndPeriod(UINT);
void     Sleep(DWORD);
void     ZeroMemory(void*, size_t);
HINSTANCE GetModuleHandleW(LPCWSTR);
void*    GetProcAddress(HMODULE, const char*);
BOOL     SetProcessDPIAware(void);
UINT     SetErrorMode(UINT);
DWORD    GetLastError(void);
int      lstrlenW(LPCWSTR);
BOOL     OpenProcessToken(HANDLE, DWORD, HANDLE*);
BOOL     GetTokenInformation(HANDLE, int, void*, DWORD, DWORD*);
BOOL     AllocateAndInitializeSid(void*, BYTE, DWORD, DWORD, DWORD, DWORD,
                                  DWORD, DWORD, DWORD, DWORD, PSID_T*);
BOOL     CheckTokenMembership(HANDLE, PVOID, BOOL*);
BOOL     FreeSid(PVOID);
BOOL     EqualSid(PVOID, PVOID);
DWORD    GetLogicalDrives(void);
UINT     GetDriveTypeW(LPCWSTR);
HANDLE   CreateFileW(LPCWSTR, DWORD, DWORD, SECURITY_ATTRIBUTES*, DWORD, DWORD, HANDLE);
BOOL     ReadFile(HANDLE, void*, DWORD, DWORD*, void*);
BOOL     WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
BOOL     DeviceIoControl(HANDLE, DWORD, void*, DWORD, void*, DWORD, DWORD*, void*);
BOOL     GetFileSizeEx(HANDLE, LARGE_INTEGER_*);
BOOL     SetFilePointerEx(HANDLE, LARGE_INTEGER_, LARGE_INTEGER_*, DWORD);
BOOL     FlushFileBuffers(HANDLE);

DWORD    SetThreadExecutionState(DWORD);
HANDLE   GetCurrentProcess(void);

#endif  // !_WIN32

#ifndef _WIN32
// ---- the rest of the surface app.h touches, for the -fsyntax-only check only
typedef long NTSTATUS;
typedef unsigned char BOOLEAN;
typedef unsigned char* PBOOLEAN;
typedef unsigned char* PBYTE;
typedef unsigned char* LPBYTE;
struct LUID_ { DWORD LowPart; LONG HighPart; };
typedef LUID_ LUID;
typedef LUID* PLUID;
typedef unsigned long ULONG;
typedef unsigned long long ULONGLONG;
typedef unsigned long long DWORDLONG;
typedef unsigned long* PULONG;
typedef unsigned long* ULONG_PTR_;
typedef wchar_t WCHAR;
typedef unsigned long* PDWORD;
typedef const wchar_t* LPCWSTR2;
typedef char* LPBYTE2;
#define NT_SUCCESS(s) ((s) >= 0)
#define NTAPI
#define KEY_READ 0x00020019L
#define HKEY_LOCAL_MACHINE ((HKEY)0x80000002)
#define ERROR_SUCCESS 0L
#define REG_SZ 1
#define REG_EXPAND_SZ 2
#define ERROR_INSUFFICIENT_BUFFER 122L
#define TOKEN_ADJUST_PRIVILEGES 0x0020
#define TOKEN_ALL_ACCESS 0xF01FF
#define SE_SHUTDOWN_NAME L"SeShutdownPrivilege"
#define SE_DEBUG_NAME L"SeDebugPrivilege"
#define MOVEFILE_REPLACE_EXISTING 0x1
#define FILE_ATTRIBUTE_HIDDEN 0x2
#define FILE_ATTRIBUTE_SYSTEM 0x4
#define FILE_FLAG_NO_BUFFERING 0x20000000
#define FILE_FLAG_WRITE_THROUGH 0x80000000
#define FILE_BEGIN 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define ERROR_ALREADY_EXISTS 183L
#define PROCESS_QUERY_INFORMATION 0x0400
#define SE_PRIVILEGE_ENABLED 0x00000002L
#define BLACK_BRUSH 4
#define WHITE_BRUSH 0
#define EWX_REBOOT 0x00000002
#define EWX_SHUTDOWN 0x00000001
#define EWX_POWEROFF 0x00000008
#define SHTDN_REASON_MAJOR_SYSTEM 0x00050000
#define SHTDN_REASON_MINOR_HUNG 0x00000005
#define SHTDN_REASON_FLAG_PLANNED 0x80000000
#define EWX_FORCE 0x00000004
#define EWX_FORCEIFHUNG 0x00000010
#define HELPINFO_ 1

struct FILETIME_ { DWORD dwLowDateTime, dwHighDateTime; };
struct SYSTEMTIME_ { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
typedef SYSTEMTIME_ SYSTEMTIME;
struct TOKEN_PRIVILEGES { DWORD PrivilegeCount; struct { LUID_ Luid; DWORD Attributes; } Privileges[1]; };
struct STARTUPINFOW_ { DWORD cb; char pad[80]; };
struct PROCESS_INFORMATION_ { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; };

BOOL RegOpenKeyExW(HKEY, LPCWSTR, DWORD, DWORD, HKEY*);
BOOL RegQueryValueExW(HKEY, LPCWSTR, DWORD*, DWORD*, LPBYTE, DWORD*);
BOOL RegCloseKey(HKEY);
BOOL RegSetValueExW(HKEY, LPCWSTR, DWORD, DWORD, const BYTE*, DWORD);
BOOL RegCreateKeyExW(HKEY, LPCWSTR, DWORD, LPCWSTR, DWORD, DWORD, void*, HKEY*, DWORD*);
LPWSTR lstrcpynW(LPWSTR, LPCWSTR, int);
LPWSTR lstrcpyW(LPWSTR, LPCWSTR);
LPWSTR wcscpy(wchar_t*, const wchar_t*);
wchar_t* wcsrchr(wchar_t*, wchar_t);
LPWSTR CharUpperW(LPWSTR);
int wsprintfW(LPWSTR, LPCWSTR, ...);
void* LoadLibraryW(LPCWSTR);
BOOL FreeLibrary(HMODULE);
BOOL LookupPrivilegeValueW(LPCWSTR, LPCWSTR, PLUID);
size_t wcslen(const wchar_t*);
const wchar_t* wcsstr(const wchar_t*, const wchar_t*);
const wchar_t* wcsrchr(const wchar_t*, wchar_t);
wchar_t* wcsrchr(wchar_t*, wchar_t);
BOOL AdjustTokenPrivileges(HANDLE, BOOL, TOKEN_PRIVILEGES*, DWORD, TOKEN_PRIVILEGES*, DWORD*);
BOOL OpenProcessToken(HANDLE, DWORD, HANDLE*);
BOOL GetSystemTimeAdjustment(DWORD*, DWORD*, BOOL*);
void GetSystemTime(SYSTEMTIME*);
void GetLocalTime(SYSTEMTIME*);
DWORD GetSystemDirectoryW(LPWSTR, UINT);
DWORD ExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
BOOL CreateProcessW(LPCWSTR, LPWSTR, void*, void*, BOOL, DWORD, void*, LPCWSTR, STARTUPINFOW_*, PROCESS_INFORMATION_*);
DWORD WaitForSingleObject(HANDLE, DWORD);
BOOL TerminateProcess(HANDLE, UINT);
DWORD GetCurrentProcessId(void);
BOOL MoveFileExW(LPCWSTR, LPCWSTR, DWORD);
BOOL DeleteFileW(LPCWSTR);
BOOL SetFileAttributesW(LPCWSTR, DWORD);
DWORD GetFileAttributesW(LPCWSTR);
BOOL ExitWindowsEx(UINT, DWORD);
BOOL InitiateSystemShutdownExW(LPWSTR, LPWSTR, DWORD, BOOL, BOOL, DWORD);
BOOL SystemParametersInfoW(UINT, UINT, void*, UINT);
#endif

#ifndef _WIN32
// ---- the disk and machine-check surface. Declarations only; these exist so
// that a typo in app.h/mbr.h/vmcheck.h is a local compile error rather than a
// CI round trip.
typedef LARGE_INTEGER_ LARGE_INTEGER;
typedef long long LONGLONG;
typedef void* PSID;
struct SID_IDENTIFIER_AUTHORITY { BYTE Value[6]; };
struct DISK_GEOMETRY { LARGE_INTEGER_ Cylinders; DWORD MediaType; DWORD TracksPerCylinder; DWORD SectorsPerTrack; DWORD BytesPerSector; };
struct DISPLAY_DEVICEW { DWORD cb; wchar_t DeviceName[32]; wchar_t DeviceString[128]; DWORD StateFlags; wchar_t DeviceID[128]; wchar_t DeviceKey[128]; };
struct STORAGE_PROPERTY_QUERY { DWORD PropertyId; DWORD QueryType; BYTE AdditionalParameters[1]; };
struct STORAGE_DEVICE_DESCRIPTOR { DWORD Version; DWORD Size; BYTE DeviceType; BYTE DeviceTypeModifier; BOOLEAN RemovableMedia; BOOLEAN CommandQueueing; DWORD VendorIdOffset; DWORD ProductIdOffset; DWORD ProductRevisionOffset; DWORD SerialNumberOffset; DWORD BusType; DWORD RawPropertiesLength; BYTE RawDeviceProperties[1]; };

#define MAX_PATH 260
#define DRIVE_FIXED 3
#define DRIVE_REMOVABLE 2
#define FILE_SHARE_DELETE 0x00000004
#define GENERIC_ALL 0x10000000
#define FILE_READ_ACCESS 0x0001
#define FILE_WRITE_ACCESS 0x0002
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define MEM_COMMIT 0x00001000
#define MEM_RELEASE 0x00008000
#define PAGE_READWRITE 0x04
#define ERROR_NOT_ENOUGH_MEMORY 8L
#define CP_ACP 0
#define MB_ICONINFORMATION 0x40
#define CTL_CODE(t,f,m,a) (((t)<<16)|((a)<<14)|((f)<<2)|(m))
#define METHOD_BUFFERED 0
#define FILE_ANY_ACCESS 0
#define IOCTL_DISK_BASE 0x00000007
#define IOCTL_DISK_GET_DRIVE_GEOMETRY CTL_CODE(IOCTL_DISK_BASE,0,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define IOCTL_DISK_SET_DRIVE_GEOMETRY CTL_CODE(IOCTL_DISK_BASE,4,METHOD_BUFFERED,FILE_READ_ACCESS|FILE_WRITE_ACCESS)
#define IOCTL_STORAGE_QUERY_PROPERTY CTL_CODE(0x2d,0x500,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define FSCTL_LOCK_VOLUME CTL_CODE(IOCTL_DISK_BASE,6,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define FSCTL_DISMOUNT_VOLUME CTL_CODE(IOCTL_DISK_BASE,8,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define FSCTL_ALLOW_EXTENDED_DASD_IO CTL_CODE(IOCTL_DISK_BASE,32,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define StorageDeviceProperty 0
#define PropertyStandardQuery 0
#define FILE_ATTRIBUTE_TEMPORARY 0x100
#define MOVEFILE_WRITE_THROUGH 0x8

DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
DWORD GetLastError(void);
LPVOID VirtualAlloc(LPVOID, size_t, DWORD, DWORD);
BOOL VirtualFree(LPVOID, size_t, DWORD);
DWORD SetFilePointer(HANDLE, LONG, LONG*, DWORD);
int MultiByteToWideChar(UINT, DWORD, const char*, int, LPWSTR, int);
LONG RegEnumKeyExW(HKEY, DWORD, LPWSTR, DWORD*, DWORD*, LPWSTR, DWORD*, FILETIME_*);
LONG RegEnumKeyW(HKEY, DWORD, LPWSTR, DWORD);
BOOL EnumDisplayDevicesW(LPCWSTR, DWORD, DISPLAY_DEVICEW*, DWORD);
BOOL QueryPerformanceCounter(LARGE_INTEGER_*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER_*);
#endif
