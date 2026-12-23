// Hardware check for DoC Recomp.exe (stop 76). Hard limits come from how the port is built: a 64-bit Windows 10 or
// later, a processor with AVX2 (the game is compiled with -msse4.1 -mavx, kzbridge.dll with /arch:AVX2), a Direct3D 11 graphics card
// (PCSX2's GS renders with D3D11), and room for the build. Below that only warnings: the port has been played on one
// PC (24 threads, 32 GB, an NVIDIA card), so smaller machines are untried rather than known to fail.
#include "hardware_check.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <intrin.h>

#include <cstring>
#include <cwchar>
#include <iterator>

namespace
{
    using hw::Item;
    using hw::Level;

    constexpr unsigned long long kGiB = 1024ull * 1024 * 1024;
    // The first build: toolchain about 0.5 GB unpacked plus its downloads, generated code 0.3 GB, and the build folder
    // 3.2 GB at its largest (0.1.4: a player with about 4 GB free ran out of space while compiling). 6 GB leaves room
    // for the shader cache and saves; the work files are deleted after the build.
    constexpr unsigned long long kBuildSpace = 6 * kGiB;

    std::wstring gib(unsigned long long bytes)
    {
        wchar_t b[32];
        swprintf(b, 32, L"%.1f GB", double(bytes) / double(kGiB));
        return b;
    }

    Item windowsItem()
    {
        Item it{L"Windows"};
        RTL_OSVERSIONINFOW v{sizeof(v)};
        using RtlGetVersionFn = LONG(WINAPI *)(RTL_OSVERSIONINFOW *);
        if (auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")))
            fn(&v);
        wchar_t b[64];
        swprintf(b, 64, L"%s, build %lu, 64-bit", v.dwBuildNumber >= 22000 ? L"Windows 11" : L"Windows 10",
                 v.dwBuildNumber);
        it.found = b;
        if (v.dwMajorVersion < 10)
        {
            it.found = L"older than Windows 10";
            it.level = Level::Fail;
            it.note = L"needs Windows 10 or 11 (64-bit)";
        }
        return it;
    }

    Item cpuItem()
    {
        Item it{L"Processor"};
        int r[4]{};
        char brand[49]{};
        __cpuid(r, 0x80000000);
        if (unsigned(r[0]) >= 0x80000004u)
            for (int i = 0; i < 3; ++i)
            {
                __cpuid(r, 0x80000002 + i);
                std::memcpy(brand + 16 * i, r, 16);
            }
        std::string name = brand;
        while (!name.empty() && name.front() == ' ')
            name.erase(name.begin());
        while (!name.empty() && name.back() == ' ')
            name.pop_back();
        if (name.empty())
            name = "unknown processor";

        __cpuid(r, 1);
        const bool sse41 = (r[2] >> 19) & 1;
        const bool osxsave = (r[2] >> 27) & 1;
        bool avx = (r[2] >> 28) & 1;
        if (avx && osxsave)
            avx = (_xgetbv(0) & 6) == 6; // Windows saves the AVX registers
        else
            avx = false;
        // Stop 79: kzvu and kzipu (kzbridge.dll) are compiled for AVX2, which MSVC pairs with FMA.
        bool avx2 = false;
        const bool fma = (r[2] >> 12) & 1;
        __cpuid(r, 0);
        if (avx && fma && r[0] >= 7)
        {
            __cpuidex(r, 7, 0);
            avx2 = (r[1] >> 5) & 1;
        }
        const DWORD threads = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);

        it.found = std::wstring(name.begin(), name.end()) + L", " + std::to_wstring(threads) + L" threads";
        if (sse41)
            it.found += L", SSE4.1";
        if (avx2)
            it.found += L", AVX2";
        else if (avx)
            it.found += L", AVX";
        if (!sse41 || !avx2)
        {
            it.level = Level::Fail;
            it.note = L"the port needs a processor with AVX2 (most made since 2013)";
        }
        else if (threads < 4)
        {
            it.level = Level::Warn;
            it.note = L"fewer than 4 threads: the game runs its own threads beside the graphics, so expect slowdowns";
        }
        return it;
    }

    Item memoryItem()
    {
        Item it{L"Memory"};
        MEMORYSTATUSEX m{sizeof(m)};
        GlobalMemoryStatusEx(&m);
        it.found = gib(m.ullTotalPhys);
        if (m.ullTotalPhys < 6 * kGiB) // "8 GB" machines report a little under 8
        {
            it.level = Level::Warn;
            it.note = L"less than 8 GB: untried, the build and the game may be slow";
        }
        return it;
    }

    Item gpuItem()
    {
        Item it{L"Graphics"};
        const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
                                          D3D_FEATURE_LEVEL_10_0};
        // The card the game draws on with its GPU setting at auto: the first one in Windows' high-performance order (the
        // game's GS, D3D::GetAutoAdapter), not adapter 0, which on a laptop is the built-in one (0.1.4 logs named an
        // Intel UHD while the game ran on the GeForce).
        IDXGIAdapter1 *pick = nullptr;
        IDXGIFactory6 *f6 = nullptr;
        if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory6), reinterpret_cast<void **>(&f6))))
        {
            for (UINT i = 0; !pick; ++i)
            {
                IDXGIAdapter1 *a = nullptr;
                if (FAILED(f6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1),
                                                          reinterpret_cast<void **>(&a))))
                    break;
                DXGI_ADAPTER_DESC1 d{};
                if (SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                    pick = a;
                else
                    a->Release();
            }
            f6->Release();
        }
        const D3D_DRIVER_TYPE type = pick ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE;
        ID3D11Device *dev = nullptr;
        D3D_FEATURE_LEVEL got{};
        HRESULT hr = D3D11CreateDevice(pick, type, nullptr, 0, want, UINT(std::size(want)), D3D11_SDK_VERSION, &dev,
                                       &got, nullptr);
        if (hr == E_INVALIDARG) // Windows without 11_1 support refuses the whole list
            hr = D3D11CreateDevice(pick, type, nullptr, 0, want + 1, UINT(std::size(want) - 1), D3D11_SDK_VERSION, &dev,
                                   &got, nullptr);
        if (pick)
            pick->Release();
        if (FAILED(hr) || !dev)
        {
            it.found = L"no Direct3D 11 graphics card";
            it.level = Level::Fail;
            it.note = L"the port draws with Direct3D 11; update the graphics driver";
            return it;
        }
        DXGI_ADAPTER_DESC desc{};
        IDXGIDevice *dx = nullptr;
        if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dx))))
        {
            IDXGIAdapter *a = nullptr;
            if (SUCCEEDED(dx->GetAdapter(&a)))
            {
                a->GetDesc(&desc);
                a->Release();
            }
            dx->Release();
        }
        dev->Release();

        const wchar_t *fl = got >= D3D_FEATURE_LEVEL_11_1 ? L"11.1" : got >= D3D_FEATURE_LEVEL_11_0 ? L"11.0"
                            : got >= D3D_FEATURE_LEVEL_10_1 ? L"10.1" : L"10.0";
        it.found = std::wstring(desc.Description) + L", " + gib(desc.DedicatedVideoMemory) + L", Direct3D " + fl;
        if (desc.VendorId == 0x1414) // Microsoft Basic Render Driver: no real driver installed
        {
            it.level = Level::Fail;
            it.note = L"only Windows' basic display driver is installed; install the graphics card's driver";
        }
        else if (got < D3D_FEATURE_LEVEL_11_0)
        {
            it.level = Level::Warn;
            it.note = L"an older card (below Direct3D 11.0): untried, it may not draw everything";
        }
        else if (desc.DedicatedVideoMemory < 2 * kGiB)
        {
            it.level = Level::Warn;
            it.note = L"less than 2 GB of graphics memory (or a built-in card): keep the resolution scale low";
        }
        return it;
    }

    Item diskItem(const std::filesystem::path &dir)
    {
        Item it{L"Free space"};
        ULARGE_INTEGER freeBytes{};
        if (!GetDiskFreeSpaceExW(dir.c_str(), &freeBytes, nullptr, nullptr))
        {
            it.found = L"unknown";
            return it;
        }
        it.found = gib(freeBytes.QuadPart) + L" free";
        if (freeBytes.QuadPart < kBuildSpace)
        {
            it.level = Level::Fail;
            it.note = L"the first build needs about " + gib(kBuildSpace) + L" free on this drive";
        }
        return it;
    }
}

namespace hw
{
    std::vector<Item> check(const std::filesystem::path &freeSpaceFor, bool needBuildSpace)
    {
        std::vector<Item> items{windowsItem(), cpuItem(), memoryItem(), gpuItem()};
        if (needBuildSpace)
            items.push_back(diskItem(freeSpaceFor));
        return items;
    }

    Level worst(const std::vector<Item> &items)
    {
        Level w = Level::Ok;
        for (const auto &i : items)
            if (i.level > w)
                w = i.level;
        return w;
    }

    std::wstring report(const std::vector<Item> &items)
    {
        std::wstring s;
        for (const auto &i : items)
        {
            s += i.level == Level::Ok ? L"OK       " : i.level == Level::Warn ? L"WARNING  " : L"PROBLEM  ";
            s += i.what + L": " + i.found + L"\n";
            if (!i.note.empty())
                s += L"         " + i.note + L"\n";
        }
        return s;
    }
}
