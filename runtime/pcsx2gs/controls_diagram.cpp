// Stop 53: the in-game menu's Controls tab as pictures (a keyboard, the mouse, the controller), each key and button
// labelled with what it does in the game. Drawn with the UI table's canvas calls (pcsx2gs_api.h version 5,
// patches/pcsx2gs/0007); ingame_menu.cpp keeps its text list for an older pcsx2gs.dll. Coordinates are canvas units;
// the DLL scales them to the column's width.
//
// What the game does with each button, and its default USB keyboard and mouse bindings, are from StrategyWiki's
// "Dirge of Cerberus: Final Fantasy VII/Controls" page (facts, rewritten; credited in README.md). The player can change
// the keyboard and mouse ones in the game's Options > Config; the pictures show the defaults.
//
// Keyboard and mouse Auto: the keyboard with the game's own defaults and the mouse beside it. Off: the keyboard as a
// PS2 controller (runtime/pad_keys.cpp, stop 55: W A S D left stick, arrows right stick, I J K L the D-pad, F L3,
// R R3, X / Space cross, C / Esc circle, Z square, V triangle, Q L1, E R1, Left / Right Shift L2 / R2, Enter Start,
// Tab Select; settings.ini key_* lines change them, the picture shows the defaults). Both:
// this port's keys (Insert, F1, F8 with PS2TK_FIELD_KEY) and the controller.
//
// Stop 56: with a version 6 UI table (patch 0008) every key, mouse button and controller button is a hotspot: picked,
// it opens a drop-down of actions that goes straight into the game's own settings (game_controls.cpp) or, for the
// keyboard-as-controller and the sticks, this port's (pad_keys.cpp, pad_options.cpp). The pictures show the game's
// bindings as they are now.
//
// Stop 83: a laptop's keyboard (no number pad or navigation block, the Fn key, half-height arrows) and a trackpad in
// place of the mouse, chosen on the Controls tab (Auto: a battery and a touchpad, ps2tkLooksLikeLaptop). Its keys are
// named as the desktop one's, so labels and hotspots are the same; Ctrl+M / Ctrl+1 / 7 / 8 / 0 stand for this port's
// Insert / F1 / F7 / F8 / F10 (usb_hid_host.cpp, ps2tkPortKeyHeld).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "pcsx2gs_api.h"
#include "../translations.h"
#include "controller_shapes.h"

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

// Stop 56: what the game's settings hold (game_controls.cpp) and this port's own (pad_keys.cpp, pad_options.cpp).
bool ps2tkGameControlsReady();
int ps2tkGameActionCount();
const char *ps2tkGameActionName(int index);
const char *ps2tkGameActionCap(int index);
bool ps2tkGameActionKeyboardOnly(int index);
int ps2tkGamePadAction(int bit);
void ps2tkGamePadSet(int bit, int index);
int ps2tkGameKeyAction(int vk);
void ps2tkGameKeySet(int vk, int index);
int ps2tkGameMouseAction(int bits);
void ps2tkGameMouseSet(int bits, int index);
int ps2tkPadKeySlot(int code);
void ps2tkPadKeySet(int code, int slot);
bool ps2tkSticksSwapped();
void ps2tkSticksSwappedSet(bool on);

namespace
{
    // RGBA with R in the low byte.
    constexpr uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a = 255u) { return r | g << 8 | b << 16 | a << 24; }
    constexpr uint32_t kText = rgba(240, 232, 226);
    constexpr uint32_t kDim = rgba(170, 146, 138);
    constexpr uint32_t kGhost = rgba(90, 78, 76);
    constexpr uint32_t kAction = rgba(255, 196, 120);
    constexpr uint32_t kCoral = rgba(222, 108, 84);
    constexpr uint32_t kGold = rgba(216, 178, 76);
    constexpr uint32_t kBody = rgba(40, 34, 36);
    constexpr uint32_t kEdge = rgba(150, 136, 130);
    constexpr uint32_t kLit = rgba(120, 52, 40);
    constexpr uint32_t kNone = 0u;
    constexpr uint32_t kCallout = rgba(150, 120, 110, 200);
    // PlayStation's button colours.
    constexpr uint32_t kCrossCol = rgba(124, 178, 232), kCircleCol = rgba(255, 102, 102), kSquareCol = rgba(214, 140, 210),
                       kTriangleCol = rgba(64, 226, 160);

    enum Glyph { kCross, kCircle, kSquare, kTriangle };

    // Kenney's Input Prompts (CC0, www.kenney.nl; assets/input-prompts, copied to resources\input-prompts next to the
    // exe): draws <name>.png at x, y, size x size. False when the image is missing (draw something else instead).
    bool image(const Pcsx2GsUi *ui, const char *name, float x, float y, float size, bool flipY = false)
    {
        static const std::string dir = [] {
            wchar_t exe[MAX_PATH] = {};
            const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
            std::wstring folder(exe, n);
            folder = folder.substr(0, folder.find_last_of(L"\\/") + 1) + L"resources\\input-prompts\\";
            const int bytes = WideCharToMultiByte(CP_UTF8, 0, folder.c_str(), -1, nullptr, 0, nullptr, nullptr);
            std::string utf8(bytes > 0 ? bytes - 1 : 0, '-');
            if (bytes > 0)
                WideCharToMultiByte(CP_UTF8, 0, folder.c_str(), -1, utf8.data(), bytes, nullptr, nullptr);
            return utf8;
        }();
        if (!name || !*name)
            return false;
        const std::string path = dir + name + ".png";
        // flipY: upside down (stop 56, D-pad down from Kenney's D-pad up; a negative height flips the image).
        return flipY ? ui->draw_image(path.c_str(), x, y + size, size, -size, 0u) != 0
                     : ui->draw_image(path.c_str(), x, y, size, size, 0u) != 0;
    }

    // A PS2 face button glyph centred on (cx, cy), r units from centre to edge.
    void glyph(const Pcsx2GsUi *ui, Glyph g, float cx, float cy, float r, float t = 2.0f)
    {
        switch (g)
        {
        case kCross:
            ui->draw_line(cx - r, cy - r, cx + r, cy + r, kCrossCol, t);
            ui->draw_line(cx - r, cy + r, cx + r, cy - r, kCrossCol, t);
            break;
        case kCircle: ui->draw_ellipse(cx, cy, r, r, kNone, kCircleCol, t); break;
        case kSquare: ui->draw_rect(cx - r, cy - r, 2 * r, 2 * r, 0.0f, kNone, kSquareCol, t, 0); break;
        case kTriangle:
            ui->draw_triangle(cx, cy - r * 1.05f, cx + r * 1.1f, cy + r * 0.85f, cx - r * 1.1f, cy + r * 0.85f, kNone,
                              kTriangleCol, t);
            break;
        }
    }

    // Lines of text ('\n'), each centred on cx, the first at y.
    void centredLines(const Pcsx2GsUi *ui, float cx, float y, float size, uint32_t colour, uint32_t flags, const char *text)
    {
        char line[64];
        while (text && *text)
        {
            const char *end = std::strchr(text, '\n');
            const size_t n = end ? static_cast<size_t>(end - text) : std::strlen(text);
            const size_t m = n < sizeof(line) - 1 ? n : sizeof(line) - 1;
            std::memcpy(line, text, m);
            line[m] = '\0';
            ui->draw_text(cx, y, size, colour, flags | PCSX2GS_TEXT_CENTER, line);
            y += size * 1.05f;
            text = end ? end + 1 : nullptr;
        }
    }

    // ---- The keyboard -----------------------------------------------------------------------------------------
    // A key on the picture: its name, where it is (in key widths) and how wide.
    struct KeyPos { const char *name; float col, row, width; float height = 1.0f; };
    // The main block is 15 keys wide; row 0 is the function keys (a little apart), rows 1-5 the rest. The navigation
    // block (Insert ... Pause, the arrows) starts at column 15.4.
    const KeyPos kKeys[] = {
        {"Esc", 0, 0, 1}, {"F1", 2, 0, 1}, {"F2", 3, 0, 1}, {"F3", 4, 0, 1}, {"F4", 5, 0, 1}, {"F5", 6.5f, 0, 1},
        {"F6", 7.5f, 0, 1}, {"F7", 8.5f, 0, 1}, {"F8", 9.5f, 0, 1}, {"F9", 11, 0, 1}, {"F10", 12, 0, 1},
        {"F11", 13, 0, 1}, {"F12", 14, 0, 1},
        {"`", 0, 1, 1}, {"1", 1, 1, 1}, {"2", 2, 1, 1}, {"3", 3, 1, 1}, {"4", 4, 1, 1}, {"5", 5, 1, 1}, {"6", 6, 1, 1},
        {"7", 7, 1, 1}, {"8", 8, 1, 1}, {"9", 9, 1, 1}, {"0", 10, 1, 1}, {"-", 11, 1, 1}, {"=", 12, 1, 1},
        {"Backspace", 13, 1, 2},
        {"Tab", 0, 2, 1.5f}, {"Q", 1.5f, 2, 1}, {"W", 2.5f, 2, 1}, {"E", 3.5f, 2, 1}, {"R", 4.5f, 2, 1}, {"T", 5.5f, 2, 1},
        {"Y", 6.5f, 2, 1}, {"U", 7.5f, 2, 1}, {"I", 8.5f, 2, 1}, {"O", 9.5f, 2, 1}, {"P", 10.5f, 2, 1}, {"[", 11.5f, 2, 1},
        {"]", 12.5f, 2, 1}, {"\\", 13.5f, 2, 1.5f},
        {"Caps", 0, 3, 1.75f}, {"A", 1.75f, 3, 1}, {"S", 2.75f, 3, 1}, {"D", 3.75f, 3, 1}, {"F", 4.75f, 3, 1},
        {"G", 5.75f, 3, 1}, {"H", 6.75f, 3, 1}, {"J", 7.75f, 3, 1}, {"K", 8.75f, 3, 1}, {"L", 9.75f, 3, 1},
        {";", 10.75f, 3, 1}, {"'", 11.75f, 3, 1}, {"Enter", 12.75f, 3, 2.25f},
        {"Shift", 0, 4, 2.25f}, {"Z", 2.25f, 4, 1}, {"X", 3.25f, 4, 1}, {"C", 4.25f, 4, 1}, {"V", 5.25f, 4, 1},
        {"B", 6.25f, 4, 1}, {"N", 7.25f, 4, 1}, {"M", 8.25f, 4, 1}, {",", 9.25f, 4, 1}, {".", 10.25f, 4, 1},
        {"/", 11.25f, 4, 1}, {"RShift", 12.25f, 4, 2.75f},
        {"Ctrl", 0, 5, 1.25f}, {"Win", 1.25f, 5, 1.25f}, {"Alt", 2.5f, 5, 1.25f}, {"Space", 3.75f, 5, 6.25f},
        {"AltGr", 10, 5, 1.25f}, {"RWin", 11.25f, 5, 1.25f}, {"Menu", 12.5f, 5, 1.25f}, {"RCtrl", 13.75f, 5, 1.25f},
        {"PrtSc", 15.4f, 0, 1}, {"ScrLk", 16.4f, 0, 1}, {"Pause", 17.4f, 0, 1},
        {"Insert", 15.4f, 1, 1}, {"Home", 16.4f, 1, 1}, {"PgUp", 17.4f, 1, 1},
        {"Delete", 15.4f, 2, 1}, {"End", 16.4f, 2, 1}, {"PgDn", 17.4f, 2, 1},
        {"Up", 16.4f, 4, 1}, {"Left", 15.4f, 5, 1}, {"Down", 16.4f, 5, 1}, {"Right", 17.4f, 5, 1},
    };
    constexpr float kKeyboardCols = 18.4f, kKeyboardRows = 6.25f;

    // Stop 83: a laptop's keyboard, 15 keys wide, rows in key heights from the top (no gap under the function row).
    // The function row is shorter, with Insert and Delete at its end; the arrows are an inverted T of half-height keys
    // beside a right Ctrl; Fn sits between Ctrl and Win (Windows never sees it).
    constexpr float kFnRow = 0.85f, kR1 = 0.95f;
    const KeyPos kLaptopKeys[] = {
        {"Esc", 0, 0, 1, kFnRow}, {"F1", 1, 0, 1, kFnRow}, {"F2", 2, 0, 1, kFnRow}, {"F3", 3, 0, 1, kFnRow},
        {"F4", 4, 0, 1, kFnRow}, {"F5", 5, 0, 1, kFnRow}, {"F6", 6, 0, 1, kFnRow}, {"F7", 7, 0, 1, kFnRow},
        {"F8", 8, 0, 1, kFnRow}, {"F9", 9, 0, 1, kFnRow}, {"F10", 10, 0, 1, kFnRow}, {"F11", 11, 0, 1, kFnRow},
        {"F12", 12, 0, 1, kFnRow}, {"Insert", 13, 0, 1, kFnRow}, {"Delete", 14, 0, 1, kFnRow},
        {"`", 0, kR1, 1}, {"1", 1, kR1, 1}, {"2", 2, kR1, 1}, {"3", 3, kR1, 1}, {"4", 4, kR1, 1}, {"5", 5, kR1, 1},
        {"6", 6, kR1, 1}, {"7", 7, kR1, 1}, {"8", 8, kR1, 1}, {"9", 9, kR1, 1}, {"0", 10, kR1, 1}, {"-", 11, kR1, 1},
        {"=", 12, kR1, 1}, {"Backspace", 13, kR1, 2},
        {"Tab", 0, kR1 + 1, 1.5f}, {"Q", 1.5f, kR1 + 1, 1}, {"W", 2.5f, kR1 + 1, 1}, {"E", 3.5f, kR1 + 1, 1},
        {"R", 4.5f, kR1 + 1, 1}, {"T", 5.5f, kR1 + 1, 1}, {"Y", 6.5f, kR1 + 1, 1}, {"U", 7.5f, kR1 + 1, 1},
        {"I", 8.5f, kR1 + 1, 1}, {"O", 9.5f, kR1 + 1, 1}, {"P", 10.5f, kR1 + 1, 1}, {"[", 11.5f, kR1 + 1, 1},
        {"]", 12.5f, kR1 + 1, 1}, {"\\", 13.5f, kR1 + 1, 1.5f},
        {"Caps", 0, kR1 + 2, 1.75f}, {"A", 1.75f, kR1 + 2, 1}, {"S", 2.75f, kR1 + 2, 1}, {"D", 3.75f, kR1 + 2, 1},
        {"F", 4.75f, kR1 + 2, 1}, {"G", 5.75f, kR1 + 2, 1}, {"H", 6.75f, kR1 + 2, 1}, {"J", 7.75f, kR1 + 2, 1},
        {"K", 8.75f, kR1 + 2, 1}, {"L", 9.75f, kR1 + 2, 1}, {";", 10.75f, kR1 + 2, 1}, {"'", 11.75f, kR1 + 2, 1},
        {"Enter", 12.75f, kR1 + 2, 2.25f},
        {"Shift", 0, kR1 + 3, 2.25f}, {"Z", 2.25f, kR1 + 3, 1}, {"X", 3.25f, kR1 + 3, 1}, {"C", 4.25f, kR1 + 3, 1},
        {"V", 5.25f, kR1 + 3, 1}, {"B", 6.25f, kR1 + 3, 1}, {"N", 7.25f, kR1 + 3, 1}, {"M", 8.25f, kR1 + 3, 1},
        {",", 9.25f, kR1 + 3, 1}, {".", 10.25f, kR1 + 3, 1}, {"/", 11.25f, kR1 + 3, 1}, {"RShift", 12.25f, kR1 + 3, 2.75f},
        {"Ctrl", 0, kR1 + 4, 1.25f}, {"Fn", 1.25f, kR1 + 4, 1}, {"Win", 2.25f, kR1 + 4, 1}, {"Alt", 3.25f, kR1 + 4, 1.25f},
        {"Space", 4.5f, kR1 + 4, 5}, {"AltGr", 9.5f, kR1 + 4, 1.25f}, {"RCtrl", 10.75f, kR1 + 4, 1.25f},
        {"Up", 13, kR1 + 4, 1, 0.5f}, {"Left", 12, kR1 + 4.5f, 1, 0.5f}, {"Down", 13, kR1 + 4.5f, 1, 0.5f},
        {"Right", 14, kR1 + 4.5f, 1, 0.5f},
    };
    constexpr float kLaptopCols = 15.0f, kLaptopRows = kR1 + 5.0f;

    // What a key does: its key name (as in kKeys), the action ('\n' between lines) and whether it is the port's own.
    struct KeyUse { const char *name, *action; bool port; };

    // The game's own defaults (Options > Config changes them).
    const KeyUse kGameKeys[] = {
        {"W", "Forward", false}, {"S", "Back", false}, {"A", "Left", false}, {"D", "Right", false},
        {"Shift", "Hold\nto walk", false}, {"Space", "Jump / action", false}, {"X", "Crouch\nstand", false},
        {"Z", "Zoom", false}, {"B", "Melee", false}, {"V", "Main\nmenu", false}, {"N", "Switch\nweapon", false},
        {"1", "Weapon 1", false}, {"2", "Weapon 2", false}, {"3", "Weapon 3", false}, {"4", "Weapon 4", false},
        {"Q", "Pick\nitem", false}, {"E", "Use\nitem", false}, {"R", "Reload", false}, {"F", "Magic", false},
        {"Tab", "Reset\ncamera", false}, {"M", "Map", false}, {"Enter", "Shoot", false}, {"Pause", "Pause", false},
        {"Up", "Aim", false}, {"Down", "Aim", false}, {"Left", "Aim", false}, {"Right", "Aim", false},
        {"F11", "Mouse\nBack", false}, {"F12", "Mouse\nFwd", false},
    };
    // The keyboard as a PS2 controller (Keyboard and mouse Off), with what the game does with each button.
    const KeyUse kPadKeys[] = {
        {"W", "Forward", false}, {"S", "Back", false}, {"A", "Left", false}, {"D", "Right", false},
        {"Up", "Aim", false}, {"Down", "Aim", false}, {"Left", "Aim", false}, {"Right", "Aim", false},
        {"I", "Map", false}, {"J", "Pick\nitem", false}, {"L", "Use\nitem", false},
        {"F", "Reset\ncamera", false}, {"R", "Zoom\nscope", false},
        {"X", "Jump\naction", false}, {"Space", "Jump / action", false}, {"C", "Melee", false}, {"Esc", "Melee", false},
        {"Z", "Crouch\nstand", false}, {"V", "Main\nmenu", false}, {"Q", "Magic", false}, {"E", "Shoot", false},
        {"Shift", "Switch\nweapon", false}, {"RShift", "Reload", false}, {"Enter", "Pause", false},
        {"Tab", "Select", false},
    };

    // ---- Stop 56: picking a key or button and choosing what it does ------------------------------------------
    // Each key, mouse button and controller button is a hotspot (UI table version 6, patch 0008). Picking one opens a
    // drop-down of what it can do; the choice goes straight into the game's own settings (game_controls.cpp) or, for
    // what the game can't set, this port's (pad_keys.cpp keys, pad_options.cpp sticks).
    enum PopKind { kPopNone, kPopPadButton, kPopStick, kPopGameKey, kPopPadKey, kPopMouse };
    constexpr const char *kPopupId = "##controls_choice";
    struct Popup
    {
        int kind = kPopNone;
        int target = 0; // the button bit, key code, mouse bits or stick side
        std::string title;
        std::vector<std::string> items;
        std::vector<int> values;
        int current = 0;
    } g_pop;
    bool g_popupOpen = false;
    bool g_portChanged = false; // a port setting changed: settings.ini to be written
    bool g_live = false;        // this frame: the game's settings can be read (its tables are in RAM)
    bool g_interactive = false; // this frame: hotspots (a version 6 UI table)

    // The game's button bits: 0 L2, 1 R2, 2 L1, 3 R1, 4 triangle, 5 circle, 6 cross, 7 square, 8 select, 9 L3, 10 R3,
    // 11 start, 12 up, 13 right, 14 down, 15 left. Its defaults, for the pictures before the game has started.
    enum { bL2, bR2, bL1, bR1, bTriangle, bCircle, bCross, bSquare, bSelect, bL3, bR3, bStart, bUp, bRight, bDown, bLeft };
    int padActionOf(int bit)
    {
        static const int kDefault[16] = {8, 2, 7, 1, 11, 3, 4, 5, 0, 10, 6, 15, 12, 14, 0, 13};
        return g_live ? ps2tkGamePadAction(bit) : kDefault[bit];
    }

    // Opens the drop-down for one thing (fills it from what it does now).
    void openPopup(const Pcsx2GsUi *ui, int kind, int target, const std::string &title)
    {
        g_pop = Popup{};
        g_pop.kind = kind;
        g_pop.target = target;
        g_pop.title = title;
        int now = 0;
        if (kind == kPopPadKey)
        {
            // The PS2 controller button (or stick direction) the key presses, with what the game does with it.
            static const int kSlotBits[16] = {bUp, bDown, bLeft, bRight, bCross, bCircle, bSquare, bTriangle, bL1, bR1,
                                              bL2, bR2, bStart, bSelect, bL3, bR3};
            static const char *const kSlotNames[24] = {
                "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Cross", "Circle", "Square", "Triangle", "L1",
                "R1", "L2", "R2", "Start", "Select", "L3", "R3", "Left stick up", "Left stick down", "Left stick left",
                "Left stick right", "Right stick up", "Right stick down", "Right stick left", "Right stick right"};
            const bool swapped = ps2tkSticksSwapped();
            g_pop.items.push_back("Nothing");
            g_pop.values.push_back(-1);
            const int slot = ps2tkPadKeySlot(target);
            for (int i = 0; i < 24; ++i)
            {
                std::string what;
                if (i < 16)
                    what = ps2tkGameActionName(padActionOf(kSlotBits[i]));
                else
                    what = ((i < 20) != swapped) ? "walk / run" : "camera / aim";
                g_pop.items.push_back(std::string(ps2tkTr(kSlotNames[i])) + "   (" + ps2tkTr(what.c_str()) + ")");
                g_pop.values.push_back(i);
                if (i == slot)
                    now = static_cast<int>(g_pop.items.size()) - 1;
            }
        }
        else if (kind == kPopStick)
        {
            g_pop.items = {"Walk / run", "Camera / aim"};
            g_pop.values = {0, 1};
            now = ((target == 0) != ps2tkSticksSwapped()) ? 0 : 1;
        }
        else
        {
            const int action = kind == kPopPadButton ? padActionOf(target)
                             : kind == kPopGameKey ? ps2tkGameKeyAction(target) : ps2tkGameMouseAction(target);
            for (int i = 0; i < ps2tkGameActionCount(); ++i)
            {
                if (kind != kPopGameKey && ps2tkGameActionKeyboardOnly(i))
                    continue;
                g_pop.items.push_back(ps2tkGameActionName(i));
                g_pop.values.push_back(i);
                if (i == action)
                    now = static_cast<int>(g_pop.items.size()) - 1;
            }
        }
        g_pop.current = now;
        ui->open_popup(kPopupId);
        g_popupOpen = true;
    }

    // Draws the open drop-down (once a frame, after the pictures) and applies the choice.
    void drawPopup(const Pcsx2GsUi *ui)
    {
        if (g_pop.kind == kPopNone)
        {
            g_popupOpen = false;
            return;
        }
        std::vector<const char *> items;
        for (const std::string &s : g_pop.items)
            items.push_back(s.c_str());
        const int picked = ui->popup_list(kPopupId, g_pop.title.c_str(), items.data(), static_cast<int>(items.size()),
                                          g_pop.current);
        if (picked >= 0 && picked < static_cast<int>(g_pop.values.size()))
        {
            const int v = g_pop.values[static_cast<size_t>(picked)];
            switch (g_pop.kind)
            {
            case kPopPadButton: ps2tkGamePadSet(g_pop.target, v); break;
            case kPopGameKey: ps2tkGameKeySet(g_pop.target, v); break;
            case kPopMouse: ps2tkGameMouseSet(g_pop.target, v); break;
            case kPopPadKey: ps2tkPadKeySet(g_pop.target, v); g_portChanged = true; break;
            case kPopStick:
                ps2tkSticksSwappedSet((g_pop.target == 0) != (v == 0));
                g_portChanged = true;
                break;
            }
            std::fprintf(stderr, "[controls] %s -> %s\n", g_pop.title.c_str(), g_pop.items[static_cast<size_t>(picked)].c_str());
        }
        if (picked != -1)
            g_pop = Popup{};
        g_popupOpen = g_pop.kind != kPopNone;
    }

    // A hotspot; true when it was picked (then the drop-down opens). inHand = the mouse or the focus is on it.
    bool hotspot(const Pcsx2GsUi *ui, const char *id, float x, float y, float w, float h, float rounding, bool *inHand = nullptr)
    {
        if (!g_interactive)
        {
            if (inHand)
                *inHand = false;
            return false;
        }
        const int r = ui->canvas_hotspot(id, x, y, w, h, rounding);
        if (inHand)
            *inHand = (r & 1) != 0;
        return (r & 2) != 0;
    }

    // Key names on the picture -> Windows key codes (the game's keyboard settings; 0 = not one the game's settings
    // can take here: modifiers, the arrows (aim), punctuation, this port's own keys) and raylib key codes (the
    // keyboard as a PS2 controller).
    int gameVk(const char *n)
    {
        if (!n[1] && ((n[0] >= 'A' && n[0] <= 'Z') || (n[0] >= '0' && n[0] <= '9')))
            return n[0];
        static const struct { const char *name; int vk; } kVk[] = {
            {"Esc", 0x1B}, {"Tab", 0x09}, {"Enter", 0x0D}, {"Space", 0x20}, {"Backspace", 0x08}, {"Caps", 0x14},
            {"PgUp", 0x21}, {"PgDn", 0x22}, {"End", 0x23}, {"Home", 0x24}, {"Delete", 0x2E}, {"Pause", 0x13},
            {"F2", 0x71}, {"F3", 0x72}, {"F4", 0x73}, {"F5", 0x74}, {"F6", 0x75}, {"F7", 0x76}, {"F10", 0x79},
            {"F11", 0x7A}, {"F12", 0x7B}};
        for (const auto &k : kVk)
            if (!std::strcmp(k.name, n))
                return k.vk;
        return 0;
    }
    int rayKey(const char *n)
    {
        if (!n[1] && ((n[0] >= 'A' && n[0] <= 'Z') || (n[0] >= '0' && n[0] <= '9')))
            return n[0];
        static const struct { const char *name; int code; } kRay[] = {
            {"Esc", 256}, {"Enter", 257}, {"Tab", 258}, {"Backspace", 259}, {"Delete", 261}, {"Right", 262},
            {"Left", 263}, {"Down", 264}, {"Up", 265}, {"PgUp", 266}, {"PgDn", 267}, {"Home", 268}, {"End", 269},
            {"Caps", 280}, {"ScrLk", 281}, {"PrtSc", 283}, {"Pause", 284}, {"Shift", 340}, {"Ctrl", 341}, {"Alt", 342},
            {"Win", 343}, {"RShift", 344}, {"RCtrl", 345}, {"AltGr", 346}, {"RWin", 347}, {"Menu", 348},
            {"Space", 32}, {"`", 96}, {"-", 45}, {"=", 61}, {"[", 91}, {"]", 93}, {"\\", 92}, {";", 59}, {"'", 39},
            {",", 44}, {".", 46}, {"/", 47}, {"F2", 291}, {"F3", 292}, {"F4", 293}, {"F5", 294}, {"F6", 295},
            {"F7", 296}, {"F10", 299}, {"F11", 300}, {"F12", 301}};
        for (const auto &k : kRay)
            if (!std::strcmp(k.name, n))
                return k.code;
        return 0;
    }

    // What a key does now, for its cap ("" = nothing), and whether it can be changed.
    struct KeyNow { const char *label; bool port, fixed, change; };
    KeyNow keyNow(const char *name, bool kbm, const KeyUse *uses, int useCount, bool laptop = false)
    {
        // Stop 83: on a laptop, Ctrl with M (this menu), 1, 7, 8 or 0 stands for the port's own keys.
        if (laptop && !std::strcmp(name, "Ctrl"))
            return {"+M: this\nmenu", true, true, false};
        static const bool fieldKey = std::getenv("PS2TK_FIELD_KEY") != nullptr;
        static const KeyUse portKeys[] = {{"Insert", "This\nmenu", true}, {"F1", "Stats", true}, {"F7", "Bug\nreplay", true},
                                          {"F8", "Frame\ncapture", true}};
        for (const KeyUse &p : portKeys)
            if (!std::strcmp(p.name, name) && (fieldKey || std::strcmp(p.name, "F8")))
                return {p.action, true, true, false};
        if (!std::strcmp(name, "Insert") || !std::strcmp(name, "F1") || !std::strcmp(name, "F7") || !std::strcmp(name, "F8") ||
            !std::strcmp(name, "F9"))
            return {"", false, true, false};
        if (kbm)
        {
            if (!std::strcmp(name, "Shift"))
                return {"Hold\nto walk", false, true, false};
            if (!std::strcmp(name, "Up") || !std::strcmp(name, "Down") || !std::strcmp(name, "Left") || !std::strcmp(name, "Right"))
                return {"Aim", false, true, false};
            const int vk = gameVk(name);
            if (!vk)
                return {"", false, true, false};
            if (!g_live)
            {
                for (int i = 0; i < useCount; ++i)
                    if (!std::strcmp(uses[i].name, name))
                        return {uses[i].action, false, false, false};
                return {"", false, false, false};
            }
            const int action = ps2tkGameKeyAction(vk);
            if (action == 0 && (vk == 0x7A || vk == 0x7B))
                return {vk == 0x7A ? "Mouse\nBack" : "Mouse\nFwd", false, false, true};
            return {ps2tkGameActionCap(action), false, false, true};
        }
        // The keyboard as a PS2 controller: the game's action for the button the key presses.
        const int code = rayKey(name);
        if (!code)
            return {"", false, true, false};
        static const int kSlotBits[16] = {bUp, bDown, bLeft, bRight, bCross, bCircle, bSquare, bTriangle, bL1, bR1,
                                          bL2, bR2, bStart, bSelect, bL3, bR3};
        static const char *const kStick[2][4] = {{"Forward", "Back", "Left", "Right"}, {"Aim", "Aim", "Aim", "Aim"}};
        const int slot = ps2tkPadKeySlot(code);
        if (slot < 0)
            return {"", false, false, true};
        if (slot >= 16)
        {
            const bool right = (slot >= 20) != ps2tkSticksSwapped();
            return {kStick[right ? 1 : 0][(slot - 16) % 4], false, false, true};
        }
        const int action = padActionOf(kSlotBits[slot]);
        return {action ? ps2tkGameActionCap(action) : (slot == 13 ? "Select" : ""), false, false, true};
    }

    void drawKeyboard(const Pcsx2GsUi *ui, float x0, float y0, float u, bool kbm, const KeyUse *uses, int useCount,
                      bool laptop)
    {
        const KeyPos *keys = laptop ? kLaptopKeys : kKeys;
        const size_t keyCount = laptop ? std::size(kLaptopKeys) : std::size(kKeys);
        for (size_t ki = 0; ki < keyCount; ++ki)
        {
            const KeyPos &k = keys[ki];
            const KeyNow use = keyNow(k.name, kbm, uses, useCount, laptop);
            // The desktop's function row stands a quarter key apart; the laptop's rows are as listed.
            const float x = x0 + k.col * u, y = y0 + (laptop ? k.row * u : k.row > 0 ? k.row * u + u * 0.25f : 0.0f);
            const float w = k.width * u - 4.0f, h = k.height * u - 4.0f;
            const bool half = k.height < 0.6f, shortKey = k.height < 0.95f;
            // Names that read better spelled out on the cap.
            const char *name = !std::strcmp(k.name, "RShift") ? "Shift" : !std::strcmp(k.name, "RCtrl") ? "Ctrl"
                             : !std::strcmp(k.name, "RWin") ? "Win" : k.name;
            const bool arrow = !std::strcmp(k.name, "Up") || !std::strcmp(k.name, "Down") || !std::strcmp(k.name, "Left") ||
                               !std::strcmp(k.name, "Right");
            if (!*use.label)
            {
                ui->draw_rect(x, y, w, h, 4.0f, rgba(28, 24, 26, 200), kGhost, 1.0f, 0);
                ui->draw_text(x + w * 0.5f, y + h * 0.5f, 11.0f, use.change ? kDim : kGhost,
                              PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE, name);
            }
            else
            {
                ui->draw_key(x, y, w, h, "", use.port ? PCSX2GS_KEY_PORT : 0u);
                // The arrows get a triangle, the others their name (top left, as on a real key).
                if (arrow && half)
                {
                    // Stop 83: a half-height arrow: the triangle at the left, what it does beside it.
                    const float ux = !std::strcmp(k.name, "Left") ? -1.0f : !std::strcmp(k.name, "Right") ? 1.0f : 0.0f;
                    const float uy = !std::strcmp(k.name, "Up") ? -1.0f : !std::strcmp(k.name, "Down") ? 1.0f : 0.0f;
                    const float mx = x + 8.0f, my = y + h * 0.5f, s = 4.0f;
                    ui->draw_triangle(mx + ux * s, my + uy * s, mx - ux * s * 0.6f - uy * s, my - uy * s * 0.6f + ux * s,
                                      mx - ux * s * 0.6f + uy * s, my - uy * s * 0.6f - ux * s, kText, kNone, 0.0f);
                    ui->draw_text(x + w * 0.6f, my, 9.5f, kAction, PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE, use.label);
                }
                else if (arrow)
                {
                    const float ux = !std::strcmp(k.name, "Left") ? -1.0f : !std::strcmp(k.name, "Right") ? 1.0f : 0.0f;
                    const float uy = !std::strcmp(k.name, "Up") ? -1.0f : !std::strcmp(k.name, "Down") ? 1.0f : 0.0f;
                    const float mx = x + 10.0f, my = y + 10.0f, s = 5.0f;
                    ui->draw_triangle(mx + ux * s, my + uy * s, mx - ux * s * 0.6f - uy * s, my - uy * s * 0.6f + ux * s,
                                      mx - ux * s * 0.6f + uy * s, my - uy * s * 0.6f - ux * s, kText, kNone, 0.0f);
                }
                else
                    ui->draw_text(x + 5.0f, y + (shortKey ? 2.0f : 3.0f), shortKey ? 10.0f : 11.5f, kText, PCSX2GS_TEXT_BOLD,
                                  name);
                const bool twoLines = std::strchr(ps2tkTr(use.label), '\n') != nullptr;
                if (!half)
                    centredLines(ui, x + w * 0.5f, y + (twoLines ? h * (shortKey ? 0.36f : 0.40f) : h * 0.52f),
                                 shortKey ? 9.5f : 10.5f, use.port ? rgba(255, 226, 210) : kAction, 0u, ps2tkTr(use.label));
            }
            if (!use.change)
                continue;
            char id[32];
            std::snprintf(id, sizeof(id), "key_%s", k.name);
            if (hotspot(ui, id, x, y, w, h, 4.0f))
            {
                char title[96];
                std::snprintf(title, sizeof(title), ps2tkTr(kbm ? "%s key" : "%s key (as the controller)"), ps2tkTr(name));
                openPopup(ui, kbm ? kPopGameKey : kPopPadKey, kbm ? gameVk(k.name) : rayKey(k.name), title);
            }
        }
    }

    // ---- The mouse --------------------------------------------------------------------------------------------
    // The mouse at (x0, y0), its labels to its right (about 230 units), one row per button.
    constexpr float kMouseRow = 30.0f, kMouseHeight = 262.0f;
    void drawMouse(const Pcsx2GsUi *ui, float x0, float y0)
    {
        const float mx = x0 + 10.0f, my = y0 + 6.0f, mw = 92.0f, mh = 150.0f, half = mw * 0.5f, split = my + 62.0f;
        ui->draw_rect(mx, my, mw, mh, half, kBody, kEdge, 2.0f, 0);
        ui->draw_rect(mx, my, half, split - my, half, kLit, kNone, 0.0f, 1u);
        ui->draw_rect(mx + half, my, half, split - my, half, kLit, kNone, 0.0f, 2u);
        ui->draw_rect(mx, my, mw, mh, half, kNone, kEdge, 2.0f, 0);
        ui->draw_line(mx + half, my, mx + half, split, kEdge, 2.0f);
        ui->draw_line(mx + 2.0f, split, mx + mw - 2.0f, split, kEdge, 2.0f);
        ui->draw_rect(mx + half - 7.0f, my + 14.0f, 14.0f, 30.0f, 7.0f, rgba(70, 60, 58), kGold, 1.5f, 0);
        ui->draw_rect(mx - 6.0f, my + 76.0f, 10.0f, 20.0f, 4.0f, kLit, kEdge, 1.5f, 0);  // Forward (front)
        ui->draw_rect(mx - 6.0f, my + 100.0f, 10.0f, 20.0f, 4.0f, kLit, kEdge, 1.5f, 0); // Back

        static const char *const kDefaults[] = {"Shoot", "Melee / lower weapon", "Switch weapon", "Switch weapon back",
                                                "Main menu", "Nothing", "Nothing"};
        const float lx = mx + mw + 26.0f;
        // A row: the glyph (Kenney's) at lx, what it does and the button's name; picked = its drop-down.
        // kind: 0 a mouse button (bits), 1 a side button (a key to the game: F11 / F12), 2 fixed.
        auto row = [&](int i, float px, float py, const char *name, const char *glyphName, int kind, int target) {
            const float ty = y0 + 12.0f + i * kMouseRow;
            ui->draw_line(px, py, lx - 6.0f, ty, kCallout, 1.2f);
            ui->draw_ellipse(px, py, 2.5f, 2.5f, kGold, kNone, 0.0f);
            const char *what = kind == 2 ? "Camera / aim"
                             : !g_live ? kDefaults[i]
                             : ps2tkGameActionName(kind == 0 ? ps2tkGameMouseAction(target) : ps2tkGameKeyAction(target));
            const float tx = image(ui, glyphName, lx, ty - 13.0f, 26.0f) ? lx + 32.0f : lx;
            ui->draw_text(tx, ty - 6.0f, 12.0f, std::strcmp(what, "Nothing") ? kAction : kDim,
                          PCSX2GS_TEXT_BOLD | PCSX2GS_TEXT_MIDDLE, what);
            ui->draw_text(tx, ty + 8.0f, 10.5f, kDim, PCSX2GS_TEXT_MIDDLE, name);
            if (kind == 2 || !g_live)
                return;
            char id[16];
            std::snprintf(id, sizeof(id), "mouse_%d", i);
            if (hotspot(ui, id, lx - 4.0f, ty - kMouseRow * 0.5f + 1.0f, 230.0f, kMouseRow - 2.0f, 4.0f))
                openPopup(ui, kind == 0 ? kPopMouse : kPopGameKey, target, std::string(ps2tkTr("Mouse: ")) + ps2tkTr(name));
        };
        row(0, mx + 20.0f, my + 26.0f, "Left button", "mouse_left", 0, 1);
        row(1, mx + mw - 20.0f, my + 32.0f, "Right button", "mouse_right", 0, 2);
        row(2, mx + half, my + 18.0f, "Wheel up", "mouse_scroll_vertical", 0, 0x40);
        row(3, mx + half, my + 30.0f, "Wheel down", "mouse_scroll_vertical", 0, 0x80);
        row(4, mx + half, my + 40.0f, "Press the wheel", "mouse_scroll", 0, 4);
        row(5, mx - 6.0f, my + 86.0f, "Side button Forward (F12)", "mouse_side", 1, 0x7B);
        row(6, mx - 6.0f, my + 110.0f, "Side button Back (F11)", "mouse_side", 1, 0x7A);
        row(7, mx + half, my + mh - 30.0f, "Move the mouse", "mouse_move", 2, 0);
    }

    // ---- Stop 83: the trackpad ------------------------------------------------------------------------------------
    // A laptop's touchpad at (x0, y0), its labels to its right like the mouse's. Windows makes a two-finger tap the right
    // button and a two-finger swipe the wheel; the camera reads raw mouse movement (usb_hid_host.cpp), which a precision
    // touchpad gives, but whether the swipe reaches it as a wheel is not checked yet (marked so on the picture).
    constexpr float kTrackpadHeight = 236.0f;
    void drawTrackpad(const Pcsx2GsUi *ui, float x0, float y0)
    {
        const float mx = x0 + 6.0f, my = y0 + 10.0f, mw = 112.0f, mh = 150.0f, clickY = my + mh * 0.78f;
        ui->draw_rect(mx, my, mw, mh, 10.0f, kBody, kEdge, 2.0f, 0);
        // The click zone along the bottom (a clickpad: its right corner is the right button).
        ui->draw_rect(mx + 2.0f, clickY, mw * 0.5f - 2.0f, my + mh - clickY - 2.0f, 8.0f, kLit, kNone, 0.0f, 0);
        ui->draw_rect(mx + mw * 0.5f, clickY, mw * 0.5f - 2.0f, my + mh - clickY - 2.0f, 8.0f, kLit, kNone, 0.0f, 0);
        ui->draw_line(mx + 2.0f, clickY, mx + mw - 2.0f, clickY, kGhost, 1.0f);
        ui->draw_line(mx + mw * 0.5f, clickY, mx + mw * 0.5f, my + mh - 2.0f, kGhost, 1.0f);
        // Two fingers, drawn as dots, with the swipe's arrows.
        const float fx = mx + mw * 0.5f, fy = my + 46.0f;
        ui->draw_ellipse(fx - 9.0f, fy, 6.0f, 6.0f, rgba(70, 60, 58), kGold, 1.5f);
        ui->draw_ellipse(fx + 9.0f, fy, 6.0f, 6.0f, rgba(70, 60, 58), kGold, 1.5f);
        ui->draw_triangle(fx, fy - 28.0f, fx - 6.0f, fy - 19.0f, fx + 6.0f, fy - 19.0f, kGold, kNone, 0.0f);
        ui->draw_triangle(fx, fy + 28.0f, fx - 6.0f, fy + 19.0f, fx + 6.0f, fy + 19.0f, kGold, kNone, 0.0f);

        static const char *const kDefaults[] = {"Shoot", "Melee / lower weapon", "Switch weapon", "Switch weapon back"};
        const float lx = mx + mw + 26.0f;
        auto row = [&](int i, float px, float py, const char *name, int kind, int target) {
            const float ty = y0 + 12.0f + i * kMouseRow;
            ui->draw_line(px, py, lx - 6.0f, ty, kCallout, 1.2f);
            ui->draw_ellipse(px, py, 2.5f, 2.5f, kGold, kNone, 0.0f);
            const char *what = kind == 2 ? "Camera / aim" : !g_live ? kDefaults[i] : ps2tkGameActionName(ps2tkGameMouseAction(target));
            ui->draw_text(lx, ty - 6.0f, 12.0f, std::strcmp(what, "Nothing") ? kAction : kDim,
                          PCSX2GS_TEXT_BOLD | PCSX2GS_TEXT_MIDDLE, what);
            ui->draw_text(lx, ty + 8.0f, 10.5f, kDim, PCSX2GS_TEXT_MIDDLE, name);
            if (kind == 2 || !g_live)
                return;
            char id[16];
            std::snprintf(id, sizeof(id), "pad_touch_%d", i);
            if (hotspot(ui, id, lx - 4.0f, ty - kMouseRow * 0.5f + 1.0f, 230.0f, kMouseRow - 2.0f, 4.0f))
                openPopup(ui, kPopMouse, target, std::string(ps2tkTr("Trackpad: ")) + ps2tkTr(name));
        };
        row(0, mx + mw * 0.25f, clickY + 14.0f, "Click, or tap with one finger", 0, 1);
        row(1, mx + mw * 0.75f, clickY + 14.0f, "Tap with two fingers, or click here", 0, 2);
        row(2, fx, fy - 24.0f, "Two fingers up (the wheel; to be checked)", 0, 0x40);
        row(3, fx, fy + 24.0f, "Two fingers down (the wheel; to be checked)", 0, 0x80);
        row(4, mx + mw - 18.0f, my + 18.0f, "Slide one finger", 2, 0);
        ui->draw_text(x0, my + mh + 22.0f, 10.5f, kDim, 0u, "No wheel press or side buttons: give those actions keys.");
        ui->draw_text(x0, my + mh + 38.0f, 10.5f, kDim, 0u, "Plays like a mouse; semi-auto aiming (the game's options) helps.");
    }

    // ---- The controller ---------------------------------------------------------------------------------------
    // One picture per kind of pad (ps2tkMenuPadKind): Xbox, PlayStation (DualShock), DualSense, Nintendo Switch Pro;
    // another kind or none gets a plain pad with Xbox names (raylib names every pad's buttons as an Xbox one's).
    // The game reads buttons by where they are (the bottom face button is Cross on every pad), so each label names
    // that pad's button in that place.
    enum PadKind { kPadNone, kPadXbox, kPadDualShock, kPadDualSense, kPadSwitch, kPadOther };
    struct PadStyle
    {
        const char *title;
        bool offsetSticks;         // Xbox / Switch: left stick above the D-pad, right stick below the face buttons
        int faceKind;              // 0 PlayStation shapes, 1 Xbox letters, 2 Switch letters
        const char *face[4];       // top, right, bottom, left
        const char *l1, *r1, *l2, *r2, *select, *start, *l3, *r3;
        uint32_t body;
        // Kenney's glyphs: the controller, then L2, L1, D-pad up, D-pad left / right, left stick, its press, R2, R1,
        // the face buttons (top, right, bottom, left), Start, right stick, its press.
        const char *glyphs[17];
    };
    enum { gIcon, gL2, gL1, gDpadUp, gDpadH, gStickL, gStickLPress, gR2, gR1, gFace0, gFace1, gFace2, gFace3, gStart,
           gStickR, gStickRPress };
    const PadStyle kPadStyles[] = {
        {"Controller (none plugged in; any controller works)", false, 0, {"Triangle", "Circle", "Cross", "Square"},
         "L1", "R1", "L2", "R2", "Select", "Start", "L3", "R3", rgba(112, 108, 116),
         {"controller_playstation2", "playstation_trigger_l2", "playstation_trigger_l1", "playstation_dpad_up", "playstation_dpad_horizontal", "playstation_stick_l", "playstation_stick_l_press", "playstation_trigger_r2", "playstation_trigger_r1", "playstation_button_color_triangle", "playstation_button_color_circle", "playstation_button_color_cross", "playstation_button_color_square", "playstation3_button_start", "playstation_stick_r", "playstation_stick_r_press"}},
        {"Xbox controller", true, 1, {"Y", "B", "A", "X"}, "LB", "RB", "LT", "RT", "View", "Menu", "Press the left stick",
         "Press the right stick", rgba(98, 102, 106),
         {"controller_xboxseries", "xbox_lt", "xbox_lb", "xbox_dpad_up", "xbox_dpad_horizontal", "xbox_stick_l", "xbox_stick_l_press", "xbox_rt", "xbox_rb", "xbox_button_color_y", "xbox_button_color_b", "xbox_button_color_a", "xbox_button_color_x", "xbox_button_menu", "xbox_stick_r", "xbox_stick_r_press"}},
        {"PlayStation controller (DualShock)", false, 0, {"Triangle", "Circle", "Cross", "Square"}, "L1", "R1", "L2",
         "R2", "Share", "Options", "L3", "R3", rgba(76, 82, 104),
         {"controller_playstation4", "playstation_trigger_l2", "playstation_trigger_l1", "playstation_dpad_up", "playstation_dpad_horizontal", "playstation_stick_l", "playstation_stick_l_press", "playstation_trigger_r2", "playstation_trigger_r1", "playstation_button_color_triangle", "playstation_button_color_circle", "playstation_button_color_cross", "playstation_button_color_square", "playstation4_button_options", "playstation_stick_r", "playstation_stick_r_press"}},
        {"DualSense", false, 0, {"Triangle", "Circle", "Cross", "Square"}, "L1", "R1", "L2", "R2", "Create", "Options",
         "L3", "R3", rgba(196, 196, 206),
         {"controller_playstation5", "playstation_trigger_l2", "playstation_trigger_l1", "playstation_dpad_up", "playstation_dpad_horizontal", "playstation_stick_l", "playstation_stick_l_press", "playstation_trigger_r2", "playstation_trigger_r1", "playstation_button_color_triangle", "playstation_button_color_circle", "playstation_button_color_cross", "playstation_button_color_square", "playstation5_button_options", "playstation_stick_r", "playstation_stick_r_press"}},
        {"Nintendo Switch Pro Controller", true, 2, {"X", "A", "B", "Y"}, "L", "R", "ZL", "ZR", "- (Minus)", "+ (Plus)",
         "Press the left stick", "Press the right stick", rgba(88, 88, 94),
         {"controller_switch_pro", "switch_button_zl", "switch_button_l", "switch_dpad_up", "switch_dpad_horizontal", "switch_stick_l", "switch_stick_l_press", "switch_button_zr", "switch_button_r", "switch_button_x", "switch_button_a", "switch_button_b", "switch_button_y", "switch_button_plus", "switch_stick_r", "switch_stick_r_press"}},
        {"Controller", true, 1, {"Y", "B", "A", "X"}, "LB", "RB", "LT", "RT", "Back / Select", "Start", "Press the left stick",
         "Press the right stick", rgba(104, 98, 98),
         {"controller_xboxseries", "xbox_lt", "xbox_lb", "xbox_dpad_up", "xbox_dpad_horizontal", "xbox_stick_l", "xbox_stick_l_press", "xbox_rt", "xbox_rb", "xbox_button_color_y", "xbox_button_color_b", "xbox_button_color_a", "xbox_button_color_x", "xbox_button_menu", "xbox_stick_r", "xbox_stick_r_press"}},
    };

    // A face button's mark: the PlayStation shape, or the letter (Xbox colours; Switch letters plain).
    void faceMark(const Pcsx2GsUi *ui, const PadStyle &s, int place, float x, float y, float r)
    {
        if (s.faceKind == 0)
        {
            static const Glyph shapes[4] = {kTriangle, kCircle, kCross, kSquare};
            glyph(ui, shapes[place], x, y, r * 0.46f, r > 8.0f ? 1.6f : 1.3f);
            return;
        }
        static const uint32_t xbox[4] = {rgba(250, 210, 60), rgba(240, 80, 70), rgba(110, 200, 90), rgba(80, 150, 240)};
        const uint32_t colour = s.faceKind == 1 ? xbox[place] : kText;
        ui->draw_text(x, y, r * 1.25f, colour, PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE | PCSX2GS_TEXT_BOLD, s.face[place]);
    }

    // Where things are on each of Kenney's silhouettes (controller_shapes.h, 64 x 64 units).
    struct PadLayout
    {
        const float *body;
        int bodyCount;
        const float *holes;
        const int *holeSizes;
        int holeCount;
        float face[4][2]; // top, right, bottom, left
        float faceSize;   // a face button's glyph, in silhouette units
        float dpad[2];
        float dpadSize;
        float ls[2], rs[2]; // the sticks
        float select[2], start[2];
    };
#define PS2TK_SHAPE(n) k##n##Body, static_cast<int>(sizeof(k##n##Body) / sizeof(float) / 2), k##n##Holes, k##n##HoleSizes, \
                       static_cast<int>(sizeof(k##n##HoleSizes) / sizeof(int))
    const PadLayout kLayoutXbox = {PS2TK_SHAPE(Xbox), {{43, 21}, {47, 25}, {43, 29}, {39, 25}}, 4.6f, {25.5f, 32.5f}, 7.6f,
                                   {20.5f, 23.5f}, {36, 32}, {28, 23}, {36, 23}};
    const PadLayout kLayoutPs2 = {PS2TK_SHAPE(Ps2), {{46, 24}, {50, 28}, {46, 32}, {42, 28}}, 4.6f, {18, 28}, 11.0f,
                                  {25, 34}, {39, 34}, {30.5f, 30}, {33.5f, 30}};
    const PadLayout kLayoutPs4 = {PS2TK_SHAPE(Ps4), {{46.5f, 23.5f}, {49.5f, 26.5f}, {46.5f, 29.5f}, {43.5f, 26.5f}}, 3.6f,
                                  {18, 26}, 11.0f, {24, 32}, {40, 32}, {24, 19}, {40, 19}};
    const PadLayout kLayoutPs5 = {PS2TK_SHAPE(Ps5), {{46.5f, 23.5f}, {49.5f, 26.5f}, {46.5f, 29.5f}, {43.5f, 26.5f}}, 3.6f,
                                  {18, 26}, 11.0f, {25, 32}, {39, 32}, {23.5f, 19}, {40.5f, 19}};
    const PadLayout kLayoutSwitch = {PS2TK_SHAPE(SwitchPro), {{45, 22}, {49, 25}, {45, 28}, {41, 25}}, 4.6f, {25, 32}, 7.6f,
                                     {19, 24}, {38, 32}, {28, 20}, {36, 20}};
#undef PS2TK_SHAPE

    // Stop 54: where the drawn part of Kenney's shoulder glyphs sits in their 128 x 128 images (measured from the PNGs;
    // each is centred left to right): its top and bottom, and its width.
    struct ShoulderBox
    {
        float top, bottom, width;
    };
    ShoulderBox shoulderBox(const char *name)
    {
        const std::string n = name ? name : "";
        const auto ends = [&](const char *tail) {
            const size_t t = std::strlen(tail);
            return n.size() >= t && n.compare(n.size() - t, t, tail) == 0;
        };
        if (ends("_lb") || ends("_rb"))
            return {32.0f, 96.0f, 96.0f};
        if (ends("_lt") || ends("_rt"))
            return {20.0f, 108.0f, 96.0f};
        if (ends("trigger_l2") || ends("trigger_r2"))
            return {16.0f, 112.0f, 96.0f};
        if (ends("button_l") || ends("button_r"))
            return {24.0f, 104.0f, 88.0f};
        return {20.0f, 108.0f, 80.0f}; // PlayStation L1 / R1, Switch ZL / ZR
    }
    // In silhouette units: how wide the bumper and the trigger are drawn (playtester: 15% smaller than first tried),
    // the gap between the trigger's flat edge and the bumper, and where the bumper's bottom is (a gap above the body).
    constexpr float kBumperWidth = 7.65f, kTriggerWidth = 6.4f, kTriggerGap = 0.6f, kBumperBottom = 14.5f;

    void drawController(const Pcsx2GsUi *ui, float width, int kind, const char *padName)
    {
        const int k = kind >= 0 && kind <= kPadOther ? kind : 0;
        const PadStyle &s = kPadStyles[k];
        const PadLayout &L = k == kPadXbox || k == kPadOther ? kLayoutXbox : k == kPadDualShock ? kLayoutPs4
                           : k == kPadDualSense ? kLayoutPs5 : k == kPadSwitch ? kLayoutSwitch : kLayoutPs2;
        const char *dpadGlyph = s.faceKind == 1 ? "xbox_dpad" : s.faceKind == 2 ? "switch_dpad" : "playstation_dpad";
        const char *dpadPrefix = s.faceKind == 1 ? "xbox" : s.faceKind == 2 ? "switch" : "playstation";
        static const char *const kSelectGlyph[] = {"playstation3_button_select", "xbox_button_view",
                                                   "playstation4_button_share", "playstation5_button_create",
                                                   "switch_button_minus", "xbox_button_view"};
        const float titleX = image(ui, s.glyphs[gIcon], 0.0f, -6.0f, 30.0f) ? 36.0f : 0.0f;
        ui->draw_text(titleX, 0.0f, 16.0f, kCoral, PCSX2GS_TEXT_BOLD, s.title);
        if (padName && *padName)
            ui->draw_text(width, 3.0f, 11.0f, kDim, PCSX2GS_TEXT_RIGHT, padName);

        // The silhouette, 7 canvas units per silhouette unit, centred; its body spans about 8..56 x 15..48 (from y 135,
        // stop 54, to leave room for the shoulder glyphs above it).
        const float sc = 7.0f, ox = width * 0.5f - 32.0f * sc, oy = 135.0f - 15.0f * sc;
        auto P = [&](float x, float y, float &cx, float &cy) { cx = ox + x * sc, cy = oy + y * sc; };
        const uint32_t body = s.body, hole = rgba(22, 14, 14);
        std::vector<float> pts(static_cast<size_t>(L.bodyCount) * 2);
        for (int i = 0; i < L.bodyCount * 2; i += 2)
            pts[i] = ox + L.body[i] * sc, pts[i + 1] = oy + L.body[i + 1] * sc;
        ui->draw_polygon(pts.data(), L.bodyCount, body, kEdge, 1.5f);
        const float *h = L.holes;
        for (int i = 0; i < L.holeCount; ++i)
        {
            const int n = L.holeSizes[i];
            pts.resize(static_cast<size_t>(n) * 2);
            for (int j = 0; j < n * 2; j += 2)
                pts[j] = ox + h[j] * sc, pts[j + 1] = oy + h[j + 1] * sc;
            ui->draw_polygon(pts.data(), n, hole, kNone, 0.0f);
            h += n * 2;
        }
        // Stop 54: the shoulder buttons are Kenney's glyphs of this controller (not in the silhouette), each fitted to
        // the button's width above the body's top corners: the bumper, and the trigger upside down on top of it (its
        // flat edge towards the bumper, playtester's choice), its letters upright.
        float bumperY[2] = {}, triggerY[2] = {};
        for (int side = 0; side < 2; ++side)
        {
            const float cx = ox + (side ? 47.0f : 17.0f) * sc;
            const ShoulderBox bumper = shoulderBox(s.glyphs[side ? gR1 : gL1]);
            const ShoulderBox trigger = shoulderBox(s.glyphs[side ? gR2 : gL2]);
            const float bSize = kBumperWidth * sc * 128.0f / bumper.width; // the image, so its drawn part is that wide
            const float tSize = kTriggerWidth * sc * 128.0f / trigger.width;
            const float bBottom = oy + kBumperBottom * sc;
            const float bTop = bBottom - (bumper.bottom - bumper.top) * bSize / 128.0f;
            const float tBottom = bTop - kTriggerGap * sc;
            const float tTop = tBottom - (trigger.bottom - trigger.top) * tSize / 128.0f;
            // <name>_flipped.png (tools/kenney_flip_triggers.py): Kenney's glyph upside down with its own letters upright,
            // so the drawn part's top and bottom swap ends: it ends at tBottom.
            const std::string flipped = std::string(s.glyphs[side ? gR2 : gL2]) + "_flipped";
            if (!image(ui, flipped.c_str(), cx - tSize * 0.5f, tBottom - (128.0f - trigger.top) * tSize / 128.0f, tSize))
                ui->draw_rect(cx - kTriggerWidth * sc * 0.5f, tTop, kTriggerWidth * sc, tBottom - tTop, 6.0f, rgba(150, 70, 56), kEdge, 1.5f, 0);
            if (!image(ui, s.glyphs[side ? gR1 : gL1], cx - bSize * 0.5f, bTop - bumper.top * bSize / 128.0f, bSize))
                ui->draw_rect(cx - kBumperWidth * sc * 0.5f, bTop, kBumperWidth * sc, bBottom - bTop, 6.0f, kLit, kEdge, 1.5f, 0);
            bumperY[side] = (bTop + bBottom) * 0.5f;
            triggerY[side] = (tTop + tBottom) * 0.5f;
        }
        // Kenney's glyphs on the face buttons, the D-pad and the sticks (the drawn marks if the images are missing).
        float fx[4], fy[4];
        for (int i = 0; i < 4; ++i)
        {
            P(L.face[i][0], L.face[i][1], fx[i], fy[i]);
            const float g = L.faceSize * sc;
            if (!image(ui, s.glyphs[gFace0 + i], fx[i] - g * 0.5f, fy[i] - g * 0.5f, g))
                faceMark(ui, s, i, fx[i], fy[i], g * 0.5f);
        }
        float dx, dy, lsx, lsy, rsx, rsy, selX, selY, startX, startY;
        P(L.dpad[0], L.dpad[1], dx, dy);
        P(L.ls[0], L.ls[1], lsx, lsy);
        P(L.rs[0], L.rs[1], rsx, rsy);
        P(L.select[0], L.select[1], selX, selY);
        P(L.start[0], L.start[1], startX, startY);
        const float dg = L.dpadSize * sc, sg = 7.6f * sc;
        image(ui, dpadGlyph, dx - dg * 0.5f, dy - dg * 0.5f, dg);
        image(ui, s.glyphs[gStickL], lsx - sg * 0.5f, lsy - sg * 0.5f, sg);
        image(ui, s.glyphs[gStickR], rsx - sg * 0.5f, rsy - sg * 0.5f, sg);

        // Rows: the button's glyph next to the line, then what it does (bright) and the button's name (dim). Left rows
        // end at lx, right ones start at rx. Stop 56: each row can be picked (its drop-down), and the button it names
        // gets a gold ring on the picture while the row is in hand.
        const float lx = ox + 6.0f * sc, rx = ox + 58.0f * sc;
        const float top = 40.0f, step = 34.0f, rowW = 205.0f;
        const bool swapped = ps2tkSticksSwapped();
        // stick: 0 none, 1 left stick, 2 right stick (what it does: walk / aim, swapped or not); else bit = game button.
        auto row = [&](int i, bool left, float px, float py, int bit, int stick, const char *button, const char *glyphName,
                       bool flipGlyph) {
            const float tx = left ? lx : rx, ty = top + step * i, gs = 28.0f;
            const char *what = stick ? (((stick == 1) != swapped) ? "Walk / run" : "Camera / aim")
                                     : ps2tkGameActionName(padActionOf(bit));
            char id[16];
            std::snprintf(id, sizeof(id), "pad_%d_%d", left ? 0 : 1, i);
            bool inHand = false;
            const bool picked = (stick || g_live) &&
                                hotspot(ui, id, left ? tx - rowW : tx - 4.0f, ty - step * 0.5f + 1.0f, rowW + 4.0f,
                                        step - 2.0f, 4.0f, &inHand);
            ui->draw_line(px, py, left ? tx + 4.0f : tx - 4.0f, ty, inHand ? kGold : kCallout, inHand ? 1.8f : 1.0f);
            ui->draw_ellipse(px, py, inHand ? 7.0f : 2.4f, inHand ? 7.0f : 2.4f, inHand ? kNone : kGold, inHand ? kGold : kNone,
                             inHand ? 2.0f : 0.0f);
            const uint32_t align = left ? PCSX2GS_TEXT_RIGHT : 0u;
            // flipGlyph: D-pad down is Kenney's D-pad up drawn upside down (a negative height flips it).
            // "@touchpad": a drawn DualSense / DualShock 4 touchpad (Kenney's set here has none; playtest 3 ask).
            const bool touchpad = glyphName && !std::strcmp(glyphName, "@touchpad");
            if (touchpad)
            {
                // The silhouette's own touchpad hole (its first), scaled to the glyph's width, white with the pad's outline.
                const int n = L.holeSizes[0];
                float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
                for (int j = 0; j < n; ++j)
                {
                    minX = std::min(minX, L.holes[j * 2]), maxX = std::max(maxX, L.holes[j * 2]);
                    minY = std::min(minY, L.holes[j * 2 + 1]), maxY = std::max(maxY, L.holes[j * 2 + 1]);
                }
                const float f = gs / std::max(1.0f, maxX - minX), gx = left ? tx - gs : tx;
                const float gy = ty - (maxY - minY) * f * 0.5f;
                std::vector<float> pad(static_cast<size_t>(n) * 2);
                for (int j = 0; j < n; ++j)
                    pad[j * 2] = gx + (L.holes[j * 2] - minX) * f, pad[j * 2 + 1] = gy + (L.holes[j * 2 + 1] - minY) * f;
                ui->draw_polygon(pad.data(), n, rgba(240, 240, 244), kEdge, 1.5f); // white: a button (playtester)
            }
            const bool drawn = touchpad || (glyphName && *glyphName &&
                                            image(ui, glyphName, left ? tx - gs : tx, ty - gs * 0.5f, gs, flipGlyph));
            const float textX = drawn ? (left ? tx - gs - 6.0f : tx + gs + 6.0f) : tx;
            ui->draw_text(textX, ty - 7.0f, 12.5f, std::strcmp(what, "Nothing") ? kAction : kDim,
                          align | PCSX2GS_TEXT_BOLD | PCSX2GS_TEXT_MIDDLE, what);
            ui->draw_text(textX, ty + 8.0f, 10.5f, kDim, align | PCSX2GS_TEXT_MIDDLE, button);
            if (picked)
                openPopup(ui, stick ? kPopStick : kPopPadButton, stick ? stick - 1 : bit, std::string(ps2tkTr("Controller: ")) + ps2tkTr(button));
        };
        char l3[48], r3[48], ends[128], select[48], dUp[48], dDown[48], dLeft[48], dRight[48];
        std::snprintf(l3, sizeof(l3), "%s", s.l3[0] == 'L' ? "Press the left stick (L3)" : s.l3);
        std::snprintf(r3, sizeof(r3), "%s", s.r3[0] == 'R' ? "Press the right stick (R3)" : s.r3);
        std::snprintf(select, sizeof(select), "%s%s", s.select, k == kPadDualSense || k == kPadDualShock ? ps2tkTr(" / touchpad") : "");
        std::snprintf(dUp, sizeof(dUp), "D-pad up");
        std::snprintf(dDown, sizeof(dDown), "D-pad down");
        std::snprintf(dLeft, sizeof(dLeft), "D-pad left");
        std::snprintf(dRight, sizeof(dRight), "D-pad right");
        std::snprintf(ends, sizeof(ends), ps2tkTr("%s + %s together: end a Limit Break      Home button: this menu"), s.l1, s.r1);
        // Stop 62: left and right each with only their own arm marked (tools/kenney_dpad_sides.py; Kenney's horizontal
        // glyph marks both, the playtester saw both arms red on each row).
        const std::string up = std::string(dpadPrefix) + "_dpad_up", dpLeft = std::string(dpadPrefix) + "_dpad_left",
                          dpRight = std::string(dpadPrefix) + "_dpad_right";
        const float shoulderL = ox + 17.0f * sc, shoulderR = ox + 47.0f * sc;
        row(0, true, shoulderL - 2.5f * sc, triggerY[0], bL2, 0, s.l2, s.glyphs[gL2], false);
        row(1, true, shoulderL - 3.5f * sc, bumperY[0], bL1, 0, s.l1, s.glyphs[gL1], false);
        row(2, true, dx, dy - dg * 0.35f, bUp, 0, dUp, up.c_str(), false);
        row(3, true, dx - dg * 0.35f, dy, bLeft, 0, dLeft, dpLeft.c_str(), false);
        row(4, true, dx + dg * 0.35f, dy, bRight, 0, dRight, dpRight.c_str(), false);
        row(5, true, dx, dy + dg * 0.35f, bDown, 0, dDown, up.c_str(), true);
        row(6, true, lsx - sg * 0.4f, lsy, 0, 1, "Left stick", s.glyphs[gStickL], false);
        row(7, true, lsx, lsy + sg * 0.4f, bL3, 0, l3, s.glyphs[gStickLPress], false);
        if (k == kPadDualSense || k == kPadDualShock)
        {
            // The line and the gold ring go to the touchpad (the silhouette's first hole), its glyph drawn from it.
            float tpx, tpy;
            P(32.0f, k == kPadDualSense ? 22.5f : 23.0f, tpx, tpy); // the hole's centre (controller_shapes.h)
            row(8, true, tpx, tpy, bSelect, 0, select, "@touchpad", false);
        }
        else
            row(8, true, selX, selY, bSelect, 0, select, kSelectGlyph[k], false);
        row(0, false, shoulderR + 2.5f * sc, triggerY[1], bR2, 0, s.r2, s.glyphs[gR2], false);
        row(1, false, shoulderR + 3.5f * sc, bumperY[1], bR1, 0, s.r1, s.glyphs[gR1], false);
        row(2, false, fx[0], fy[0], bTriangle, 0, s.face[0], s.glyphs[gFace0], false);
        row(3, false, fx[1], fy[1], bCircle, 0, s.face[1], s.glyphs[gFace1], false);
        row(4, false, fx[2], fy[2], bCross, 0, s.face[2], s.glyphs[gFace2], false);
        row(5, false, fx[3], fy[3], bSquare, 0, s.face[3], s.glyphs[gFace3], false);
        row(6, false, startX, startY, bStart, 0, s.start, s.glyphs[gStart], false);
        row(7, false, rsx + sg * 0.4f, rsy, 0, 2, "Right stick", s.glyphs[gStickR], false);
        row(8, false, rsx, rsy + sg * 0.4f, bR3, 0, r3, s.glyphs[gStickRPress], false);
        ui->draw_text(width * 0.5f, top + step * 8 + 40.0f, 11.5f, kDim, PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE, ends);
    }

    void heading(const Pcsx2GsUi *ui, float x, float y, const char *text)
    {
        ui->draw_text(x, y, 16.0f, kCoral, PCSX2GS_TEXT_BOLD, text);
    }
}

// Draws the Controls tab's pictures; kbm = Keyboard and mouse Auto, narrow = the compact side panel (the mouse goes
// under the keyboard), padKind / padName = the controller plugged in (ps2tkMenuPadKind). Needs a UI table of version 5
// (the caller checks); with version 6 (patch 0008) each key and button can be picked to change what it does.
void ps2tkDrawControlsDiagram(const Pcsx2GsUi *ui, bool kbm, bool narrow, int padKind, const char *padName, bool laptop)
{
    g_live = ps2tkGameControlsReady();
    g_interactive = ui->version >= 6u;
    const float u = 46.0f; // one key width
    const float kbW = (laptop ? kLaptopCols : kKeyboardCols) * u, kbH = (laptop ? kLaptopRows : kKeyboardRows) * u,
                mouseW = 340.0f, mouseH = laptop ? kTrackpadHeight : kMouseHeight;
    const char *const mouseTitle = laptop ? "Trackpad" : "Mouse";
    const auto drawPointer = [&](float x, float y) { laptop ? drawTrackpad(ui, x, y) : drawMouse(ui, x, y); };
    const KeyUse *uses = kbm ? kGameKeys : kPadKeys;
    const int count = kbm ? static_cast<int>(sizeof(kGameKeys) / sizeof(kGameKeys[0]))
                          : static_cast<int>(sizeof(kPadKeys) / sizeof(kPadKeys[0]));
    const char *title = kbm ? (g_interactive ? (laptop ? "Laptop keyboard (the game's own keys: pick one to change it)"
                                                       : "Keyboard (the game's own keys: pick one to change it)")
                                             : "Keyboard (the game's own keys; change them in its Options > Config)")
                            : (g_interactive ? (laptop ? "Laptop keyboard as a PS2 controller (pick a key to change it)"
                                                       : "Keyboard as a PS2 controller (pick a key to change it)")
                                             : "Keyboard as a PS2 controller");
    if (kbm && !narrow)
    {
        ui->begin_canvas(kbW + 30.0f + mouseW, std::max(kbH, mouseH) + 30.0f);
        heading(ui, 0.0f, 0.0f, title);
        heading(ui, kbW + 30.0f, 0.0f, mouseTitle);
        drawKeyboard(ui, 0.0f, 30.0f, u, kbm, uses, count, laptop);
        drawPointer(kbW + 30.0f, 36.0f);
        ui->end_canvas();
    }
    else
    {
        ui->begin_canvas(kbW, kbH + 30.0f);
        heading(ui, 0.0f, 0.0f, title);
        drawKeyboard(ui, 0.0f, 30.0f, u, kbm, uses, count, laptop);
        ui->end_canvas();
        if (kbm)
        {
            ui->spacing();
            ui->begin_canvas(mouseW + 40.0f, mouseH + 30.0f);
            heading(ui, 0.0f, 0.0f, mouseTitle);
            drawPointer(0.0f, 36.0f);
            ui->end_canvas();
        }
    }
    if (!g_interactive)
    {
        if (kbm)
            ui->note("Coral keys are this port's own. In the game's Options > Config, pick an action and press a key or "
                     "mouse button to change it (the mouse's side buttons reach the game as F11 and F12). Left click + F, "
                     "or Enter + F: end a Limit Break.");
        else
            ui->note("Coral keys are this port's own. The keyboard is a PS2 controller here: W A S D the left stick, the "
                     "arrows the right stick, I J K L the D-pad (I map, J / L items). Any key can be changed in "
                     "settings.ini, e.g. key_l3=G or key_cross=X,Space.");
    }
    else if (kbm)
        ui->note(g_live ? "Coral keys are this port's own; faded keys do nothing yet. Changes go into the game's own "
                          "settings (its Options > Config shows them too) and onto the memory card when the game saves "
                          "its settings. The mouse's side buttons reach the game as F11 and F12."
                        : "The game's own keys are shown once the game has started (its settings are read from its memory).");
    else
        ui->note("Coral keys are this port's own; faded keys do nothing yet. Each key presses a PS2 controller button "
                 "(kept in settings.ini).");
    if (laptop)
        ui->note("Laptop: if F1-F12 change the volume or brightness, hold Fn with them (or turn on Fn Lock). This "
                 "port's keys also work as Ctrl+M (this menu, for keyboards without Insert), Ctrl+1 (stats, F1), Ctrl+7 "
                 "(bug replay, F7) and Ctrl+0 (screenshot, F10). The game's Pause key is missing on most laptops: give "
                 "Pause to a key you have. If the camera stops while you hold W A S D, Windows is ignoring the "
                 "touchpad while you type: Settings > Bluetooth & devices > Touchpad > Taps > Touchpad sensitivity, "
                 "Most sensitive.");
    ui->spacing();
    ui->begin_canvas(860.0f, 430.0f);
    drawController(ui, 860.0f, padKind, padName);
    ui->end_canvas();
    if (g_interactive)
        drawPopup(ui);
}

// Stop 56: for ingame_menu.cpp. A drop-down is open (Esc / the back button close it, not the menu); a port setting
// changed (settings.ini to be written; taken once).
bool ps2tkControlsPopupOpen() { return g_popupOpen; }
bool ps2tkControlsTakeChanged()
{
    const bool changed = g_portChanged;
    g_portChanged = false;
    return changed;
}

// Stop 83: a battery and a precision touchpad (a HID touch pad, usage page 0x0D usage 0x05): the Controls tab's Auto
// keyboard picture is then the laptop's. Asked once.
bool ps2tkLooksLikeLaptop()
{
    static const bool laptop = [] {
        SYSTEM_POWER_STATUS power{};
        const bool battery = GetSystemPowerStatus(&power) && power.BatteryFlag != 128 && power.BatteryFlag != 255;
        bool touchpad = false;
        UINT n = 0;
        GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST));
        std::vector<RAWINPUTDEVICELIST> list(n);
        if (n && GetRawInputDeviceList(list.data(), &n, sizeof(RAWINPUTDEVICELIST)) != static_cast<UINT>(-1))
            for (UINT i = 0; i < n && !touchpad; ++i)
            {
                if (list[i].dwType != RIM_TYPEHID)
                    continue;
                RID_DEVICE_INFO info{};
                info.cbSize = sizeof(info);
                UINT size = sizeof(info);
                if (GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &info, &size) != static_cast<UINT>(-1) &&
                    info.hid.usUsagePage == 0x0D && info.hid.usUsage == 0x05)
                    touchpad = true;
            }
        std::fprintf(stderr, "[controls] laptop check: battery %s, touchpad %s\n", battery ? "yes" : "no", touchpad ? "yes" : "no");
        return battery && touchpad;
    }();
    return laptop;
}
