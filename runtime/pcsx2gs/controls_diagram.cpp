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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "pcsx2gs_api.h"
#include "controller_shapes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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
    bool image(const Pcsx2GsUi *ui, const char *name, float x, float y, float size)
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
        return ui->draw_image(path.c_str(), x, y, size, size, 0u) != 0;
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
    struct KeyPos { const char *name; float col, row, width; };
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

    void drawKeyboard(const Pcsx2GsUi *ui, float x0, float y0, float u, const KeyUse *uses, int useCount)
    {
        static const bool fieldKey = std::getenv("PS2TK_FIELD_KEY") != nullptr;
        const KeyUse portKeys[] = {{"Insert", "This\nmenu", true}, {"F1", "Stats", true}, {"F8", "Frame\ncapture", true}};
        for (const KeyPos &k : kKeys)
        {
            const KeyUse *use = nullptr;
            for (int i = 0; i < useCount && !use; ++i)
                if (!std::strcmp(uses[i].name, k.name))
                    use = &uses[i];
            for (const KeyUse &p : portKeys)
                if (!use && !std::strcmp(p.name, k.name) && (fieldKey || std::strcmp(p.name, "F8")))
                    use = &p;
            const float x = x0 + k.col * u, y = y0 + (k.row > 0 ? k.row * u + u * 0.25f : 0.0f);
            const float w = k.width * u - 4.0f, h = u - 4.0f;
            // Names that read better spelled out on the cap.
            const char *name = !std::strcmp(k.name, "RShift") ? "Shift" : !std::strcmp(k.name, "RCtrl") ? "Ctrl"
                             : !std::strcmp(k.name, "RWin") ? "Win" : k.name;
            if (!use)
            {
                ui->draw_rect(x, y, w, h, 4.0f, rgba(28, 24, 26, 200), kGhost, 1.0f, 0);
                ui->draw_text(x + w * 0.5f, y + h * 0.5f, 11.0f, kGhost, PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE, name);
                continue;
            }
            ui->draw_key(x, y, w, h, "", use->port ? PCSX2GS_KEY_PORT : 0u);
            // The arrows get a triangle, the others their name (top left, as on a real key).
            const bool arrow = !std::strcmp(k.name, "Up") || !std::strcmp(k.name, "Down") || !std::strcmp(k.name, "Left") ||
                               !std::strcmp(k.name, "Right");
            if (arrow)
            {
                const float ux = !std::strcmp(k.name, "Left") ? -1.0f : !std::strcmp(k.name, "Right") ? 1.0f : 0.0f;
                const float uy = !std::strcmp(k.name, "Up") ? -1.0f : !std::strcmp(k.name, "Down") ? 1.0f : 0.0f;
                const float mx = x + 10.0f, my = y + 10.0f, s = 5.0f;
                ui->draw_triangle(mx + ux * s, my + uy * s, mx - ux * s * 0.6f - uy * s, my - uy * s * 0.6f + ux * s,
                                  mx - ux * s * 0.6f + uy * s, my - uy * s * 0.6f - ux * s, kText, kNone, 0.0f);
            }
            else
                ui->draw_text(x + 5.0f, y + 3.0f, 11.5f, kText, PCSX2GS_TEXT_BOLD, name);
            const bool twoLines = std::strchr(use->action, '\n') != nullptr;
            centredLines(ui, x + w * 0.5f, y + (twoLines ? h * 0.40f : h * 0.52f), 10.5f,
                         use->port ? rgba(255, 226, 210) : kAction, 0u, use->action);
        }
    }

    // ---- The mouse --------------------------------------------------------------------------------------------
    // The mouse at (x0, y0), its labels to its right (about 190 units).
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

        const float lx = mx + mw + 26.0f;
        // A glyph (Kenney's) at lx, then what it does and the button's name.
        auto callout = [&](float px, float py, float ty, const char *name, const char *what, const char *glyphName) {
            ui->draw_line(px, py, lx - 6.0f, ty, kCallout, 1.2f);
            ui->draw_ellipse(px, py, 2.5f, 2.5f, kGold, kNone, 0.0f);
            if (!what || !*what)
                return;
            const float tx = image(ui, glyphName, lx, ty - 13.0f, 26.0f) ? lx + 32.0f : lx;
            ui->draw_text(tx, ty - 7.0f, 12.0f, kAction, PCSX2GS_TEXT_BOLD | PCSX2GS_TEXT_MIDDLE, what);
            ui->draw_text(tx, ty + 8.0f, 10.5f, kDim, PCSX2GS_TEXT_MIDDLE, name);
        };
        callout(mx + 20.0f, my + 26.0f, y0 + 12.0f, "Left button", "Shoot", "mouse_left");
        callout(mx + mw - 20.0f, my + 32.0f, y0 + 50.0f, "Right button", "Melee / lower weapon", "mouse_right");
        callout(mx + half, my + 24.0f, y0 + 88.0f, "Turn the wheel", "Switch weapon", "mouse_scroll_vertical");
        callout(mx + half, my + 38.0f, y0 + 126.0f, "Press the wheel", "Main menu", "mouse_scroll");
        callout(mx + half, my + mh - 30.0f, y0 + 164.0f, "Move the mouse", "Camera / aim", "mouse_move");
        callout(mx - 6.0f, my + 86.0f, y0 + 202.0f, "Side buttons (F12 / F11)", "Not set: give them an action", "mouse_side");
        callout(mx - 6.0f, my + 110.0f, y0 + 202.0f, "", "", nullptr);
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
        {"Controller", true, 1, {"Y", "B", "A", "X"}, "LB", "RB", "LT", "RT", "Back", "Start", "Press the left stick",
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

        // Labels: the button's glyph next to the line, then what it does (bright) and the button's name (dim).
        // Left labels end at lx, right ones start at rx.
        const float lx = ox + 6.0f * sc, rx = ox + 58.0f * sc;
        auto label = [&](float px, float py, bool left, float ty, const char *what, const char *button, int g) {
            const float tx = left ? lx : rx, gs = 28.0f;
            ui->draw_line(px, py, left ? tx + 4.0f : tx - 4.0f, ty, kCallout, 1.0f);
            ui->draw_ellipse(px, py, 2.4f, 2.4f, kGold, kNone, 0.0f);
            const uint32_t align = left ? PCSX2GS_TEXT_RIGHT : 0u;
            const bool drawn = image(ui, s.glyphs[g], left ? tx - gs : tx, ty - gs * 0.5f, gs);
            const float textX = drawn ? (left ? tx - gs - 6.0f : tx + gs + 6.0f) : tx;
            ui->draw_text(textX, ty - 7.0f, 12.5f, kAction, align | PCSX2GS_TEXT_BOLD | PCSX2GS_TEXT_MIDDLE, what);
            ui->draw_text(textX, ty + 8.0f, 10.5f, kDim, align | PCSX2GS_TEXT_MIDDLE, button);
        };
        char l3[48], r3[48], ends[96];
        std::snprintf(l3, sizeof(l3), "%s", s.l3[0] == 'L' ? "Press the left stick (L3)" : s.l3);
        std::snprintf(r3, sizeof(r3), "%s", s.r3[0] == 'R' ? "Press the right stick (R3)" : s.r3);
        std::snprintf(ends, sizeof(ends), "%s + %s together: end a Limit Break      Home button: this menu", s.l1, s.r1);
        const float top = 40.0f, step = 36.0f;
        const float shoulderL = ox + 17.0f * sc, shoulderR = ox + 47.0f * sc;
        label(shoulderL - 2.5f * sc, triggerY[0], true, top, "Switch weapon", s.l2, gL2);
        label(shoulderL - 3.5f * sc, bumperY[0], true, top + step, "Magic", s.l1, gL1);
        label(dx, dy - dg * 0.4f, true, top + step * 2, "Map", "D-pad up", gDpadUp);
        label(dx - dg * 0.4f, dy, true, top + step * 3, "Pick / use item", "D-pad left / right", gDpadH);
        label(lsx - sg * 0.4f, lsy, true, top + step * 4, "Walk / run", "Left stick", gStickL);
        label(lsx, lsy + sg * 0.4f, true, top + step * 5, "Reset camera", l3, gStickLPress);
        label(shoulderR + 2.5f * sc, triggerY[1], false, top, "Reload", s.r2, gR2);
        label(shoulderR + 3.5f * sc, bumperY[1], false, top + step, "Shoot", s.r1, gR1);
        label(fx[0], fy[0], false, top + step * 2, "Main menu", s.face[0], gFace0);
        label(fx[1], fy[1], false, top + step * 3, "Melee / lower weapon", s.face[1], gFace1);
        label(fx[2], fy[2], false, top + step * 4, "Jump / action", s.face[2], gFace2);
        label(fx[3], fy[3], false, top + step * 5, "Crouch / stand", s.face[3], gFace3);
        label(startX, startY, false, top + step * 6, "Pause", s.start, gStart);
        label(rsx + sg * 0.4f, rsy, false, top + step * 7, "Camera / aim", "Right stick", gStickR);
        label(rsx, rsy + sg * 0.4f, false, top + step * 8, "Zoom / scope", r3, gStickRPress);
        ui->draw_text(width * 0.5f, top + step * 8 + 62.0f, 11.5f, kDim, PCSX2GS_TEXT_CENTER | PCSX2GS_TEXT_MIDDLE, ends);
    }

    void heading(const Pcsx2GsUi *ui, float x, float y, const char *text)
    {
        ui->draw_text(x, y, 16.0f, kCoral, PCSX2GS_TEXT_BOLD, text);
    }
}

// Draws the Controls tab's pictures; kbm = Keyboard and mouse Auto, narrow = the compact side panel (the mouse goes
// under the keyboard), padKind / padName = the controller plugged in (ps2tkMenuPadKind). Needs a UI table of version 5 (the caller checks).
void ps2tkDrawControlsDiagram(const Pcsx2GsUi *ui, bool kbm, bool narrow, int padKind, const char *padName)
{
    const float u = 46.0f; // one key width
    const float kbW = kKeyboardCols * u, kbH = kKeyboardRows * u, mouseW = 330.0f, mouseH = 228.0f;
    const KeyUse *uses = kbm ? kGameKeys : kPadKeys;
    const int count = kbm ? static_cast<int>(sizeof(kGameKeys) / sizeof(kGameKeys[0]))
                          : static_cast<int>(sizeof(kPadKeys) / sizeof(kPadKeys[0]));
    const char *title = kbm ? "Keyboard (the game's own keys; change them in its Options > Config)"
                            : "Keyboard as a PS2 controller";
    if (kbm && !narrow)
    {
        ui->begin_canvas(kbW + 30.0f + mouseW, kbH + 30.0f);
        heading(ui, 0.0f, 0.0f, title);
        heading(ui, kbW + 30.0f, 0.0f, "Mouse");
        drawKeyboard(ui, 0.0f, 30.0f, u, uses, count);
        drawMouse(ui, kbW + 30.0f, 36.0f);
        ui->end_canvas();
    }
    else
    {
        ui->begin_canvas(kbW, kbH + 30.0f);
        heading(ui, 0.0f, 0.0f, title);
        drawKeyboard(ui, 0.0f, 30.0f, u, uses, count);
        ui->end_canvas();
        if (kbm)
        {
            ui->spacing();
            ui->begin_canvas(mouseW + 40.0f, mouseH + 30.0f);
            heading(ui, 0.0f, 0.0f, "Mouse");
            drawMouse(ui, 0.0f, 36.0f);
            ui->end_canvas();
        }
    }
    if (kbm)
        ui->note("Coral keys are this port's own. In the game's Options > Config, pick an action and press a key or "
                 "mouse button to change it (the mouse's side buttons reach the game as F11 and F12; to have Reload and Melee "
                 "on the mouse, we recommend setting them to F11 and F12). Left click + F, "
                 "or Enter + F: end a Limit Break.");
    else
        ui->note("Coral keys are this port's own. The keyboard is a PS2 controller here: W A S D the left stick, the "
                 "arrows the right stick, I J K L the D-pad (I map, J / L items). The mouse does nothing with "
                 "Keyboard and mouse off. Any key can be changed in settings.ini, e.g. key_l3=G or key_cross=X,Space.");
    ui->spacing();
    ui->begin_canvas(860.0f, 430.0f);
    drawController(ui, 860.0f, padKind, padName);
    ui->end_canvas();
}
