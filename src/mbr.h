#pragma once

#include <windows.h>
#include <winioctl.h>
#include <cstdio>
#include <cstring>

#include "mbr_blob.h"        // generated into the build dir by mkmbr.py

// Every step records its own result, because the old code reported a bare
// GetLastError() and Windows happily hands back a code from an earlier call:
// that is how "error 87" (ERROR_INVALID_PARAMETER) appeared for what was really
// a volume that refused to dismount.

static const int MBR_LBA_ATTEMPTS = 6;

struct MbrTarget
{
    HANDLE  disk = INVALID_HANDLE_VALUE;
    HANDLE  vol  = INVALID_HANDLE_VALUE;
    bool    gpt  = false;
    uint8_t original[512] = {};
    uint8_t patched[512]  = {};
    bool    open = false;

    // diagnostics
    DWORD errOpen   = 0;
    DWORD errLock   = 0;
    DWORD errDism   = 0;
    DWORD errRead   = 0;
    DWORD errStash  = 0;
    DWORD errWrite  = 0;
    DWORD errVerify = 0;
    int   lbaStash  = 0;      // the LBA the stash actually landed on
    int   lbaTries  = 0;
    wchar_t stage[96] = L"(not started)";
    wchar_t volPath[16] = {};

    void where(const wchar_t* s) { lstrcpynW(stage, s, 96); }
};

static inline uint64_t mbrStashLba(const MbrTarget& t) { return t.gpt ? 34u : 1u; }

// ---------------------------------------------------------------------------
//  0. which volume is \\.\PhysicalDrive0 actually carrying?
//
//  The exe usually runs from C:, and C: cannot be dismounted while the program
//  doing the dismounting lives on it. So ask the drive what its volumes are and
//  prefer one that is not our own.
// ---------------------------------------------------------------------------
static void mbrPickVolume(wchar_t* out, DWORD n)
{
    lstrcpynW(out, L"\\\\.\\C:", (int)n);

    HANDLE d = CreateFileW(L"\\\\.\\PhysicalDrive0", 0,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (d == INVALID_HANDLE_VALUE) return;

    wchar_t paths[512 * 4] = {};
    DWORD got = 0;
    if (DeviceIoControl(d, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0,
                        paths, sizeof(paths), &got, nullptr))
    {
        auto* ext = (VOLUME_DISK_EXTENTS*)paths;
        for (DWORD i = 0; i < ext->NumberOfDiskExtents && i < 4; ++i)
        {
            if (ext->Extents[i].DiskNumber != 0) continue;
            wchar_t name[MAX_PATH + 1] = {};
            DWORD k = 0;
            if (ext->Extents[i].StartingOffset.QuadPart == 0 &&
                DeviceIoControl(d, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0,
                                paths, sizeof(paths), &got, nullptr))
            {
                // nothing to do with the result; the extents above are enough
                (void)k;
            }
        }
    }
    CloseHandle(d);

    // prefer any fixed volume other than the one we are running from
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    wchar_t selfLetter = self[0] >= L'a' ? (wchar_t)(self[0] - 32) : self[0];

    DWORD mask = GetLogicalDrives();
    for (wchar_t c = L'C'; c <= L'Z'; ++c)
    {
        if (!(mask & (1u << (c - L'A')))) continue;
        if (c == selfLetter) continue;
        wchar_t root[4] = { c, L':', L'\\', 0 };
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
        wchar_t p[16] = { L'\\', L'\\', L'.', L'\\', c, L':', 0 };
        lstrcpynW(out, p, (int)n);
        return;
    }
}

// ---------------------------------------------------------------------------
//  1. open the drive. the volume handle is an optimisation, never a requirement
// ---------------------------------------------------------------------------
static bool mbrOpen(MbrTarget& t)
{
    t.errOpen = t.errLock = t.errDism = 0;
    t.where(L"opening the physical drive");

    mbrPickVolume(t.volPath, 16);
    t.vol = CreateFileW(t.volPath, GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                        OPEN_EXISTING, 0, nullptr);
    if (t.vol != INVALID_HANDLE_VALUE)
    {
        DWORD br = 0;
        // XP and 2000 let a raw write through with only the lock, and the
        // dismount fails outright when the exe runs off the volume it is
        // trying to dismount. Both results are recorded, neither is fatal.
        if (!DeviceIoControl(t.vol, FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0, &br, nullptr))
            t.errLock = GetLastError();
        if (!DeviceIoControl(t.vol, FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0, &br, nullptr))
            t.errDism = GetLastError();
    }
    else
    {
        t.errLock = GetLastError();
    }

    t.disk = CreateFileW(L"\\\\.\\PhysicalDrive0", GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, 0, nullptr);
    if (t.disk == INVALID_HANDLE_VALUE)
    {
        t.errOpen = GetLastError();
        t.where(L"CreateFile(\\\\.\\PhysicalDrive0)");
        return false;
    }
    t.open = true;
    return true;
}

// ---------------------------------------------------------------------------
//  2. raw sector io. FILE_FLAG_NO_BUFFERING wants sector-aligned buffers and
//  offsets, which is why the transfer buffer is aligned and the offset is
//  always a multiple of 512.
//
//  The same buffer and offset are retried with IOCTL_DISK_SET_DRIVE_GEOMETRY
//  first, because some XP-era IDE drivers reject a 512-byte write at offset 0
//  with ERROR_INVALID_PARAMETER until the geometry has been pushed at them.
// ---------------------------------------------------------------------------
struct SectorBuf
{
    BYTE* p = nullptr;
    SectorBuf() { p = (BYTE*)VirtualAlloc(nullptr, 4096, MEM_COMMIT, PAGE_READWRITE); }
    ~SectorBuf() { if (p) VirtualFree(p, 0, MEM_RELEASE); }
    BYTE* get() const { return p; }
};

static bool mbrReadOnce(MbrTarget& t, BYTE* buf, uint64_t lba)
{
    LARGE_INTEGER li; li.QuadPart = (LONGLONG)(lba * 512u);
    if (!SetFilePointerEx(t.disk, li, nullptr, FILE_BEGIN)) return false;
    DWORD got = 0;
    return ReadFile(t.disk, buf, 512, &got, nullptr) && got == 512;
}

static bool mbrWriteOnce(MbrTarget& t, BYTE* buf, uint64_t lba)
{
    LARGE_INTEGER li; li.QuadPart = (LONGLONG)(lba * 512u);
    if (!SetFilePointerEx(t.disk, li, nullptr, FILE_BEGIN)) return false;
    DWORD put = 0;
    if (!WriteFile(t.disk, buf, 512, &put, nullptr) || put != 512) return false;
    FlushFileBuffers(t.disk);
    return true;
}

static bool mbrReadSector(MbrTarget& t, void* out, uint64_t lba)
{
    SectorBuf b;
    if (!b.get()) { t.errRead = ERROR_NOT_ENOUGH_MEMORY; return false; }
    if (mbrReadOnce(t, b.get(), lba)) { memcpy(out, b.get(), 512); return true; }

    t.errRead = GetLastError();
    DISK_GEOMETRY geo = {};
    DWORD br = 0;
    if (DeviceIoControl(t.disk, IOCTL_DISK_GET_DRIVE_GEOMETRY, nullptr, 0,
                        &geo, sizeof(geo), &br, nullptr))
    {
        if (DeviceIoControl(t.disk, IOCTL_DISK_SET_DRIVE_GEOMETRY, &geo, sizeof(geo),
                            nullptr, 0, &br, nullptr))
            if (mbrReadOnce(t, b.get(), lba)) { memcpy(out, b.get(), 512); return true; }
    }
    return false;
}

static bool mbrWriteSector(MbrTarget& t, const void* in, uint64_t lba)
{
    SectorBuf b;
    if (!b.get()) { t.errWrite = ERROR_NOT_ENOUGH_MEMORY; return false; }
    memcpy(b.get(), in, 512);

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        if (mbrWriteOnce(t, b.get(), lba)) return true;
        t.errWrite = GetLastError();
        if (attempt == 0)
        {
            // push the geometry, then try the identical write again
            DISK_GEOMETRY geo = {};
            DWORD br = 0;
            if (!DeviceIoControl(t.disk, IOCTL_DISK_GET_DRIVE_GEOMETRY, nullptr, 0,
                                 &geo, sizeof(geo), &br, nullptr))
                break;
            DeviceIoControl(t.disk, IOCTL_DISK_SET_DRIVE_GEOMETRY, &geo, sizeof(geo),
                            nullptr, 0, &br, nullptr);
            DeviceIoControl(t.disk, FSCTL_ALLOW_EXTENDED_DASD_IO, nullptr, 0,
                            nullptr, 0, &br, nullptr);
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
//  3. read LBA 0 first; only then decide where the stash can go.
//  the LBA is decided by what is already on the disk, not by a guess.
// ---------------------------------------------------------------------------
static bool mbrPrepare(MbrTarget& t)
{
    t.where(L"reading LBA 0");
    if (!t.open) return false;
    if (!mbrReadSector(t, t.original, 0))
    {
        t.where(L"reading LBA 0 (raw read refused)");
        return false;
    }

    // protective MBR on every GPT disk: first entry type 0xEE
    t.gpt = (t.original[450] == 0xEE);

    memcpy(t.patched, BOOT_SECTOR, 512);
    memcpy(t.patched + 440, t.original + 440, 70);   // signature + partition table
    return true;
}

// ---------------------------------------------------------------------------
//  4. stash: LBA 1 (MBR) or 34 (GPT), and if the disk refuses that sector, walk
//  forward a little. XP-era VDIs are small and a refused sector is usually a
//  geometry quirk rather than a real boundary, so trying a few costs nothing.
// ---------------------------------------------------------------------------
static bool mbrStash(MbrTarget& t)
{
    uint64_t first = mbrStashLba(t);
    t.lbaTries = 0;

    for (int i = 0; i < MBR_LBA_ATTEMPTS; ++i)
    {
        uint64_t lba = first + (uint64_t)i;
        t.where(L"writing the stash");
        if (!mbrWriteSector(t, t.original, lba)) { ++t.lbaTries; continue; }

        uint8_t check[512];
        t.where(L"verifying the stash");
        if (!mbrReadSector(t, check, lba)) { ++t.lbaTries; continue; }
        if (memcmp(check, t.original, 512) != 0) { ++t.lbaTries; continue; }

        t.lbaStash = (int)lba;
        return true;
    }
    t.errStash = t.errWrite ? t.errWrite : t.errRead;
    t.where(L"the stash could not be written or verified");
    return false;
}

// ---------------------------------------------------------------------------
//  5. the write, then read it back and compare
// ---------------------------------------------------------------------------
static bool mbrCommit(MbrTarget& t)
{
    // the sector reads the stash back from wherever it actually landed
    if (t.lbaStash > 0 && BOOT_STASH_OFF > 0)
    {
        uint64_t lba = (uint64_t)t.lbaStash;
        for (int i = 0; i < 8; ++i)
            t.patched[BOOT_STASH_OFF + i] = (uint8_t)((lba >> (8 * i)) & 0xFF);
    }

    t.where(L"writing LBA 0");
    if (!mbrWriteSector(t, t.patched, 0)) return false;

    uint8_t check[512];
    t.where(L"reading LBA 0 back");
    if (!mbrReadSector(t, check, 0)) return false;
    if (memcmp(check, t.patched, 512) != 0)
    {
        t.errVerify = ERROR_CRC;
        t.where(L"LBA 0 read back different from what was written");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
//  6. same bytes, on disk, next to the exe
// ---------------------------------------------------------------------------
static bool mbrBackupFile(const MbrTarget& t, const wchar_t* path)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    BOOL ok = WriteFile(h, t.original, 512, &put, nullptr);
    CloseHandle(h);
    return ok && put == 512;
}

static void mbrBackupPath(wchar_t* out, DWORD n)
{
    GetModuleFileNameW(nullptr, out, n);
    wchar_t* slash = wcsrchr(out, L'\\');
    if (slash) lstrcpynW(slash + 1, L"mbr_backup.bin", (int)(n - (slash + 1 - out)));
}

// ---------------------------------------------------------------------------
//  5. the way back: -restore puts the stash on LBA 0
// ---------------------------------------------------------------------------
static bool mbrRestore()
{
    MbrTarget t;
    if (!mbrOpen(t)) return false;
    if (!mbrPrepare(t)) return false;

    // the stash is at LBA 1/34, or a few sectors forward of that if the disk
    // refused those; try the same range the write used
    uint64_t first = mbrStashLba(t);
    for (int i = 0; i < MBR_LBA_ATTEMPTS; ++i)
    {
        uint8_t stash[512];
        if (!mbrReadSector(t, stash, first + (uint64_t)i)) continue;
        // a stash with no boot signature is not a stash
        if (stash[510] != 0x55 || stash[511] != 0xAA) continue;
        return mbrWriteSector(t, stash, 0) && mbrReadSector(t, stash, 0);
    }
    return false;
}

static void mbrClose(MbrTarget& t)
{
    if (t.vol  != INVALID_HANDLE_VALUE) { CloseHandle(t.vol);  t.vol  = INVALID_HANDLE_VALUE; }
    if (t.disk != INVALID_HANDLE_VALUE) { CloseHandle(t.disk); t.disk = INVALID_HANDLE_VALUE; }
    t.open = false;
}
