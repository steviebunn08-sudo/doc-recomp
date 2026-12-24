// Ours: DoC's external-GS install (main.cpp patch 0035 calls it before PS2Runtime::run). PCSX2's GS is used when
// pcsx2gs.dll sits next to the exe (the software GS is the fallback). Settings:
//   PS2TK_GS_SCALE   internal resolution 1..8 (default 4)
//   PS2TK_GS_VSYNC   0 off / 1 on (default) / 2 mailbox ("Fast"); settings.ini vsync=, the Insert menu (stop 66)
//   PS2TK_VOLUME     0..100 (default 100), PS2TK_MUTE=1: the game's sound (stop 66; settings.ini volume=, mute=)
//   PS2TK_GS_TEXTURES  folder holding replacements/ (an HD texture pack in PCSX2's layout, e.g. ...\SLUS-21419)
//   PS2TK_GS_TEXTURE_DUMP  1: save every texture drawn (PCSX2's dump) into <that folder, or textures\SLUS-21419
//                    next to the exe>\dumps, named as PCSX2 names them (stop 65; the Insert menu switches it live)
//   PS2TK_RESOLUTION 1080p / 1440p / 4k (or 2160p) / <width>x<height>: the window's picture size (16:9 sizes with
//                    widescreen, 4:3 ones with PS2TK_WIDESCREEN=off) and, unless PS2TK_GS_SCALE is set, the GS scale
//                    that draws at least that much detail (1080p 3, 1440p 4, 4k 6 at 16:9 or 5 at 4:3). Fullscreen
//                    without it: the main screen's height (stop 48)
//   PS2TK_DISPLAY    borderless (default since stop 48) / window / exclusive: fullscreen covers the window's
//                    monitor; exclusive asks for DXGI exclusive, which falls back to borderless (child window)
// PCSX2's GameIndex GS fixes for SLUS-21419 are always applied.
#include "dod_pcsx2_gs.h"
#include "../doc_region.h"
#include <atomic>
#include <cstdint>
void ps2tkWidescreenField(); // widescreen.cpp (stop 47)
bool ps2tkWidescreenOn();     // widescreen.cpp (stop 47)
bool ps2tkPortKeyHeld(int vk); // usb_hid_host.cpp (stop 83): a port key, or its Ctrl one (laptops)
#include "runtime/ps2tk_gs_hooks.h"

#include <cstdio>
#include <algorithm>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <mutex>
#include <string>
#include <chrono>
#include <vector>
#include <filesystem>
#include <iterator>
#include "../translations.h"

HMONITOR ps2tkChosenMonitor(); // launcher.cpp (stop 48)

namespace
{
    int envInt(const char *name, int fallback, int lo, int hi)
    {
        const char *v = std::getenv(name);
        if (!v || !*v)
            return fallback;
        const int n = std::atoi(v);
        return n < lo ? lo : (n > hi ? hi : n);
    }

    // Bytes handed to PCSX2's GS per GIF path (logged every 10 s while PS2TK_GS_STATS is set; tests).
    std::atomic<uint64_t> g_pathBytes[4]{};
    // GS -> host readbacks (each one makes the game thread wait until the GS worker has drained its queue).
    std::atomic<uint64_t> g_readFifoCalls{0}, g_readFifoBytes{0};

    // Stop 63: anti-aliasing (PS2TK_AA=off|fxaa|ss2|ss2_fxaa: 0 off, 1 FXAA, 2 supersampling 2x, 3 both) and AMD CAS
    // sharpening (PS2TK_SHARPEN=0..100, 0 = off), PCSX2's own FXAA and CAS passes. Supersampling draws at twice the
    // internal scale the picture needs (g_baseScale, at most 8) and the present shrinks it to the screen.
    int aaFromEnv()
    {
        const char *v = std::getenv("PS2TK_AA");
        if (!v || !*v)
            return 0;
        if (!std::strcmp(v, "fxaa") || !std::strcmp(v, "1"))
            return 1;
        if (!std::strcmp(v, "ss2") || !std::strcmp(v, "2"))
            return 2;
        if (!std::strcmp(v, "ss2_fxaa") || !std::strcmp(v, "3"))
            return 3;
        return 0;
    }
    std::atomic<int> g_antiAlias{aaFromEnv()};
    std::atomic<int> g_sharpen{envInt("PS2TK_SHARPEN", 0, 0, 100)};
    std::atomic<int> g_baseScale{0}; // 0 until ps2tkGsInstall worked it out
    int imageScale(int aa, int base) { return (aa >= 2) ? std::min(8, base * 2) : base; }

    // Stop 65: the folder textures are saved under (<root>\dumps) and whether saving is on.
    std::string g_textureRoot;
    std::atomic<bool> g_textureDump{false};

    std::wstring wideFromUtf8(const std::string &s)
    {
        if (s.empty())
            return {};
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }

    // PCSX2 makes <root>\dumps but not the folders above it.
    void makeTextureRoot()
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(wideFromUtf8(g_textureRoot)), ec);
    }

    std::string exeDirUtf8()
    {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        const std::wstring dir = std::filesystem::path(path).parent_path().wstring();
        const int n = WideCharToMultiByte(CP_UTF8, 0, dir.data(), static_cast<int>(dir.size()), nullptr, 0, nullptr, nullptr);
        std::string out(static_cast<size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, dir.data(), static_cast<int>(dir.size()), out.data(), n, nullptr, nullptr);
        return out;
    }
}

// Stop 65 (Insert menu, Graphics tab): saving textures on or off while the game runs (patches/pcsx2gs/0014).
void ps2tkTextureDumpSet(bool on)
{
    if (g_textureDump.exchange(on) == on)
        return;
    using TextureDumpFn = void(__cdecl *)(int on);
    static TextureDumpFn fn = nullptr;
    if (!fn)
        if (HMODULE m = GetModuleHandleA("pcsx2gs.dll"))
            fn = reinterpret_cast<TextureDumpFn>(GetProcAddress(m, "pcsx2gs_doc_texture_dump"));
    if (on)
        makeTextureRoot();
    if (fn)
        fn(on ? 1 : 0);
    std::fprintf(stderr, "[textures] saving %s%s\n", on ? "on" : "off", fn ? "" : " (pcsx2gs.dll lacks pcsx2gs_doc_texture_dump)");
}
bool ps2tkTextureDumping() { return g_textureDump.load(); }
std::string ps2tkTextureDumpFolder() { return g_textureRoot.empty() ? std::string() : g_textureRoot + "\\dumps"; }
int ps2tkTextureDumpCount() // files in the dumps folder (the Insert menu counts them when it opens)
{
    std::error_code ec;
    int n = 0;
    for (std::filesystem::directory_iterator it(std::filesystem::path(wideFromUtf8(ps2tkTextureDumpFolder())), ec), end;
         !ec && it != end; it.increment(ec))
        ++n;
    return n;
}

// Stop 63 (Insert menu, Graphics tab): changes anti-aliasing and sharpening while the game runs (pcsx2gs.dll applies
// them at its next vsync, patches/pcsx2gs/0012).
void ps2tkImageSet(int antiAlias, int sharpen)
{
    antiAlias = std::clamp(antiAlias, 0, 3);
    sharpen = std::clamp(sharpen, 0, 100);
    g_antiAlias.store(antiAlias);
    g_sharpen.store(sharpen);
    using ImageOptionsFn = void(__cdecl *)(int fxaa, int cas, int sharpness, float scale);
    static ImageOptionsFn fn = nullptr;
    if (!fn)
        if (HMODULE m = GetModuleHandleA("pcsx2gs.dll"))
            fn = reinterpret_cast<ImageOptionsFn>(GetProcAddress(m, "pcsx2gs_doc_image_options"));
    const int base = g_baseScale.load();
    if (fn && base > 0)
        fn((antiAlias & 1) ? 1 : 0, sharpen > 0 ? 1 : 0, sharpen, static_cast<float>(imageScale(antiAlias, base)));
    std::fprintf(stderr, "[gs] anti-aliasing %s, sharpening %d%%%s\n",
                 antiAlias == 0 ? "off" : antiAlias == 1 ? "FXAA" : antiAlias == 2 ? "supersampling 2x" : "supersampling 2x and FXAA",
                 sharpen, fn ? "" : " (pcsx2gs.dll lacks pcsx2gs_doc_image_options)");
}
int ps2tkAntiAlias() { return g_antiAlias.load(); }
int ps2tkSharpen() { return g_sharpen.load(); }

// Stop 66: vertical sync (0 off, 1 on, 2 fast = PCSX2's mailbox), changed while the game runs (patches/pcsx2gs/0015).
namespace
{
    std::atomic<int> g_vsync{envInt("PS2TK_GS_VSYNC", 1, 0, 2)};
}
void ps2tkVsyncSet(int mode)
{
    mode = std::clamp(mode, 0, 2);
    if (g_vsync.exchange(mode) == mode)
        return;
    using VsyncFn = void(__cdecl *)(int mode);
    static VsyncFn fn = nullptr;
    if (!fn)
        if (HMODULE m = GetModuleHandleA("pcsx2gs.dll"))
            fn = reinterpret_cast<VsyncFn>(GetProcAddress(m, "pcsx2gs_doc_vsync"));
    if (fn)
        fn(mode);
    std::fprintf(stderr, "[gs] vertical sync %s%s\n", mode == 0 ? "off" : mode == 1 ? "on" : "fast (mailbox)",
                 fn ? "" : " (pcsx2gs.dll lacks pcsx2gs_doc_vsync)");
}
int ps2tkVsync() { return g_vsync.load(); }

// Stop 66: volume (PS2TK_VOLUME=0..100, default 100) and mute (PS2TK_MUTE=1), for all the game's sound (raylib's
// master volume over the speaker stream). Any thread; the main thread applies it at its next host frame.
extern "C" void SetMasterVolume(float volume); // raylib
extern "C" bool IsAudioDeviceReady(void);      // raylib
namespace
{
    std::atomic<int> g_volume{envInt("PS2TK_VOLUME", 100, 0, 100)};
    std::atomic<bool> g_mute{[] { const char *v = std::getenv("PS2TK_MUTE"); return v && (std::strcmp(v, "1") == 0 || std::strcmp(v, "on") == 0); }()};
    std::atomic<bool> g_volumeDirty{true};

    void applyVolume()
    {
        if (!g_volumeDirty.load(std::memory_order_acquire) || !IsAudioDeviceReady())
            return;
        g_volumeDirty.store(false, std::memory_order_release);
        const int percent = g_volume.load();
        // Squared: the slider's middle sounds about half as loud (-12 dB) rather than barely quieter.
        const float gain = g_mute.load() ? 0.0f : (percent / 100.0f) * (percent / 100.0f);
        SetMasterVolume(gain);
        static bool first = true;
        if (!first || percent != 100 || g_mute.load())
            std::fprintf(stderr, "[sound] volume %d%%%s\n", percent, g_mute.load() ? ", muted" : "");
        first = false;
    }
}
void ps2tkVolumeSet(int percent, bool mute)
{
    g_volume.store(std::clamp(percent, 0, 100));
    g_mute.store(mute);
    g_volumeDirty.store(true, std::memory_order_release);
}
int ps2tkVolume() { return g_volume.load(); }
bool ps2tkMuted() { return g_mute.load(); }

// Stop 66: the Insert menu's "Take a screenshot" (taken by the next host frame, pcsx2gs_glue.cpp's F10 code).
namespace
{
    std::atomic<bool> g_screenshotAsked{false};
    std::mutex g_shotsMutex;
    std::vector<std::string> g_shots; // stop 70: the screenshots taken in this run (UTF-8), for the bug report
}
void ps2tkScreenshotRequest() { g_screenshotAsked.store(true); }
std::vector<std::string> ps2tkScreenshotsTaken()
{
    std::lock_guard<std::mutex> lock(g_shotsMutex);
    return g_shots;
}

// Stop 70: characters typed while the Insert menu is open go to its text box (the bug report's description). raylib
// queues the game window's characters (WM_CHAR, so the keyboard layout and dead keys are Windows' own) at each
// PollInputEvents, which runs right after the host tick, and empties the queue at the next one.
extern "C" int GetCharPressed(void);
extern "C" void *GetWindowHandle(void); // raylib: the game window's HWND
extern std::atomic<bool> g_ps2tkMenuOpen; // stall_watchdog.cpp
namespace
{
    // Stop 71: speech-to-text tools (the playtester's Wispr Flow) paste with a Ctrl+V sent in a few microseconds, and
    // other tools type a whole sentence at once. The menu reads its keys once a field (a quick Ctrl+V falls between
    // two reads), and raylib keeps 16 characters a frame. So a message hook on the window's thread takes every
    // WM_CHAR, and on Ctrl+V reads the clipboard at once, as any Windows text box does (a tool may put its old
    // clipboard back right after). The characters go to the menu at most 128 a host frame (pcsx2gs queues 512).
    std::mutex g_typedMutex;
    std::vector<uint32_t> g_typed;
    uint32_t g_typedHigh = 0; // a UTF-16 high surrogate waiting for its low half
    HHOOK g_typedHook = nullptr;
    std::atomic<bool> g_typedHooked{false};

    void pushTyped(uint32_t c) // under g_typedMutex
    {
        if (c >= 0xD800u && c <= 0xDBFFu)
        {
            g_typedHigh = c;
            return;
        }
        if (c >= 0xDC00u && c <= 0xDFFFu)
        {
            if (g_typedHigh)
                c = 0x10000u + ((g_typedHigh - 0xD800u) << 10) + (c - 0xDC00u);
            g_typedHigh = 0;
            if (c < 0x10000u)
                return;
        }
        else
            g_typedHigh = 0;
        if (c == 0x7Fu || (c < 0x20u && c != 0x0Au))
            return; // Enter, Backspace, Tab, Esc and Ctrl+letters are keys, not text
        if (g_typed.size() < 16384u)
            g_typed.push_back(c);
    }

    void pasteClipboard()
    {
        bool open = false;
        for (int i = 0; i < 5 && !(open = OpenClipboard(nullptr) != FALSE); ++i)
            Sleep(2); // the tool that set it may still hold it
        if (!open)
            return;
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT))
            if (const wchar_t *text = static_cast<const wchar_t *>(GlobalLock(h)))
            {
                std::lock_guard<std::mutex> lock(g_typedMutex);
                for (const wchar_t *c = text; *c; ++c)
                    if (*c != L'\r') // CR LF -> LF
                        pushTyped(*c == L'\t' ? 0x20u : static_cast<uint32_t>(*c));
                GlobalUnlock(h);
            }
        CloseClipboard();
    }

    LRESULT CALLBACK typedHook(int code, WPARAM removed, LPARAM lp)
    {
        if (code == HC_ACTION && removed == PM_REMOVE && g_ps2tkMenuOpen.load(std::memory_order_relaxed))
        {
            const MSG &m = *reinterpret_cast<const MSG *>(lp);
            if (m.message == WM_CHAR)
            {
                std::lock_guard<std::mutex> lock(g_typedMutex);
                pushTyped(static_cast<uint32_t>(m.wParam));
            }
            else if (m.message == WM_KEYDOWN && m.wParam == 'V' && (GetKeyState(VK_CONTROL) & 0x8000) &&
                     !(GetKeyState(VK_MENU) & 0x8000)) // the key state as of this message, however quick
                pasteClipboard();
        }
        return CallNextHookEx(g_typedHook, code, removed, lp);
    }

    void forwardMenuChars()
    {
        if (!g_typedHook)
            if (HWND window = static_cast<HWND>(GetWindowHandle()))
            {
                g_typedHook = SetWindowsHookExW(WH_GETMESSAGE, typedHook, nullptr, GetWindowThreadProcessId(window, nullptr));
                g_typedHooked.store(g_typedHook != nullptr);
                std::fprintf(stderr, "[menu] typing hook %s\n", g_typedHook ? "on" : "failed: raylib's characters only");
            }
        uint32_t chars[128];
        uint32_t n = 0;
        if (!g_typedHooked.load())
        {
            for (int c = GetCharPressed(); c > 0 && n < 32u; c = GetCharPressed())
                chars[n++] = static_cast<uint32_t>(c);
        }
        else
        {
            while (GetCharPressed() > 0) {} // the hook has them
            std::lock_guard<std::mutex> lock(g_typedMutex);
            if (!g_ps2tkMenuOpen.load(std::memory_order_relaxed))
                g_typed.clear();
            n = static_cast<uint32_t>(std::min<size_t>(g_typed.size(), 128u));
            std::copy(g_typed.begin(), g_typed.begin() + n, chars);
            g_typed.erase(g_typed.begin(), g_typed.begin() + n);
        }
        if (n && g_ps2tkMenuOpen.load(std::memory_order_relaxed))
            dodpcsx2::menuChars(chars, n);
    }
}

// Stop 71: true when the hook pastes Ctrl+V itself (the menu then keeps V away from ImGui, which would paste again).
bool ps2tkMenuPasteHooked() { return g_typedHooked.load(); }

// Stop 68: a note at the top left for a few seconds from any thread (the bug-report replay, bug_replay.cpp), shown
// by the next host frame like the screenshot's.
namespace
{
    std::mutex g_noteMutex;
    std::string g_noteText;
    double g_noteSeconds = 0.0;
    bool g_notePending = false;
}
void ps2tkOsdNote(const std::string &text, double seconds)
{
    std::lock_guard<std::mutex> lock(g_noteMutex);
    g_noteText = text;
    g_noteSeconds = seconds;
    g_notePending = true;
}
// Stop 86: is the graphics card keeping up? Players' logs showed supersampling (GS scale 6-8) on mid-range cards
// leaving 50-55 fields/s and 300-800 ms of every second waited on full GS queues. A second counts as slow when the
// game thread waited 100 ms or more on full GS queues and under 58 fields were shown; 5 slow seconds in the last 10
// mean "behind" (the Insert menu's Graphics tab says so). The first time in a run a note names the cure, and the log
// gets one line. A slow CPU (the opening movie on Zen 3) shows no such waits, so it does not count.
extern std::atomic<uint64_t> g_ps2tkGsBackpressureNs; // PS2Recomp patch 0071 (EeScheduler.cpp)
namespace
{
    std::atomic<bool> g_gpuBehind{false};
    void gpuBehindTick()
    {
        static auto last = std::chrono::steady_clock::now();
        static uint64_t lastNs = g_ps2tkGsBackpressureNs.load(std::memory_order_relaxed);
        static uint64_t lastPresents = dodpcsx2::presents();
        static uint32_t slowBits = 0; // one bit a second, the newest lowest
        static bool noted = false;
        const auto now = std::chrono::steady_clock::now();
        const double span = std::chrono::duration<double>(now - last).count();
        if (span < 1.0)
            return;
        const uint64_t ns = g_ps2tkGsBackpressureNs.load(std::memory_order_relaxed);
        const uint64_t presents = dodpcsx2::presents();
        const double waitMs = (ns - lastNs) / 1e6 / span, fields = (presents - lastPresents) / span;
        last = now;
        lastNs = ns;
        lastPresents = presents;
        slowBits = ((slowBits << 1) | ((waitMs >= 100.0 && fields < 58.0) ? 1u : 0u)) & 0x3FFu;
        int slow = 0;
        for (uint32_t b = slowBits; b; b &= b - 1u)
            ++slow;
        const bool behind = slow >= 5;
        if (behind && !g_gpuBehind.load())
        {
            const int aa = g_antiAlias.load();
            std::fprintf(stderr, "[gpu] the graphics card is falling behind: GS scale %d%s, %.0f ms/s waited on full GS "
                                 "queues, %.1f fields/s\n",
                         imageScale(aa, g_baseScale.load()), aa >= 2 ? " (supersampling 2x)" : "", waitMs, fields);
            if (!noted)
            {
                noted = true;
                ps2tkOsdNote(ps2tkTr(aa >= 2 ? "The graphics card is falling behind: Insert > Graphics > Anti-aliasing, "
                                               "FXAA or Off is lighter"
                                             : "The graphics card is falling behind: a lower Resolution in the settings "
                                               "window is lighter"),
                             8.0);
            }
        }
        g_gpuBehind.store(behind);
    }
}
bool ps2tkGpuBehind() { return g_gpuBehind.load(); }
int ps2tkGsScale() { return imageScale(g_antiAlias.load(), g_baseScale.load()); }

void ps2tkReplaySave(int how); // bug_replay.cpp (stop 68): 0 F7, 1 the Insert menu

// Stop 66: the Insert menu learns of an Alt+Enter switch (ingame_menu.cpp), settings.ini keeps it (launcher.cpp).
void ps2tkMenuDisplaySwitched(int display);
void ps2tkSettingsSaveDisplay(bool window);

// Stop 49: the stats box as the Insert menu sees it: Want = -1 (nothing asked) / 0 / 1, Shown = on screen now.
std::atomic<int> g_ps2tkOsdWant{-1};
std::atomic<int> g_ps2tkOsdShown{0};
// Stop 49: the Insert menu (ingame_menu.cpp); true while it is open (it holds the game in its vsync).
bool ps2tkMenuVsync(const GSRegisters &regs);

// The runtime's wait counters (patch 0047): EeScheduler.cpp and gs_frontend.cpp.
extern std::atomic<uint64_t> g_ps2tkEePacingWaitNs, g_ps2tkEeIdleWaitNs, g_ps2tkVblankLateNs, g_ps2tkVblanks;
extern std::atomic<uint64_t> g_ps2tkGsSyncWaitNs;
// Patch 0061: game frame counters (Kernel/Stubs/GS.cpp) and sound gaps (ps2_audio.cpp).
extern std::atomic<uint64_t> g_ps2tkGsSwaps, g_ps2tkGsSyncVs, g_ps2tkGsSwapMaxGapNs;
extern std::atomic<uint32_t> g_ps2tkAudioGaps;
// Ours (stop 46): HD movies (hd_movies.cpp).
void ps2tkHdMovieGif(int path, const uint8_t *data, uint32_t sizeBytes);
bool ps2tkHdMovieGifBefore(int path, const uint8_t *data, uint32_t sizeBytes); // stop 50: subtitles in both halves
void ps2tkHdMovieField();
void ps2tkHdMovieReset();
void ps2tkHdMovieShutdown();

namespace
{

    // PS2TK_GS_SNAPSHOT=250,340,... (tests): PCSX2's picture as gs_<s>.bmp at those seconds after start.
    void hostTickWithSnapshots()
    {
        dodpcsx2::hostTick();
        forwardMenuChars(); // stop 70
        static std::vector<int> at = [] {
            std::vector<int> v;
            if (const char *e = std::getenv("PS2TK_GS_SNAPSHOT"))
                for (const char *c = e; *c;)
                {
                    v.push_back(std::atoi(c));
                    while (*c && *c != ',')
                        ++c;
                    if (*c)
                        ++c;
                }
            return v;
        }();
        static const auto start = std::chrono::steady_clock::now();
        const int sec = static_cast<int>(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        // Ours (stop 40): one sampler a second feeds both the [gs-stats] log line (every 5 s, as before) and the
        // on-screen stats. Stop 49: PS2TK_OSD=1 (or "compact") = a thin banner centred across the top (FPS, frame
        // time, CPU, sound gaps), 2 (or "detailed") = the banner plus a second row of the GS / EE numbers; F1 (as in Steam) goes
        // off -> compact -> detailed -> off while the game window has the focus; the Insert menu sets it too.
        static const bool stats = std::getenv("PS2TK_GS_STATS") != nullptr;
        static int osd = [] {
            const char *v = std::getenv("PS2TK_OSD");
            if (!v || !*v || std::strcmp(v, "0") == 0 || std::strcmp(v, "off") == 0)
                return 0;
            return (std::strcmp(v, "2") == 0 || std::strcmp(v, "detailed") == 0) ? 2 : 1;
        }();
        static int lastStat = 0;
        static bool f1Was = false;
        {
            const bool f1 = ps2tkPortKeyHeld(VK_F1); // stop 83: or its Ctrl key (laptops)
            const int before = osd;
            if (f1 && !f1Was)
            {
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                if (pid == GetCurrentProcessId())
                    osd = (osd + 1) % 3;
            }
            // Stop 49: the Insert menu's choice (ingame_menu.cpp).
            if (const int want = g_ps2tkOsdWant.exchange(-1); want >= 0 && want <= 2)
                osd = want;
            if (osd != before)
            {
                dodpcsx2::setOsd(nullptr, 0u, 0.0f, nullptr);
                dodpcsx2::setOsdBanner(nullptr);
            }
            g_ps2tkOsdShown.store(osd);
            f1Was = f1;
            // Stop 66: Alt+Enter switches between fullscreen and a window (kept in settings.ini for the next start).
            // Enter does not reach the game while Alt is held (patch 0072, usb_hid_host.cpp). Not F11: the game's
            // keyboard has F11 / F12 for the mouse's side buttons (stop 52), which players bind (melee).
            static bool switchWas = false;
            const bool switchKey = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0 && (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
            if (switchKey && !switchWas)
            {
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                if (pid == GetCurrentProcessId() && dodpcsx2::active())
                {
                    const bool toWindow = dodpcsx2::displayMode() != 0;
                    dodpcsx2::switchDisplay(toWindow ? 0 : 1);
                    ps2tkMenuDisplaySwitched(toWindow ? 1 : 0);
                    ps2tkSettingsSaveDisplay(toWindow);
                }
            }
            switchWas = switchKey;
            applyVolume(); // stop 66
            // Stop 66: F10 (or the Insert menu's "Take a screenshot") saves the picture (the GS's image at its internal
            // resolution, without this note or the menu) as screenshots\DoC_<date>_<time>.png next to the exe; a note
            // shows at the top left for 2 s. The keyboard's F10 does not reach the game (usb_hid_host.cpp).
            // PS2TK_KEY_LOG=1 (tests): the virtual-key code of each key that goes down while the game is in front
            // (only then), to see what a keyboard really sends (stop 66: F12 did nothing on the playtester's).
            static const bool keyLog = std::getenv("PS2TK_KEY_LOG") != nullptr;
            if (keyLog)
            {
                static bool keyWas[256] = {};
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                const bool front = pid == GetCurrentProcessId();
                for (int vk = 1; vk < 255; ++vk)
                {
                    const bool down = front && (GetAsyncKeyState(vk) & 0x8000) != 0;
                    if (down && !keyWas[vk])
                        std::fprintf(stderr, "[keys] down vk 0x%02X\n", vk);
                    keyWas[vk] = down;
                }
            }
            static bool f10Was = false;
            static std::chrono::steady_clock::time_point noteUntil{};
            const bool f10 = ps2tkPortKeyHeld(VK_F10); // stop 83: or its Ctrl key (laptops)
            const bool asked = g_screenshotAsked.exchange(false);
            if ((f10 && !f10Was) || asked)
            {
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                if ((asked || pid == GetCurrentProcessId()) && dodpcsx2::active())
                {
                    const std::string dir = exeDirUtf8() + "\\screenshots";
                    std::error_code ec;
                    std::filesystem::create_directories(std::filesystem::path(wideFromUtf8(dir)), ec);
                    SYSTEMTIME t{};
                    GetLocalTime(&t);
                    char name[64];
                    std::snprintf(name, sizeof(name), "DoC_%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay,
                                  t.wHour, t.wMinute, t.wSecond);
                    std::string path = dir + "\\" + name + ".png";
                    for (int n = 2; std::filesystem::exists(std::filesystem::path(wideFromUtf8(path)), ec) && n < 100; ++n)
                        path = dir + "\\" + name + "_" + std::to_string(n) + ".png";
                    dodpcsx2::requestSnapshot(path.c_str());
                    std::fprintf(stderr, "[screenshot] %s\n", path.c_str());
                    {
                        std::lock_guard<std::mutex> lock(g_shotsMutex);
                        g_shots.push_back(path);
                    }
                    const std::string note = (std::string(ps2tkTr("Screenshot saved: ")) + "screenshots\\") +
                                             path.substr(path.find_last_of('\\') + 1);
                    dodpcsx2::setOsd(note.c_str(), 0x000F102Eu, 0.85f, nullptr); // the menus' maroon, R in the low byte
                    noteUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
                }
            }
            f10Was = f10;
            // Stop 68: F7 saves the bug-report replay (the last 5 s and the next 2, bug_replay.cpp); the keyboard's F7
            // does not reach the game (usb_hid_host.cpp) and cannot be a controller key (pad_keys.cpp).
            static bool f7Was = false;
            const bool f7 = ps2tkPortKeyHeld(VK_F7); // stop 83: or its Ctrl key (laptops)
            if (f7 && !f7Was)
            {
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                if (pid == GetCurrentProcessId() && dodpcsx2::active())
                    ps2tkReplaySave(0);
            }
            f7Was = f7;
            {
                std::lock_guard<std::mutex> lock(g_noteMutex);
                if (g_notePending)
                {
                    g_notePending = false;
                    dodpcsx2::setOsd(g_noteText.c_str(), 0x000F102Eu, 0.85f, nullptr);
                    noteUntil = std::chrono::steady_clock::now() +
                                std::chrono::milliseconds(static_cast<int>(g_noteSeconds * 1000.0));
                }
            }
            if (noteUntil != std::chrono::steady_clock::time_point{} && std::chrono::steady_clock::now() >= noteUntil)
            {
                noteUntil = {};
                dodpcsx2::setOsd(nullptr, 0u, 0.0f, nullptr);
            }
            // Ours (stop 45): PS2TK_FIELD_KEY=<dir>: F8 saves every one of the next 300 fields there (see the jitter
            // frame by frame), each in its own numbered sub-folder.
            static const char *fieldKeyDir = std::getenv("PS2TK_FIELD_KEY");
            static bool f8Was = false;
            static int f8Shots = 0;
            const bool f8 = fieldKeyDir && ps2tkPortKeyHeld(VK_F8); // stop 83: or Ctrl+8
            if (f8 && !f8Was)
            {
                DWORD pid = 0;
                GetWindowThreadProcessId(GetForegroundWindow(), &pid);
                if (pid == GetCurrentProcessId())
                {
                    const std::string dir = std::string(fieldKeyDir) + "/k" + std::to_string(++f8Shots);
                    CreateDirectoryA(fieldKeyDir, nullptr);
                    CreateDirectoryA(dir.c_str(), nullptr);
                    // PS2TK_FIELD_KEY_COUNT=<fields> (default 300, 5 s)
                    static const uint64_t count = [] { const char *v = std::getenv("PS2TK_FIELD_KEY_COUNT"); const uint64_t n = v ? std::strtoull(v, nullptr, 10) : 0u; return n ? n : 300u; }();
                    std::fprintf(stderr, "[field-key] F8: next %llu fields into %s\n", static_cast<unsigned long long>(count), dir.c_str());
                    dodpcsx2::requestFieldShots(dir.c_str(), count);
                    // Stop 57: PS2TK_FIELD_KEY_DRAWS=1 also saves the draw list and PCSX2's dump of each draw (with
                    // the textures it reads) into <dir>/cap (which texture a prompt over a movie comes from).
                    static const bool draws = std::getenv("PS2TK_FIELD_KEY_DRAWS") != nullptr;
                    if (draws && CreateDirectoryA((dir + "/cap").c_str(), nullptr) &&
                        CreateDirectoryA((dir + "/cap/draws").c_str(), nullptr))
                        dodpcsx2::requestLineCapture((dir + "/cap").c_str(), false, false,
                                                     "Dirge of Cerberus " DOC_REGION_SERIAL " (F8 capture)");
                }
            }
            f8Was = f8;
        }
        gpuBehindTick();
        static const auto sampleStart = std::chrono::steady_clock::now();
        static auto lastSample = sampleStart;
        const auto nowSample = std::chrono::steady_clock::now();
        const double sampleSpan = std::chrono::duration<double>(nowSample - lastSample).count();
        if ((stats || osd) && sampleSpan >= 1.0)
        {
            lastSample = nowSample;
            // Accumulated for the 5 s log line; the box shows the last second.
            static double accWait = 0, accPacing = 0, accIdle = 0, accSync = 0, accLate = 0;
            static uint64_t accVblanks = 0;
            static uint64_t lastPresents = 0, lastCalls = 0, lastSwaps = 0, lastSyncVs = 0;
            static uint64_t logPresents = 0, logCalls = 0, logSwaps = 0;
            static double logGapMs = 0;
            const uint64_t presents = dodpcsx2::presents();
            const uint64_t calls = g_readFifoCalls.load();
            const uint64_t swaps = g_ps2tkGsSwaps.load(std::memory_order_relaxed);
            const uint64_t syncVs = g_ps2tkGsSyncVs.load(std::memory_order_relaxed);
            const double gapMs = g_ps2tkGsSwapMaxGapNs.exchange(0) / 1e6;
            // Game thread time spent waiting for the GS worker (fields in flight, queue full, readback flushes).
            const double waitMs = dodpcsx2::takeGuestWaitNs() / 1e6;
            const double pacingMs = g_ps2tkEePacingWaitNs.exchange(0) / 1e6;
            const double idleMs = g_ps2tkEeIdleWaitNs.exchange(0) / 1e6;
            const double syncMs = g_ps2tkGsSyncWaitNs.exchange(0) / 1e6;
            const double lateMs = g_ps2tkVblankLateNs.exchange(0) / 1e6;
            const uint64_t vblanks = g_ps2tkVblanks.exchange(0);
            accWait += waitMs; accPacing += pacingMs; accIdle += idleMs; accSync += syncMs; accLate += lateMs;
            accVblanks += vblanks;
            logGapMs = std::max(logGapMs, gapMs);
            // The process's CPU use over the last second, as a share of all cores (as Task Manager shows it).
            static uint64_t lastCpu100ns = 0;
            static const double cores = [] { SYSTEM_INFO si{}; GetSystemInfo(&si); return double(std::max<DWORD>(1, si.dwNumberOfProcessors)); }();
            FILETIME created{}, exited{}, kernel{}, user{};
            uint64_t cpu100ns = lastCpu100ns;
            if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
                cpu100ns = ((uint64_t(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime) +
                           ((uint64_t(user.dwHighDateTime) << 32) | user.dwLowDateTime);
            const double cpuPercent = lastCpu100ns ? (cpu100ns - lastCpu100ns) / 1e7 / sampleSpan / cores * 100.0 : 0.0;
            lastCpu100ns = cpu100ns;
            static uint32_t lastGaps = 0;
            const uint32_t gaps = g_ps2tkAudioGaps.load(std::memory_order_relaxed);
            const bool newGaps = gaps != lastGaps;
            lastGaps = gaps;
            bool bannerShown = false;
            if (osd != 0)
            {
                const double fps = (presents - lastPresents) / sampleSpan;
                const int t = static_cast<int>(std::chrono::duration<double>(nowSample - sampleStart).count());
                char banner[640];
                int n = std::snprintf(banner, sizeof(banner), "%.0f\tFPS%s\n%.1f\tms\n%.0f%%\tCPU\n%u\tsound gaps%s", fps,
                                      fps < 57.0 ? "\t!" : "", fps > 0.5 ? 1000.0 / fps : 0.0, cpuPercent, gaps,
                                      newGaps ? "\t!" : "");
                if (osd == 2 && n > 0 && n < int(sizeof(banner)))
                    std::snprintf(banner + n, sizeof(banner) - n,
                                  "\n-\n%d:%02d\tplayed\n%.0f\tms/s GS wait\n%.1f\tms VBlank late\n%.0f\treadbacks/s\n"
                                  "%.0f\tms/s EE pacing\n%.0f\tms/s idle\n%.0f\tsyncV/s",
                                  t / 60, t % 60, waitMs / sampleSpan, vblanks ? lateMs / double(vblanks) : 0.0,
                                  (calls - lastCalls) / sampleSpan, pacingMs / sampleSpan, idleMs / sampleSpan,
                                  (syncVs - lastSyncVs) / sampleSpan);
                bannerShown = dodpcsx2::setOsdBanner(banner); // drawn by the DLL (patches/pcsx2gs/0005)
            }
            if (osd != 0 && !bannerShown) // a DLL without the banner: the stop 40 box at the top left
            {
                const int t = static_cast<int>(std::chrono::duration<double>(nowSample - sampleStart).count());
                char text[512];
                std::snprintf(text, sizeof(text),
                              "%d:%02d  fields %.0f/s\n"
                              "GS wait %.0f ms/s  VBlank late %.1f ms  readbacks %.0f/s\n"
                              "EE pacing %.0f  idle %.0f ms/s  sound gaps %u  syncV %.0f/s",
                              t / 60, t % 60, (presents - lastPresents) / sampleSpan,
                              waitMs / sampleSpan, vblanks ? lateMs / double(vblanks) : 0.0,
                              (calls - lastCalls) / sampleSpan, pacingMs / sampleSpan, idleMs / sampleSpan,
                              g_ps2tkAudioGaps.load(std::memory_order_relaxed), (syncVs - lastSyncVs) / sampleSpan);
                dodpcsx2::setOsd(text, 0x000000FFu, 0.55f, nullptr);
            }
            lastPresents = presents;
            lastCalls = calls;
            lastSwaps = swaps;
            lastSyncVs = syncVs;
            if (stats && sec >= lastStat + 5)
            {
                const int span = sec - lastStat;
                lastStat = sec;
                std::fprintf(stderr,
                             "[gs-stats] %d s: %.1f presents/s; game thread waits ms/s: GS worker %.0f, EE pacing %.0f, EE idle "
                             "%.0f, own GS sync %.0f; VBlank late avg %.2f ms; readbacks %.1f/s; game frames %.1f/s, longest %.0f ms\n",
                             sec, double(presents - logPresents) / span, accWait / span, accPacing / span, accIdle / span,
                             accSync / span, accVblanks ? accLate / double(accVblanks) : 0.0, double(calls - logCalls) / span,
                             double(swaps - logSwaps) / span, logGapMs);
                logPresents = presents;
                logCalls = calls;
                logSwaps = swaps;
                logGapMs = 0;
                accWait = accPacing = accIdle = accSync = accLate = 0;
                accVblanks = 0;
            }
        }
        for (int &t : at)
            if (t >= 0 && sec >= t)
            {
                char name[64];
                std::snprintf(name, sizeof(name), "gs_%d.bmp", t);
                dodpcsx2::requestSnapshot(name);
                t = -1;
            }
    }

    void countedReadFifo(uint8_t *dst, uint32_t sizeBytes)
    {
        g_readFifoCalls.fetch_add(1, std::memory_order_relaxed);
        g_readFifoBytes.fetch_add(sizeBytes, std::memory_order_relaxed);
        dodpcsx2::readFifo(dst, sizeBytes);
    }

    void countedGif(int path, const uint8_t *data, uint32_t sizeBytes)
    {
        if (path >= 1 && path <= 3)
            g_pathBytes[path].fetch_add(sizeBytes, std::memory_order_relaxed);
        if (!ps2tkHdMovieGifBefore(path, data, sizeBytes)) // a movie's subtitle packet may be sent moved
            dodpcsx2::gif(path, data, sizeBytes);
        ps2tkHdMovieGif(path, data, sizeBytes); // after: an HD picture queued there follows the points it replaces
    }

    void countedVsync(const GSRegisters &regs)
    {
        ps2tkHdMovieField();
        ps2tkWidescreenField();
        dodpcsx2::vsync(regs);
        ps2tkMenuVsync(regs); // stop 49: Insert opens the menu; the game waits here until it is closed
    }

    std::atomic<uint64_t> g_resets{0};
    void countedReset()
    {
        const uint64_t n = g_resets.fetch_add(1) + 1;
        if (n <= 5 || (n % 100) == 0)
            std::fprintf(stderr, "[gs] CSR.RESET #%llu\n", static_cast<unsigned long long>(n));
        ps2tkHdMovieReset();
        dodpcsx2::reset();
    }

    bool attachGs(void *window)
    {
        if (!dodpcsx2::attach(window))
            return false;
        ps2tk_gs::Hooks &h = ps2tk_gs::hooks();
        h.gif = &countedGif;
        h.vsync = &countedVsync;
        h.reset = &countedReset;
        h.readFifo = &countedReadFifo;
        h.exclusive = true; // our software GS draws nothing while PCSX2's does
        std::fprintf(stderr, "[gs] PCSX2's GS presents (pcsx2gs.dll)\n");
        return true;
    }
}

void ps2tkGsInstall()
{
    // The runtime's software GS is the safety net: when pcsx2gs.dll is missing or fails to open, attach() returns
    // false and the runtime draws and presents itself.
    // PCSX2 GameIndex, SLUS-21419: autoFlush 1 (lighting), halfPixelOffset 5 (ghosting), nativeScaling 2
    // (post-processing), recommendedBlendingLevel 4 (light brightness).
    std::string options = "autoflush=1;half_pixel_offset=5;native_scaling=2;blending=4;anisotropy=16";
    // Stop 69: pcsx2gs.dll waits for the GPU after every present (patch 0017), which stops the boot logos jumping
    // a line on some fields. PS2TK_GPU_SYNC=off leaves the GPU a field or more behind, as PCSX2 does.
    if (const char *sync = std::getenv("PS2TK_GPU_SYNC"); sync && std::strcmp(sync, "off") == 0)
        options += ";gpu_sync=0";
    // Stop 65: the texture folder is always given, so saving textures can be switched on while playing: the pack's
    // folder (saved textures are then the ones the pack lacks), else textures\SLUS-21419 next to the exe, only for
    // saving (texture_load=0, patch 0014).
    if (const char *tex = std::getenv("PS2TK_GS_TEXTURES"); tex && *tex)
    {
        g_textureRoot = tex;
        options += std::string(";texture_dir=") + tex + ";texture_precache=1";
    }
    else
    {
        g_textureRoot = exeDirUtf8() + "\\textures\\" DOC_REGION_SERIAL;
        options += ";texture_dir=" + g_textureRoot + ";texture_load=0";
    }
    if (const char *dump = std::getenv("PS2TK_GS_TEXTURE_DUMP"); dump && std::strcmp(dump, "1") == 0)
    {
        g_textureDump.store(true);
        makeTextureRoot();
        options += ";texture_dump=1";
        std::fprintf(stderr, "[textures] saving into %s\n", ps2tkTextureDumpFolder().c_str());
    }
    // Ours (stop 43, tests): PS2TK_GS_OPTIONS=<key=value;...> is added after these (later keys win), e.g. PCSX2's
    // draw dumps: dump_dir=<folder>;dump_field=<n>;dump_output=1.
    if (const char *extra = std::getenv("PS2TK_GS_OPTIONS"); extra && *extra)
        options += std::string(";") + extra;
    // Stop 47: output size and display mode.
    const bool wide = ps2tkWidescreenOn();
    uint32_t width = 0u, height = 0u;
    if (const char *res = std::getenv("PS2TK_RESOLUTION"); res && *res)
    {
        std::string r(res);
        std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (r == "1080p" || r == "1080")
            height = 1080u;
        else if (r == "1440p" || r == "1440")
            height = 1440u;
        else if (r == "4k" || r == "2160p" || r == "2160")
            height = 2160u;
        else if (unsigned w = 0, h = 0; std::sscanf(r.c_str(), "%ux%u", &w, &h) == 2 && w >= 320u && h >= 224u)
            width = w, height = h;
        else
            std::fprintf(stderr, "[display] PS2TK_RESOLUTION=%s not understood (1080p, 1440p, 4k or <w>x<h>)\n", res);
        if (height != 0u && width == 0u)
            width = wide ? (height * 16u + 8u) / 9u : height * 4u / 3u;
    }
    int display = 1; // borderless fullscreen by default (stop 48, the playtester's choice)
    if (const char *d = std::getenv("PS2TK_DISPLAY"); d && *d)
    {
        if (std::strcmp(d, "window") == 0 || std::strcmp(d, "windowed") == 0)
            display = 0;
        else if (std::strcmp(d, "exclusive") == 0)
            display = 2;
    }
    if (display != 0 && height == 0u)
    {
        // Fullscreen with no size asked for: draw for the chosen screen (PS2TK_MONITOR, launcher.cpp) or the main one,
        // in physical pixels whatever Windows' scaling.
        MONITORINFOEXW screen{};
        screen.cbSize = sizeof(screen);
        const HMONITOR chosen = ps2tkChosenMonitor();
        const wchar_t *device = (chosen && GetMonitorInfoW(chosen, &screen)) ? screen.szDevice : nullptr;
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsW(device, ENUM_CURRENT_SETTINGS, &mode) && mode.dmPelsHeight >= 224u)
        {
            height = mode.dmPelsHeight;
            width = wide ? std::min<uint32_t>(mode.dmPelsWidth, (height * 16u + 8u) / 9u) : height * 4u / 3u;
        }
    }
    if (display == 2)
        options += ";exclusive_fullscreen=1";
    int scale = 4;
    if (height != 0u)
    {
        // Enough GS detail for the picture: the game draws 640x448; at 16:9 those 640 columns fill the full width.
        const double content = wide ? height * 16.0 / 9.0 : height * 4.0 / 3.0;
        scale = static_cast<int>(std::ceil(std::max(height / 448.0, std::min<double>(width, content) / 640.0) - 0.01));
    }
    scale = envInt("PS2TK_GS_SCALE", scale, 1, 8);
    // Stop 63: anti-aliasing and sharpening as the run starts (the Insert menu changes them later: ps2tkImageSet).
    g_baseScale.store(scale);
    const int aa = g_antiAlias.load(), sharpen = g_sharpen.load();
    scale = imageScale(aa, scale);
    options += std::string(";fxaa=") + ((aa & 1) ? "1" : "0") + ";cas=" + (sharpen > 0 ? "1" : "0") +
               ";cas_sharpness=" + std::to_string(sharpen);
    dodpcsx2::requestDisplay(width, height, display);
    std::fprintf(stderr, "[display] %s, %s, picture %ux%u, GS scale %d%s, FXAA %s, sharpening %d%%\n",
                 display == 2 ? "exclusive fullscreen" : display == 1 ? "borderless fullscreen" : "window",
                 wide ? "16:9" : "4:3", width, height, scale, aa >= 2 ? " (supersampling 2x)" : "", (aa & 1) ? "on" : "off", sharpen);
    dodpcsx2::configure("pcsx2", scale, g_vsync.load(), options.c_str()); // stop 66: the Insert menu changes it later
    ps2tk_gs::Hooks &h = ps2tk_gs::hooks();
    h.attach = &attachGs;
    h.hostTick = &hostTickWithSnapshots;
    h.shutdown = [] { ps2tkHdMovieShutdown(); dodpcsx2::shutdown(); };
}
