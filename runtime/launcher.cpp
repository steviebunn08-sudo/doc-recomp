// Stop 48: the settings window ("launcher", titled DoC Recomp: no game title or art, on purpose) shown before the game starts, and the monitor choice.
//
// A small native window: display mode, monitor, resolution, widescreen, the stats box, removing the game's blur
// (stop 51), and "show this window at every start". Play (Enter) starts the game, Quit (Esc) leaves. The choices are
// kept in settings.ini next to the exe and handed to the rest of the port as the usual PS2TK_* settings, so a setting
// already in the environment (scripted runs, a shortcut) always wins and the window never overrides it.
//
//   PS2TK_LAUNCHER=off   never show the window (scripted runs); =on shows it even when turned off in settings.ini
//   Shift held at start  shows the window even when "show at every start" is off
//   PS2TK_MONITOR=<n>    the screen to play on: 1, 2, ... in the window's list order, or a Windows device name
//                        (\\.\DISPLAY2); empty or 0 = the main screen
//
// It runs from a static object's constructor, before main(), like profiler.cpp: nothing in PS2Recomp changes.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <dxgi.h>

// Current Windows control looks (common controls 6) for the window's buttons, boxes and lists.
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <io.h>
#include <map>
#include <string>
#include <vector>

#include "doc_region.h"
#include "doc_version.h"
#include "ps2tk_settings.h"
#include "system_language.h"
#include "themed_box.h"
#include "translations.h"

namespace
{
    std::string utf8(const std::wstring &w)
    {
        if (w.empty())
            return {};
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(static_cast<size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    std::wstring wide(const std::string &s)
    {
        if (s.empty())
            return {};
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }

    std::filesystem::path exeDir()
    {
        wchar_t path[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        return std::filesystem::path(std::wstring(path, n)).parent_path();
    }

    // Stop 84: message boxes and list items in the system's language (translations.cpp).
    int box(HWND owner, const wchar_t *text, const wchar_t *title, UINT type)
    {
        themed::g_buttonText = [](const wchar_t *t) { return ps2tkTr(t); };
        return themed::box(owner, ps2tkTr(text).c_str(), title, type);
    }
    void addItem(HWND list, const std::wstring &text)
    {
        SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ps2tkTr(text.c_str()).c_str()));
    }

    // ---- Monitors --------------------------------------------------------------------------------------------------

    struct Monitor
    {
        HMONITOR handle = nullptr;
        std::wstring device; // \\.\DISPLAY1
        std::wstring name;   // the screen's own name (EDID), e.g. "LG TV"
        RECT rect{};         // desktop coordinates, physical pixels (the process is DPI aware)
        int width = 0, height = 0, hz = 0;
        bool primary = false;
    };

    // Friendly names from the display configuration (the names Windows' Display settings show).
    std::map<std::wstring, std::wstring> screenNames()
    {
        std::map<std::wstring, std::wstring> names;
        UINT32 paths = 0, modes = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes) != ERROR_SUCCESS)
            return names;
        std::vector<DISPLAYCONFIG_PATH_INFO> p(paths);
        std::vector<DISPLAYCONFIG_MODE_INFO> m(modes);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, p.data(), &modes, m.data(), nullptr) != ERROR_SUCCESS)
            return names;
        for (UINT32 i = 0; i < paths; ++i)
        {
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
            source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            source.header.size = sizeof(source);
            source.header.adapterId = p[i].sourceInfo.adapterId;
            source.header.id = p[i].sourceInfo.id;
            DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
            target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
            target.header.size = sizeof(target);
            target.header.adapterId = p[i].targetInfo.adapterId;
            target.header.id = p[i].targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&source.header) == ERROR_SUCCESS &&
                DisplayConfigGetDeviceInfo(&target.header) == ERROR_SUCCESS && target.monitorFriendlyDeviceName[0])
                names[source.viewGdiDeviceName] = target.monitorFriendlyDeviceName;
        }
        return names;
    }

    // The screens in a stable order: the main screen first, then left to right.
    std::vector<Monitor> monitors()
    {
        std::vector<Monitor> list;
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM user) -> BOOL
        {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(h, &info))
                return TRUE;
            Monitor m;
            m.handle = h;
            m.device = info.szDevice;
            m.rect = info.rcMonitor;
            m.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode))
                m.width = static_cast<int>(mode.dmPelsWidth), m.height = static_cast<int>(mode.dmPelsHeight),
                m.hz = static_cast<int>(mode.dmDisplayFrequency);
            else
                m.width = info.rcMonitor.right - info.rcMonitor.left, m.height = info.rcMonitor.bottom - info.rcMonitor.top;
            reinterpret_cast<std::vector<Monitor> *>(user)->push_back(m);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&list));
        const auto names = screenNames();
        for (Monitor &m : list)
            if (auto it = names.find(m.device); it != names.end())
                m.name = it->second;
        std::stable_sort(list.begin(), list.end(), [](const Monitor &a, const Monitor &b)
        {
            if (a.primary != b.primary)
                return a.primary;
            return a.rect.left != b.rect.left ? a.rect.left < b.rect.left : a.rect.top < b.rect.top;
        });
        return list;
    }

    std::wstring monitorLabel(const Monitor &m, size_t index)
    {
        wchar_t text[256];
        std::swprintf(text, std::size(text), L"%zu: %ls  (%dx%d%ls%ls)", index + 1,
                      m.name.empty() ? m.device.c_str() : m.name.c_str(), m.width, m.height,
                      m.hz > 1 ? (L" " + std::to_wstring(m.hz) + L" Hz").c_str() : L"", m.primary ? ps2tkTr(L", main screen").c_str() : L"");
        return text;
    }

    // ---- Settings file ---------------------------------------------------------------------------------------------

    // Stop 63: anti-aliasing (settings.ini / PS2TK_AA name, label), and the sharpening levels the lists offer.
    const char *const kAntiAlias[][2] = {{"off", "Off"}, {"fxaa", "FXAA (smooths edges, a little soft)"},
                                         {"ss2", "Supersampling 2x (sharp; needs an RTX 4070 or faster)"},
                                         {"ss2_fxaa", "Supersampling 2x and FXAA (RTX 4070 or faster)"}};
    constexpr int kAntiAliasCount = static_cast<int>(std::size(kAntiAlias));
    int antiAliasFromName(const std::string &v)
    {
        for (int i = 0; i < kAntiAliasCount; ++i)
            if (v == kAntiAlias[i][0])
                return i;
        return 0;
    }
    const int kSharpenLevels[] = {0, 25, 50, 75, 100};
    const char *const kSharpenLabels[] = {"Off", "Light (25%)", "Medium (50%)", "Strong (75%)", "Strongest (100%)"};
    constexpr int kSharpenCount = static_cast<int>(std::size(kSharpenLevels));
    int sharpenIndex(int level) // the nearest level the lists offer
    {
        int best = 0;
        for (int i = 1; i < kSharpenCount; ++i)
            if (std::abs(kSharpenLevels[i] - level) < std::abs(kSharpenLevels[best] - level))
                best = i;
        return best;
    }

    // Stop 64: the field of view choices, tenths of a degree of the normal camera's angle (the game's is 73.5;
    // aiming and the scope stay the game's own). The Insert menu's slider goes in half degrees over the same range.
    constexpr int kFovGame = 735, kFovMin = 590, kFovMax = 1030;
    const int kFovLevels[] = {590, 650, 700, 735, 780, 820, 860, 900, 950, 1000, 1030};
    constexpr int kFovCount = static_cast<int>(std::size(kFovLevels));
    int fovIndex(int tenths) // the nearest level the list offers
    {
        int best = 0;
        for (int i = 1; i < kFovCount; ++i)
            if (std::abs(kFovLevels[i] - tenths) < std::abs(kFovLevels[best] - tenths))
                best = i;
        return best;
    }
    std::string fovText(int tenths) // "73.5" / "90"
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), tenths % 10 ? "%.1f" : "%.0f", tenths / 10.0);
        return buf;
    }

    // Stop 64: the settings window's depth of field choices (the Insert menu has a slider for Custom's strength).
    struct DofChoice
    {
        int dof, strength;
        const wchar_t *label;
    };
    constexpr DofChoice kDofChoices[] = {{0, 100, L"Original (the game's own blur)"},
                                         {1, 0, L"Off (no blur)"},
                                         {2, 25, L"Custom, light (25% of the game's, cutscenes as the game's)"},
                                         {2, 50, L"Custom, half (50% of the game's, cutscenes as the game's)"},
                                         {2, 75, L"Custom, most (75% of the game's, cutscenes as the game's)"}};
    constexpr int kDofCount = static_cast<int>(std::size(kDofChoices));

    struct Settings
    {
        bool showAtStart = true;
        bool updateCheck = true;            // stop 79: DoC Recomp.exe looks for a newer version at every start
        bool widescreen = true;
        std::string display = "borderless"; // borderless / window
        std::string monitor;                // device name, empty = main screen
        std::string resolution = "fit";     // fit / 1080p / 1440p / 4k
        int osd = 0;                        // stats: 0 off, 1 compact banner, 2 detailed (stop 49)
        int keyboardPicture = 0;            // stop 83: the Controls tab's keyboard: 0 auto, 1 desktop, 2 laptop
        int dof = 0;                        // stop 64: depth of field: 0 original, 1 off, 2 custom (stop 51's remove_blur before)
        int dofStrength = 50;               // stop 64: Custom's strength, 0..100 % of the game's gameplay blur
        bool glow = true;                   // stop 64: the game's glow (remove_blur=2 turned it off)
        int antiAlias = 0;                  // stop 63: 0 off, 1 FXAA, 2 supersampling 2x, 3 both (kAntiAlias)
        int sharpen = 0;                    // stop 63: AMD CAS sharpening, 0 (off) .. 100
        int fov = kFovGame;                 // stop 64: the normal camera's field of view, tenths of a degree
        bool fovCutscenes = false;          // stop 64: also in cutscenes
        std::string kbm = "auto";           // stop 52: keyboard and mouse: auto (found when used) / off / on
        bool menuCompact = false;           // stop 49: the Insert menu as a side panel
        int menuOpacity = 65;               // stop 49: how solid the Insert menu's backgrounds are, 20..100 %
        bool saveMovies = false;            // stop 50: save each movie as it plays (movies_original next to the exe)
        bool saveTextures = false;          // stop 65: save each texture as it is drawn (textures\SLUS-21419\dumps)
        int vsync = 1;                      // stop 66: vertical sync 0 off, 1 on, 2 fast (PCSX2's mailbox)
        int volume = 100;                   // stop 66: the game's sound, 0..100 %
        bool mute = false;                  // stop 66
        bool replay = true;                 // stop 68: the bug-report replay (the last 5 s kept in memory)
        std::string sendLogs;               // stop 80: off / errors / problems / always; empty = not asked yet
        std::string sendLogsWording;        // stop 82: "2" once chosen with the words of launcher/log_sender.cpp's stop 82
        std::string upscaler;               // stop 50: video2x.exe, empty = found by itself
        std::string upscaleModel = "fast"; // stop 50: fast (realesr-animevideov3, the default: playtester saw no difference) / detail (realesrgan-plus, ~18x slower)
        std::string iso;                    // the disc image (UTF-8 path); one on the command line is shown first
        std::string textures;               // an HD texture pack folder (PCSX2's layout), empty = none
        std::vector<std::string> keyLines;  // stop 55: key_* lines (pad_keys.cpp reads them), written back as they are;
                                            // stop 56: and pad_* (pad_options.cpp), both written by the Insert menu
    };

    // The row for the setting: Original, Off, or the Custom row nearest its strength.
    int dofIndex(const Settings &s)
    {
        if (s.dof != 2)
            return s.dof == 1 ? 1 : 0;
        int best = 2;
        for (int i = 3; i < kDofCount; ++i)
            if (std::abs(kDofChoices[i].strength - s.dofStrength) < std::abs(kDofChoices[best].strength - s.dofStrength))
                best = i;
        return best;
    }

    std::filesystem::path settingsPath() { return exeDir() / "settings.ini"; }

    Settings load()
    {
        Settings s;
        std::ifstream in(settingsPath());
        std::string line;
        int oldBlur = -1;                   // stop 51's remove_blur, used when the file has no dof= yet
        bool sawDof = false;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const size_t eq = line.find('=');
            if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos)
                continue;
            const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            const bool on = v == "1" || v == "on" || v == "true" || v == "yes";
            if (k == "show_at_start") s.showAtStart = on;
            else if (k == "update_check") s.updateCheck = on;
            else if (k == "widescreen") s.widescreen = on;
            else if (k == "display") s.display = v;
            else if (k == "monitor") s.monitor = v;
            else if (k == "resolution") s.resolution = v;
            else if (k == "osd") s.osd = v == "2" ? 2 : on ? 1 : 0;
            else if (k == "remove_blur") oldBlur = v == "2" ? 2 : on ? 1 : 0;
            else if (k == "dof") { sawDof = true; s.dof = v == "off" ? 1 : v == "custom" ? 2 : 0; }
            else if (k == "dof_strength") s.dofStrength = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "glow") s.glow = on;
            else if (k == "anti_aliasing") s.antiAlias = antiAliasFromName(v);
            else if (k == "sharpening") s.sharpen = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "fov") s.fov = std::clamp(static_cast<int>(std::lround(std::atof(v.c_str()) * 10.0)), kFovMin, kFovMax);
            else if (k == "fov_cutscenes") s.fovCutscenes = on;
            else if (k == "kbm") s.kbm = (v == "off" || v == "0") ? "off" : (v == "on" ? "on" : "auto");
            else if (k == "menu_compact") s.menuCompact = on;
            else if (k == "keyboard_picture") s.keyboardPicture = v == "desktop" ? 1 : v == "laptop" ? 2 : 0;
            else if (k == "menu_opacity") s.menuOpacity = std::clamp(std::atoi(v.c_str()), 20, 100);
            else if (k == "save_movies") s.saveMovies = on;
            else if (k == "texture_dump") s.saveTextures = on;
            else if (k == "vsync") s.vsync = v == "off" || v == "0" ? 0 : v == "fast" || v == "mailbox" || v == "2" ? 2 : 1;
            else if (k == "volume") s.volume = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "mute") s.mute = on;
            else if (k == "replay") s.replay = on;
            else if (k == "send_logs") s.sendLogs = v;
            else if (k == "send_logs_wording") s.sendLogsWording = v;
            else if (k == "upscaler") s.upscaler = v;
            else if (k == "upscale_model") s.upscaleModel = v == "detail" ? "detail" : "fast";
            else if (k == "iso") s.iso = v;
            else if (k == "textures") s.textures = v;
            else if (k.rfind("key_", 0) == 0 || k.rfind("pad_", 0) == 0) s.keyLines.push_back(line); // stop 56: pad_*
        }
        if (!sawDof && oldBlur > 0) // stop 64: remove_blur=1 -> dof=off, glow on; 2 -> dof=off, glow off
        {
            s.dof = 1;
            s.glow = oldBlur != 2;
        }
        return s;
    }

    void save(const Settings &s)
    {
        std::ofstream out(settingsPath(), std::ios::trunc);
        out << "# DoC Recomp settings (the window before the game writes this file).\n"
               "# A PS2TK_* environment variable overrides the matching line.\n"
            << "show_at_start=" << (s.showAtStart ? 1 : 0) << "\n"
            << "update_check=" << (s.updateCheck ? 1 : 0) << "\n"
            << "display=" << s.display << "\n"
            << "monitor=" << s.monitor << "\n"
            << "resolution=" << s.resolution << "\n"
            << "widescreen=" << (s.widescreen ? 1 : 0) << "\n"
            << "osd=" << s.osd << "\n"
            << "dof=" << (s.dof == 1 ? "off" : s.dof == 2 ? "custom" : "original") << "\n"
            << "dof_strength=" << std::clamp(s.dofStrength, 0, 100) << "\n"
            << "glow=" << (s.glow ? 1 : 0) << "\n"
            << "anti_aliasing=" << kAntiAlias[std::clamp(s.antiAlias, 0, kAntiAliasCount - 1)][0] << "\n"
            << "sharpening=" << std::clamp(s.sharpen, 0, 100) << "\n"
            << "fov=" << fovText(std::clamp(s.fov, kFovMin, kFovMax)) << "\n"
            << "fov_cutscenes=" << (s.fovCutscenes ? 1 : 0) << "\n"
            << "kbm=" << s.kbm << "\n"
            << "menu_compact=" << (s.menuCompact ? 1 : 0) << "\n"
            << "keyboard_picture=" << (s.keyboardPicture == 1 ? "desktop" : s.keyboardPicture == 2 ? "laptop" : "auto") << "\n"
            << "menu_opacity=" << s.menuOpacity << "\n"
            << "save_movies=" << (s.saveMovies ? 1 : 0) << "\n"
            << "texture_dump=" << (s.saveTextures ? 1 : 0) << "\n"
            << "vsync=" << (s.vsync == 0 ? "off" : s.vsync == 2 ? "fast" : "on") << "\n"
            << "volume=" << std::clamp(s.volume, 0, 100) << "\n"
            << "mute=" << (s.mute ? 1 : 0) << "\n"
            << "replay=" << (s.replay ? 1 : 0) << "\n"
            << "send_logs=" << s.sendLogs << "\n"
            << (s.sendLogsWording.empty() ? std::string() : "send_logs_wording=" + s.sendLogsWording + "\n")
            << "upscaler=" << s.upscaler << "\n"
            << "upscale_model=" << s.upscaleModel << "\n"
            << "iso=" << s.iso << "\n"
            << "textures=" << s.textures << "\n";
        for (const std::string &line : s.keyLines)
            out << line << "\n";
    }

    std::string texturesInUse(const Settings &s); // below

    // Stop 80: which logs the launcher sends (launcher/log_sender.cpp does it; here only the choice). Shown only when a
    // launcher that can send them started the game.
    const char *const kSendLogs[] = {"off", "errors", "problems", "always"};
    int sendLogsIndex(const Settings &s)
    {
        for (int i = 0; i < static_cast<int>(std::size(kSendLogs)); ++i)
            if (s.sendLogs == kSendLogs[i])
                return i;
        return 0;
    }
    bool canSendLogs()
    {
        const char *v = std::getenv("DOC_LOGS");
        return v && std::strcmp(v, "1") == 0;
    }
    const wchar_t *const kSendLogsButton[] = {L"Logs: not sent", L"Logs: errors only", L"Logs: when it goes wrong", L"Logs: every session"};

    // Stop 74: the settings must be in the environment before any other file's globals read them (dod_pcsx2_gs.cpp's
    // glow and depth of field do, at start). MSVC runs this file's globals early only because of the link order, and
    // MinGW runs them in the reverse order, so with GCC/clang this file's two globals get an early priority.
#if defined(__GNUC__)
#define PS2TK_EARLY_INIT __attribute__((init_priority(200)))
#else
#define PS2TK_EARLY_INIT
#endif
    std::vector<std::string> g_setFromFile PS2TK_EARLY_INIT; // stop 49: the variables apply() set (unset again for a restart)

    // The settings as PS2TK_* variables; one already set from outside wins.
    void apply(const Settings &s)
    {
        auto set = [](const char *k, const std::string &v)
        {
            if (const char *cur = std::getenv(k); cur && *cur)
                return;
            _putenv_s(k, v.c_str());
            SetEnvironmentVariableA(k, v.c_str());
            g_setFromFile.push_back(k);
        };
        set("PS2TK_WIDESCREEN", s.widescreen ? "on" : "off");
        set("PS2TK_DISPLAY", s.display == "window" ? "window" : "borderless");
        if (s.resolution == "native")
            set("PS2TK_GS_SCALE", "1"); // the PS2's own 640x448, scaled up to the screen as it is
        else if (s.resolution != "fit" && !s.resolution.empty())
            set("PS2TK_RESOLUTION", s.resolution);
        if (!s.monitor.empty())
            set("PS2TK_MONITOR", s.monitor);
        if (s.osd)
            set("PS2TK_OSD", s.osd == 2 ? "2" : "1");
        if (s.saveMovies)
            set("PS2TK_SAVE_MOVIES", "on");
        if (s.saveTextures)
            set("PS2TK_GS_TEXTURE_DUMP", "1");
        if (s.vsync != 1)
            set("PS2TK_GS_VSYNC", s.vsync == 0 ? "0" : "2");
        if (s.volume != 100)
            set("PS2TK_VOLUME", std::to_string(std::clamp(s.volume, 0, 100)));
        if (s.mute)
            set("PS2TK_MUTE", "1");
        if (!s.replay)
            set("PS2TK_REPLAY", "off");
        if (s.dof)
            set("PS2TK_DOF", s.dof == 1 ? "off" : "custom");
        if (s.dof == 2)
            set("PS2TK_DOF_STRENGTH", std::to_string(std::clamp(s.dofStrength, 0, 100)));
        if (!s.glow)
            set("PS2TK_GLOW", "off");
        if (s.kbm != "auto")
            set("PS2TK_KBM", s.kbm);
        if (s.antiAlias)
            set("PS2TK_AA", kAntiAlias[std::clamp(s.antiAlias, 0, kAntiAliasCount - 1)][0]);
        if (s.sharpen)
            set("PS2TK_SHARPEN", std::to_string(std::clamp(s.sharpen, 0, 100)));
        if (s.fov != kFovGame)
            set("PS2TK_FOV", fovText(std::clamp(s.fov, kFovMin, kFovMax)));
        if (s.fovCutscenes)
            set("PS2TK_FOV_CUTSCENES", "1");
        if (const std::string t = texturesInUse(s); !t.empty())
            set("PS2TK_GS_TEXTURES", t);
    }

    // The disc image for main(): the C runtime reads __argc / __argv only when it calls main(), after the static
    // constructors (this file's) have run, so the chosen ISO goes in as argument 1.
    void useIso(const std::string &iso)
    {
        if (iso.empty())
            return;
        static std::string narrow;
        static std::vector<char *> args;
        // main() takes ANSI; a path the ANSI code page cannot hold falls back to its short (8.3) name.
        std::wstring w = wide(iso);
        BOOL lost = FALSE;
        WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.c_str(), -1, nullptr, 0, nullptr, &lost);
        if (lost)
        {
            wchar_t shortPath[MAX_PATH * 4];
            if (GetShortPathNameW(w.c_str(), shortPath, static_cast<DWORD>(std::size(shortPath))))
                w = shortPath;
        }
        const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
        narrow.assign(static_cast<size_t>(std::max(n, 1)), ' ');
        WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, narrow.data(), n, nullptr, nullptr);
        narrow.resize(std::strlen(narrow.c_str()));
        args.assign({__argv[0], narrow.data()});
        for (int i = 2; i < __argc; ++i)
            args.push_back(__argv[i]);
        args.push_back(nullptr);
        __argc = static_cast<int>(args.size()) - 1;
        __argv = args.data();
    }

    // The ISO given on the command line (UTF-8), if any.
    std::string commandLineIso()
    {
        int wargc = 0;
        LPWSTR *wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
        std::string r = (wargv && wargc >= 2) ? utf8(wargv[1]) : std::string();
        LocalFree(wargv);
        return r;
    }

    // An ISO next to the exe (or in its game folder) when there is exactly one.
    std::string findIsoNearExe()
    {
        std::vector<std::filesystem::path> found;
        for (const auto &dir : {exeDir(), exeDir() / "game"})
        {
            std::error_code ec;
            for (const auto &e : std::filesystem::directory_iterator(dir, ec))
            {
                std::wstring ext = e.path().extension().wstring();
                std::transform(ext.begin(), ext.end(), ext.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
                if (e.is_regular_file(ec) && ext == L".iso")
                    found.push_back(e.path());
            }
        }
        return found.size() == 1 ? utf8(found[0].wstring()) : std::string();
    }

    // A texture pack folder holds "replacements" (PCSX2's layout); picking PCSX2's textures folder itself finds this
    // game's folder inside it.
    std::string texturePackFolder(const std::wstring &picked)
    {
        const std::filesystem::path p(picked);
        std::error_code ec;
        if (std::filesystem::is_directory(p / L"" DOC_REGION_SERIAL / L"replacements", ec))
            return utf8((p / L"" DOC_REGION_SERIAL).wstring());
#if !DOC_REGION_US // the US pack: PCSX2 names textures by their pixels, so what the discs share applies here too
        if (std::filesystem::is_directory(p / L"SLUS-21419" / L"replacements", ec))
            return utf8((p / L"SLUS-21419").wstring());
#endif
        return utf8(p.wstring());
    }

    bool hasFiles(const std::filesystem::path &dir)
    {
        std::error_code ec;
        return std::filesystem::is_directory(dir, ec) &&
               std::filesystem::directory_iterator(dir, ec) != std::filesystem::directory_iterator();
    }

    // The port's own place for a texture pack (no PCSX2 folders needed): "textures" next to the exe, then "textures"
    // next to the disc image; the pack's replacements folder directly inside, or in SLUS-21419 inside.
    std::string findTexturePack(const std::string &iso)
    {
        std::vector<std::filesystem::path> roots{exeDir() / L"textures"};
        if (!iso.empty())
            roots.push_back(std::filesystem::path(wide(iso)).parent_path() / L"textures");
        for (const auto &root : roots)
        {
            std::error_code ec;
            // Stop 65: a replacements folder with something in it (saving textures makes an empty one).
            if (hasFiles(root / L"replacements"))
                return utf8(root.wstring());
            if (hasFiles(root / L"" DOC_REGION_SERIAL / L"replacements"))
                return utf8((root / L"" DOC_REGION_SERIAL).wstring());
#if !DOC_REGION_US // as in texturePackFolder
            if (hasFiles(root / L"SLUS-21419" / L"replacements"))
                return utf8((root / L"SLUS-21419").wstring());
#endif
        }
        return {};
    }

    // settings.textures: empty = find it (above), "none" = the game's own textures, else a folder chosen by hand.
    std::string texturesInUse(const Settings &s)
    {
        if (s.textures == "none")
            return {};
        return s.textures.empty() ? findTexturePack(s.iso) : s.textures;
    }

    std::wstring texturesLabel(const Settings &s)
    {
        const std::string t = texturesInUse(s);
        if (t.empty())
            return ps2tkTr(s.textures == "none" ? L"None (the game's own textures)"
                                                : L"None found (put a pack in a \"textures\" folder next to the game)");
        return wide(t);
    }

    std::wstring pickIso(HWND owner, const std::string &current)
    {
        wchar_t file[MAX_PATH * 4] = L"";
        OPENFILENAMEW o{};
        o.lStructSize = sizeof(o);
        o.hwndOwner = owner;
        o.lpstrFilter = L"Disc images (*.iso)\0*.iso\0All files\0*.*\0";
        o.lpstrFile = file;
        o.nMaxFile = static_cast<DWORD>(std::size(file));
        const std::wstring title = ps2tkTr(L"Choose your disc image") + L" (" DOC_REGION_SERIAL ")";
        o.lpstrTitle = title.c_str();
        const std::wstring dir = current.empty() ? std::wstring() : std::filesystem::path(wide(current)).parent_path().wstring();
        o.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
        o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        return GetOpenFileNameW(&o) ? std::wstring(file) : std::wstring();
    }

    // ---- HD movies (stop 50) -----------------------------------------------------------------------------------
    // Saved movies are movies_original\movie_NN_original.mkv (hd_movies.cpp writes them); HD versions are
    // movies_hd\movie_NN.<mkv|mp4|...>. The Upscale button runs Video2X (free, by k4yt3x; not shipped with the port)
    // on every saved movie without an HD version, in its own console window, so the game can be played meanwhile.

    struct MovieCounts
    {
        int saved = 0, hd = 0;
        std::vector<int> todo; // saved, no HD version yet
    };

    MovieCounts countMovies()
    {
        MovieCounts c;
        std::error_code ec;
        for (const auto &e : std::filesystem::directory_iterator(exeDir() / L"movies_original", ec))
        {
            const std::string n = e.path().filename().string();
            int id = -1;
            if (n.size() != 21u || std::sscanf(n.c_str(), "movie_%d_original.mkv", &id) != 1)
                continue;
            ++c.saved;
            char stem[32];
            std::snprintf(stem, sizeof(stem), "movie_%02d", id);
            bool hd = false;
            for (const char *ext : {".mkv", ".mp4", ".mov", ".webm", ".avi"})
                hd = hd || std::filesystem::is_regular_file(exeDir() / L"movies_hd" / (std::string(stem) + ext), ec);
            if (hd)
                ++c.hd;
            else
                c.todo.push_back(id);
        }
        return c;
    }

    std::wstring moviesLabel()
    {
        const MovieCounts c = countMovies();
        if (c.saved == 0)
            return ps2tkTr(L"No movies saved yet (turn on \"Save movies as they play\" below)");
        return std::to_wstring(c.saved) + ps2tkTr(c.saved == 1 ? L" movie saved, " : L" movies saved, ") +
               std::to_wstring(c.hd) + ps2tkTr(L" in HD") +
               (c.todo.empty() ? L"" : L" (" + std::to_wstring(c.todo.size()) + ps2tkTr(L" to upscale)"));
    }

    // video2x.exe: the one chosen before, else a "video2x" folder next to the exe or next to its folder.
    std::filesystem::path findUpscaler(const Settings &s)
    {
        std::error_code ec;
        std::vector<std::filesystem::path> tries;
        if (!s.upscaler.empty())
            tries.push_back(std::filesystem::path(wide(s.upscaler)));
        tries.push_back(exeDir() / L"video2x" / L"video2x.exe");
        tries.push_back(exeDir().parent_path() / L"video2x" / L"video2x.exe");
        for (const auto &t : tries)
            if (std::filesystem::is_regular_file(t, ec))
                return t;
        return {};
    }

    std::wstring pickUpscaler(HWND owner)
    {
        wchar_t file[MAX_PATH * 4] = L"";
        OPENFILENAMEW o{};
        o.lStructSize = sizeof(o);
        o.hwndOwner = owner;
        o.lpstrFilter = L"Video2X (video2x.exe)\0video2x.exe\0Programs (*.exe)\0*.exe\0";
        o.lpstrFile = file;
        o.nMaxFile = static_cast<DWORD>(std::size(file));
        const std::wstring title = ps2tkTr(L"Choose video2x.exe (from Video2X's Windows download, unzipped)");
        o.lpstrTitle = title.c_str();
        o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        return GetOpenFileNameW(&o) ? std::wstring(file) : std::wstring();
    }

    // The video encoder for the HD files: the graphics card's own (fast, small files), else x264 on the CPU.
    std::string encoderArgs()
    {
        UINT vendor = 0;
        IDXGIFactory1 *f = nullptr;
        if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&f))))
        {
            IDXGIAdapter1 *a = nullptr;
            if (SUCCEEDED(f->EnumAdapters1(0, &a)))
            {
                DXGI_ADAPTER_DESC1 d{};
                if (SUCCEEDED(a->GetDesc1(&d)))
                    vendor = d.VendorId;
                a->Release();
            }
            f->Release();
        }
        switch (vendor)
        {
        case 0x10DE: return "-c hevc_nvenc -e preset=p7 -e cq=18";                       // NVIDIA (tested)
        case 0x1002: return "-c hevc_amf -e quality=quality -e rc=cqp -e qp_i=18 -e qp_p=20"; // AMD (not tried)
        case 0x8086: return "-c hevc_qsv -e global_quality=20";                          // Intel (not tried)
        default: return "-c libx264 -e crf=16 -e preset=medium";
        }
    }

    // Writes movies_hd\upscale.cmd and starts it in its own console window. False = nothing started.
    bool startUpscale(HWND owner, Settings &s)
    {
        const MovieCounts c = countMovies();
        if (c.saved == 0)
        {
            box(owner,
                        L"No movies are saved yet.\n\nTurn on \"Save movies as they play\", play, and each movie is saved "
                        L"from your disc as it plays. Then come back here to upscale them.",
                        L"DoC Recomp", MB_OK | MB_ICONINFORMATION);
            return false;
        }
        if (c.todo.empty())
        {
            box(owner,
                        L"Every saved movie already has an HD version in the movies_hd folder.\n\nTo upscale one again, "
                        L"delete its file there first.",
                        L"DoC Recomp", MB_OK | MB_ICONINFORMATION);
            return false;
        }
        std::filesystem::path v2x = findUpscaler(s);
        if (v2x.empty())
        {
            const int r = box(owner,
                                      L"Upscaling uses Video2X, a free program (not part of this port).\n\n"
                                      L"Yes: choose video2x.exe now (unzip video2x-windows-amd64.zip first; putting the "
                                      L"\"video2x\" folder next to the game finds it by itself).\n"
                                      L"No: open Video2X's download page.",
                                      L"DoC Recomp - Video2X", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (r == IDNO)
                ShellExecuteW(owner, L"open", L"https://github.com/k4yt3x/video2x/releases", nullptr, nullptr, SW_SHOWNORMAL);
            if (r != IDYES)
                return false;
            const std::wstring f = pickUpscaler(owner);
            if (f.empty())
                return false;
            v2x = f;
            s.upscaler = utf8(f);
        }
        std::error_code ec;
        std::filesystem::create_directories(exeDir() / L"movies_hd", ec);
        const bool fast = s.upscaleModel == "fast";
        const std::string model = fast ? "realesr-animevideov3" : "realesrgan-plus";
        const std::string enc = encoderArgs();
        const std::filesystem::path script = exeDir() / L"movies_hd" / L"upscale.cmd";
        {
            std::ofstream out(script, std::ios::trunc | std::ios::binary);
            out << "@echo off\r\nchcp 65001 >nul\r\ntitle DoC Recomp - upscaling movies\r\n"
                << "cd /d \"" << utf8(exeDir().wstring()) << "\"\r\n"
                << "echo Upscaling " << c.todo.size() << " movie(s) 4x with Video2X (Real-ESRGAN, " << model << ").\r\n"
                << "echo " << (fast ? "About 25 pictures a second on an RTX 4070 SUPER: a few minutes a movie."
                                    : "About 1.5 pictures a second on an RTX 4070 SUPER: 45 minutes for the opening, 2.5 hours for the prologue.")
                << "\r\necho Close this window to stop; a movie that was not finished is upscaled again next time.\r\necho.\r\n";
            int n = 0;
            for (const int id : c.todo)
            {
                char stem[32];
                std::snprintf(stem, sizeof(stem), "movie_%02d", id);
                const std::string in = std::string("movies_original\\") + stem + "_original.mkv";
                const std::string part = std::string("movies_hd\\") + stem + ".part.mkv";
                const std::string done = std::string("movies_hd\\") + stem + ".mkv";
                out << "echo [" << ++n << "/" << c.todo.size() << "] " << stem << "\r\n"
                    << "\"" << utf8(v2x.wstring()) << "\" -i \"" << in << "\" -o \"" << part
                    << "\" -p realesrgan --realesrgan-model " << model << " -s 4 " << enc << "\r\n"
                    // Video2X 6.4.0 can crash while closing after writing the whole file (stop 50: exit 139 with all
                    // 3,720 pictures written), so a file is kept whenever one was written; a short one only means the
                    // game shows its own picture for the rest of the movie.
                    << "if exist \"" << part << "\" (move /y \"" << part << "\" \"" << done << "\" >nul & echo " << stem
                    << " done) else (echo " << stem << " failed)\r\necho.\r\n";
            }
            out << "echo Finished. The game plays the HD movies from movies_hd from now on.\r\npause\r\n";
        }
        std::wstring cmd = L"cmd.exe /c \"" + script.wstring() + L"\"";
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE | BELOW_NORMAL_PRIORITY_CLASS,
                            nullptr, exeDir().c_str(), &si, &pi))
        {
            box(owner, L"Could not start the upscale.", L"DoC Recomp", MB_OK | MB_ICONERROR);
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        save(s);
        return true;
    }

    std::wstring pickFolder(HWND owner, const wchar_t *title)
    {
        std::wstring result;
        const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        IFileOpenDialog *dlg = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        {
            DWORD opts = 0;
            dlg->GetOptions(&opts);
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
            dlg->SetTitle(ps2tkTr(title).c_str());
            // Open in the port's own textures folder next to the exe, else where PCSX2 keeps packs
            // (Documents\PCSX2\textures).
            std::filesystem::path start = exeDir() / L"textures";
            std::error_code ec;
            if (!std::filesystem::is_directory(start, ec))
            {
                PWSTR docs = nullptr;
                if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)))
                {
                    start = std::filesystem::path(docs) / L"PCSX2" / L"textures";
                    CoTaskMemFree(docs);
                }
            }
            {
                IShellItem *folder = nullptr;
                if (std::filesystem::is_directory(start, ec) &&
                    SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&folder))))
                {
                    dlg->SetFolder(folder);
                    folder->Release();
                }
            }
            IShellItem *item = nullptr;
            if (SUCCEEDED(dlg->Show(owner)) && SUCCEEDED(dlg->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    result = path;
                    CoTaskMemFree(path);
                }
                item->Release();
            }
            dlg->Release();
        }
        if (SUCCEEDED(init))
            CoUninitialize();
        return result;
    }

    // ---- The window ------------------------------------------------------------------------------------------------
    // Colours after the game's own menus (dark maroon panels, coral highlights, a gold frame on the chosen item, light
    // text); Windows' own fonts and drawing, no game art.

    constexpr COLORREF kBg = RGB(18, 8, 8), kPanel = RGB(46, 16, 15), kPanelHi = RGB(74, 24, 21),
                       kLine = RGB(128, 42, 34), kText = RGB(234, 228, 222), kDim = RGB(132, 112, 106),
                       kCoral = RGB(222, 108, 84), kGold = RGB(216, 178, 76);

    enum : int
    {
        kDisplay = 101, kMonitor, kResolution, kWidescreen, kOsd, kGlow, kShowAtStart, kIsoText, kIsoBrowse, kTexText,
        kTexBrowse, kTexClear, kMovieText, kUpscale, kUpscaleModel, kSaveMovies, kAntiAliasBox, kSharpenBox, kFovBox, kFovCutscenes, kDofBox, kSaveTextures, kVsyncBox, kVolumeBox, kSteam, kUpdateCheck, kUpdates, kLogs, kPlay = IDOK, kQuit = IDCANCEL
    };

    // Stop 66: the cutscenes box does nothing at the game's own field of view, so it is greyed with the reason then.
    void showFovCutscenes(HWND wnd, bool usable)
    {
        HWND check = GetDlgItem(wnd, kFovCutscenes);
        EnableWindow(check, usable);
        SetWindowTextW(check, ps2tkTr(usable ? L"Field of view also in cutscenes (they are framed for the game's own view)"
                                   : L"Field of view also in cutscenes (choose a field of view other than the game's first)").c_str());
        InvalidateRect(check, nullptr, FALSE);
    }

    std::wstring shownPath(const std::string &p, const wchar_t *none) { return p.empty() ? std::wstring(none) : wide(p); }

    struct Ui
    {
        Settings settings;
        std::vector<Monitor> screens;
        HWND wnd = nullptr;
        HFONT font = nullptr, bold = nullptr;
        HBRUSH bg = nullptr, panel = nullptr;
        std::map<int, bool> checked; // the owner-drawn check boxes
        int dpi = 96;
        int titleBottom = 0, buttonsTop = 0;
        bool play = false;
        bool done = false;
        int px(int v) const { return MulDiv(v, dpi, 96); }
    };
    Ui *g_ui = nullptr;

    const wchar_t *kResolutions[][2] = {{L"fit", L"Fit the screen"}, {L"1080p", L"1080p (1920x1080)"},
                                        {L"1440p", L"1440p (2560x1440)"}, {L"4k", L"4K (3840x2160, for 4K screens)"},
                                        {L"native", L"Native (the PS2's own 640x448, scaled up)"}};
    constexpr int kResolutionCount = static_cast<int>(std::size(kResolutions));

    // Stop 66: vertical sync (index = the setting) and the volume list (100% .. 10%, then Muted).
    const wchar_t *kVsyncLabels[] = {L"Vsync off (least delay, may tear)", L"Vsync on (no tearing)",
                                     L"Vsync fast (no tearing, less delay)"};
    constexpr int kVolumeSteps = 10;
    int volumeIndex(const Settings &s)
    {
        return s.mute ? kVolumeSteps : std::clamp((100 - std::clamp(s.volume, 0, 100) + 5) / 10, 0, kVolumeSteps - 1);
    }

    void readControls(Ui &ui)
    {
        Settings &s = ui.settings;
        s.display = SendDlgItemMessageW(ui.wnd, kDisplay, CB_GETCURSEL, 0, 0) == 1 ? "window" : "borderless";
        const LRESULT vs = SendDlgItemMessageW(ui.wnd, kVsyncBox, CB_GETCURSEL, 0, 0);
        s.vsync = (vs >= 0 && vs <= 2) ? static_cast<int>(vs) : 1;
        const LRESULT vol = SendDlgItemMessageW(ui.wnd, kVolumeBox, CB_GETCURSEL, 0, 0);
        if (vol >= 0 && vol <= kVolumeSteps && vol != volumeIndex(s)) // keeps a level set in the Insert menu
        {
            s.mute = vol == kVolumeSteps;
            if (!s.mute)
                s.volume = 100 - static_cast<int>(vol) * 10;
        }
        const LRESULT mon = SendDlgItemMessageW(ui.wnd, kMonitor, CB_GETCURSEL, 0, 0);
        s.monitor = (mon > 0 && static_cast<size_t>(mon) < ui.screens.size()) ? utf8(ui.screens[static_cast<size_t>(mon)].device) : "";
        const LRESULT res = SendDlgItemMessageW(ui.wnd, kResolution, CB_GETCURSEL, 0, 0);
        s.resolution = utf8(kResolutions[(res >= 0 && res < kResolutionCount) ? res : 0][0]);
        const LRESULT aa = SendDlgItemMessageW(ui.wnd, kAntiAliasBox, CB_GETCURSEL, 0, 0);
        s.antiAlias = (aa >= 0 && aa < kAntiAliasCount) ? static_cast<int>(aa) : 0;
        const LRESULT sh = SendDlgItemMessageW(ui.wnd, kSharpenBox, CB_GETCURSEL, 0, 0);
        if (sh >= 0 && sh < kSharpenCount && sh != sharpenIndex(s.sharpen)) // keeps a level set in settings.ini by hand
            s.sharpen = kSharpenLevels[sh];
        const LRESULT fv = SendDlgItemMessageW(ui.wnd, kFovBox, CB_GETCURSEL, 0, 0);
        if (fv >= 0 && fv < kFovCount && fv != fovIndex(s.fov)) // keeps a value set in settings.ini by hand
            s.fov = kFovLevels[fv];
        s.widescreen = ui.checked[kWidescreen];
        s.fovCutscenes = ui.checked[kFovCutscenes];
        s.osd = ui.checked[kOsd] ? (s.osd == 2 ? 2 : 1) : 0; // the Insert menu chooses compact or detailed
        s.glow = ui.checked[kGlow];
        const LRESULT df = SendDlgItemMessageW(ui.wnd, kDofBox, CB_GETCURSEL, 0, 0);
        if (df >= 0 && df < kDofCount && df != dofIndex(s)) // keeps a strength set in the Insert menu
        {
            s.dof = kDofChoices[df].dof;
            if (s.dof == 2)
                s.dofStrength = kDofChoices[df].strength;
        }
        s.saveMovies = ui.checked[kSaveMovies];
        s.saveTextures = ui.checked[kSaveTextures];
        s.upscaleModel = SendDlgItemMessageW(ui.wnd, kUpscaleModel, CB_GETCURSEL, 0, 0) == 1 ? "fast" : "detail";
        s.showAtStart = ui.checked[kShowAtStart];
        if (ui.checked.count(kUpdateCheck))
            s.updateCheck = ui.checked[kUpdateCheck];
    }

    void fill(HDC dc, RECT r, COLORREF c)
    {
        SetDCBrushColor(dc, c);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }

    void frame(HDC dc, RECT r, COLORREF c, int width)
    {
        for (int i = 0; i < width; ++i)
        {
            SetDCBrushColor(dc, c);
            FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            InflateRect(&r, -1, -1);
        }
    }

    void text(HDC dc, const wchar_t *t, RECT r, COLORREF c, UINT flags)
    {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, c);
        DrawTextW(dc, t, -1, &r, flags | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    }

    void drawItem(Ui &ui, const DRAWITEMSTRUCT &d)
    {
        HDC dc = d.hDC;
        RECT r = d.rcItem;
        SelectObject(dc, ui.font);
        const bool focus = (d.itemState & ODS_FOCUS) != 0;
        const bool disabled = (d.itemState & ODS_DISABLED) != 0;
        if (d.CtlType == ODT_COMBOBOX)
        {
            if (static_cast<int>(d.itemID) < 0)
            {
                fill(dc, r, kPanel);
                return;
            }
            wchar_t buf[256] = L"";
            SendMessageW(d.hwndItem, CB_GETLBTEXT, d.itemID, reinterpret_cast<LPARAM>(buf));
            const bool inList = (d.itemState & ODS_COMBOBOXEDIT) == 0;
            const bool selected = (d.itemState & ODS_SELECTED) != 0;
            fill(dc, r, inList && selected ? kPanelHi : kPanel);
            if (inList && selected)
            {
                RECT bar{r.left, r.top, r.left + ui.px(3), r.bottom};
                fill(dc, bar, kCoral);
            }
            RECT t = r;
            t.left += ui.px(8);
            text(dc, buf, t, kText, DT_LEFT);
            return;
        }
        // Buttons: Play / Quit, and the check boxes.
        const int id = static_cast<int>(d.CtlID);
        fill(dc, r, kBg);
        wchar_t label[256] = L"";
        GetWindowTextW(d.hwndItem, label, static_cast<int>(std::size(label)));
        if (id == kPlay || id == kQuit || id == kIsoBrowse || id == kTexBrowse || id == kTexClear || id == kUpscale || id == kSteam || id == kUpdates || id == kLogs) // stop 66: Upscale was drawn as a check box
        {
            const bool pressed = (d.itemState & ODS_SELECTED) != 0;
            fill(dc, r, id == kPlay ? (pressed ? kPanelHi : RGB(150, 46, 36)) : (pressed ? kPanelHi : kPanel));
            frame(dc, r, focus ? kGold : kLine, focus ? ui.px(2) : 1);
            text(dc, label, r, kText, DT_CENTER);
            return;
        }
        const int box = ui.px(16);
        RECT b{r.left + ui.px(2), r.top + (r.bottom - r.top - box) / 2, 0, 0};
        b.right = b.left + box;
        b.bottom = b.top + box;
        const bool on = ui.checked[id];
        fill(dc, b, on && !disabled ? kCoral : kPanel);
        frame(dc, b, disabled ? RGB(70, 40, 38) : focus ? kGold : kLine, focus ? ui.px(2) : 1);
        if (on && !disabled)
        {
            HPEN pen = CreatePen(PS_SOLID, ui.px(2), kText);
            HGDIOBJ old = SelectObject(dc, pen);
            MoveToEx(dc, b.left + box * 22 / 100, b.top + box * 52 / 100, nullptr);
            LineTo(dc, b.left + box * 42 / 100, b.top + box * 72 / 100);
            LineTo(dc, b.left + box * 78 / 100, b.top + box * 30 / 100);
            SelectObject(dc, old);
            DeleteObject(pen);
        }
        RECT t = r;
        t.left = b.right + ui.px(10);
        text(dc, label, t, disabled ? kDim : kText, DT_LEFT);
        if (focus)
        {
            RECT u{t.left, r.bottom - ui.px(2), t.left, r.bottom - 1};
            SIZE sz{};
            GetTextExtentPoint32W(dc, label, static_cast<int>(wcslen(label)), &sz);
            u.right = t.left + sz.cx;
            fill(dc, u, kGold);
        }
    }

    LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        Ui &ui = *g_ui;
        switch (msg)
        {
        case WM_COMMAND:
        {
            const int id = LOWORD(wp);
            if (id == kIsoBrowse)
            {
                const std::wstring f = pickIso(h, ui.settings.iso);
                if (!f.empty())
                {
                    ui.settings.iso = utf8(f);
                    SetDlgItemTextW(h, kIsoText, f.c_str());
                    SetDlgItemTextW(h, kTexText, texturesLabel(ui.settings).c_str()); // a pack next to the new disc
                }
                return 0;
            }
            if (id == kTexBrowse || id == kTexClear)
            {
                if (id == kTexClear)
                    ui.settings.textures = "none";
                else if (const std::wstring f = pickFolder(h, L"Choose the HD texture pack folder (PCSX2 layout)"); !f.empty())
                    ui.settings.textures = texturePackFolder(f);
                SetDlgItemTextW(h, kTexText, texturesLabel(ui.settings).c_str());
                InvalidateRect(GetDlgItem(h, kTexText), nullptr, TRUE);
                return 0;
            }
            if (id == kUpscale)
            {
                readControls(ui);
                if (startUpscale(h, ui.settings))
                    SetDlgItemTextW(h, kMovieText, ps2tkTr(L"Upscaling in its own window (you can play meanwhile)").c_str());
                return 0;
            }
            if (id == kFovBox && HIWORD(wp) == CBN_SELCHANGE)
            {
                const LRESULT fv = SendDlgItemMessageW(h, kFovBox, CB_GETCURSEL, 0, 0);
                showFovCutscenes(h, fv >= 0 && fv < kFovCount && kFovLevels[fv] != kFovGame);
                return 0;
            }
            if (id == kSteam)
            {
                // Stop 77: the launcher next to the game does it (it closes and reopens Steam if needed, and says how
                // it went); the shortcut points at the launcher, so a newer install still rebuilds before playing.
                const std::filesystem::path launcherExe = exeDir() / L"DoC Recomp.exe";
                std::wstring cmd = L"\"" + launcherExe.wstring() + L"\" --add-to-steam";
                STARTUPINFOW si{sizeof(si)};
                PROCESS_INFORMATION pi{};
                if (CreateProcessW(launcherExe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, exeDir().c_str(), &si, &pi))
                {
                    CloseHandle(pi.hThread);
                    CloseHandle(pi.hProcess);
                }
                else
                    box(h, L"DoC Recomp.exe (the launcher) is not in the game's folder, so this copy cannot be added to Steam.", L"DoC Recomp", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            if (id == kUpdates || id == kLogs)
            {
                // Stop 79: the launcher asks GitHub and says what came of it. Exit code 10: the player took the update and
                // the new setup is starting, so this window closes to let it replace the files.
                // Stop 80: or it shows the window about sending logs and writes the choice into settings.ini.
                const std::filesystem::path launcherExe = exeDir() / L"DoC Recomp.exe";
                std::wstring cmd = L"\"" + launcherExe.wstring() + (id == kLogs ? L"\" --logs" : L"\" --check-updates");
                STARTUPINFOW si{sizeof(si)};
                PROCESS_INFORMATION pi{};
                if (!CreateProcessW(launcherExe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, exeDir().c_str(), &si, &pi))
                    return 0;
                CloseHandle(pi.hThread);
                EnableWindow(h, FALSE);
                while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
                {
                    MSG m; // keeps this window drawn meanwhile
                    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                    {
                        TranslateMessage(&m);
                        DispatchMessageW(&m);
                    }
                }
                DWORD code = 0;
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hProcess);
                EnableWindow(h, TRUE);
                SetForegroundWindow(h);
                if (id == kLogs)
                {
                    ui.settings.sendLogs = load().sendLogs;
                    SetDlgItemTextW(h, kLogs, ps2tkTr(kSendLogsButton[sendLogsIndex(ui.settings)]).c_str());
                    InvalidateRect(GetDlgItem(h, kLogs), nullptr, TRUE);
                    return 0;
                }
                if (code == 10)
                {
                    ui.done = true;
                    DestroyWindow(h);
                }
                return 0;
            }
            if (id == kPlay && ui.settings.iso.empty())
            {
                box(h, L"Choose your disc image first (Browse, next to Game disc).", L"DoC Recomp", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            if (id == kPlay || id == kQuit)
            {
                ui.play = id == kPlay;
                if (ui.play)
                    readControls(ui);
                ui.done = true;
                DestroyWindow(h);
                return 0;
            }
            if (ui.checked.count(id) && (HIWORD(wp) == BN_CLICKED || HIWORD(wp) == BN_DOUBLECLICKED))
            {
                ui.checked[id] = !ui.checked[id];
                InvalidateRect(reinterpret_cast<HWND>(lp), nullptr, FALSE);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            ui.done = true;
            DestroyWindow(h);
            return 0;
        case WM_MEASUREITEM:
        {
            auto *m = reinterpret_cast<MEASUREITEMSTRUCT *>(lp);
            if (m->CtlType == ODT_COMBOBOX)
                m->itemHeight = static_cast<UINT>(ui.px(m->itemID == static_cast<UINT>(-1) ? 24 : 26));
            return TRUE;
        }
        case WM_DRAWITEM:
            drawItem(ui, *reinterpret_cast<DRAWITEMSTRUCT *>(lp));
            return TRUE;
        case WM_CTLCOLORSTATIC:
            SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
        {
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            const bool emptyPath = (id == kIsoText && ui.settings.iso.empty()) || (id == kTexText && texturesInUse(ui.settings).empty());
            SetTextColor(reinterpret_cast<HDC>(wp), id == 1 ? kCoral : emptyPath ? kDim : kText);
        }
            return reinterpret_cast<LRESULT>(ui.bg);
        case WM_CTLCOLORLISTBOX:
            SetBkColor(reinterpret_cast<HDC>(wp), kPanel);
            SetTextColor(reinterpret_cast<HDC>(wp), kText);
            return reinterpret_cast<LRESULT>(ui.panel);
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT c{};
            GetClientRect(h, &c);
            fill(dc, c, kBg);
            // The menus' thin rules: coral under the title, darker red above the buttons.
            fill(dc, RECT{ui.px(20), ui.titleBottom, c.right - ui.px(20), ui.titleBottom + ui.px(2)}, kCoral);
            fill(dc, RECT{ui.px(20), ui.buttonsTop, c.right - ui.px(20), ui.buttonsTop + 1}, kLine);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        default:
            break;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    // Shows the window; true = play.
    bool run(Ui &ui)
    {
        g_ui = &ui;
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&icc);
        const HINSTANCE inst = GetModuleHandleW(nullptr);
        ui.bg = CreateSolidBrush(kBg);
        ui.panel = CreateSolidBrush(kPanel);
        WNDCLASSW wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)) /* IDC_ARROW */;
        wc.hbrBackground = ui.bg;
        wc.lpszClassName = L"ps2tk_launcher";
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        RegisterClassW(&wc);

        // Lay out on the main screen at its scaling.
        ui.dpi = static_cast<int>(GetDpiForSystem());
        auto px = [&ui](int v) { return ui.px(v); };
        ui.font = CreateFontW(-px(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        ui.bold = CreateFontW(-px(24), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        const int longer = systemLanguage() == SystemLanguage::English ? 0 : 48; // stop 84: "Profundidad de campo" in one line
        const int w = px(600 + longer), labelW = px(110 + longer), field = px(450), x0 = px(20), x1 = x0 + labelW, rowH = px(36);
        // Stop 79: the update check only in an installed copy (the launcher next to the game does it), with a row for its box.
        std::error_code installedEc;
        const bool installed = std::filesystem::exists(exeDir() / L"DoC Recomp.exe", installedEc);
        RECT frameRect{0, 0, w, px(installed ? 830 : 800)}; // stop 63: two rows more (568 + 2 x 36); stop 64: two rows and a check box (Remove blur's box is Glow now); stop 65: a check box; stop 66: a row (Sound), 8 less padding
        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        AdjustWindowRectExForDpi(&frameRect, style, FALSE, 0, static_cast<UINT>(ui.dpi));
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const std::string version = docVersion(exeDir());
        const std::wstring title = L"DoC Recomp" + (version.empty() ? std::wstring() : L" " + wide(version) + ps2tkTr(L" (pre-alpha)")) + ps2tkTr(L" - settings");
        const int ww = frameRect.right - frameRect.left, wh = frameRect.bottom - frameRect.top;
        ui.wnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, title.c_str(), style,
                                 work.left + (work.right - work.left - ww) / 2, std::max<LONG>(work.top, work.top + (work.bottom - work.top - wh) / 2), // stop 66: the title bar stays on a short screen
                                 ww, wh, nullptr, nullptr, inst, nullptr);
        if (!ui.wnd)
            return true; // no window: just play with the saved settings
        // A dark title bar in the menus' maroon (Windows 11; ignored elsewhere).
        const BOOL darkMode = TRUE;
        DwmSetWindowAttribute(ui.wnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode));
        const COLORREF caption = RGB(40, 12, 11), captionText = kText, border = kLine;
        DwmSetWindowAttribute(ui.wnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
        DwmSetWindowAttribute(ui.wnd, 36 /* DWMWA_TEXT_COLOR */, &captionText, sizeof(captionText));
        DwmSetWindowAttribute(ui.wnd, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof(border));

        auto make = [&](const wchar_t *cls, const wchar_t *t, DWORD st, int x, int y, int cw, int ch, int id, HFONT f)
        {
            HWND c = CreateWindowExW(0, cls, ps2tkTr(t).c_str(), WS_CHILD | WS_VISIBLE | st, x, y, cw, ch, ui.wnd,
                                     reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : ui.font), TRUE);
            return c;
        };
        int y = px(14);
        make(L"STATIC", L"DoC Recomp", 0, x0, y, w - 2 * x0, px(34), 1, ui.bold);
        y += px(40);
        ui.titleBottom = y;
        y += px(14);
        const Settings &s = ui.settings;
        auto label = [&](const wchar_t *t) { make(L"STATIC", t, SS_LEFT, x0, y + px(5), labelW, px(22), -1, nullptr); };
        auto combo = [&](int id)
        {
            HWND c = make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL,
                          x1, y, field, px(220), id, nullptr);
            SetWindowTheme(c, L"DarkMode_CFD", nullptr); // dark frame and arrow
            return c;
        };

        label(L"Display");
        HWND display = combo(kDisplay);
        addItem(display, L"Borderless fullscreen");
        addItem(display, L"Window");
        SendMessageW(display, CB_SETCURSEL, s.display == "window" ? 1 : 0, 0);
        // Stop 66: vertical sync shares the row (also in the Insert menu's Display tab, live there).
        const int halfField = (field - px(8)) / 2;
        SetWindowPos(display, nullptr, 0, 0, halfField, px(220), SWP_NOMOVE | SWP_NOZORDER);
        HWND vsyncBox = combo(kVsyncBox);
        SetWindowPos(vsyncBox, nullptr, x1 + field - halfField, y, halfField, px(220), SWP_NOZORDER);
        for (const wchar_t *t : kVsyncLabels)
            addItem(vsyncBox, t);
        SendMessageW(vsyncBox, CB_SETCURSEL, std::clamp(s.vsync, 0, 2), 0);
        y += rowH;

        label(L"Screen");
        HWND screen = combo(kMonitor);
        int chosen = 0;
        for (size_t i = 0; i < ui.screens.size(); ++i)
        {
            addItem(screen, monitorLabel(ui.screens[i], i));
            if (!s.monitor.empty() && wide(s.monitor) == ui.screens[i].device)
                chosen = static_cast<int>(i);
        }
        SendMessageW(screen, CB_SETCURSEL, chosen, 0);
        y += rowH;

        label(L"Resolution");
        HWND res = combo(kResolution);
        int resSel = 0;
        for (int i = 0; i < kResolutionCount; ++i)
        {
            addItem(res, kResolutions[i][1]);
            if (wide(s.resolution) == kResolutions[i][0])
                resSel = i;
        }
        SendMessageW(res, CB_SETCURSEL, resSel, 0);
        y += rowH;

        // Stop 63: anti-aliasing and AMD CAS sharpening (also in the Insert menu's Graphics tab, live there).
        label(L"Anti-aliasing");
        HWND aa = combo(kAntiAliasBox);
        for (int i = 0; i < kAntiAliasCount; ++i)
            addItem(aa, wide(kAntiAlias[i][1]));
        SendMessageW(aa, CB_SETCURSEL, std::clamp(s.antiAlias, 0, kAntiAliasCount - 1), 0);
        y += rowH;
        label(L"Sharpening");
        HWND sharp = combo(kSharpenBox);
        for (int i = 0; i < kSharpenCount; ++i)
            addItem(sharp, wide(std::string(ps2tkTr(kSharpenLabels[i])) + (i ? ", AMD CAS" : "")));
        SendMessageW(sharp, CB_SETCURSEL, sharpenIndex(s.sharpen), 0);
        y += rowH;
        // Stop 64: field of view (also a slider in the Insert menu's Graphics tab, live there).
        label(L"Field of view");
        HWND fovBox = combo(kFovBox);
        for (int i = 0; i < kFovCount; ++i)
        {
            const int t = kFovLevels[i];
            const std::string text = fovText(t) + "\xC2\xB0" + ps2tkTr(t == kFovGame ? " (the game's own)" : t < kFovGame ? " (narrower)" : " (wider)");
            addItem(fovBox, wide(text));
        }
        SendMessageW(fovBox, CB_SETCURSEL, fovIndex(s.fov), 0);
        y += rowH;
        // Stop 64: depth of field (also in the Insert menu's Graphics tab, with a strength slider, live there).
        label(L"Depth of field");
        HWND dofBox = combo(kDofBox);
        for (int i = 0; i < kDofCount; ++i)
            addItem(dofBox, kDofChoices[i].label);
        SendMessageW(dofBox, CB_SETCURSEL, dofIndex(s), 0);
        y += rowH;
        // Stop 66: the game's volume (also in the Insert menu's Sound tab, a slider there, live).
        label(L"Sound");
        HWND volBox = combo(kVolumeBox);
        for (int i = 0; i < kVolumeSteps; ++i)
            addItem(volBox, ps2tkTr(L"Volume ") + std::to_wstring(100 - i * 10) + L"%" + (i == 0 ? ps2tkTr(L" (full)") : std::wstring()));
        addItem(volBox, L"Muted");
        SendMessageW(volBox, CB_SETCURSEL, volumeIndex(s), 0);
        y += rowH;

        // Files: the disc image and an HD texture pack (both chosen with Windows' own pickers).
        const int sb = px(84), gap = px(8);
        label(L"Game disc");
        make(L"STATIC", shownPath(s.iso, L"Not chosen yet").c_str(), SS_LEFT | SS_PATHELLIPSIS | SS_CENTERIMAGE, x1,
             y, field - sb - gap, px(26), kIsoText, nullptr);
        make(L"BUTTON", L"Browse", BS_OWNERDRAW | WS_TABSTOP, x1 + field - sb, y, sb, px(28), kIsoBrowse, nullptr);
        y += rowH;
        label(L"HD textures");
        make(L"STATIC", texturesLabel(s).c_str(),
             SS_LEFT | SS_PATHELLIPSIS | SS_CENTERIMAGE, x1, y, field - 2 * sb - 2 * gap, px(26), kTexText, nullptr);
        make(L"BUTTON", L"Browse", BS_OWNERDRAW | WS_TABSTOP, x1 + field - 2 * sb - gap, y, sb, px(28), kTexBrowse, nullptr);
        make(L"BUTTON", L"Clear", BS_OWNERDRAW | WS_TABSTOP, x1 + field - sb, y, sb, px(28), kTexClear, nullptr);
        y += rowH;
        // Stop 50: HD movies (saved from the disc as they play, upscaled with Video2X).
        label(L"HD movies");
        make(L"STATIC", moviesLabel().c_str(), SS_LEFT | SS_ENDELLIPSIS | SS_CENTERIMAGE, x1, y, field - sb - gap, px(26),
             kMovieText, nullptr);
        make(L"BUTTON", L"Upscale", BS_OWNERDRAW | WS_TABSTOP, x1 + field - sb, y, sb, px(28), kUpscale, nullptr);
        y += rowH;
        label(L"Upscaler");
        HWND model = combo(kUpscaleModel);
        addItem(model, L"Detailed (Real-ESRGAN plus, slow)");
        addItem(model, L"Fast (Real-ESRGAN anime video, smoother)");
        SendMessageW(model, CB_SETCURSEL, s.upscaleModel == "fast" ? 1 : 0, 0);
        y += rowH + px(8);

        auto check = [&](int id, const wchar_t *t, bool on, bool enabled)
        {
            ui.checked[id] = on;
            HWND c = make(L"BUTTON", t, BS_OWNERDRAW | WS_TABSTOP, x0, y, w - 2 * x0, px(26), id, nullptr);
            EnableWindow(c, enabled);
            y += px(30);
        };
        check(kWidescreen, L"Widescreen (16:9)", s.widescreen, true);
        check(kFovCutscenes, L"Field of view also in cutscenes (they are framed for the game's own view)", s.fovCutscenes, true);
        showFovCutscenes(ui.wnd, s.fov != kFovGame);
        check(kOsd, L"Performance stats (F1 switches compact / detailed / off)", s.osd != 0, true);
        check(kSaveMovies, L"Save movies as they play (for HD movies; about 400 MB a minute)", s.saveMovies, true);
        check(kSaveTextures, L"Save textures as they are drawn (to make HD textures; into the textures folder's \"dumps\")", s.saveTextures, true);
        check(kGlow, L"Glow (the game's soft light around bright things)", s.glow, true);
        check(kShowAtStart, L"Show this window at every start (hold Shift to see it again)", s.showAtStart, true);
        if (installed)
        {
            // Stop 80: the row is shared with the button about sending logs (the window is as tall as a screen allows).
            const bool logs = canSendLogs();
            check(kUpdateCheck, logs ? L"Look for a newer version at every start"
                                     : L"Look for a newer version at every start (asks GitHub; nothing about you is sent)", s.updateCheck, true);
            if (logs)
            {
                const int lw = px(190);
                SetWindowPos(GetDlgItem(ui.wnd, kUpdateCheck), nullptr, 0, 0, w - 2 * x0 - lw - px(10), px(26), SWP_NOMOVE | SWP_NOZORDER);
                make(L"BUTTON", kSendLogsButton[sendLogsIndex(s)], BS_OWNERDRAW | WS_TABSTOP, w - x0 - lw, y - px(31), lw, px(28), kLogs, nullptr);
            }
        }

        y += px(6);
        ui.buttonsTop = y;
        y += px(14);
        const int bw = px(120), bh = px(36);
        make(L"BUTTON", L"Play", BS_OWNERDRAW | WS_TABSTOP, w - x0 - 2 * bw - px(12), y, bw, bh, kPlay, nullptr);
        make(L"BUTTON", L"Quit", BS_OWNERDRAW | WS_TABSTOP, w - x0 - bw, y, bw, bh, kQuit, nullptr);
        // Stop 77: only in an installed copy (the launcher next to the game makes the Steam entry).
        if (installed)
        {
            make(L"BUTTON", L"Add to Steam", BS_OWNERDRAW | WS_TABSTOP, x0, y, px(130), bh, kSteam, nullptr);
            make(L"BUTTON", L"Check for updates", BS_OWNERDRAW | WS_TABSTOP, x0 + px(142), y, px(150), bh, kUpdates, nullptr);
        }

        ShowWindow(ui.wnd, SW_SHOW);
        SetForegroundWindow(ui.wnd);
        SetFocus(GetDlgItem(ui.wnd, kPlay));
        MSG msg;
        while (!ui.done && GetMessageW(&msg, nullptr, 0, 0) > 0)
        {
            if (!IsDialogMessageW(ui.wnd, &msg)) // Tab, Enter (Play), Esc (Quit), Space toggles
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        DeleteObject(ui.font);
        DeleteObject(ui.bold);
        DeleteObject(ui.bg);
        DeleteObject(ui.panel);
        g_ui = nullptr;
        return ui.play;
    }

    // Stop 66 (as Rogue Galaxy Recompiled does): the log goes to last-run.log next to the exe, the run before kept as
    // last-run.prev.log, for bug reports. Only when nothing else takes stderr: a pipe or a file given by whoever
    // started the game (the test scripts, a terminal's 2>) keeps it. Unbuffered, so a crash loses nothing.
    // PS2TK_LAST_RUN_LOG=off: never.
    void startLastRunLog()
    {
        if (const char *v = std::getenv("PS2TK_LAST_RUN_LOG"); v && (std::strcmp(v, "off") == 0 || std::strcmp(v, "0") == 0))
            return;
        const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
        const DWORD type = (err && err != INVALID_HANDLE_VALUE) ? GetFileType(err) : FILE_TYPE_UNKNOWN;
        if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE)
            return;
        const std::filesystem::path log = exeDir() / "last-run.log";
        MoveFileExW(log.c_str(), (exeDir() / "last-run.prev.log").c_str(), MOVEFILE_REPLACE_EXISTING);
        FILE *f = nullptr;
        if (_wfreopen_s(&f, log.c_str(), L"w", stderr) != 0 || !f)
            return;
        std::setvbuf(stderr, nullptr, _IONBF, 0);
        SetStdHandle(STD_ERROR_HANDLE, reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stderr))));
        SYSTEMTIME t{};
        GetLocalTime(&t);
        const char *run = std::getenv("DOC_RUN_ID"); // stop 80: the launcher finds this run's log by it
        std::fprintf(stderr, "[log] DoC Recomp, started %04u-%02u-%02u %02u:%02u:%02u%s%s%s\n", t.wYear, t.wMonth, t.wDay, t.wHour,
                     t.wMinute, t.wSecond, run && *run ? " (run " : "", run && *run ? run : "", run && *run ? ")" : "");
    }

    struct Launcher
    {
        Launcher()
        {
            // Physical pixels everywhere (GLFW asks for the same later; the first call wins).
            SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            // Stop 49: started by the in-game menu's Restart: wait (up to 20 s) for the old game to close first.
            if (const char *wait = std::getenv("PS2TK_WAIT_PID"); wait && *wait)
            {
                if (HANDLE old = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(std::strtoul(wait, nullptr, 10))))
                {
                    WaitForSingleObject(old, 20000);
                    CloseHandle(old);
                }
                _putenv_s("PS2TK_WAIT_PID", "");
                SetEnvironmentVariableA("PS2TK_WAIT_PID", nullptr);
            }
            startLastRunLog(); // after the wait: a restarted game's old process still writes the log until it closes
            Ui ui;
            ui.settings = load();
            const char *mode = std::getenv("PS2TK_LAUNCHER");
            const bool off = mode && (std::strcmp(mode, "off") == 0 || std::strcmp(mode, "0") == 0);
            const bool forced = mode && (std::strcmp(mode, "on") == 0 || std::strcmp(mode, "1") == 0);
            const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
            // The disc: the command line's (shown, and kept unless another is chosen), else the saved one, else the
            // only ISO next to the exe.
            const std::string given = commandLineIso();
            if (!given.empty())
                ui.settings.iso = given;
            else if (ui.settings.iso.empty() || !std::filesystem::exists(std::filesystem::path(wide(ui.settings.iso))))
                ui.settings.iso = findIsoNearExe();
            if (!off && (ui.settings.showAtStart || forced || shift))
            {
                ui.screens = monitors();
                if (!run(ui))
                {
                    std::fprintf(stderr, "[launcher] quit\n");
                    std::fflush(stderr);
                    ExitProcess(0);
                }
                save(ui.settings);
            }
            else if (!std::filesystem::exists(settingsPath()))
                save(ui.settings);
            apply(ui.settings);
            if (ui.settings.iso != given)
                useIso(ui.settings.iso);
        }
    };
    Launcher g_launcher PS2TK_EARLY_INIT;
}

// The screen chosen with PS2TK_MONITOR (1-based in the window's order, or a device name), or nullptr for the main
// screen. Used by the GS bridge to size and place the game window (pcsx2gs_glue.cpp, dod_pcsx2_gs.cpp).
HMONITOR ps2tkChosenMonitor()
{
    const char *v = std::getenv("PS2TK_MONITOR");
    if (!v || !*v || std::strcmp(v, "0") == 0)
        return nullptr;
    const std::vector<Monitor> list = monitors();
    char *end = nullptr;
    const long n = std::strtol(v, &end, 10);
    if (end && *end == '\0')
        return (n >= 1 && static_cast<size_t>(n) <= list.size()) ? list[static_cast<size_t>(n - 1)].handle : nullptr;
    const std::wstring device = wide(v);
    for (const Monitor &m : list)
        if (_wcsicmp(m.device.c_str(), device.c_str()) == 0)
            return m.handle;
    std::fprintf(stderr, "[display] PS2TK_MONITOR=%s: no such screen, using the main screen\n", v);
    return nullptr;
}

// Stop 49: the in-game menu's Restart. The new process inherits this environment, so what apply() set from
// settings.ini is unset again and the new one reads the file afresh; settings given from outside stay.
void ps2tkLauncherForgetSettings()
{
    for (const std::string &k : g_setFromFile)
    {
        _putenv_s(k.c_str(), "");
        SetEnvironmentVariableA(k.c_str(), nullptr);
    }
    g_setFromFile.clear();
}

// Stop 49: settings.ini for the in-game (Insert) menu, ingame_menu.cpp. Everything the settings window does not show
// (the disc, show at start, a hand-picked pack folder) is kept as it is.
std::vector<std::string> ps2tkControlLines(); // pad_options.cpp (stop 56)

// Stop 56: settings.ini's control lines (key_*, pad_*) as they are now, the rest as it is (the game stored its own
// Config: game_controls.cpp keeps that layout).
void ps2tkSettingsSaveControls()
{
    Settings s = load();
    s.keyLines = ps2tkControlLines();
    save(s);
}

// Stop 66: F11 / Alt+Enter while playing (pcsx2gs_glue.cpp): the next start opens the same way.
void ps2tkSettingsSaveDisplay(bool window)
{
    Settings s = load();
    s.display = window ? "window" : "borderless";
    save(s);
}

Ps2tkMenuSettings ps2tkMenuSettingsLoad()
{
    const Settings s = load();
    Ps2tkMenuSettings m;
    m.widescreen = s.widescreen;
    m.osd = s.osd;
    m.compact = s.menuCompact;
    m.keyboardPicture = std::clamp(s.keyboardPicture, 0, 2);
    m.opacity = s.menuOpacity;
    m.saveMovies = s.saveMovies;
    m.saveTextures = s.saveTextures;
    m.dof = s.dof;
    m.dofStrength = s.dofStrength;
    m.glow = s.glow;
    m.antiAlias = std::clamp(s.antiAlias, 0, kAntiAliasCount - 1);
    m.sharpen = std::clamp(s.sharpen, 0, 100);
    m.fov = std::clamp(s.fov, kFovMin, kFovMax);
    m.fovCutscenes = s.fovCutscenes;
    m.kbm = s.kbm == "off" ? 0 : 1;
    m.display = s.display == "window" ? 1 : 0;
    m.vsync = std::clamp(s.vsync, 0, 2);
    m.volume = std::clamp(s.volume, 0, 100);
    m.mute = s.mute;
    m.replay = s.replay;
    m.canSendLogs = canSendLogs();
    m.sendLogs = sendLogsIndex(s);
    const std::vector<Monitor> list = monitors();
    for (size_t i = 0; i < list.size(); ++i)
    {
        m.screens.push_back(utf8(monitorLabel(list[i], i)));
        if (!s.monitor.empty() && wide(s.monitor) == list[i].device)
            m.screen = static_cast<int>(i);
    }
    if (m.screens.empty())
        m.screens.push_back("1: the main screen");
    for (int i = 0; i < kResolutionCount; ++i)
    {
        m.resolutions.push_back(utf8(kResolutions[i][1]));
        if (wide(s.resolution) == kResolutions[i][0])
            m.resolution = i;
    }
    m.textures = s.textures != "none";
    Settings on = s;
    if (on.textures == "none")
        on.textures.clear();
    m.texturesFolder = texturesInUse(on);
    return m;
}

void ps2tkMenuSettingsSave(const Ps2tkMenuSettings &m)
{
    Settings s = load();
    s.widescreen = m.widescreen;
    s.osd = m.osd;
    s.menuCompact = m.compact;
    s.keyboardPicture = std::clamp(m.keyboardPicture, 0, 2);
    s.menuOpacity = std::clamp(m.opacity, 20, 100);
    s.saveMovies = m.saveMovies;
    s.saveTextures = m.saveTextures;
    s.dof = std::clamp(m.dof, 0, 2);
    s.dofStrength = std::clamp(m.dofStrength, 0, 100);
    s.glow = m.glow;
    s.antiAlias = std::clamp(m.antiAlias, 0, kAntiAliasCount - 1);
    s.sharpen = std::clamp(m.sharpen, 0, 100);
    s.fov = std::clamp(m.fov, kFovMin, kFovMax);
    s.fovCutscenes = m.fovCutscenes;
    if (m.kbm == 0)
        s.kbm = "off";
    else if (s.kbm == "off")
        s.kbm = "auto";
    s.display = m.display == 1 ? "window" : "borderless";
    s.vsync = std::clamp(m.vsync, 0, 2);
    s.volume = std::clamp(m.volume, 0, 100);
    s.mute = m.mute;
    s.replay = m.replay;
    if (m.canSendLogs && m.sendLogs != sendLogsIndex(s))
        s.sendLogs = kSendLogs[std::clamp(m.sendLogs, 0, 3)], s.sendLogsWording = "2";
    const std::vector<Monitor> list = monitors();
    s.monitor = (m.screen > 0 && static_cast<size_t>(m.screen) < list.size()) ? utf8(list[static_cast<size_t>(m.screen)].device) : "";
    s.resolution = utf8(kResolutions[(m.resolution >= 0 && m.resolution < kResolutionCount) ? m.resolution : 0][0]);
    if (!m.textures)
        s.textures = "none";
    else if (s.textures == "none")
        s.textures.clear(); // found by itself again
    s.keyLines = ps2tkControlLines(); // stop 56: the Controls tab's keys and options as they are now
    save(s);
}
