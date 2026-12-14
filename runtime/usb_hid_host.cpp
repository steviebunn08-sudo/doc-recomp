// Stop 52: the PC's keyboard and mouse as the game's USB keyboard and mouse (usb_hid.cpp has the game's side).
//
// Mouse: Windows raw input (movement as the mouse reports it, without pointer acceleration), on a thread of its own
// with a message-only window. Buttons and keys are read when the game asks (once a frame). Only while the game window
// is in front and the Insert menu is closed.
//
// Found by itself (the playtester's choice, no setting to turn on): in "auto", the game sees no keyboard or mouse
// until a key is pressed or the mouse clicked in the game window; from then on both are plugged in, as on a PS2 with
// them in its USB ports (a controller keeps working). Then the Windows pointer is hidden and kept inside the game
// window (the game draws its own in menus), so the mouse aims and turns; Alt+Tab or the Insert menu gives it back
// until the game is in front again. The keyboard is then no longer also read as the PS2 controller (patch 0068).
//
// PS2TK_KBM=auto (default) | off (the game sees none; the keyboard is a PS2 controller when no controller is in) |
// on (plugged in from the start). settings.ini kbm=auto|off|on; Insert > Controls switches auto / off.
// PS2TK_KBM_MOUSE_SPEED=<x> (default 1.0) multiplies the mouse movement on top of the game's own sensitivity setting.
// The mouse's side buttons reach the game as keys (Back = F11, Forward = F12): its mouse has only three buttons.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

extern std::atomic<bool> g_ps2tkMenuOpen; // stall_watchdog.cpp: the Insert menu holds the game
extern std::atomic<bool> g_ps2PadKeyboardOff; // ps2_pad.cpp (patch 0068)
bool ps2tkKbmActive();
extern std::atomic<int64_t> g_ps2tkKbmInputMs; // button_prompts.cpp (stop 57): the keyboard / mouse was used now
int64_t ps2tkInputNowMs();

namespace
{
    // Windows' ShowCursor, looked up in user32: raylib (linked into the game) has a ShowCursor() of its own, which
    // MinGW's linker refuses to let replace the import (stop 74, llvm-mingw build).
    int winShowCursor(BOOL show)
    {
        using Fn = int(WINAPI*)(BOOL);
        static const Fn fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "ShowCursor")));
        return fn ? fn(show) : (show ? 0 : -1);
    }

    int envMode() // 0 off, 1 auto, 2 on
    {
        const char *v = std::getenv("PS2TK_KBM");
        if (!v || !*v || !std::strcmp(v, "auto"))
            return 1;
        if (!std::strcmp(v, "off") || !std::strcmp(v, "0") || !std::strcmp(v, "false") || !std::strcmp(v, "no"))
            return 0;
        return 2;
    }
    double envSpeed()
    {
        const char *v = std::getenv("PS2TK_KBM_MOUSE_SPEED");
        const double s = v ? std::atof(v) : 1.0;
        return (s > 0.05 && s < 20.0) ? s : 1.0;
    }

    std::atomic<int> g_mode{envMode()};
    std::atomic<bool> g_detected{false}; // auto: a key or click in the game seen
    const double g_speed = envSpeed();

    std::mutex g_mouseMutex;
    long g_dx = 0, g_dy = 0, g_wheel = 0; // raw counts since the game last read them (wheel in WHEEL_DELTA units)
    double g_fx = 0.0, g_fy = 0.0;       // fractions left over from the speed factor
    std::chrono::steady_clock::time_point g_lastTake{};
    std::once_flag g_threadOnce;

    bool gameInFront()
    {
        if (g_ps2tkMenuOpen.load(std::memory_order_relaxed))
            return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    LRESULT CALLBACK RawProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        if (msg == WM_INPUT)
        {
            RAWINPUT raw{};
            UINT size = sizeof(raw);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lparam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1) &&
                raw.header.dwType == RIM_TYPEMOUSE && ps2tkKbmActive() && gameInFront())
            {
                const RAWMOUSE &m = raw.data.mouse;
                std::lock_guard<std::mutex> lock(g_mouseMutex);
                if ((m.usFlags & MOUSE_MOVE_ABSOLUTE) == 0)
                {
                    g_dx = std::clamp(g_dx + m.lLastX, -100000L, 100000L);
                    g_dy = std::clamp(g_dy + m.lLastY, -100000L, 100000L);
                }
                if (m.usButtonFlags & RI_MOUSE_WHEEL)
                    g_wheel += static_cast<SHORT>(m.usButtonData);
            }
        }
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    void rawThread()
    {
        WNDCLASSW wc{};
        wc.lpfnWndProc = RawProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"ps2tk_kbm_raw";
        RegisterClassW(&wc);
        HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        RAWINPUTDEVICE device{0x01, 0x02, RIDEV_INPUTSINK, hwnd}; // generic desktop, mouse
        if (!hwnd || !RegisterRawInputDevices(&device, 1, sizeof(device)))
        {
            std::fprintf(stderr, "[kbm] raw mouse input not available (error %lu)\n", GetLastError());
            return;
        }
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    void startRawThread()
    {
        std::call_once(g_threadOnce, [] { std::thread(rawThread).detach(); });
    }

    // Windows virtual keys -> USB HID keyboard usages (page 7).
    struct KeyMap { uint8_t vk, usage; };
    const KeyMap kKeys[] = {
        {VK_RETURN, 0x28}, {VK_ESCAPE, 0x29}, {VK_BACK, 0x2A}, {VK_TAB, 0x2B}, {VK_SPACE, 0x2C},
        {VK_OEM_MINUS, 0x2D}, {VK_OEM_PLUS, 0x2E}, {VK_OEM_4, 0x2F}, {VK_OEM_6, 0x30}, {VK_OEM_5, 0x31},
        {VK_OEM_1, 0x33}, {VK_OEM_7, 0x34}, {VK_OEM_3, 0x35}, {VK_OEM_COMMA, 0x36}, {VK_OEM_PERIOD, 0x37},
        {VK_OEM_2, 0x38}, {VK_CAPITAL, 0x39},
        {VK_F2, 0x3B}, {VK_F3, 0x3C}, {VK_F4, 0x3D}, {VK_F5, 0x3E}, {VK_F6, 0x3F},
        {VK_F11, 0x44}, {VK_F12, 0x45}, // F1 (stats), F7 (bug replay, stop 68), F8 (frame capture), F9 and F10
                                        // (screenshot, stop 66) stay ours
        {VK_SNAPSHOT, 0x46}, {VK_SCROLL, 0x47}, {VK_PAUSE, 0x48}, // Insert (the menu) stays ours
        {VK_HOME, 0x4A}, {VK_PRIOR, 0x4B}, {VK_DELETE, 0x4C}, {VK_END, 0x4D}, {VK_NEXT, 0x4E},
        {VK_RIGHT, 0x4F}, {VK_LEFT, 0x50}, {VK_DOWN, 0x51}, {VK_UP, 0x52},
        {VK_NUMLOCK, 0x53}, {VK_DIVIDE, 0x54}, {VK_MULTIPLY, 0x55}, {VK_SUBTRACT, 0x56}, {VK_ADD, 0x57},
        {VK_NUMPAD1, 0x59}, {VK_NUMPAD2, 0x5A}, {VK_NUMPAD3, 0x5B}, {VK_NUMPAD4, 0x5C}, {VK_NUMPAD5, 0x5D},
        {VK_NUMPAD6, 0x5E}, {VK_NUMPAD7, 0x5F}, {VK_NUMPAD8, 0x60}, {VK_NUMPAD9, 0x61}, {VK_NUMPAD0, 0x62},
        {VK_DECIMAL, 0x63}, {VK_OEM_102, 0x64}, {VK_APPS, 0x65},
    };

    // Stop 83: Ctrl with M, 1, 7, 8 or 0 is one of this port's laptop keys (ps2tkPortKeyHeld), so that key does not
    // reach the game meanwhile (not with Alt as well: AltGr is Ctrl+Alt on many layouts).
    bool portComboKey(int vk)
    {
        return (vk == 'M' || vk == '1' || vk == '7' || vk == '8' || vk == '0') && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 &&
               (GetAsyncKeyState(VK_MENU) & 0x8000) == 0;
    }

    inline bool down(int vk)
    {
        if (portComboKey(vk))
            return false;
        // Stop 66: Alt+Enter switches fullscreen (pcsx2gs_glue.cpp), so Enter does not reach the game while Alt is held.
        if (vk == VK_RETURN && (GetAsyncKeyState(VK_MENU) & 0x8000) != 0)
            return false;
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    bool g_captured = false;

    bool anyGameKey()
    {
        for (int c = 'A'; c <= 'Z'; ++c)
            if (down(c))
                return true;
        for (int c = '0'; c <= '9'; ++c)
            if (down(c))
                return true;
        for (const KeyMap &k : kKeys)
            if (down(k.vk))
                return true;
        return false;
    }
}

// Stop 83: this port's own keys, or their laptop keys (many laptops put Insert and F1-F12 behind Fn, some have no
// Insert): Ctrl+M this menu (Insert), Ctrl+1 stats (F1), Ctrl+7 bug replay (F7), Ctrl+8 frame capture (F8), Ctrl+0
// screenshot (F10). 0 = none.
int ps2tkPortKeyAlt(int vk)
{
    switch (vk)
    {
    case VK_INSERT: return 'M';
    case VK_F1: return '1';
    case VK_F7: return '7';
    case VK_F8: return '8';
    case VK_F10: return '0';
    default: return 0;
    }
}
// The key, or its Ctrl one, held now (any thread).
bool ps2tkPortKeyHeld(int vk)
{
    if (GetAsyncKeyState(vk) & 0x8000)
        return true;
    const int alt = ps2tkPortKeyAlt(vk);
    return alt && (GetAsyncKeyState(alt) & 0x8000) != 0 && portComboKey(alt);
}

// Stop 56: the USB usage this file sends for a Windows key code (0 = none), for the zoom hold (usb_hid.cpp).
int ps2tkKbmUsageForVk(int vk)
{
    if (vk >= 'A' && vk <= 'Z')
        return 0x04 + (vk - 'A');
    if (vk >= '1' && vk <= '9')
        return 0x1E + (vk - '1');
    if (vk == '0')
        return 0x27;
    for (const KeyMap &k : kKeys)
        if (k.vk == vk)
            return k.usage;
    return 0;
}

// Plugged into the game now (on, or auto once used). Any thread.
bool ps2tkKbmActive()
{
    const int mode = g_mode.load(std::memory_order_relaxed);
    return mode == 2 || (mode == 1 && g_detected.load(std::memory_order_relaxed));
}

int ps2tkKbmMode()
{
    return g_mode.load();
}

// Insert > Controls: 0 off, 1 auto (2 = on, from PS2TK_KBM only).
void ps2tkKbmSetMode(int mode)
{
    mode = mode < 0 ? 0 : (mode > 2 ? 2 : mode);
    g_mode.store(mode);
    std::fprintf(stderr, "[kbm] keyboard and mouse %s\n", mode == 0 ? "off" : (mode == 1 ? "auto" : "on"));
}

// The game thread, once a frame (the mouse driver's reply): movement since the last call, buttons now.
bool ps2tkKbmTakeMouse(int &dx, int &dy, int &wheel, uint32_t &buttons)
{
    dx = dy = wheel = 0;
    buttons = 0u;
    const auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lock(g_mouseMutex);
        // After a pause (a load, the menu) start from rest, not with everything moved meanwhile.
        const bool stale = now - g_lastTake > std::chrono::milliseconds(250);
        g_lastTake = now;
        if (!stale)
        {
            const double x = static_cast<double>(g_dx) * g_speed + g_fx, y = static_cast<double>(g_dy) * g_speed + g_fy;
            dx = static_cast<int>(std::trunc(x));
            dy = static_cast<int>(std::trunc(y));
            g_fx = x - dx;
            g_fy = y - dy;
            wheel = static_cast<int>(g_wheel / WHEEL_DELTA);
            g_wheel -= static_cast<long>(wheel) * WHEEL_DELTA;
        }
        else
        {
            g_fx = g_fy = 0.0;
            g_wheel = 0;
        }
        g_dx = g_dy = 0;
    }
    if (!gameInFront())
        return false;
    const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    if (down(swapped ? VK_RBUTTON : VK_LBUTTON))
        buttons |= 1u;
    if (down(swapped ? VK_LBUTTON : VK_RBUTTON))
        buttons |= 2u;
    if (down(VK_MBUTTON))
        buttons |= 4u;
    if (down(VK_XBUTTON1))
        buttons |= 8u;
    if (down(VK_XBUTTON2))
        buttons |= 16u;
    if (buttons != 0u || wheel != 0 || std::abs(dx) + std::abs(dy) > 2)
        g_ps2tkKbmInputMs.store(ps2tkInputNowMs(), std::memory_order_relaxed);
    return true;
}

// The game thread, once a frame (the keyboard driver's reply): an 8-byte USB boot keyboard report and the lights.
void ps2tkKbmKeyboardReport(uint8_t report[8], uint8_t &leds)
{
    std::memset(report, 0, 8);
    leds = static_cast<uint8_t>(((GetKeyState(VK_NUMLOCK) & 1) ? 1u : 0u) | ((GetKeyState(VK_CAPITAL) & 1) ? 2u : 0u) |
                                ((GetKeyState(VK_SCROLL) & 1) ? 4u : 0u));
    if (!gameInFront())
        return;
    uint8_t mods = 0u;
    if (down(VK_LCONTROL)) mods |= 0x01u;
    if (down(VK_LSHIFT)) mods |= 0x02u;
    if (down(VK_LMENU)) mods |= 0x04u;
    if (down(VK_LWIN)) mods |= 0x08u;
    if (down(VK_RCONTROL)) mods |= 0x10u;
    if (down(VK_RSHIFT)) mods |= 0x20u;
    if (down(VK_RMENU)) mods |= 0x40u;
    if (down(VK_RWIN)) mods |= 0x80u;
    report[0] = mods;
    int n = 2;
    auto add = [&](uint8_t usage)
    {
        if (n < 8)
            report[n++] = usage;
    };
    for (int c = 'A'; c <= 'Z'; ++c)
        if (down(c))
            add(static_cast<uint8_t>(0x04 + (c - 'A')));
    for (int c = '1'; c <= '9'; ++c)
        if (down(c))
            add(static_cast<uint8_t>(0x1E + (c - '1')));
    if (down('0'))
        add(0x27);
    for (const KeyMap &k : kKeys)
        if (down(k.vk))
            add(k.usage);
    // The game's mouse has three buttons and the wheel (it keeps buttons & 7), so its controls menu can't take the
    // side buttons: they reach it as keys instead, Back as F11 and Forward as F12 (the playtester maps melee to one).
    if (!down(VK_F11) && down(VK_XBUTTON1))
        add(0x44);
    if (!down(VK_F12) && down(VK_XBUTTON2))
        add(0x45);
    if (n > 2 || mods != 0u)
        g_ps2tkKbmInputMs.store(ps2tkInputNowMs(), std::memory_order_relaxed);
}

// The main (window) thread, every host frame (dod_pcsx2_gs.cpp hostTick): while the game has the keyboard and mouse,
// the pointer is hidden and kept inside the game window.
void ps2tkKbmHostTick(void *childHwnd)
{
    HWND child = static_cast<HWND>(childHwnd);
    const int mode = g_mode.load(std::memory_order_relaxed);
    const bool front = child && mode != 0 && gameInFront();
    RECT clip{};
    if (front)
    {
        RECT r{};
        POINT cursor{};
        bool inWindow = false;
        if (GetClientRect(child, &r))
        {
            POINT a{r.left, r.top}, b{r.right, r.bottom};
            ClientToScreen(child, &a);
            ClientToScreen(child, &b);
            clip = RECT{a.x, a.y, b.x, b.y};
            inWindow = GetCursorPos(&cursor) && PtInRect(&clip, cursor);
        }
        const bool click = inWindow && (down(VK_LBUTTON) || down(VK_RBUTTON) || down(VK_MBUTTON));
        if (mode == 1 && !g_detected.load(std::memory_order_relaxed) && (click || anyGameKey()))
        {
            g_detected.store(true);
            std::fprintf(stderr, "[kbm] keyboard and mouse found (%s): plugged into the game\n", click ? "a click" : "a key");
        }
    }
    g_ps2PadKeyboardOff.store(ps2tkKbmActive());
    if (ps2tkKbmActive())
        startRawThread();
    // Playtest 3: the pointer came back mid-game when it waited for a click after the game lost the front for a moment;
    // now it is taken whenever the game is in front, and hidden again if anything shows it.
    const bool want = front && ps2tkKbmActive();
    if (want)
    {
        ClipCursor(&clip);
        CURSORINFO info{sizeof(info)};
        const bool showing = GetCursorInfo(&info) && (info.flags & CURSOR_SHOWING) != 0;
        if (!g_captured || showing)
        {
            while (winShowCursor(FALSE) >= 0)
            {
            }
            SetCursor(nullptr);
            g_captured = true;
        }
    }
    else if (g_captured)
    {
        ClipCursor(nullptr);
        while (winShowCursor(TRUE) < 0)
        {
        }
        g_captured = false;
    }
}
