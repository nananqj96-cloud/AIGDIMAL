// ============================================================================
//  src/vmcheck.h -- is this a virtual machine?
//
//  Six independent tests. Two hits are required, and the CPUID hypervisor bit
//  counts as one on its own evidence only, so a machine cannot pass by
//  accident. A false negative (a VM scored as real) costs nothing: the program
//  exits. A false positive (a real PC scored as virtual) is the only failure
//  that matters, which is why no single string match is enough.
// ============================================================================
#pragma once

#include <windows.h>
#include <winioctl.h>
#include <intrin.h>
#include <cstdio>
#include <cstring>

struct VmReport
{
    int  hits = 0;
    bool hypervisorBit = false;
    bool firmware = false;
    bool devices = false;
    bool registry = false;
    bool timing = false;
    bool services = false;
    wchar_t evidence[6][128] = {};
    int evidenceCount = 0;

    void add(const wchar_t* why)
    {
        if (evidenceCount < 6) lstrcpynW(evidence[evidenceCount++], why, 128);
        ++hits;
    }
};

// ---------------------------------------------------------------------------
//  1. CPUID hypervisor present bit
// ---------------------------------------------------------------------------
static bool vmCpuid()
{
    int regs[4] = {};
    __cpuid(regs, 1);
    return (regs[2] & (1 << 31)) != 0;
}

// ---------------------------------------------------------------------------
//  2. firmware tables: BIOS vendor, system manufacturer, product name
// ---------------------------------------------------------------------------
static bool vmFirmware(VmReport& r)
{
    static const wchar_t* needles[] = {
        L"VBOX", L"VIRTUALBOX", L"VMWARE", L"QEMU", L"KVM", L"XEN",
        L"HYPER-V", L"VIRTUAL MACHINE", L"PARALLELS", L"BOCHS",
    };
    static const wchar_t* tables[] = {
        L"HARDWARE\\DESCRIPTION\\System\\BIOS",
        L"HARDWARE\\DESCRIPTION\\System",
    };
    static const wchar_t* keys[] = {
        L"SystemManufacturer", L"SystemProductName", L"BIOSVendor", L"BaseBoardManufacturer",
    };
    for (const wchar_t* table : tables)
        for (const wchar_t* key : keys)
        {
            wchar_t buf[256] = {};
            DWORD cb = sizeof(buf) - 2;
            if (RegGetValueW(HKEY_LOCAL_MACHINE, table, key, RRF_RT_REG_SZ,
                             nullptr, buf, &cb) != ERROR_SUCCESS)
                continue;
            CharUpperW(buf);
            for (const wchar_t* n : needles)
                if (wcsstr(buf, n))
                {
                    wchar_t ev[128];
                    wsprintfW(ev, L"%s = %s", key, buf);
                    r.add(ev);
                    return true;
                }
        }
    return false;
}

// ---------------------------------------------------------------------------
//  3. device model strings: disk, GPU, NIC. These come from the driver stack,
//  so masking SMBIOS does not hide them.
// ---------------------------------------------------------------------------
static bool vmDevices(VmReport& r)
{
    static const wchar_t* needles[] = {
        L"VBOX", L"VMWARE", L"VIRTUAL", L"QEMU", L"HYPER-V", L"XEN", L"BOCHS",
        L"PARALLELS", L"VIRTIO", L"BASIC DISPLAY", L"STANDARD VGA",
    };

    // disk: read the model string straight off the device
    HANDLE h = CreateFileW(L"\\\\.\\PhysicalDrive0", 0,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE)
    {
        STORAGE_PROPERTY_QUERY q = {};
        q.PropertyId = StorageDeviceProperty;
        q.QueryType  = PropertyStandardQuery;
        BYTE buf[1024] = {};
        DWORD got = 0;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q),
                            buf, sizeof(buf), &got, nullptr))
        {
            auto* d = (STORAGE_DEVICE_DESCRIPTOR*)buf;
            const char* s = d->ProductIdOffset ? (const char*)(buf + d->ProductIdOffset) : nullptr;
            wchar_t w[256] = {};
            if (s && *s)
            {
                MultiByteToWideChar(CP_ACP, 0, s, -1, w, 256);
                CharUpperW(w);
                for (const wchar_t* n : needles)
                    if (wcsstr(w, n))
                    {
                        wchar_t ev[128];
                        wsprintfW(ev, L"disk = %s", w);
                        r.add(ev);
                        CloseHandle(h);
                        return true;
                    }
            }
        }
        CloseHandle(h);
    }

    // GPU: the display adapter description
    DISPLAY_DEVICEW dd = {};
    dd.cb = sizeof(dd);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i)
    {
        wchar_t w[256];
        lstrcpynW(w, dd.DeviceString, 256);
        CharUpperW(w);
        for (const wchar_t* n : needles)
            if (wcsstr(w, n))
            {
                wchar_t ev[128];
                wsprintfW(ev, L"gpu = %s", w);
                r.add(ev);
                return true;
            }
        dd.cb = sizeof(dd);
    }

    // NIC: the first adapter's description
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}",
                      0, KEY_READ, &k) == ERROR_SUCCESS)
    {
        wchar_t sub[64];
        for (DWORD i = 0; RegEnumKeyW(k, i, sub, 64) == ERROR_SUCCESS; ++i)
        {
            wchar_t w[256] = {};
            DWORD cb = sizeof(w) - 2;
            if (RegGetValueW(k, sub, L"DriverDesc", RRF_RT_REG_SZ, nullptr, w, &cb) != ERROR_SUCCESS)
                continue;
            CharUpperW(w);
            for (const wchar_t* n : needles)
                if (wcsstr(w, n))
                {
                    wchar_t ev[128];
                    wsprintfW(ev, L"nic = %s", w);
                    r.add(ev);
                    RegCloseKey(k);
                    return true;
                }
        }
        RegCloseKey(k);
    }
    return false;
}

// ---------------------------------------------------------------------------
//  4. hypervisor registry keys / services
// ---------------------------------------------------------------------------
static bool vmRegistry(VmReport& r)
{
    static const wchar_t* keys[] = {
        L"SOFTWARE\\Oracle\\VirtualBox Guest Additions",
        L"SOFTWARE\\VMware, Inc.\\VMware Tools",
        L"SOFTWARE\\Microsoft\\Virtual Machine\\Guest\\Parameters",
        L"SYSTEM\\CurrentControlSet\\Services\\VBoxGuest",
        L"SYSTEM\\CurrentControlSet\\Services\\vmci",
        L"SYSTEM\\CurrentControlSet\\Services\\vmmouse",
        L"SYSTEM\\CurrentControlSet\\Services\\VBoxMouse",
        L"SYSTEM\\CurrentControlSet\\Services\\qemu-ga",
    };
    for (const wchar_t* k : keys)
    {
        HKEY h = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &h) == ERROR_SUCCESS)
        {
            RegCloseKey(h);
            r.add(k);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
//  5. timing: CPUID costs far more under a hypervisor than on bare metal
// ---------------------------------------------------------------------------
static bool vmTiming(VmReport& r)
{
    int regs[4];
    LARGE_INTEGER a, b;
    long long total = 0;
    for (int i = 0; i < 64; ++i)
    {
        QueryPerformanceCounter(&a);
        __cpuid(regs, 0);
        QueryPerformanceCounter(&b);
        total += b.QuadPart - a.QuadPart;
    }
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    double us = (double)(total / 64) * 1e6 / (double)f.QuadPart;
    if (us > 1.0)   // bare metal is well under half a microsecond
    {
        wchar_t ev[128];
        wsprintfW(ev, L"cpuid = %.2f us", us);
        r.add(ev);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
//  6. guest service names in a running process list is out of scope; instead
//  look for the hypervisor's own driver files, which the installers drop
// ---------------------------------------------------------------------------
static bool vmServices(VmReport& r)
{
    static const wchar_t* files[] = {
        L"C:\\Windows\\System32\\drivers\\VBoxGuest.sys",
        L"C:\\Windows\\System32\\drivers\\vmhgfs.sys",
        L"C:\\Windows\\System32\\drivers\\vmmouse.sys",
        L"C:\\Windows\\System32\\drivers\\vmci.sys",
        L"C:\\Windows\\System32\\drivers\\vioscsi.sys",
        L"C:\\Windows\\System32\\vboxservice.exe",
    };
    for (const wchar_t* f : files)
    {
        DWORD attr = GetFileAttributesW(f);
        if (attr != INVALID_FILE_ATTRIBUTES)
        {
            r.add(f);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
static bool vmDetect(VmReport& r)
{
    r.hypervisorBit = vmCpuid();
    if (r.hypervisorBit) r.add(L"cpuid hypervisor present bit");
    r.firmware  = vmFirmware(r);
    r.devices   = vmDevices(r);
    r.registry  = vmRegistry(r);
    r.timing    = vmTiming(r);
    r.services  = vmServices(r);
    return r.hits >= 2;
}
