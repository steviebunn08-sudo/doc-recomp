// Ours (doc-recomp): copied from PS2Recomp-Fixer (She39, GPL-3.0), see README.md. "dod" / "DoD" / DOD_* here mean
// Fixer's reference game, Shin Onimusha: Dawn of Dreams, not Dirge of Cerberus; comments about "DoD" describe that game.
// [DoD] PCSX2's GS as the image source (dod_pcsx2_gs.h). Adapted from the Urban Reign port's gs_pcsx2_backend.cpp
// (github.com/thiagordsfx/urban-reign-recomp, GPL-3.0): same DLL interface and child window; here the raw GIF is
// taken per path where the runtime submits it (PS2Memory::submitGifPacket) instead of through a raster back end, so
// the generated code's headers stay unchanged.
#include "dod_pcsx2_gs.h"
#include "ps2_gs_pacing.h"

#include "runtime/ps2_memory.h"

#include <algorithm>
#include <cmath>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cfloat>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <emmintrin.h>
#include <xmmintrin.h>

#if defined(_WIN32)
#include "pcsx2gs_api.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#define DOD_HAS_PCSX2_GS 1
#endif

#if DOD_HAS_PCSX2_GS
#include "dod_cg_cadence.h"

extern std::atomic<uint64_t> g_ps2tkClockDiag[8]; // patch 0065 (ps2xIOP iop_emulator.cpp)
extern std::atomic<int> g_ps2tkRpcLogFields;
extern std::atomic<uint64_t> g_ps2tkGsBackpressureNs; // PS2Recomp patch 0071 (EeScheduler.cpp): full-queue waits
#endif

extern "C" void ps2_ipu_report(void); // ipu/ps2_ipu.c
extern std::atomic<uint64_t> g_dodIopEeCyclesTotal; // ps2_runtime.cpp

namespace dodpcsx2
{
    namespace
    {
        thread_local int t_suppress = 0;
    }

    SuppressRaw::SuppressRaw() { ++t_suppress; }
    SuppressRaw::~SuppressRaw() { --t_suppress; }
    bool rawSuppressed() { return t_suppress != 0; }
}

void ps2tkDofSet(int dof, int strength, bool glow); // stops 51 and 64, below
int ps2tkDof();
int ps2tkDofStrength();
bool ps2tkGlow();
void ps2tkKbmHostTick(void *childHwnd); // usb_hid_host.cpp (stop 52)
void ps2tkPromptsTick();                 // button_prompts.cpp (stop 57)
void ps2tkReplayField(uint64_t field, int(__cdecl *grab)(uint32_t, uint32_t *, uint32_t, uint32_t *, uint32_t *)); // bug_replay.cpp (stop 68)

#if DOD_HAS_PCSX2_GS

// Inside dodpcsx2 so that these names cannot meet another file's in a unity build.
namespace dodpcsx2
{
namespace
{
    using GifPathFn = void(__cdecl *)(uint32_t path, const uint8_t *data, uint32_t qwc);
    using HdCgFn = void(__cdecl *)(const void*, uint32_t);
    std::atomic<HdCgFn> g_hdCg{nullptr};
    // Ours (stop 46, HD movies): pcsx2gs_doc_hd_movie_v1 (patches/pcsx2gs/0003).
    using HdMovieFn = int(__cdecl *)(const void *pixels, uint32_t w, uint32_t h, uint32_t fbp, uint32_t fbw, uint32_t lines,
                                     uint32_t which);
    std::atomic<HdMovieFn> g_hdMovie{nullptr};
    using MovieHalfFn = void(__cdecl *)(uint32_t which);
    std::atomic<MovieHalfFn> g_movieHalf{nullptr};
    // Ours (stop 47, widescreen): pcsx2gs_set_aspect (Fixer's Bridge): 0 = 4:3, 1 = 16:9, read at every present.
    using SetAspectFn = void(__cdecl *)(uint32_t mode);
    std::atomic<SetAspectFn> g_setAspect{nullptr};
    using OsdBannerFn = void(__cdecl *)(const char *segments); // ours (stop 49, patches/pcsx2gs/0005)
    std::atomic<OsdBannerFn> g_osdBanner{nullptr};
    using PrefetchSceneFn = void(__cdecl *)(uint32_t scene);
    // Ours (stop 68): pcsx2gs_doc_replay_grab (patches/pcsx2gs/0016), the bug-report replay's pictures (bug_replay.cpp).
    using ReplayGrabFn = int(__cdecl *)(uint32_t height, uint32_t *pixels, uint32_t capacity, uint32_t *width,
                                        uint32_t *heightOut);
    std::atomic<ReplayGrabFn> g_replayGrab{nullptr};
    // Ours (stop 70): pcsx2gs_doc_menu_chars (patches/pcsx2gs/0018), the bug report's text box.
    std::atomic<Pcsx2GsMenuCharsFn> g_menuChars{nullptr};

    const Pcsx2GsApi *g_api = nullptr;
    GifPathFn g_gifPath = nullptr;
    std::atomic<PrefetchSceneFn> g_prefetchScene{nullptr}; // [DoD] optional export (HD room prefetch)
    HWND g_parent = nullptr;
    HWND g_child = nullptr;
    std::atomic<bool> g_active{false};
    std::atomic<uint32_t> g_clientWidth{0u};
    std::atomic<uint32_t> g_clientHeight{0u};
    std::atomic<uint64_t> g_presents{0u};
    std::atomic<uint64_t> g_queuedVsyncs{0u};
    // Ours (stop 45): XYOFFSET writes with OFY x.5 seen by the field-offset walker (DOD_GS_FIELD_OFFSET=fix or count),
    // logged every 300 fields as "[gs-field] ... half-line offsets".
    std::atomic<uint64_t> g_halfLineOffsets{0u};
    // Ours (stop 45): requestFieldShots (F8 with PS2TK_FIELD_KEY); guarded by g_snapshotMutex.
    std::string g_keyShotsDir;
    uint64_t g_keyShotsCount = 0u, g_keyShotsFirst = 0u;
    // Ours (stop 45): the clock counters (patch 0065) as they were when each field's vsync was queued (game thread),
    // printed with the field in the F8 window; indexed by field number.
    constexpr size_t kClockRing = 64u;
    uint64_t g_clockRing[kClockRing][8] = {};

    std::string g_renderer = "pcsx2";
    int g_scale = 1;
    int g_vsync = 2;
    std::string g_options;

    // Game-thread state.
    bool g_open = false;
    bool g_failed = false;
    uint32_t g_width = 0u, g_height = 0u;
    uint64_t g_gifBytes[4] = {};
    std::thread::id g_gsThread{};
    bool g_wrongThreadLogged = false;

    std::mutex g_snapshotMutex;
    std::string g_snapshotPath;

    // [DoD] requestLineCapture: a burst of GS output snapshots (every kBurstStep-th field, kBurstShots of them; light:
    // one) and the GS's dump of the next frames (pcsx2gs_dod_capture: draw table, PNG images; a DLL with only
    // pcsx2gs_dod_dump_now: per-draw info and BMP images; nothing with a DLL that lacks both).
    using DumpNowFn = void(__cdecl *)(const char *dir, uint32_t frames);
    std::atomic<DumpNowFn> g_dumpNow{nullptr};
    std::atomic<Pcsx2GsDodCaptureFn> g_dodCapture{nullptr};
    constexpr uint64_t kBurstStep = 3u, kBurstShots = 10u;
    std::string g_burstDir;      // under g_snapshotMutex
    uint64_t g_burstFirst = 0u;  // 0: starts at the next vsync
    uint64_t g_burstLast = 0u;
    uint64_t g_burstShots = kBurstShots;
    const char *g_burstExt = ".bmp";
    std::atomic<uint32_t> g_lastScene{0xFFFFu};

    std::filesystem::path exeDirectory()
    {
        wchar_t path[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        return length ? std::filesystem::path(path).parent_path() : std::filesystem::current_path();
    }

    std::string utf8(const std::filesystem::path &path)
    {
        const std::u8string text = path.u8string();
        return std::string(reinterpret_cast<const char *>(text.data()), text.size());
    }

    // The child window only shows the GS output: mouse input goes through to the game window.
    LRESULT CALLBACK ChildProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        switch (msg)
        {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_ERASEBKGND:
            return 1;
        default:
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
    }

    // gif/vsync/reset/readFifo come from one thread (the game thread); a call from elsewhere is logged once. The DLL
    // itself is called from that thread, or with the GS thread (below) only from the GS thread.
    bool onGsThread()
    {
        const std::thread::id self = std::this_thread::get_id();
        if (g_gsThread == std::thread::id{})
            g_gsThread = self;
        if (g_gsThread == self)
            return true;
        if (!g_wrongThreadLogged)
        {
            g_wrongThreadLogged = true;
            std::fprintf(stderr, "[pcsx2-gs] call from a second thread ignored (the GS is single-threaded)\n");
        }
        return false;
    }

    // Opened on the game thread at its first command, as the Urban port does: the main thread (which owns the window
    // and pumps its messages) stays free while DXGI creates the swap chain.
    bool ensureOpen()
    {
        if (g_open)
            return true;
        if (g_failed || !g_api || !g_child)
            return false;
        const std::filesystem::path dir = exeDirectory();
        const std::string resources = utf8(dir / "resources");
        // [DoD] DOD_GS_CACHE_DIR (tests): another shader cache folder, so that test runs side by side do not write
        // the same cache files.
        const char *cacheEnv = std::getenv("DOD_GS_CACHE_DIR");
        const std::filesystem::path cacheDir = cacheEnv && *cacheEnv ? std::filesystem::path(cacheEnv) : dir / "shadercache_pcsx2";
        std::error_code ec;
        std::filesystem::create_directories(cacheDir, ec);
        const std::string cache = utf8(cacheDir);
        g_width = g_clientWidth.load();
        g_height = g_clientHeight.load();
        Pcsx2GsOpenParams params{};
        params.hwnd = g_child;
        params.width = g_width;
        params.height = g_height;
        params.scale = static_cast<float>(std::clamp(g_scale, 1, 8));
        params.resources = resources.c_str();
        params.cache = cache.c_str();
        params.vsync = static_cast<uint32_t>(std::clamp(g_vsync, 0, 2));
        params.stretch = 0u; // the game's 4:3, as the launcher promises
        params.options = g_options.c_str();
        g_open = g_api->open(&params) != 0;
        g_failed = !g_open;
        if (g_failed)
            std::fprintf(stderr, "[pcsx2-gs] the GS failed to open; nothing will be drawn\n");
        return g_open;
    }
}
}

HMONITOR ps2tkChosenMonitor(); // launcher.cpp (stop 48)
bool ps2tkWidescreenOn();      // widescreen.cpp (stop 47)

namespace dodpcsx2
{
    // Ours (stop 47): the window the game asks for (requestDisplay), applied once in attach().
    uint32_t g_wantWidth = 0u, g_wantHeight = 0u;
    int g_displayMode = 0; // 0 window, 1 borderless fullscreen, 2 exclusive fullscreen

    // Main thread, before the child window: a client area of g_wantWidth x g_wantHeight centred on the window's monitor
    // (shrunk to fit its work area, keeping the shape), or the whole monitor without borders for fullscreen.
    void placeWindow()
    {
        // The screen chosen in the launcher (PS2TK_MONITOR, stop 48), else the one the window is on.
        const HMONITOR chosen = ps2tkChosenMonitor();
        const HMONITOR monitor = chosen ? chosen : MonitorFromWindow(g_parent, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(monitor, &info))
            return;
        if (g_displayMode != 0)
        {
            const RECT &m = info.rcMonitor;
            LONG_PTR style = GetWindowLongPtrW(g_parent, GWL_STYLE);
            style = (style & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW)) | WS_POPUP;
            SetWindowLongPtrW(g_parent, GWL_STYLE, style);
            // Stop 48: one line taller than the monitor. The game window is an OpenGL window that still presents
            // (black, plus the debug UI) under the GS child window; covering the monitor exactly, with focus, the
            // driver flips it straight to the screen and the child is no longer composited (black screen). Exclusive
            // too: DXGI refuses exclusive fullscreen for the GS's child-window swap chain (0x887A0001), so Fixer's
            // exclusive_fullscreen falls back to this borderless window.
            // The extra line goes over an edge with no other screen behind it (else it shows there: the playtester's
            // TV sits above the main screen), bottom first, then top, right, left.
            RECT r = m;
            auto free = [](RECT strip) { return MonitorFromRect(&strip, MONITOR_DEFAULTTONULL) == nullptr; };
            const char *edge = "bottom";
            if (free(RECT{m.left, m.bottom, m.right, m.bottom + 1}))
                r.bottom += 1;
            else if (free(RECT{m.left, m.top - 1, m.right, m.top}))
                r.top -= 1, edge = "top";
            else if (free(RECT{m.right, m.top, m.right + 1, m.bottom}))
                r.right += 1, edge = "right";
            else if (free(RECT{m.left - 1, m.top, m.left, m.bottom}))
                r.left -= 1, edge = "left";
            else
                r.bottom += 1, edge = "bottom (no free edge: one line shows on the next screen)";
            // Twice: moving onto a screen with another scaling (the playtester's TV 250%, main screen 125%) can make
            // Windows or GLFW resize the window on the way (WM_DPICHANGED).
            for (int pass = 0; pass < 2; ++pass)
                SetWindowPos(g_parent, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                             SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            RECT got{};
            GetWindowRect(g_parent, &got);
            std::fprintf(stderr, "[display] %s fullscreen %ldx%ld, extra line at the %s; window %ld,%ld %ldx%ld\n",
                         g_displayMode == 2 ? "exclusive" : "borderless", m.right - m.left, m.bottom - m.top, edge,
                         got.left, got.top, got.right - got.left, got.bottom - got.top);
            return;
        }
        if (g_wantWidth == 0u || g_wantHeight == 0u)
            return;
        const LONG_PTR style = GetWindowLongPtrW(g_parent, GWL_STYLE);
        const LONG_PTR exStyle = GetWindowLongPtrW(g_parent, GWL_EXSTYLE);
        const RECT &work = info.rcWork;
        double w = g_wantWidth, h = g_wantHeight;
        RECT frame{0, 0, 0, 0};
        AdjustWindowRectEx(&frame, static_cast<DWORD>(style), FALSE, static_cast<DWORD>(exStyle));
        const double maxW = (work.right - work.left) - (frame.right - frame.left);
        const double maxH = (work.bottom - work.top) - (frame.bottom - frame.top);
        const double fit = std::min({1.0, maxW / w, maxH / h});
        w = std::floor(w * fit);
        h = std::floor(h * fit);
        RECT r{0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};
        AdjustWindowRectEx(&r, static_cast<DWORD>(style), FALSE, static_cast<DWORD>(exStyle));
        const LONG outerW = r.right - r.left, outerH = r.bottom - r.top;
        const LONG x = work.left + ((work.right - work.left) - outerW) / 2;
        const LONG y = work.top + ((work.bottom - work.top) - outerH) / 2;
        SetWindowPos(g_parent, nullptr, x, y, outerW, outerH, SWP_NOZORDER | SWP_NOACTIVATE);
        std::fprintf(stderr, "[display] window %ux%u asked, %.0fx%.0f given%s\n", g_wantWidth, g_wantHeight, w, h,
                     fit < 1.0 ? " (shrunk to fit the screen; use fullscreen for this size)" : "");
    }

    void configure(const char *renderer, int scale, int vsync, const char *options)
    {
        if (renderer && *renderer)
        {
            g_renderer = renderer;
            std::transform(g_renderer.begin(), g_renderer.end(), g_renderer.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        }
        g_scale = scale;
        g_vsync = vsync;
        g_options = options ? options : "";
    }

    void requestDisplay(uint32_t width, uint32_t height, int mode)
    {
        g_wantWidth = width;
        g_wantHeight = height;
        g_displayMode = mode;
    }

    // Ours (stop 66): F11 / Alt+Enter and the Insert menu's Display switch fullscreen and window while playing.
    std::atomic<int> g_displayRequest{-1};   // asked for (any thread), -1 = nothing
    std::atomic<int> g_displayNow{-1};       // the mode in use, -1 before attach
    int g_fullscreenMode = 1;                // what fullscreen means this run (exclusive stays exclusive)
    LONG_PTR g_windowStyle = 0;              // the window as it was before fullscreen (0 = never a window yet)
    RECT g_windowRect{};

    void switchDisplay(int mode)
    {
        g_displayRequest.store(mode == 0 ? 0 : 1, std::memory_order_release);
    }

    int displayMode()
    {
        const int asked = g_displayRequest.load(std::memory_order_acquire);
        if (asked >= 0)
            return asked == 0 ? 0 : g_fullscreenMode;
        const int now = g_displayNow.load(std::memory_order_acquire);
        return now >= 0 ? now : g_displayMode;
    }

    // Main thread (hostTick): applies a switch asked for with switchDisplay.
    void applyDisplaySwitch()
    {
        int asked = g_displayRequest.exchange(-1, std::memory_order_acq_rel);
        if (asked < 0 || !g_parent)
            return;
        asked = asked == 0 ? 0 : g_fullscreenMode;
        if ((asked != 0) == (g_displayMode != 0))
            return;
        if (asked != 0)
        {
            g_windowStyle = GetWindowLongPtrW(g_parent, GWL_STYLE);
            GetWindowRect(g_parent, &g_windowRect);
            g_displayMode = asked;
            placeWindow();
        }
        else
        {
            g_displayMode = 0;
            const bool had = g_windowStyle != 0;
            LONG_PTR style = had ? g_windowStyle
                                 : ((GetWindowLongPtrW(g_parent, GWL_STYLE) & ~static_cast<LONG_PTR>(WS_POPUP)) |
                                    WS_OVERLAPPEDWINDOW);
            SetWindowLongPtrW(g_parent, GWL_STYLE, style | WS_CLIPCHILDREN);
            if (had)
                SetWindowPos(g_parent, HWND_NOTOPMOST, g_windowRect.left, g_windowRect.top,
                             g_windowRect.right - g_windowRect.left, g_windowRect.bottom - g_windowRect.top,
                             SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            else
            {
                // Started fullscreen: a window three quarters of the screen's height, the picture's shape, centred.
                SetWindowPos(g_parent, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
                if (g_wantWidth == 0u || g_wantHeight == 0u)
                {
                    MONITORINFO info{};
                    info.cbSize = sizeof(info);
                    GetMonitorInfoW(MonitorFromWindow(g_parent, MONITOR_DEFAULTTOPRIMARY), &info);
                    g_wantHeight = static_cast<uint32_t>((info.rcWork.bottom - info.rcWork.top) * 3 / 4);
                    g_wantWidth = ::ps2tkWidescreenOn() ? (g_wantHeight * 16u + 8u) / 9u : g_wantHeight * 4u / 3u;
                }
                placeWindow();
            }
        }
        g_displayNow.store(g_displayMode, std::memory_order_release);
        RECT got{};
        GetWindowRect(g_parent, &got);
        std::fprintf(stderr, "[display] switched to %s; window %ld,%ld %ldx%ld\n",
                     g_displayMode == 0 ? "a window" : g_displayMode == 2 ? "exclusive fullscreen" : "borderless fullscreen",
                     got.left, got.top, got.right - got.left, got.bottom - got.top);
    }

    bool attach(void *parentHwnd)
    {
        if (g_child || !parentHwnd)
            return g_child != nullptr;
        if (g_renderer != "pcsx2")
        {
            std::fprintf(stderr, "[pcsx2-gs] renderer=%s: using the CPU raster\n", g_renderer.c_str());
            return false;
        }
        const std::filesystem::path dll = exeDirectory() / "pcsx2gs.dll";
        HMODULE module = LoadLibraryW(dll.c_str());
        if (!module)
        {
            std::fprintf(stderr, "[pcsx2-gs] %s did not load (error %lu); using the CPU raster\n", utf8(dll).c_str(),
                         GetLastError());
            return false;
        }
        const auto getApi = reinterpret_cast<Pcsx2GsGetApiFn>(GetProcAddress(module, "pcsx2gs_get_api"));
        g_api = getApi ? getApi(PCSX2GS_API_VERSION) : nullptr;
        g_gifPath = reinterpret_cast<GifPathFn>(GetProcAddress(module, "pcsx2gs_gif_path"));
        g_hdCg.store(reinterpret_cast<HdCgFn>(GetProcAddress(module, "pcsx2gs_dod_hd_cg_v1")), std::memory_order_release);
        g_hdMovie.store(reinterpret_cast<HdMovieFn>(GetProcAddress(module, "pcsx2gs_doc_hd_movie_v1")), std::memory_order_release);
        g_movieHalf.store(reinterpret_cast<MovieHalfFn>(GetProcAddress(module, "pcsx2gs_doc_movie_half")), std::memory_order_release);
        g_setAspect.store(reinterpret_cast<SetAspectFn>(GetProcAddress(module, "pcsx2gs_set_aspect")), std::memory_order_release);
        g_osdBanner.store(reinterpret_cast<OsdBannerFn>(GetProcAddress(module, "pcsx2gs_doc_osd_banner")), std::memory_order_release);
        g_replayGrab.store(reinterpret_cast<ReplayGrabFn>(GetProcAddress(module, "pcsx2gs_doc_replay_grab")), std::memory_order_release);
        g_menuChars.store(reinterpret_cast<Pcsx2GsMenuCharsFn>(GetProcAddress(module, "pcsx2gs_doc_menu_chars")), std::memory_order_release);
        g_prefetchScene.store(reinterpret_cast<PrefetchSceneFn>(GetProcAddress(module, "pcsx2gs_dod_prefetch_scene")),
                              std::memory_order_release);
        g_dumpNow.store(reinterpret_cast<DumpNowFn>(GetProcAddress(module, "pcsx2gs_dod_dump_now")),
                        std::memory_order_release);
        g_dodCapture.store(reinterpret_cast<Pcsx2GsDodCaptureFn>(GetProcAddress(module, "pcsx2gs_dod_capture")),
                           std::memory_order_release);
        ::ps2tkDofSet(::ps2tkDof(), ::ps2tkDofStrength(), ::ps2tkGlow()); // stops 51 and 64: the starting choice
        if (!g_api || !g_gifPath)
        {
            std::fprintf(stderr, "[pcsx2-gs] pcsx2gs.dll lacks pcsx2gs_get_api v%u / pcsx2gs_gif_path; using the CPU raster\n",
                         PCSX2GS_API_VERSION);
            g_api = nullptr;
            return false;
        }
        g_parent = static_cast<HWND>(parentHwnd);
        // The game window must not paint over its child (GLFW sets WS_CLIPCHILDREN; made sure here).
        SetWindowLongPtrW(g_parent, GWL_STYLE, GetWindowLongPtrW(g_parent, GWL_STYLE) | WS_CLIPCHILDREN);
        if (g_displayMode != 0)
            g_fullscreenMode = g_displayMode; // stop 66: F11 goes back to this
        placeWindow();
        g_displayNow.store(g_displayMode, std::memory_order_release);
        WNDCLASSW wc{};
        wc.lpfnWndProc = ChildProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"dod_pcsx2_gs";
        RegisterClassW(&wc);
        RECT rect{};
        GetClientRect(g_parent, &rect);
        const uint32_t width = static_cast<uint32_t>(std::max<LONG>(1, rect.right - rect.left));
        const uint32_t height = static_cast<uint32_t>(std::max<LONG>(1, rect.bottom - rect.top));
        g_child = CreateWindowExW(WS_EX_NOPARENTNOTIFY, wc.lpszClassName, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0,
                                  static_cast<int>(width), static_cast<int>(height), g_parent, nullptr, wc.hInstance, nullptr);
        if (!g_child)
        {
            std::fprintf(stderr, "[pcsx2-gs] child window creation failed (error %lu); using the CPU raster\n", GetLastError());
            g_api = nullptr;
            return false;
        }
        g_clientWidth.store(width);
        g_clientHeight.store(height);
        g_active.store(true, std::memory_order_release);
        std::fprintf(stderr, "[pcsx2-gs] renderer: PCSX2 GS (pcsx2gs.dll), scale %d, vsync %d, window %ux%u\n", g_scale, g_vsync,
                     width, height);
        return true;
    }

    void hostTick()
    {
        if (!g_child)
            return;
        ::ps2tkKbmHostTick(g_child); // stop 52: the pointer, while the game has the keyboard and mouse
        ::ps2tkPromptsTick();        // stop 57: the game's button prompts in the glyphs of the device in use
        applyDisplaySwitch();        // stop 66: F11 / Alt+Enter / the Insert menu's Display
        RECT rect{};
        GetClientRect(g_parent, &rect);
        const uint32_t width = static_cast<uint32_t>(std::max<LONG>(1, rect.right - rect.left));
        const uint32_t height = static_cast<uint32_t>(std::max<LONG>(1, rect.bottom - rect.top));
        if (width == g_clientWidth.load(std::memory_order_relaxed) && height == g_clientHeight.load(std::memory_order_relaxed))
            return;
        SetWindowPos(g_child, nullptr, 0, 0, static_cast<int>(width), static_cast<int>(height), SWP_NOZORDER | SWP_NOACTIVATE);
        g_clientWidth.store(width, std::memory_order_relaxed);
        g_clientHeight.store(height, std::memory_order_relaxed);
    }

    bool active()
    {
        return g_active.load(std::memory_order_acquire);
    }

    // [DoD] DOD_GS_CAPTURE=<file>:<first field>:<fields>: records (u32 path, u32 bytes, data) of what the GS gets;
    // path 0xFFFFFFFF marks the start of a field (bytes = field number). Read by tools/scripts/diag/gif_analyze.py.
    struct GsCapture
    {
        FILE *file = nullptr;
        uint64_t first = 0, last = 0;
        bool parsed = false;
        bool on = false;
    };
    GsCapture g_capture;

    void captureField(uint64_t field)
    {
        if (!g_capture.parsed)
        {
            g_capture.parsed = true;
            if (const char *v = std::getenv("DOD_GS_CAPTURE"))
            {
                std::string spec(v);
                const size_t b = spec.rfind(':');
                const size_t a = b == std::string::npos ? std::string::npos : spec.rfind(':', b - 1);
                if (a != std::string::npos)
                {
                    g_capture.first = std::strtoull(spec.c_str() + a + 1, nullptr, 10);
                    g_capture.last = g_capture.first + std::strtoull(spec.c_str() + b + 1, nullptr, 10);
                    g_capture.file = std::fopen(spec.substr(0, a).c_str(), "wb");
                }
            }
        }
        if (!g_capture.file)
            return;
        g_capture.on = field >= g_capture.first && field < g_capture.last;
        if (g_capture.on)
        {
            const uint32_t header[2] = {0xFFFFFFFFu, static_cast<uint32_t>(field)};
            std::fwrite(header, sizeof(header), 1, g_capture.file);
        }
        else if (field >= g_capture.last)
        {
            std::fclose(g_capture.file);
            g_capture.file = nullptr;
            std::fprintf(stderr, "[pcsx2-gs] capture done\n");
        }
    }

    // The DLL side of gif/vsync/reset/readFifo: on the game thread, or with the GS thread on the GS thread.
    void gifDirect(int path, const uint8_t *data, uint32_t sizeBytes)
    {
        cgtrace::gif(static_cast<unsigned>(path), data, sizeBytes);
        if (g_capture.on && g_capture.file)
        {
            const uint32_t header[2] = {static_cast<uint32_t>(path), sizeBytes & ~15u};
            std::fwrite(header, sizeof(header), 1, g_capture.file);
            std::fwrite(data, 1, sizeBytes & ~15u, g_capture.file);
        }
        // PCSX2's GIF handlers read the qwords with aligned SSE loads (movntdqa): a VIF1 DIRECT payload follows a
        // 4-byte VIFcode in our buffers, and an unaligned pointer faulted inside the DLL (as the Urban port's GS
        // thread does, the data goes through an aligned copy then).
        if ((reinterpret_cast<uintptr_t>(data) & 15u) != 0u)
        {
            static thread_local std::vector<__m128i> aligned;
            const size_t qwords = sizeBytes / 16u;
            if (aligned.size() < qwords)
                aligned.resize(qwords);
            std::memcpy(aligned.data(), data, qwords * 16u);
            data = reinterpret_cast<const uint8_t *>(aligned.data());
        }
        g_gifPath(static_cast<uint32_t>(path), data, sizeBytes / 16u);
        g_gifBytes[std::clamp(path, 0, 3)] += sizeBytes & ~15u;
    }

    bool fieldOffsetFixOn();
    bool fieldOffsetStrip();

    void vsyncDirect(Pcsx2GsPrivRegs priv)
    {
        const uint32_t width = g_clientWidth.load(std::memory_order_relaxed);
        const uint32_t height = g_clientHeight.load(std::memory_order_relaxed);
        if (width != g_width || height != g_height)
        {
            g_width = width;
            g_height = height;
            g_api->resize(width, height);
        }
        cgtrace::select(g_presents.load(std::memory_order_relaxed) + 1u, priv);
        const auto presentStart = std::chrono::steady_clock::now();
        g_api->vsync(&priv);
        // Explicit diagnostic only; malformed/overflowing periods are disabled.
        // Simulates a display/driver that limits Present, without changing guest clocks.
        static const uint32_t testPresentUs = ps2host::boundedUnsigned(
            std::getenv("PS2_TEST_PRESENT_PERIOD_US"), 1000000u);
        if (testPresentUs != 0u)
        {
            static auto due = std::chrono::steady_clock::now();
            due = std::max(due + std::chrono::microseconds(testPresentUs), std::chrono::steady_clock::now());
            std::this_thread::sleep_until(due);
        }
        const uint64_t fields = g_presents.fetch_add(1u, std::memory_order_relaxed) + 1u;
        cgtrace::vsync(fields, priv, std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - presentStart).count());
        captureField(fields);
        ps2tkReplayField(fields, g_replayGrab.load(std::memory_order_acquire)); // stop 68 (bug_replay.cpp)
        {
            // [DoD] DOD_FPS=1: the game's frame rate = display flips (DISPFB changes) per second, every 300 fields.
            static const bool fpsLog = std::getenv("DOD_FPS") != nullptr;
            static uint64_t lastDispfb = 0, flips = 0;
            static auto windowStart = std::chrono::steady_clock::now();
            const uint64_t dispfb = priv.regset1[7] ^ (priv.regset1[9] << 1); // DISPFB1, DISPFB2
            if (dispfb != lastDispfb)
            {
                lastDispfb = dispfb;
                ++flips;
            }
            if (fpsLog && fields % 300u == 0u)
            {
                const auto now = std::chrono::steady_clock::now();
                const double seconds = std::chrono::duration<double>(now - windowStart).count();
                static uint64_t lastEe = 0;
                const uint64_t ee = g_dodIopEeCyclesTotal.load(std::memory_order_relaxed);
                std::fprintf(stderr, "[fps] field %llu: %.1f game frames/s, %.1f fields/s, EE clock %.1f MHz (real 294.9)\n",
                             static_cast<unsigned long long>(fields), flips / seconds, 300.0 / seconds,
                             (ee - lastEe) / seconds / 1e6);
                lastEe = ee;
                flips = 0;
                windowStart = now;
            }
        }
        if (fieldOffsetFixOn() && fields % 300u == 0u)
            std::fprintf(stderr, "[gs-field] fields %llu-%llu: %llu half-line offsets (%s)\n",
                         static_cast<unsigned long long>(fields - 299u), static_cast<unsigned long long>(fields),
                         static_cast<unsigned long long>(g_halfLineOffsets.exchange(0u, std::memory_order_relaxed)),
                         fieldOffsetStrip() ? "removed" : "kept");
        static const bool regLog = std::getenv("DOD_PCSX2_REGLOG") != nullptr;
        if (regLog && (fields % 120u) == 1u)
            std::fprintf(stderr, "[pcsx2-gs] field %llu pmode %llX smode1 %llX smode2 %llX dispfb1 %llX display1 %llX dispfb2 %llX display2 %llX bg %llX csr %llX\n",
                         static_cast<unsigned long long>(fields), static_cast<unsigned long long>(priv.regset1[0]),
                         static_cast<unsigned long long>(priv.regset1[1]), static_cast<unsigned long long>(priv.regset1[2]),
                         static_cast<unsigned long long>(priv.regset1[7]), static_cast<unsigned long long>(priv.regset1[8]),
                         static_cast<unsigned long long>(priv.regset1[9]), static_cast<unsigned long long>(priv.regset1[10]),
                         static_cast<unsigned long long>(priv.regset1[14]), static_cast<unsigned long long>(priv.csr));
        static const bool ipuReport = std::getenv("DOD_IPU_REPORT") != nullptr; // [DoD] IPU command counts every 600 fields
        if (ipuReport && fields % 600u == 0u)
            ps2_ipu_report();
        if (fields == 60u || fields % 3600u == 0u)
            std::fprintf(stderr, "[pcsx2-gs] %llu fields, GIF MB path1 %.1f path2 %.1f path3 %.1f\n",
                         static_cast<unsigned long long>(fields), g_gifBytes[1] / 1048576.0, g_gifBytes[2] / 1048576.0,
                         g_gifBytes[3] / 1048576.0);
        std::string snapshot;
        {
            std::lock_guard<std::mutex> lock(g_snapshotMutex);
            snapshot.swap(g_snapshotPath);
            if (snapshot.empty() && !g_burstDir.empty())
            {
                if (g_burstFirst == 0u)
                    g_burstFirst = fields, g_burstLast = fields + kBurstStep * g_burstShots;
                if (fields >= g_burstLast)
                    g_burstDir.clear();
                else if ((fields - g_burstFirst) % kBurstStep == 0u)
                    snapshot = g_burstDir + "/field_" + std::to_string(fields) + g_burstExt;
            }
        }
        {
            // [DoD] DOD_PCSX2_FIELDS=<dir>:<first field>:<count>: every field in the window, its display registers on
            // stderr and PCSX2's presented image as <dir>/field_<n>.bmp (to look for per-field jitter).
            struct FieldShots { std::string dir; uint64_t first = 0, last = 0; };
            static const FieldShots shots = []() {
                FieldShots f;
                if (const char *v = std::getenv("DOD_PCSX2_FIELDS"))
                {
                    std::string text(v);
                    const size_t b = text.rfind(':'), a = b == std::string::npos ? b : text.rfind(':', b - 1);
                    if (a != std::string::npos && a > 0)
                    {
                        f.dir = text.substr(0, a);
                        f.first = std::strtoull(text.c_str() + a + 1, nullptr, 10);
                        f.last = f.first + std::strtoull(text.c_str() + b + 1, nullptr, 10);
                    }
                }
                return f;
            }();
            // Ours (stop 41): PS2TK_GS_SNAPSHOT_EVERY=<dir>:<fields> (tests) saves the picture every <fields> fields as
            // <dir>/f_<n>.bmp. Runs on the GS side, so it also works while a movie blocks the game thread (the
            // per-second PS2TK_GS_SNAPSHOT is taken from the host tick, which a movie does not reach).
            static const std::pair<std::string, uint64_t> every = []() {
                std::pair<std::string, uint64_t> e{std::string(), 0u};
                if (const char *v = std::getenv("PS2TK_GS_SNAPSHOT_EVERY"))
                {
                    std::string text(v);
                    const size_t c = text.rfind(':');
                    if (c != std::string::npos && c > 0)
                        e = {text.substr(0, c), std::strtoull(text.c_str() + c + 1, nullptr, 10)};
                }
                return e;
            }();
            if (every.second != 0u && snapshot.empty() && fields % every.second == 0u)
                snapshot = every.first + "/f_" + std::to_string(fields) + ".bmp";
            bool keyShot = false;
            std::string keyDir;
            {
                std::lock_guard<std::mutex> lock(g_snapshotMutex);
                if (!g_keyShotsDir.empty())
                {
                    if (g_keyShotsFirst == 0u)
                        g_keyShotsFirst = fields;
                    if (fields < g_keyShotsFirst + g_keyShotsCount)
                        keyShot = true, keyDir = g_keyShotsDir;
                    else
                        g_keyShotsDir.clear();
                }
            }
            if ((!shots.dir.empty() && fields >= shots.first && fields < shots.last) || keyShot)
            {
                static const auto fieldClock0 = std::chrono::steady_clock::now();
                const uint64_t *c = g_clockRing[fields % kClockRing];
                std::fprintf(stderr, "[pcsx2-field] t %.2f ms clocks spu %llu irq %llu adma %llu nested %llu t1 %llu iop %llu eeclk %llu rpc %llu\n",
                             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - fieldClock0).count(),
                             (unsigned long long)c[0], (unsigned long long)c[1], (unsigned long long)c[2], (unsigned long long)c[3],
                             (unsigned long long)c[4], (unsigned long long)c[5], (unsigned long long)c[6], (unsigned long long)c[7]);
                std::fprintf(stderr, "[pcsx2-field] %llu pmode %llX smode2 %llX dispfb1 %llX display1 %llX dispfb2 %llX display2 %llX csr %llX\n",
                             static_cast<unsigned long long>(fields), static_cast<unsigned long long>(priv.regset1[0]),
                             static_cast<unsigned long long>(priv.regset1[2]), static_cast<unsigned long long>(priv.regset1[7]),
                             static_cast<unsigned long long>(priv.regset1[8]), static_cast<unsigned long long>(priv.regset1[9]),
                             static_cast<unsigned long long>(priv.regset1[10]), static_cast<unsigned long long>(priv.csr));
                if (snapshot.empty())
                    snapshot = (keyShot ? keyDir : shots.dir) + "/field_" + std::to_string(fields) + ".bmp";
            }
        }
        if (!snapshot.empty() && !g_api->snapshot(snapshot.c_str()))
            std::fprintf(stderr, "[pcsx2-gs] snapshot %s failed\n", snapshot.c_str());
    }

    void resetDirect()
    {
        cgtrace::submitted(0, 0, false);
        for (auto& path : cgtrace::state.paths) path = {};
        if (g_open)
            g_api->reset();
    }

    void readFifoDirect(uint8_t *dst, uint32_t sizeBytes)
    {
        const uint32_t qwc = (sizeBytes + 15u) / 16u;
        if ((sizeBytes & 15u) == 0u && (reinterpret_cast<uintptr_t>(dst) & 15u) == 0u)
        {
            g_api->read_fifo(dst, qwc);
            return;
        }
        std::vector<__m128i> scratch(qwc); // aligned, as PCSX2 writes whole qwords
        g_api->read_fifo(reinterpret_cast<uint8_t *>(scratch.data()), qwc);
        std::memcpy(dst, scratch.data(), sizeBytes);
    }

    // [DoD] GS thread (DOD_GS_THREAD=0 turns it off): PCSX2's GS draws and presents on its own thread, as in PCSX2
    // (MTGS) and the Urban Reign port (gs_threaded_backend.cpp). The game thread only copies each command into a
    // 64 KB chunk; full chunks, and the open one at every vsync, go to the GS thread in order. At most two fields
    // may wait for the GS thread (PCSX2's VsyncQueueSize); the game thread waits beyond that, and readFifo waits
    // for everything queued before it. The game thread's MXCSR travels with each command.
    // [DoD] DoD renders its interlaced fields (SMODE2 FFMD, 224-line fields at 60 fps) with the 3D half a line apart on
    // alternate fields (XYOFFSET OFY x.5 on one buffer, x.0 on the other) for a TV that puts odd fields one scanline
    // lower; its 2D is drawn at the same place on both. PCSX2 shows the fields progressive (SYNCV left as the port sets
    // it), so the 3D shook by a line from field to field. This takes the half line out of the copy of the GIF stream
    // that PCSX2's GS gets (the game's memory and state are untouched): every field lines up. A tag walker per GIF
    // path, because tags continue across transfers. DOD_GS_FIELD_OFFSET=keep sends the stream as it is.
    // (Ours: in this port the stream goes as it is by default; see fieldOffsetFixOn.)
    struct GifFieldOffsetFix
    {
        uint32_t left = 0u;
        uint32_t nreg = 1u;
        uint32_t idx = 0u;
        uint32_t flg = 0u;
        uint8_t regs[16]{};
    };
    GifFieldOffsetFix g_fieldFix[4];

    // Ours: off by default in this port, DOD_GS_FIELD_OFFSET=fix turns it on (keep, or anything else, leaves it off).
    // Dirge does not draw its fields half a line apart: from boot to the end of the chapter 1 final boss this changed
    // no command at all (DOD_GS_FIELD_LOG=40, stop 36), and walking every GIF packet on the game thread cost about
    // 1.5-2 fields/s in that fight. Fixer's walker below is left as it was, so the file still compares with Fixer's.
    bool fieldOffsetFixOn()
    {
        static const bool on = []() { const char *v = std::getenv("DOD_GS_FIELD_OFFSET"); return v && (std::strcmp(v, "fix") == 0 || std::strcmp(v, "count") == 0); }();
        return on;
    }

    // Ours (stop 45): DOD_GS_FIELD_OFFSET=count walks and counts like fix but leaves the stream as it is.
    bool fieldOffsetStrip()
    {
        static const bool strip = []() { const char *v = std::getenv("DOD_GS_FIELD_OFFSET"); return v && std::strcmp(v, "fix") == 0; }();
        return strip;
    }

    void fixFieldOffsets(uint32_t path, uint8_t *data, uint32_t bytes)
    {
        GifFieldOffsetFix &st = g_fieldFix[path & 3u];
        for (uint32_t pos = 0u; pos + 16u <= bytes; pos += 16u)
        {
            uint64_t lo = 0u;
            uint64_t hi = 0u;
            std::memcpy(&lo, data + pos, 8u);
            std::memcpy(&hi, data + pos + 8u, 8u);
            if (st.left == 0u)
            {
                const uint32_t nloop = static_cast<uint32_t>(lo & 0x7FFFu);
                st.flg = static_cast<uint32_t>((lo >> 58u) & 3u);
                st.nreg = static_cast<uint32_t>((lo >> 60u) & 0xFu);
                if (st.nreg == 0u)
                    st.nreg = 16u;
                for (uint32_t i = 0u; i < 16u; ++i)
                    st.regs[i] = static_cast<uint8_t>((hi >> (4u * i)) & 0xFu);
                st.idx = 0u;
                st.left = st.flg == 0u ? nloop * st.nreg : st.flg == 1u ? (nloop * st.nreg + 1u) / 2u : nloop;
                continue;
            }
            if (st.flg == 0u)
            {
                if (st.regs[st.idx % st.nreg] == 0xEu) // A+D
                {
                    const uint32_t addr = static_cast<uint32_t>(hi & 0xFFu);
                    if ((addr == 0x18u || addr == 0x19u) && ((lo >> 32u) & 0xFu) == 8u) // XYOFFSET_1/2, OFY x.5
                    {
                        // DOD_GS_FIELD_LOG=<n>: the first n changes (path, offset, the qword before the change)
                        static const int logLeft = []() { const char *v = std::getenv("DOD_GS_FIELD_LOG"); return v ? std::atoi(v) : 0; }();
                        static int logged = 0;
                        if (logged < logLeft)
                        {
                            ++logged;
                            std::fprintf(stderr, "[gs-field] path %u pos %u nreg %u idx %u left %u lo %016llX hi %016llX\n", path, pos,
                                         st.nreg, st.idx, st.left, static_cast<unsigned long long>(lo),
                                         static_cast<unsigned long long>(hi));
                        }
                        g_halfLineOffsets.fetch_add(1u, std::memory_order_relaxed);
                        if (fieldOffsetStrip())
                        {
                            lo &= ~(0xFull << 32u);
                            std::memcpy(data + pos, &lo, 8u);
                        }
                    }
                }
                ++st.idx;
            }
            --st.left;
        }
    }

    // [DoD] std::vector::resize value-initializes (zero-fills) the new qwords, which push() then overwrites at once:
    // 8% of the EE thread's memcpy/memset time in room 0x386 (RUNTIME_PATCHES row 120). New qwords stay uninitialized.
    template <class T>
    struct DefaultInitAllocator : std::allocator<T>
    {
        template <class U>
        struct rebind
        {
            using other = DefaultInitAllocator<U>;
        };
        DefaultInitAllocator() noexcept = default;
        template <class U>
        DefaultInitAllocator(const DefaultInitAllocator<U> &) noexcept {}
        template <class U>
        void construct(U *p) noexcept { ::new (static_cast<void *>(p)) U; }
        template <class U, class... Args>
        void construct(U *p, Args &&...args) { ::new (static_cast<void *>(p)) U(std::forward<Args>(args)...); }
    };
    using QwordChunk = std::vector<__m128i, DefaultInitAllocator<__m128i>>;

    class GsThread
    {
    public:
        enum Op : uint32_t
        {
            kGif = 1,
            kVsync = 2,
            kReset = 3,
            kReadFifo = 4,
            kCgSubmit = 5,
            kHdCg = 6,
            kHdMovie = 7, // ours (stop 46): payload HdMovieFrame
            kMovieHalf = 8, // ours (stop 46): arg = which half of a movie picture was drawn
            kAspect = 9, // ours (stop 47): arg = 0 4:3, 1 16:9
        };

        GsThread()
        {
            m_open.reserve(kChunkQwords + 64u);
            m_thread = std::thread([this] { loop(); });
        }

        // Main thread only, after the producer has joined. No further push/flush calls.
        void stop()
        {
            if (!m_thread.joinable())
                return;
            publish();
            {
                std::lock_guard lock(m_mutex);
                m_stopping = true;
            }
            m_work.notify_one();
            // DXGI teardown can send synchronous window messages. Service those while
            // waiting, without dispatching new posted input or running another frame.
            const HANDLE handle = m_thread.native_handle();
            while (MsgWaitForMultipleObjects(1, &handle, FALSE, INFINITE, QS_SENDMESSAGE) == WAIT_OBJECT_0 + 1)
            {
                MSG message;
                PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
            }
            m_thread.join();
        }

        // Game thread.
        void push(Op op, uint32_t arg, const void *payload, uint32_t bytes)
        {
            const size_t qwords = (static_cast<size_t>(bytes) + 15u) / 16u;
            const size_t at = m_open.size();
            m_open.resize(at + 1u + qwords);
            const uint32_t header[4] = {static_cast<uint32_t>(op), arg, bytes, _mm_getcsr()};
            std::memcpy(&m_open[at], header, sizeof(header));
            if (bytes)
            {
                std::memcpy(&m_open[at + 1u], payload, bytes);
                if ((bytes & 15u) != 0u) // the rest of the last qword, zero as before
                    std::memset(reinterpret_cast<uint8_t *>(&m_open[at + 1u]) + bytes, 0, 16u - (bytes & 15u));
            }
            if (op == kGif && fieldOffsetFixOn())
                fixFieldOffsets(arg, reinterpret_cast<uint8_t *>(&m_open[at + 1u]), bytes);
            if (op == kVsync)
            {
                m_vsyncsInFlight.fetch_add(1u, std::memory_order_relaxed);
                publish();
                std::unique_lock lock(m_mutex);
                const auto start = std::chrono::steady_clock::now();
                m_waitTime.wait(m_done, lock, [this] { return m_vsyncsInFlight.load(std::memory_order_relaxed) <= kMaxFieldsInFlight; });
                addBackpressure(start);
            }
            else if (m_open.size() >= kChunkQwords)
                publish();
        }

        // Game thread: runs everything queued so far, then returns.
        void flush()
        {
            publish();
            std::unique_lock lock(m_mutex);
            m_waitTime.wait(m_done, lock, [this] { return m_queue.empty() && !m_busy; });
        }

        uint64_t takeGuestWaitNs() { return m_waitTime.take(); }
        uint32_t fieldsInFlight() const { return m_vsyncsInFlight.load(std::memory_order_relaxed); }

    private:
        static constexpr size_t kChunkQwords = 64u * 1024u / 16u;
        static constexpr size_t kMaxChunks = 64u;
        static constexpr uint32_t kMaxFieldsInFlight = 2u;

        // Stop 58: waits on a full queue (fields in flight, GIF chunks; not flush) for the EE scheduler's present
        // backlog check (PS2Recomp patch 0071). Flush is left out: readbacks wait by design.
        static void addBackpressure(std::chrono::steady_clock::time_point start)
        {
            const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
            if (ns > 1000)
                g_ps2tkGsBackpressureNs.fetch_add(static_cast<uint64_t>(ns), std::memory_order_relaxed);
        }

        // Stop 58 test: PS2TK_TEST_GS_STALL=<field>:<ms> holds the GS thread once after presenting that field (a GS
        // hitch on demand, e.g. to check the EE scheduler's present backlog drain, PS2Recomp patch 0071).
        static void testStall()
        {
            static const std::pair<uint64_t, int> at = [] {
                std::pair<uint64_t, int> r{0u, 0};
                if (const char *v = std::getenv("PS2TK_TEST_GS_STALL"))
                {
                    char *end = nullptr;
                    r.first = std::strtoull(v, &end, 10);
                    r.second = (end && *end == ':') ? std::atoi(end + 1) : 60;
                }
                return r;
            }();
            if (at.first != 0u && g_presents.load(std::memory_order_relaxed) == at.first)
                std::this_thread::sleep_for(std::chrono::milliseconds(at.second));
        }

        void publish()
        {
            if (m_open.empty())
                return;
            QwordChunk next;
            {
                std::unique_lock lock(m_mutex);
                const auto start = std::chrono::steady_clock::now();
                m_waitTime.wait(m_done, lock, [this] { return m_queue.size() < kMaxChunks; });
                addBackpressure(start);
                m_queue.push_back(std::move(m_open));
                if (!m_free.empty())
                {
                    next = std::move(m_free.back());
                    m_free.pop_back();
                }
            }
            m_work.notify_one();
            next.clear();
            m_open = std::move(next);
            m_open.reserve(kChunkQwords + 64u);
        }

        void loop()
        {
            // Ours: a name for profilers (runtime/profiler.cpp: PS2TK_PROFILE_THREAD=PCSX2GS).
            ::SetThreadDescription(::GetCurrentThread(), L"PCSX2GS");
            for (;;)
            {
                QwordChunk chunk;
                {
                    std::unique_lock lock(m_mutex);
                    m_work.wait(lock, [this] { return m_stopping || !m_queue.empty(); });
                    if (m_queue.empty())
                        break;
                    chunk = std::move(m_queue.front());
                    m_queue.pop_front();
                    m_busy = true;
                }
                run(chunk);
                {
                    std::lock_guard lock(m_mutex);
                    m_busy = !m_queue.empty();
                    if (m_free.size() < 8u)
                        m_free.push_back(std::move(chunk));
                }
                m_done.notify_all();
            }
            if (g_open)
            {
                g_api->close(); // joins the HD texture loader before DLL static destruction
                g_open = false;
            }
        }

        void run(const QwordChunk &chunk)
        {
            const bool open = ensureOpen();
            size_t at = 0u;
            while (at < chunk.size())
            {
                uint32_t header[4];
                std::memcpy(header, &chunk[at], sizeof(header));
                const uint8_t *payload = reinterpret_cast<const uint8_t *>(&chunk[at + 1u]);
                at += 1u + (static_cast<size_t>(header[2]) + 15u) / 16u;
                if (header[3] != m_mxcsr)
                    _mm_setcsr(m_mxcsr = header[3]);
                if (!open)
                {
                    if (header[0] == kVsync)
                        m_vsyncsInFlight.fetch_sub(1u, std::memory_order_relaxed);
                    continue;
                }
                // Avoid clock reads per command unless diagnostics were requested.
                struct SlowOp
                {
                    bool enabled;
                    uint32_t op, bytes;
                    std::chrono::steady_clock::time_point start;
                    ~SlowOp()
                    {
                        if (!enabled) return;
                        const double ms = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - start).count();
                        if (ms >= 10.0)
                            std::fprintf(stderr, "[gs-slow] op=%u ms=%.1f bytes=%u field=%llu\n", op, ms, bytes,
                                         static_cast<unsigned long long>(g_presents.load(std::memory_order_relaxed)));
                    }
                };
                static const bool perf = std::getenv("DOD_PERF") != nullptr;
                SlowOp slow{perf, header[0], header[2], perf ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{}};
                switch (header[0])
                {
                case kGif:
                    gifDirect(static_cast<int>(header[1]), payload, header[2]);
                    break;
                case kVsync:
                {
                    Pcsx2GsPrivRegs priv;
                    std::memcpy(&priv, payload, sizeof(priv));
                    vsyncDirect(priv);
                    testStall();
                    {
                        std::lock_guard lock(m_mutex);
                        m_vsyncsInFlight.fetch_sub(1u, std::memory_order_relaxed);
                    }
                    m_done.notify_all();
                    break;
                }
                case kReset:
                    resetDirect();
                    break;
                case kHdCg:
                    if(auto fn=g_hdCg.load(std::memory_order_acquire)) fn(header[2]?payload:nullptr,header[2]);
                    break;
                case kMovieHalf:
                    if (auto fn = g_movieHalf.load(std::memory_order_acquire))
                        fn(header[1]);
                    break;
                case kAspect:
                    if (auto fn = g_setAspect.load(std::memory_order_acquire))
                        fn(header[1]);
                    break;
                case kHdMovie:
                {
                    HdMovieFrame f;
                    std::memcpy(&f, payload, sizeof(f));
                    if (auto fn = g_hdMovie.load(std::memory_order_acquire))
                        fn(f.pixels, f.width, f.height, f.fbp, f.fbw, f.lines, f.which);
                    if (f.done)
                        f.done(f.user);
                    break;
                }
                case kCgSubmit:
                {
                    uint64_t queued = 0;
                    std::memcpy(&queued, payload, sizeof(queued));
                    cgtrace::submitted(header[1] & 0x7fffffffu, queued, (header[1] >> 31) != 0);
                    break;
                }
                case kReadFifo:
                {
                    uint8_t *dst = nullptr;
                    std::memcpy(&dst, payload, sizeof(dst));
                    readFifoDirect(dst, header[1]);
                    break;
                }
                default:
                    break;
                }
            }
        }

        QwordChunk m_open; // game thread
        std::mutex m_mutex;
        std::condition_variable m_work, m_done;
        std::deque<QwordChunk> m_queue;
        std::vector<QwordChunk> m_free;
        bool m_busy = false;
        bool m_stopping = false; // m_mutex; set only after the producer has stopped
        std::atomic<uint32_t> m_vsyncsInFlight{0u};
        ps2host::GsWaitTime m_waitTime;
        uint32_t m_mxcsr = 0u; // GS thread
        std::thread m_thread;
    };

    GsThread *g_worker = nullptr;

    bool asynchronous()
    {
        static const bool threaded = []() {
            const char* value = std::getenv("DOD_GS_THREAD");
            return !(value && *value == '0');
        }();
        return active() && threaded;
    }

    uint64_t takeGuestWaitNs() { return g_worker ? g_worker->takeGuestWaitNs() : 0u; }
    uint32_t fieldsInFlight() { return g_worker ? g_worker->fieldsInFlight() : 0u; }

    GsThread *gsThread()
    {
        static GsThread *const thread = []() -> GsThread *
        {
            if (!asynchronous())
            {
                std::fprintf(stderr, "[pcsx2-gs] GS on the game thread (DOD_GS_THREAD=0)\n");
                return nullptr;
            }
            return g_worker = new GsThread(); // explicitly stopped after the game thread joins
        }();
        return thread;
    }

    void shutdown()
    {
        if (!g_active.exchange(false))
            return;
        if (g_worker)
        {
            g_worker->stop();
            delete g_worker;
            g_worker = nullptr;
        }
        else if (g_open)
        {
            g_api->close();
            g_open = false;
        }
        std::fprintf(stderr, "[pcsx2-gs] shutdown complete: renderer and texture worker closed\n");
    }

    void gif(int path, const uint8_t *data, uint32_t sizeBytes)
    {
        if (!active() || rawSuppressed() || !data || sizeBytes < 16u || !onGsThread())
            return;
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kGif, static_cast<uint32_t>(path), data, sizeBytes & ~15u);
        else if (ensureOpen())
            gifDirect(path, data, sizeBytes);
    }

    bool hdCgSupported() { return active() && g_hdCg.load(std::memory_order_acquire)!=nullptr; }
    const wchar_t* hdCgDefaultRoot() { static const std::wstring path=(exeDirectory()/"movies_hd").wstring(); return path.c_str(); }
    bool hdMovieSupported() { return active() && g_hdMovie.load(std::memory_order_acquire) != nullptr; }
    // Ours (stop 47). Game thread, in stream order: the picture's shape from here on (0 = 4:3, 1 = 16:9).
    void setAspect(uint32_t mode)
    {
        auto fn = g_setAspect.load(std::memory_order_acquire);
        if (!active() || !fn || !onGsThread())
            return;
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kAspect, mode, nullptr, 0);
        else if (ensureOpen())
            fn(mode);
    }

    void movieHalf(uint32_t which)
    {
        auto fn = g_movieHalf.load(std::memory_order_acquire);
        if (!active() || !fn || !onGsThread())
            return;
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kMovieHalf, which, nullptr, 0);
        else if (ensureOpen())
            fn(which);
    }
    void hdMovieFrame(const HdMovieFrame &frame)
    {
        if (!hdMovieSupported() || !onGsThread())
        {
            if (frame.done)
                frame.done(frame.user);
            return;
        }
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kHdMovie, 0, &frame, sizeof(frame));
        else
        {
            if (ensureOpen())
                g_hdMovie.load(std::memory_order_acquire)(frame.pixels, frame.width, frame.height, frame.fbp, frame.fbw, frame.lines,
                                                          frame.which);
            if (frame.done)
                frame.done(frame.user);
        }
    }
    void hdCgFrame(const void* data, uint32_t bytes)
    {
        if (!hdCgSupported() || !onGsThread()) return;
        if (GsThread* thread=gsThread()) thread->push(GsThread::kHdCg,0,data,bytes);
        else if (ensureOpen()) g_hdCg.load(std::memory_order_acquire)(data,bytes);
    }

    // Called only by the guarded story-player hook, in game-thread order.
    void cgSubmit(uint32_t frame, bool eligible)
    {
        if (!active() || !cgtrace::cadenceOn() || !onGsThread()) return;
        const uint64_t queued = g_queuedVsyncs.load(std::memory_order_relaxed);
        if (GsThread* thread = gsThread())
            thread->push(GsThread::kCgSubmit, (frame & 0x7fffffffu) | (eligible ? 0x80000000u : 0u),
                         &queued, sizeof(queued));
        else
            cgtrace::submitted(frame, queued, eligible);
    }

    void vsync(const GSRegisters &regs)
    {
        if (!active() || !onGsThread())
            return;
        const uint64_t queued = g_queuedVsyncs.fetch_add(1u, std::memory_order_relaxed) + 1u;
        for (int i = 0; i < 8; ++i)
            g_clockRing[queued % kClockRing][i] = g_ps2tkClockDiag[i].load(std::memory_order_relaxed);
        // Ours (stop 45): PS2TK_RPC_LOG_AT=<field>:<count> logs the RPCs of <count> fields from <field>, no pictures.
        static const std::pair<uint64_t, int> rpcLogAt = [] {
            std::pair<uint64_t, int> r{0u, 0};
            if (const char *v = std::getenv("PS2TK_RPC_LOG_AT"))
            {
                char *end = nullptr;
                r.first = std::strtoull(v, &end, 10);
                r.second = (end && *end == ':') ? std::atoi(end + 1) : 300;
            }
            return r;
        }();
        if (rpcLogAt.first != 0u && queued == rpcLogAt.first)
            g_ps2tkRpcLogFields.store(rpcLogAt.second, std::memory_order_relaxed);
        if (g_ps2tkRpcLogFields.load(std::memory_order_relaxed) > 0)
        {
            g_ps2tkRpcLogFields.fetch_sub(1, std::memory_order_relaxed);
            std::fprintf(stderr, "[rpc-field] vsync %llu\n", static_cast<unsigned long long>(queued));
        }
        Pcsx2GsPrivRegs priv{};
        const uint64_t regset1[15] = {regs.pmode, regs.smode1, regs.smode2, regs.srfsh, regs.synch1,
                                      regs.synch2, regs.syncv, regs.dispfb1, regs.display1, regs.dispfb2,
                                      regs.display2, regs.extbuf, regs.extdata, regs.extwrite, regs.bgcolor};
        std::memcpy(priv.regset1, regset1, sizeof(regset1));
        priv.csr = regs.csr.load(std::memory_order_acquire);
        // [DoD] diagnostics: DOD_GS_FIELD_INVERT=1 gives PCSX2's GS the other field (CSR.FIELD flipped) than the game
        // sees, to check which field order lines up with the half-line offset DoD renders alternate fields with.
        static const bool fieldInvert = []() { const char *v = std::getenv("DOD_GS_FIELD_INVERT"); return v && v[0] == '1'; }();
        if (fieldInvert)
            priv.csr ^= 0x2000ull;
        priv.imr = regs.imr;
        priv.busdir = regs.busdir;
        priv.siglblid = regs.siglblid;
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kVsync, 0u, &priv, sizeof(priv));
        else if (ensureOpen())
            vsyncDirect(priv);
    }

    void reset()
    {
        if (!active() || !onGsThread())
            return;
        if (GsThread *thread = gsThread())
            thread->push(GsThread::kReset, 0u, nullptr, 0u);
        else
            resetDirect();
    }

    void readFifo(uint8_t *dst, uint32_t sizeBytes)
    {
        if (!active() || !dst || sizeBytes == 0u || !onGsThread())
            return;
        if (GsThread *thread = gsThread())
        {
            thread->push(GsThread::kReadFifo, sizeBytes, &dst, sizeof(dst));
            thread->flush();
        }
        else if (ensureOpen())
            readFifoDirect(dst, sizeBytes);
    }

    void requestSnapshot(const char *path)
    {
        if (!path)
            return;
        std::lock_guard<std::mutex> lock(g_snapshotMutex);
        g_snapshotPath = path;
    }

    uint64_t presents()
    {
        return g_presents.load(std::memory_order_relaxed);
    }

    void requestFieldShots(const char *dir, uint64_t count)
    {
        if (!dir || !*dir || count == 0u)
            return;
        std::lock_guard<std::mutex> lock(g_snapshotMutex);
        g_keyShotsDir = dir;
        g_keyShotsCount = count;
        g_keyShotsFirst = 0u;
        g_ps2tkRpcLogFields.store(static_cast<int>(count) + 4, std::memory_order_relaxed);
    }

    void requestLineCapture(const char *dir, bool light, bool ab, const char *gameInfo)
    {
        if (!dir || !*dir)
            return;
        const Pcsx2GsDodCaptureFn capture = g_dodCapture.load(std::memory_order_acquire);
        const DumpNowFn dumpNow = g_dumpNow.load(std::memory_order_acquire);
        {
            std::lock_guard<std::mutex> lock(g_snapshotMutex);
            g_burstDir = dir;
            g_burstFirst = g_burstLast = 0u;
            g_burstShots = light ? 1u : kBurstShots;
            g_burstExt = capture ? ".png" : ".bmp";
        }
        const std::string draws = std::string(dir) + "/draws";
        if (capture)
            capture(draws.c_str(), light && !ab ? 1u : 2u,
                    (light ? PCSX2GS_DOD_CAPTURE_LIGHT : 0u) | (ab ? PCSX2GS_DOD_CAPTURE_AB : 0u));
        else if (dumpNow)
            dumpNow(draws.c_str(), 2u);
        if (FILE *f = std::fopen((std::string(dir) + "/info.txt").c_str(), "w"))
        {
            const char *edges = std::getenv("DOD_PARTICLE_EDGES");
            std::fprintf(f, "%sscene prefetched 0x%X\nfields presented %llu\nscale %d\noptions %s\ncapture %s\n"
                            "particle edge fix %s\ndraw dump %s\n",
                         gameInfo ? gameInfo : "", g_lastScene.load(), static_cast<unsigned long long>(g_presents.load()),
                         g_scale, g_options.c_str(),
                         ab ? "A/B (1 snapshot; baseline frame and forced-off frame; baseline may already be profile-disabled)"
                         : light ? "light (1 snapshot, frame output)" : "full",
                         edges && edges[0] == '0' ? "OFF (DOD_PARTICLE_EDGES=0)" : "see GS draw log (profile/env/draw gates; not assumed enabled)",
                         capture ? "draws\\: dod_draws_summary.txt (each frame's draws by effect kind), dod_draws.tsv (one line per draw), frame PNGs"
                         : dumpNow ? "draws\\ (old pcsx2gs.dll: per-draw info, BMP; no draw table)"
                                   : "no (pcsx2gs.dll lacks pcsx2gs_dod_capture)");
            // The GPU the GS picked (GSDevice11 writes logs\gpu.txt at the start)
            if (FILE *gpu = std::fopen("logs\\gpu.txt", "r"))
            {
                std::fprintf(f, "gpu.txt:\n");
                char line[512];
                while (std::fgets(line, sizeof(line), gpu))
                    std::fprintf(f, "  %s", line);
                std::fclose(gpu);
            }
            std::fclose(f);
        }
    }

    void prefetchScene(uint32_t scene)
    {
        g_lastScene.store(scene, std::memory_order_relaxed);
        if (const PrefetchSceneFn fn = g_prefetchScene.load(std::memory_order_acquire))
            fn(scene);
    }

    uint64_t queuedVsyncs()
    {
        return g_queuedVsyncs.load(std::memory_order_relaxed);
    }

    void setMenu(void (*draw)(const ::Pcsx2GsUi *ui, void *user), void *user)
    {
        if (g_api && g_api->set_menu)
            g_api->set_menu(draw, user);
    }

    // Ours (PS2TK_OSD, pcsx2gs_glue.cpp).
    void setOsd(const char *top, uint32_t topRgba, float topAlpha, const char *bottom)
    {
        if (g_api && g_api->set_osd)
            g_api->set_osd(top, topRgba, topAlpha, bottom);
    }

    // Ours (stop 49): the stats banner (pcsx2gs_doc_osd_banner, patches/pcsx2gs/0005). False without it.
    bool setOsdBanner(const char *segments)
    {
        auto fn = g_osdBanner.load(std::memory_order_acquire);
        if (!fn)
            return false;
        fn(segments);
        return true;
    }

    // The cursor from Win32 in the GS child window's client area, scaled to the size given to the GS (the image's
    // pixels): the same numbers ImGui lays out with, whatever the DPI awareness, Windows scaling, window size or
    // fullscreen mode. GetAsyncKeyState reads physical buttons, so swapped mouse buttons are swapped back.
    void menuInput(uint32_t keys, uint32_t pad, float wheel)
    {
        if (!g_api || !g_api->menu_input || !g_child)
            return;
        Pcsx2GsMenuInput input{-FLT_MAX, -FLT_MAX, 0u, wheel, keys, pad};
        POINT cursor{};
        RECT client{};
        const HWND foreground = GetForegroundWindow();
        if ((foreground == g_parent || foreground == g_child) && GetCursorPos(&cursor) && ScreenToClient(g_child, &cursor) &&
            GetClientRect(g_child, &client) && client.right > 0 && client.bottom > 0 && cursor.x >= 0 && cursor.y >= 0 &&
            cursor.x < client.right && cursor.y < client.bottom)
        {
            const float sx = static_cast<float>(g_clientWidth.load(std::memory_order_relaxed)) / static_cast<float>(client.right);
            const float sy = static_cast<float>(g_clientHeight.load(std::memory_order_relaxed)) / static_cast<float>(client.bottom);
            input.mouse_x = (static_cast<float>(cursor.x) + 0.5f) * sx;
            input.mouse_y = (static_cast<float>(cursor.y) + 0.5f) * sy;
            const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
            const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
            if (down(swapped ? VK_RBUTTON : VK_LBUTTON))
                input.mouse_buttons |= 1u;
            if (down(swapped ? VK_LBUTTON : VK_RBUTTON))
                input.mouse_buttons |= 2u;
            if (down(VK_MBUTTON))
                input.mouse_buttons |= 4u;
        }
        g_api->menu_input(&input);
    }

    bool menuChars(const uint32_t *codepoints, uint32_t count)
    {
        const Pcsx2GsMenuCharsFn chars = g_menuChars.load(std::memory_order_acquire);
        if (!chars)
            return false;
        if (codepoints && count)
            chars(codepoints, count);
        return true;
    }
}

// Stop 51 "Remove blur", stop 64 "Depth of field" and "Glow" (settings window, Insert menu): the game's own
// full-screen passes in PCSX2's GS (patches/pcsx2gs/0006 skips them, 0013 sets the gameplay blur's strength).
// dof 0 the game's, 1 off, 2 custom (the gameplay blur at strength %, the cutscene blur as the game's).
// PS2TK_DOF=original|off|custom, PS2TK_DOF_STRENGTH=0..100, PS2TK_GLOW=on|off; PS2TK_REMOVE_BLUR=on|all still works.
namespace
{
    using PostEffectsFn = void(__cdecl *)(uint32_t off);
    using DofStrengthFn = void(__cdecl *)(uint32_t percent);
    bool envIs(const char *name, const char *a, const char *b)
    {
        const char *v = std::getenv(name);
        return v && (!std::strcmp(v, a) || !std::strcmp(v, b));
    }
    int dofAtStart()
    {
        int dof = (envIs("PS2TK_REMOVE_BLUR", "on", "1") || envIs("PS2TK_REMOVE_BLUR", "all", "2")) ? 1 : 0;
        if (envIs("PS2TK_DOF", "off", "1"))
            dof = 1;
        else if (envIs("PS2TK_DOF", "custom", "2"))
            dof = 2;
        else if (envIs("PS2TK_DOF", "original", "0"))
            dof = 0;
        return dof;
    }
    std::atomic<int> g_dof{dofAtStart()};
    std::atomic<int> g_dofStrength{[]
                                   {
                                       const char *v = std::getenv("PS2TK_DOF_STRENGTH");
                                       const int s = v && *v ? std::atoi(v) : 50;
                                       return s < 0 ? 0 : (s > 100 ? 100 : s);
                                   }()};
    std::atomic<bool> g_glow{!envIs("PS2TK_REMOVE_BLUR", "all", "2") && !envIs("PS2TK_GLOW", "off", "0")};
}

void ps2tkDofSet(int dof, int strength, bool glow)
{
    dof = dof < 0 ? 0 : (dof > 2 ? 2 : dof);
    strength = strength < 0 ? 0 : (strength > 100 ? 100 : strength);
    g_dof.store(dof);
    g_dofStrength.store(strength);
    g_glow.store(glow);
    static PostEffectsFn skip = nullptr; // looked up once the DLL is in (the bridge calls this again after loading it)
    static DofStrengthFn power = nullptr;
    if (HMODULE m = (!skip || !power) ? GetModuleHandleA("pcsx2gs.dll") : nullptr)
    {
        skip = reinterpret_cast<PostEffectsFn>(GetProcAddress(m, "pcsx2gs_doc_post_effects"));
        power = reinterpret_cast<DofStrengthFn>(GetProcAddress(m, "pcsx2gs_doc_dof_strength"));
    }
    if (skip)
        skip((dof == 1 ? 1u : 0u) | (glow ? 0u : 2u));
    if (power)
        power(dof == 2 ? static_cast<uint32_t>(strength) : 100u);
    static int logged = -1;
    const int key = dof | (strength << 2) | (glow ? 1 << 10 : 0);
    if (logged != key)
        std::fprintf(stderr, "[pcsx2-gs] depth of field: %s, glow %s%s\n",
                     dof == 0 ? "the game's" : dof == 1 ? "off" : (std::to_string(strength) + "% in gameplay (cutscenes the game's)").c_str(),
                     glow ? "on" : "off",
                     !skip ? " (pcsx2gs.dll lacks pcsx2gs_doc_post_effects)" : (!power && dof == 2) ? " (pcsx2gs.dll lacks pcsx2gs_doc_dof_strength)" : "");
    logged = key;
}

int ps2tkDof() { return g_dof.load(); }
int ps2tkDofStrength() { return g_dofStrength.load(); }
bool ps2tkGlow() { return g_glow.load(); }

#else // not Windows: the CPU raster only

namespace dodpcsx2
{
    void configure(const char *, int, int, const char *) {}
    void requestDisplay(uint32_t, uint32_t, int) {}
    void switchDisplay(int) {}
    int displayMode() { return 0; }
    bool attach(void *) { return false; }
    void hostTick() {}
    void shutdown() {}
    bool active() { return false; }
    bool asynchronous() { return false; }
    uint64_t takeGuestWaitNs() { return 0u; }
    uint32_t fieldsInFlight() { return 0u; }
    bool hdCgSupported() { return false; }
    const wchar_t* hdCgDefaultRoot() { return L""; }
    void hdCgFrame(const void*, uint32_t) {}
    bool hdMovieSupported() { return false; }
    void movieHalf(uint32_t) {}
    void setAspect(uint32_t) {}
    void hdMovieFrame(const HdMovieFrame &frame) { if (frame.done) frame.done(frame.user); }
    void gif(int, const uint8_t *, uint32_t) {}
    void vsync(const GSRegisters &) {}
    void reset() {}
    void readFifo(uint8_t *, uint32_t) {}
    void requestSnapshot(const char *) {}
    void requestLineCapture(const char *, bool, bool, const char *) {}
    uint64_t presents() { return 0u; }
    void prefetchScene(uint32_t) {}
    uint64_t queuedVsyncs() { return 0u; }
    void cgSubmit(uint32_t, bool) {}
    void setMenu(void (*)(const ::Pcsx2GsUi *, void *), void *) {}
    void setOsd(const char *, uint32_t, float, const char *) {}
    bool setOsdBanner(const char *) { return false; }
    void menuInput(uint32_t, uint32_t, float) {}
    bool menuChars(const uint32_t *, uint32_t) { return false; }
}

void ps2tkDofSet(int, int, bool) {}
int ps2tkDof() { return 0; }
int ps2tkDofStrength() { return 50; }
bool ps2tkGlow() { return true; }

#endif
