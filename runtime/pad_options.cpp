// Stop 56: this port's own controller options (the Insert menu's Controls tab), for what the game's settings can't do:
//   Sticks: normal / swapped (southpaw: walk with the right stick, aim with the left).
//   Zoom: toggle (the game's own: press to look through the scope, press again to stop) / hold (look while the
//     button or key is held: letting go sends the game a second press). Works for the controller, the keyboard and
//     the mouse, whichever the game's settings put Zoom on.
//   A DualSense's or DualShock 4's touchpad click is Select (playtester's ask; GLFW's gamepad layout has no touchpad,
//   so it is read from the pad's own button list, button 13 on both).
// PS2Recomp patch 0070 (ps2PadSetFilter) hands each pad read to padFilter below; usb_hid.cpp asks ps2tkZoomHold for
// the keyboard and mouse. settings.ini: pad_sticks=normal|swapped, pad_zoom=toggle|hold.
// Stop 59: a round dead zone per physical stick, 0-50 % of its travel (0 = only the game's own), the rest of the travel
// stretched back to the full range; settings.ini pad_deadzone_left=N, pad_deadzone_right=N (written when not 0).
// Issue #2: each stick's round gate is stretched to the DualShock 2's square, so a full diagonal runs.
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
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

void ps2PadSetFilter(void (*filter)(uint16_t &pressed, uint8_t *sticks, bool gamepad)); // ps2_pad.cpp (patch 0070)
uint16_t ps2tkGamePadBitsFor(int index); // game_controls.cpp
int ps2tkGameActionZoom();
int ps2tkMenuPadKind(char *name, int size); // ingame_menu_pad.cpp
extern std::atomic<int64_t> g_ps2tkPadInputMs; // button_prompts.cpp (stop 57)
int64_t ps2tkInputNowMs();
std::vector<std::string> ps2tkPadKeyLines(); // pad_keys.cpp
void ps2tkGameControlsLoadLine(const std::string &hex); // game_controls.cpp
std::string ps2tkGameControlsLine();
void ps2tkGameControlsSetPending(int pad, int kbm);
std::vector<std::string> ps2tkGameControlsPendingLines();
extern "C" const unsigned char *glfwGetJoystickButtons(int jid, int *count); // GLFW, inside raylib
void ps2tkDeadZoneSet(int stick, int percent); // below (stop 59)

namespace
{
    std::atomic<bool> g_sticksSwapped{false};
    std::atomic<bool> g_zoomHold{false};
    // Stop 59: dead zone per physical stick, percent of its travel (0 = none of the port's own, the game's still applies).
    constexpr int kDeadZoneMax = 50;
    std::atomic<int> g_deadZone[2]{{0}, {0}}; // 0 left, 1 right

    // A round dead zone: inside it the stick reads centred; past it the rest of the travel is stretched back to the
    // full range, so there is no jump at its edge and full tilt still reaches the edge. x, y = the stick's two bytes.
    void applyDeadZone(uint8_t &x, uint8_t &y, int percent)
    {
        if (percent <= 0)
            return;
        const double dz = percent / 100.0;
        const double fx = (x - 128.0) / 127.5, fy = (y - 128.0) / 127.5;
        const double r = std::sqrt(fx * fx + fy * fy);
        if (r <= dz)
        {
            x = y = 0x80;
            return;
        }
        const double scale = (r - dz) / (1.0 - dz) / r;
        auto out = [scale](double f) {
            const long v = std::lround(128.0 + f * scale * 127.5);
            return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        };
        x = out(fx);
        y = out(fy);
    }

    // Issue #2: a modern pad's stick moves in a round gate, so a full diagonal reads about 0.71 on each axis; a
    // DualShock 2 reaches close to the square's corner, and the game only runs past a per-axis threshold, so on the
    // port Vincent walked on every diagonal. Stretch the circle to the square along each direction, as PCSX2's
    // DualShock 2 "Diagonal Scale Correction" does: each axis becomes (axis / larger axis) * tilt, so a straight
    // push is unchanged, a full diagonal reaches the corner, and a half tilt on a diagonal is a half push.
    void circleToSquare(uint8_t &x, uint8_t &y)
    {
        const double fx = (x - 128.0) / 127.5, fy = (y - 128.0) / 127.5;
        const double big = std::max(std::fabs(fx), std::fabs(fy));
        if (big <= 0.0)
            return;
        const double scale = std::min(std::sqrt(fx * fx + fy * fy), 1.0) / big;
        auto out = [scale](double f) {
            const long v = std::lround(128.0 + f * scale * 127.5);
            return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        };
        x = out(fx);
        y = out(fy);
    }

    // Hold: when the zoom input is let go, the game is sent a gap, then one more press (each long enough for a 30 fps
    // frame to see it), so its toggle turns the scope off again. Pressing again first cancels the press to come.
    struct Hold
    {
        bool was = false;
        int phase = 0; // 1 gap, 2 the second press
        std::chrono::steady_clock::time_point at;
    };
    constexpr auto kTap = std::chrono::milliseconds(70);
    bool step(Hold &h, bool held)
    {
        if (!g_zoomHold.load(std::memory_order_relaxed))
        {
            h = Hold{};
            return held;
        }
        const auto now = std::chrono::steady_clock::now();
        if (held)
        {
            h.phase = 0;
            h.was = true;
            return true;
        }
        if (h.was)
        {
            h.was = false;
            h.phase = 1;
            h.at = now;
            return false;
        }
        if (h.phase == 1 && now - h.at >= kTap)
        {
            h.phase = 2;
            h.at = now;
        }
        if (h.phase == 2)
        {
            if (now - h.at < kTap)
                return true;
            h.phase = 0;
        }
        return false;
    }
    Hold g_holds[3]; // controller, keyboard, mouse
    std::mutex g_holdMutex;

    bool touchpadDown()
    {
        char name[96];
        const int kind = ps2tkMenuPadKind(name, sizeof(name)); // 2 DualShock, 3 DualSense
        if (kind != 2 && kind != 3)
            return false;
        int count = 0;
        const unsigned char *buttons = glfwGetJoystickButtons(0, &count);
        return buttons && count > 13 && buttons[13] != 0;
    }

    // A pad read (patch 0070): pressed = PS2 order (bit 0 select, 1 L3, 2 R3, 3 start, 4-7 up right down left,
    // 8 L2, 9 R2, 10 L1, 11 R1, 12-15 triangle circle cross square); sticks = right X, right Y, left X, left Y.
    void padFilter(uint16_t &pressed, uint8_t *sticks, bool gamepad)
    {
        // Issue #2 tests: PS2TK_PAD_ROUND_GATE=1 turns any stick input (keys, PS2TK_PAD_SCRIPT, a pad) into what a
        // round-gate stick sends (a full diagonal 0.71 per axis), then squares it like a pad's; PS2TK_PAD_SQUARE=off
        // leaves the squaring out, as before the fix.
        static const bool roundGate = std::getenv("PS2TK_PAD_ROUND_GATE") != nullptr;
        static const bool square = [] {
            const char *v = std::getenv("PS2TK_PAD_SQUARE");
            return !(v && std::strcmp(v, "off") == 0);
        }();
        if (roundGate)
            for (int i = 0; i < 4; i += 2)
            {
                const double fx = (sticks[i] - 128.0) / 127.5, fy = (sticks[i + 1] - 128.0) / 127.5;
                const double r = std::sqrt(fx * fx + fy * fy);
                if (r > 1.0)
                {
                    sticks[i] = static_cast<uint8_t>(std::lround(128.0 + fx / r * 127.5));
                    sticks[i + 1] = static_cast<uint8_t>(std::lround(128.0 + fy / r * 127.5));
                }
            }
        // Stop 59: the physical sticks' dead zones, before any swap (each setting stays with its stick).
        if (gamepad)
        {
            applyDeadZone(sticks[2], sticks[3], g_deadZone[0].load(std::memory_order_relaxed));
            applyDeadZone(sticks[0], sticks[1], g_deadZone[1].load(std::memory_order_relaxed));
        }
        // Issue #2: after the round dead zone, so the dead zone stays round.
        if ((gamepad || roundGate) && square)
        {
            circleToSquare(sticks[2], sticks[3]);
            circleToSquare(sticks[0], sticks[1]);
        }
        static bool logged = false;
        if (roundGate && !logged && sticks[2] != 0x80 && sticks[3] != 0x80)
        {
            logged = true;
            std::fprintf(stderr, "[pad-gate] left stick diagonal sent as %02x %02x (square %s)\n", sticks[2], sticks[3],
                         square ? "on" : "off");
        }
        // Stop 57: the controller was used now (button_prompts.cpp shows its glyphs).
        if (gamepad)
        {
            bool used = pressed != 0u;
            for (int i = 0; i < 4 && !used; ++i)
                used = sticks[i] < 0x80 - 0x30 || sticks[i] > 0x80 + 0x30;
            if (used)
                g_ps2tkPadInputMs.store(ps2tkInputNowMs(), std::memory_order_relaxed);
        }
        if (gamepad && touchpadDown())
            pressed |= 1u;
        if (g_sticksSwapped.load(std::memory_order_relaxed))
        {
            std::swap(sticks[0], sticks[2]);
            std::swap(sticks[1], sticks[3]);
        }
        // The game's button bits are the PS2 pad's two bytes swapped.
        const uint16_t game = ps2tkGamePadBitsFor(ps2tkGameActionZoom());
        const uint16_t zoom = static_cast<uint16_t>((game >> 8) | (game << 8));
        if (zoom != 0u)
        {
            std::lock_guard<std::mutex> lock(g_holdMutex);
            const bool out = step(g_holds[0], (pressed & zoom) != 0u);
            if (out)
                pressed = static_cast<uint16_t>(pressed | (zoom & static_cast<uint16_t>(~zoom + 1u))); // its lowest bit
            else
                pressed = static_cast<uint16_t>(pressed & ~zoom);
        }
    }

    std::filesystem::path settingsFile()
    {
        wchar_t path[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        return std::filesystem::path(std::wstring(path, n)).parent_path() / "settings.ini";
    }

    struct Init
    {
        Init()
        {
            std::ifstream in(settingsFile());
            std::string line;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line == "pad_sticks=swapped")
                    g_sticksSwapped.store(true);
                else if (line == "pad_zoom=hold")
                    g_zoomHold.store(true);
                else if (line.rfind("pad_deadzone_left=", 0) == 0)
                    ps2tkDeadZoneSet(0, std::atoi(line.c_str() + 18));
                else if (line.rfind("pad_deadzone_right=", 0) == 0)
                    ps2tkDeadZoneSet(1, std::atoi(line.c_str() + 19));
                else if (line.rfind("pad_game_tables=", 0) == 0)
                    ps2tkGameControlsLoadLine(line.substr(16));
                else if (line.rfind("pad_pending_pad=", 0) == 0)
                    ps2tkGameControlsSetPending(std::atoi(line.c_str() + 16), -1);
                else if (line.rfind("pad_pending_kbm=", 0) == 0)
                    ps2tkGameControlsSetPending(-1, std::atoi(line.c_str() + 16));
            }
            ps2PadSetFilter(&padFilter);
        }
    } g_init;
}

int ps2tkDeadZone(int stick) { return g_deadZone[stick == 1 ? 1 : 0].load(); }
void ps2tkDeadZoneSet(int stick, int percent)
{
    g_deadZone[stick == 1 ? 1 : 0].store(percent < 0 ? 0 : (percent > kDeadZoneMax ? kDeadZoneMax : percent));
}
bool ps2tkSticksSwapped() { return g_sticksSwapped.load(); }
void ps2tkSticksSwappedSet(bool on) { g_sticksSwapped.store(on); }
bool ps2tkZoomHoldOn() { return g_zoomHold.load(); }
void ps2tkZoomHoldSet(bool on) { g_zoomHold.store(on); }

// usb_hid.cpp, once a frame: source 1 keyboard, 2 mouse; held = the zoom key / button is down. Returns whether the game
// should see it down.
bool ps2tkZoomHold(int source, bool held)
{
    std::lock_guard<std::mutex> lock(g_holdMutex);
    return step(g_holds[source == 2 ? 2 : 1], held);
}

// The port's control lines for settings.ini (launcher.cpp writes them back): the keyboard-as-controller keys
// (pad_keys.cpp) and the options above, where they differ from the defaults.
std::vector<std::string> ps2tkControlLines()
{
    std::vector<std::string> lines = ps2tkPadKeyLines();
    if (g_sticksSwapped.load())
        lines.push_back("pad_sticks=swapped");
    if (g_zoomHold.load())
        lines.push_back("pad_zoom=hold");
    if (const int left = g_deadZone[0].load(); left != 0)
        lines.push_back("pad_deadzone_left=" + std::to_string(left));
    if (const int right = g_deadZone[1].load(); right != 0)
        lines.push_back("pad_deadzone_right=" + std::to_string(right));
    if (const std::string game = ps2tkGameControlsLine(); !game.empty())
        lines.push_back(game); // stop 56 playtest 3: the newest layout of the game's own settings
    for (const std::string &line : ps2tkGameControlsPendingLines())
        lines.push_back(line);
    return lines;
}
