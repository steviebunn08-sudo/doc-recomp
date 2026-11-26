// Stop 57: the game's own on-screen button prompts in the glyphs of the device in use, for the player's own bindings.
//
// Every prompt the game draws (tutorial text, "skip", the HUD) is a cell of one 256 x 128 HUD texture (PCSX2's data
// hash 0e1cbd3fe1c3c059, found with a texture dump: PS2TK_GS_OPTIONS=texture_dump=1). The game always draws the default
// button (its tutorial says so), so each cell is read as "the action that button does by default while playing" and
// shown as the button, key or mouse button the player has for that action now (game_controls.cpp's tables), in the
// glyphs of the controller in use (Kenney's Input Prompts, CC0, assets/input-prompts; ps2tkMenuPadKind) or of the
// keyboard and mouse when they were used last. The cells are drawn here with GDI+ into an overlay at 8 x the texture's
// size, and pcsx2gs.dll (patches/pcsx2gs/0009) pastes them into the texture the GS uses for it, the game's own or an
// HD pack's. PS2TK_PROMPTS=off keeps the game's own glyphs. Stop 61: the "skip" over the original movies is in the
// movie player's own texture (kMovieSkipCells below); patches/pcsx2gs/0011 keeps one overlay per texture.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include "controller_shapes.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

int ps2tkMenuPadKind(char *name, int size);       // ingame_menu_pad.cpp: 0 none, 1 Xbox, 2 DualShock, 3 DualSense, 4 Switch, 5 other
bool ps2tkKbmActive();                            // usb_hid_host.cpp
bool ps2tkSticksSwapped();                        // pad_options.cpp
uint32_t ps2tkGameControlsStamp();                // game_controls.cpp
bool ps2tkGameConfigOpen();                       // game_controls.cpp: the game's Config screen is open
int ps2tkGamePadAction(int bit);                  // the action on a game button bit now
extern std::atomic<int> g_ps2tkMovieId;           // overlay_swap.cpp: the movie playing, -1 none
uint16_t ps2tkGamePadBitsFor(int index);          // the game's button bits bound to an action
int ps2tkGameKeysFor(int index, int *vks, int max);
int ps2tkGameMouseAction(int bits);

// When the controller and the keyboard / mouse were last used (steady clock, ms): pad_options.cpp and usb_hid_host.cpp.
std::atomic<int64_t> g_ps2tkPadInputMs{0};
std::atomic<int64_t> g_ps2tkKbmInputMs{0};
int64_t ps2tkInputNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

namespace
{
    using Gdiplus::Bitmap;
    using Gdiplus::Graphics;

    constexpr uint64_t kHudHash = 0x0e1cbd3fe1c3c059ull; // PCSX2's TEX0 hash of the HUD texture (dump e1cbd3fe1c3c059-...)
    constexpr float kScale = 8.0f; // overlay pixels per texel

    // game_controls.cpp's list indexes.
    enum : int { aNone, aShoot, aReload, aMelee, aJump, aCrouch, aZoom, aMagic, aSwitch, aSwitchBack, aCamera, aMenu,
                 aMap, aUse, aNextItem, aPrevItem, aPause, aForward, aBack, aLeft, aRight };
    // The game's button bits: 0 L2, 1 R2, 2 L1, 3 R1, 4 triangle, 5 circle, 6 cross, 7 square, 8 select, 9 L3, 10 R3,
    // 11 start, 12-15 up right down left.
    enum : int { bL2, bR2, bL1, bR1, bTriangle, bCircle, bCross, bSquare, bSelect, bL3, bR3, bStart, bUp, bRight, bDown,
                 bLeft, bStickMove = 100, bStickAim };

    // The cells (texels, x0 y0 x1 y1; measured from the dump's alpha), the button the game drew and its default action.
    struct Cell
    {
        float x0, y0, x1, y1;
        int button;
        int action; // aNone: the button does nothing by default (its own glyph for the device)
        float clearTop = 0.0f, clearBottom = 0.0f; // texels left empty at an edge shared with another prompt
    };
    const Cell kCells[] = {
        {112, 48, 128, 64, bCircle, aMelee},   {128, 48, 144, 64, bCross, aJump},
        {144, 48, 160, 64, bTriangle, aMenu},  {160, 48, 176, 64, bSquare, aCrouch},
        {94, 66, 119, 81, bR1, aShoot},        {119, 66, 144, 81, bR2, aReload},   {144, 66, 176, 81, bStart, aPause},
        {94, 81, 119, 96, bL1, aMagic},        {119, 81, 144, 96, bL2, aSwitch},   {144, 81, 176, 96, bSelect, aNone},
        {52, 96, 70, 112, bL3, aCamera},       {70, 96, 88, 112, bR3, aZoom},
        {176, 16, 194, 33, bUp, aMap},         {194, 16, 211, 33, bRight, aUse},
        {176, 33, 194, 50, bDown, aNone},      {194, 33, 211, 50, bLeft, aNextItem},
        {211, 16, 230, 33, bStickMove, aNone}, {211, 33, 230, 50, bStickAim, aNone},
    };
    // Stop 61: over the original (IPU) movies the "skip" prompt comes from the movie player's own 128 x 256 texture
    // (PCSX2 hash a7b3789b10910dda, at TBP 0x1404; the HUD texture is not drawn then): "<circle> skip" in rows 0-16
    // and "<cross> skip" in rows 17-31 (movie 11 draws the cross one). Only the balls are redrawn, each a texel clear of
    // the row they share: the GS reads a little past a prompt's edge (playtest 5: a red line of the circle cell's
    // glyph above the cross prompt's).
    constexpr uint64_t kMovieSkipHash = 0xa7b3789b10910ddaull;
    const Cell kMovieSkipCells[] = {
        {35, 0, 55, 17, bCircle, aMelee, 0.0f, 1.5f}, {35, 17, 55, 32, bCross, aJump, 1.0f, 0.0f},
    };
    struct PromptTexture
    {
        uint64_t hash;
        int width, height; // texels
        const Cell *cells;
        size_t count;
    };
    const PromptTexture kTextures[] = {
        {kHudHash, 256, 128, kCells, sizeof(kCells) / sizeof(kCells[0])},
        {kMovieSkipHash, 128, 256, kMovieSkipCells, sizeof(kMovieSkipCells) / sizeof(kMovieSkipCells[0])},
    };

    // ---- Images ------------------------------------------------------------------------------------------------
    std::wstring promptDir()
    {
        wchar_t exe[MAX_PATH] = {};
        const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring folder(exe, n);
        return folder.substr(0, folder.find_last_of(L"\\/") + 1) + L"resources\\input-prompts\\";
    }

    struct Glyph
    {
        std::unique_ptr<Bitmap> bitmap;
        Gdiplus::Rect drawn; // the part that is not see-through
    };
    const Glyph *glyph(const std::string &name)
    {
        static std::map<std::string, Glyph> cache;
        auto it = cache.find(name);
        if (it != cache.end())
            return it->second.bitmap ? &it->second : nullptr;
        Glyph g;
        const std::wstring path = promptDir() + std::wstring(name.begin(), name.end()) + L".png";
        g.bitmap.reset(Bitmap::FromFile(path.c_str()));
        if (g.bitmap && g.bitmap->GetLastStatus() == Gdiplus::Ok)
        {
            const int w = static_cast<int>(g.bitmap->GetWidth()), h = static_cast<int>(g.bitmap->GetHeight());
            int x0 = w, y0 = h, x1 = -1, y1 = -1;
            Gdiplus::BitmapData data{};
            Gdiplus::Rect all(0, 0, w, h);
            if (g.bitmap->LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) == Gdiplus::Ok)
            {
                for (int y = 0; y < h; ++y)
                {
                    const uint32_t *row = reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(data.Scan0) + y * data.Stride);
                    for (int x = 0; x < w; ++x)
                        if ((row[x] >> 24) > 16u)
                            x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
                }
                g.bitmap->UnlockBits(&data);
            }
            g.drawn = x1 >= x0 ? Gdiplus::Rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1) : all;
        }
        else
        {
            std::fprintf(stderr, "[prompts] missing glyph %s\n", name.c_str());
            g.bitmap.reset();
        }
        auto &slot = cache[name] = std::move(g);
        return slot.bitmap ? &slot : nullptr;
    }

    // Draws a glyph's drawn part fitted into r (kept in proportion, centred), turned by quarter turns.
    // While set, the draw calls only note what they would draw (the overlay is redrawn only when that changes).
    std::string *g_describe = nullptr;

    bool drawGlyph(Graphics &g, const std::string &name, const Gdiplus::RectF &r, int quarter = 0)
    {
        const Glyph *gl = glyph(name);
        if (!gl)
            return false;
        if (g_describe)
        {
            *g_describe += name + ":" + std::to_string(quarter) + ";";
            return true;
        }
        const float gw = static_cast<float>(gl->drawn.Width), gh = static_cast<float>(gl->drawn.Height);
        const bool sideways = (quarter & 1) != 0;
        const float fit = std::min(r.Width / (sideways ? gh : gw), r.Height / (sideways ? gw : gh));
        const float w = gw * fit, h = gh * fit;
        g.TranslateTransform(r.X + r.Width * 0.5f, r.Y + r.Height * 0.5f);
        g.RotateTransform(90.0f * static_cast<float>(quarter));
        g.DrawImage(gl->bitmap.get(), Gdiplus::RectF(-w * 0.5f, -h * 0.5f, w, h), static_cast<float>(gl->drawn.X),
                    static_cast<float>(gl->drawn.Y), gw, gh, Gdiplus::UnitPixel);
        g.ResetTransform();
        return true;
    }

    // Kenney's look for keys we have no image for: a white cap with a shaded lower edge and a dark label.
    const Gdiplus::Color kWhite(255, 255, 255, 255), kShade(255, 196, 196, 208), kInk(255, 60, 60, 84);
    void roundRect(Gdiplus::GraphicsPath &p, const Gdiplus::RectF &r, float radius)
    {
        const float d = std::min(radius * 2.0f, std::min(r.Width, r.Height));
        p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
        p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
        p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
        p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
        p.CloseFigure();
    }
    void drawKeyCap(Graphics &g, const Gdiplus::RectF &r, const std::wstring &label)
    {
        if (g_describe)
        {
            for (const wchar_t c : label)
                *g_describe += std::to_string(static_cast<unsigned>(c)) + ",";
            *g_describe += ";";
            return;
        }
        const float radius = std::min(r.Width, r.Height) * 0.18f;
        Gdiplus::GraphicsPath under, cap;
        roundRect(under, r, radius);
        const Gdiplus::RectF top(r.X, r.Y, r.Width, r.Height * 0.9f);
        roundRect(cap, top, radius);
        Gdiplus::SolidBrush shade(kShade), white(kWhite), ink(kInk);
        g.FillPath(&shade, &under);
        g.FillPath(&white, &cap);
        // The biggest bold Segoe UI that fits, up to 62% of the cap's height.
        Gdiplus::FontFamily family(L"Segoe UI");
        Gdiplus::StringFormat centre;
        centre.SetAlignment(Gdiplus::StringAlignmentCenter);
        centre.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        centre.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        float size = top.Height * 0.62f;
        for (; size > 6.0f; size *= 0.92f)
        {
            Gdiplus::Font font(&family, size, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            Gdiplus::RectF box;
            g.MeasureString(label.c_str(), -1, &font, Gdiplus::PointF(0, 0), &centre, &box);
            if (box.Width <= top.Width * 0.86f)
                break;
        }
        Gdiplus::Font font(&family, size, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        g.DrawString(label.c_str(), -1, &font, top, &centre, &ink);
    }

    std::wstring keyName(int vk)
    {
        if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
            return std::wstring(1, static_cast<wchar_t>(vk));
        if (vk >= VK_F1 && vk <= VK_F24)
            return L"F" + std::to_wstring(vk - VK_F1 + 1);
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
            return L"Num" + std::to_wstring(vk - VK_NUMPAD0);
        switch (vk)
        {
        case VK_SPACE: return L"Space";
        case VK_RETURN: return L"Enter";
        case VK_TAB: return L"Tab";
        case VK_ESCAPE: return L"Esc";
        case VK_PAUSE: return L"Pause";
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return L"Shift";
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return L"Ctrl";
        case VK_MENU: case VK_LMENU: case VK_RMENU: return L"Alt";
        case VK_BACK: return L"Bksp";
        // Stop 62: escapes, not the arrow characters (the compiler reads this file as ANSI: the caps showed mojibake).
        case VK_UP: return L"\u2191";
        case VK_DOWN: return L"\u2193";
        case VK_LEFT: return L"\u2190";
        case VK_RIGHT: return L"\u2192";
        case VK_PRIOR: return L"PgUp";
        case VK_NEXT: return L"PgDn";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_INSERT: return L"Ins";
        case VK_DELETE: return L"Del";
        case VK_CAPITAL: return L"Caps";
        default: break;
        }
        const UINT ch = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_CHAR) & 0x7FFFu;
        return ch ? std::wstring(1, static_cast<wchar_t>(ch)) : L"?";
    }

    // The DualSense / DualShock 4 touchpad (Select in this port, stop 56): the silhouette's own touchpad hole, white
    // with a dark edge, as the Controls tab draws it.
    void drawTouchpad(Graphics &g, const Gdiplus::RectF &r, bool dualSense)
    {
        if (g_describe)
        {
            *g_describe += dualSense ? "touchpad5;" : "touchpad4;";
            return;
        }
        const float *pts = dualSense ? kPs5Holes : kPs4Holes;
        const int n = dualSense ? kPs5HoleSizes[0] : kPs4HoleSizes[0];
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for (int j = 0; j < n; ++j)
        {
            minX = std::min(minX, pts[j * 2]), maxX = std::max(maxX, pts[j * 2]);
            minY = std::min(minY, pts[j * 2 + 1]), maxY = std::max(maxY, pts[j * 2 + 1]);
        }
        const float fit = std::min(r.Width * 0.94f / (maxX - minX), r.Height * 0.94f / (maxY - minY));
        const float ox = r.X + (r.Width - (maxX - minX) * fit) * 0.5f, oy = r.Y + (r.Height - (maxY - minY) * fit) * 0.5f;
        std::vector<Gdiplus::PointF> p(static_cast<size_t>(n));
        for (int j = 0; j < n; ++j)
            p[j] = Gdiplus::PointF(ox + (pts[j * 2] - minX) * fit, oy + (pts[j * 2 + 1] - minY) * fit);
        Gdiplus::SolidBrush white(kWhite);
        Gdiplus::Pen edge(kInk, std::max(2.0f, fit * 0.6f));
        g.FillPolygon(&white, p.data(), n);
        g.DrawPolygon(&edge, p.data(), n);
    }

    // ---- What each cell shows ---------------------------------------------------------------------------------
    struct State
    {
        int mode = 0;  // 0 the game's own glyphs, 1 a controller, 2 keyboard and mouse
        int kind = 0;  // ps2tkMenuPadKind
        bool swapped = false;
        uint32_t stamp = 0u;
        // Stop 62: the game's Config screen is open. Its Controller Setup rows draw these cells by the BUTTON bound
        // (playtest 3: D-pad left on "previous shortcut item" showed the right arm, as the left cell was redrawn for
        // its default action, next shortcut item, now on the right), so each cell shows its own button then.
        bool config = false;
        bool operator==(const State &o) const
        {
            return mode == o.mode && kind == o.kind && swapped == o.swapped && stamp == o.stamp && config == o.config;
        }
    };

    // Kenney's name for a button (the game's bit) on a pad kind; quarter = quarter turns for the D-pad arms.
    std::string padGlyph(int kind, int bit, int &quarter)
    {
        quarter = 0;
        const bool xbox = kind == 1 || kind == 5, nintendo = kind == 4;
        const std::string ps = "playstation";
        switch (bit)
        {
        case bL2: return xbox ? "xbox_lt" : nintendo ? "switch_button_zl" : "playstation_trigger_l2";
        case bR2: return xbox ? "xbox_rt" : nintendo ? "switch_button_zr" : "playstation_trigger_r2";
        case bL1: return xbox ? "xbox_lb" : nintendo ? "switch_button_l" : "playstation_trigger_l1";
        case bR1: return xbox ? "xbox_rb" : nintendo ? "switch_button_r" : "playstation_trigger_r1";
        // By place, as the game reads them: top, right, bottom, left.
        case bTriangle: return xbox ? "xbox_button_color_y" : nintendo ? "switch_button_x" : "playstation_button_color_triangle";
        case bCircle: return xbox ? "xbox_button_color_b" : nintendo ? "switch_button_a" : "playstation_button_color_circle";
        case bCross: return xbox ? "xbox_button_color_a" : nintendo ? "switch_button_b" : "playstation_button_color_cross";
        case bSquare: return xbox ? "xbox_button_color_x" : nintendo ? "switch_button_y" : "playstation_button_color_square";
        case bSelect: return xbox ? "xbox_button_view" : nintendo ? "switch_button_minus" : kind == 3 || kind == 2 ? "@touchpad" : "playstation3_button_select";
        case bStart: return xbox ? "xbox_button_menu" : nintendo ? "switch_button_plus" : kind == 3 ? "playstation5_button_options"
                          : kind == 2 ? "playstation4_button_options" : "playstation3_button_start";
        case bL3: return xbox ? "xbox_stick_l_press" : nintendo ? "switch_stick_l_press" : "playstation_stick_l_press";
        case bR3: return xbox ? "xbox_stick_r_press" : nintendo ? "switch_stick_r_press" : "playstation_stick_r_press";
        case bUp: case bRight: case bDown: case bLeft:
            quarter = bit - bUp;
            return xbox ? "xbox_dpad_up" : nintendo ? "switch_dpad_up" : "playstation_dpad_up";
        default: return {};
        }
    }

    // Draws one cell for the state; false = leave the game's own glyph.
    bool drawCell(Graphics &g, const Cell &c, const State &s)
    {
        const float pad = 0.04f;
        const float top = c.y0 + c.clearTop, w = (c.x1 - c.x0) * kScale, h = (c.y1 - c.clearBottom - top) * kScale;
        const Gdiplus::RectF r(c.x0 * kScale + w * pad, top * kScale + h * pad, w * (1.0f - 2 * pad), h * (1.0f - 2 * pad));
        const bool xbox = s.kind == 1 || s.kind == 5, nintendo = s.kind == 4;
        if (s.mode == 1)
        {
            if (c.button == bStickMove || c.button == bStickAim)
            {
                const bool left = (c.button == bStickMove) != s.swapped;
                const std::string side = left ? "_stick_l" : "_stick_r";
                return drawGlyph(g, (xbox ? "xbox" : nintendo ? "switch" : "playstation") + side, r);
            }
            int bit = c.button;
            if (c.action != aNone && !s.config)
            {
                const uint16_t bits = ps2tkGamePadBitsFor(c.action);
                if (bits & (1u << c.button))
                    bit = c.button; // still on its own button
                else if (bits != 0u)
                    for (int b = 0; b < 16; ++b)
                        if (bits & (1u << b))
                        {
                            bit = b;
                            break;
                        }
            }
            int quarter = 0;
            const std::string name = padGlyph(s.kind, bit, quarter);
            if (name == "@touchpad")
            {
                drawTouchpad(g, r, s.kind == 3);
                return true;
            }
            return !name.empty() && drawGlyph(g, name, r, quarter);
        }
        // Keyboard and mouse.
        if (c.button == bStickAim)
            return drawGlyph(g, "mouse_move", r);
        if (c.button == bStickMove)
        {
            // The four move keys as small caps, W above A S D.
            int vk[4] = {};
            const int actions[4] = {aForward, aLeft, aBack, aRight};
            for (int i = 0; i < 4; ++i)
            {
                int k[4] = {};
                vk[i] = ps2tkGameKeysFor(actions[i], k, 4) > 0 ? k[0] : 0;
                if (!vk[i])
                    return false;
            }
            const float kw = std::min(r.Width / 3.0f, r.Height / 2.0f), gap = kw * 0.06f;
            const float ox = r.X + (r.Width - kw * 3.0f) * 0.5f, oy = r.Y + (r.Height - kw * 2.0f) * 0.5f;
            drawKeyCap(g, Gdiplus::RectF(ox + kw + gap, oy + gap, kw - 2 * gap, kw - 2 * gap), keyName(vk[0]));
            for (int i = 1; i < 4; ++i)
                drawKeyCap(g, Gdiplus::RectF(ox + kw * (i - 1) + gap, oy + kw + gap, kw - 2 * gap, kw - 2 * gap), keyName(vk[i]));
            return true;
        }
        // Stop 62: in the game's Config a cell stands for its button, so its key is that of the action the button is
        // bound to now (playtest 4: forcing controller glyphs there left the keyboard without key caps; before that a
        // cell's default action gave a key cap that did not match the row once rebound).
        // The Config's page arrows use the L2 / R2 cells too (as do the rows bound to them): there, the keys that turn
        // its pages in the game's own keyboard table (menu actions 07 / 08: Shift+Tab back, Tab on). Playtest 9: the
        // arrow keys move within a page, so their caps there did not do what they showed.
        if (s.config && (c.button == bL2 || c.button == bR2))
        {
            drawKeyCap(g, r, c.button == bL2 ? L"Shift+Tab" : L"Tab");
            return true;
        }
        const int action = s.config && c.button < 16 ? ps2tkGamePadAction(c.button) : c.action;
        if (action == aNone)
            return false;
        // A mouse button first (Shoot on the left button rather than Enter), then the first key.
        static const struct { int bits; const char *name; } kMouse[] = {
            {1, "mouse_left"}, {2, "mouse_right"}, {4, "mouse_scroll"}, {0x40, "mouse_scroll_vertical"}, {0x80, "mouse_scroll_vertical"}};
        for (const auto &m : kMouse)
            if (ps2tkGameMouseAction(m.bits) == action)
                return drawGlyph(g, m.name, r);
        int k[4] = {};
        if (ps2tkGameKeysFor(action, k, 4) <= 0)
            return s.config; // in the Config an empty cell: no key (playtest 5: the game's old D-pad showed instead)
        if (k[0] == VK_F11 || k[0] == VK_F12) // the mouse's side buttons reach the game as F11 / F12 (stop 52)
            return drawGlyph(g, "mouse_side", r);
        drawKeyCap(g, r, keyName(k[0]));
        return true;
    }

    using PromptFn = void(__cdecl *)(uint64_t, const uint32_t *, uint32_t, uint32_t, const float *, uint32_t);

    void build(const State &s, PromptFn send)
    {
        // What every cell would show; nothing to do when that is what the GS has already.
        static std::string sentKey = "-";
        std::string key = std::to_string(s.mode) + "|";
        if (s.mode != 0)
        {
            Bitmap probe(1, 1, PixelFormat32bppARGB);
            Graphics g(&probe);
            g_describe = &key;
            for (const PromptTexture &t : kTextures)
                for (size_t i = 0; i < t.count; ++i)
                {
                    key += "|";
                    drawCell(g, t.cells[i], s);
                }
            g_describe = nullptr;
        }
        if (key == sentKey)
            return;
        sentKey = key;
        if (s.mode == 0)
        {
            for (const PromptTexture &t : kTextures)
                send(t.hash, nullptr, 0u, 0u, nullptr, 0u);
            std::fprintf(stderr, "[prompts] the game's own glyphs\n");
            return;
        }
        size_t total = 0;
        for (const PromptTexture &t : kTextures)
        {
            const int overW = static_cast<int>(t.width * kScale), overH = static_cast<int>(t.height * kScale);
            Bitmap overlay(overW, overH, PixelFormat32bppARGB);
            std::vector<float> cells;
            {
                Graphics g(&overlay);
                g.Clear(Gdiplus::Color(0, 0, 0, 0));
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
                for (size_t i = 0; i < t.count; ++i)
                {
                    const Cell &c = t.cells[i];
                    if (drawCell(g, c, s))
                        cells.insert(cells.end(), {c.x0, c.y0, c.x1, c.y1, c.x0 * kScale, c.y0 * kScale, c.x1 * kScale, c.y1 * kScale});
                }
            }
            // PS2TK_PROMPTS_DUMP=<folder> (tests): each overlay as prompts_<texture hash>_<mode>_<kind>.png.
            if (const char *dir = std::getenv("PS2TK_PROMPTS_DUMP"); dir && *dir)
            {
                UINT count = 0, bytes = 0;
                Gdiplus::GetImageEncodersSize(&count, &bytes);
                std::vector<uint8_t> buffer(bytes);
                auto *codecs = reinterpret_cast<Gdiplus::ImageCodecInfo *>(buffer.data());
                if (bytes && Gdiplus::GetImageEncoders(count, bytes, codecs) == Gdiplus::Ok)
                    for (UINT i = 0; i < count; ++i)
                        if (!std::wcscmp(codecs[i].MimeType, L"image/png"))
                        {
                            wchar_t name[64];
                            std::swprintf(name, 64, L"\\prompts_%016llx_%d_%d.png", static_cast<unsigned long long>(t.hash), s.mode, s.kind);
                            const std::string d(dir);
                            const std::wstring path = std::wstring(d.begin(), d.end()) + name;
                            overlay.Save(path.c_str(), &codecs[i].Clsid, nullptr);
                        }
            }
            // PS2 colours: R in the low byte, alpha 0x80 = solid.
            std::vector<uint32_t> rgba(static_cast<size_t>(overW) * overH);
            Gdiplus::BitmapData data{};
            Gdiplus::Rect all(0, 0, overW, overH);
            if (overlay.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
                continue;
            for (int y = 0; y < overH; ++y)
            {
                const uint32_t *row = reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(data.Scan0) + y * data.Stride);
                uint32_t *out = &rgba[static_cast<size_t>(y) * overW];
                for (int x = 0; x < overW; ++x)
                {
                    const uint32_t p = row[x], a = p >> 24;
                    out[x] = ((p >> 16) & 0xFFu) | (p & 0xFF00u) | ((p & 0xFFu) << 16) | (((a * 128u + 127u) / 255u) << 24);
                }
            }
            overlay.UnlockBits(&data);
            if (cells.empty())
                send(t.hash, nullptr, 0u, 0u, nullptr, 0u);
            else
                send(t.hash, rgba.data(), static_cast<uint32_t>(overW), static_cast<uint32_t>(overH), cells.data(),
                     static_cast<uint32_t>(cells.size() / 8u));
            total += cells.size() / 8u;
        }
        static const char *const kKinds[] = {"none", "Xbox", "DualShock", "DualSense", "Switch", "other"};
        std::fprintf(stderr, "[prompts] %s glyphs, %zu cells\n", s.mode == 2 ? "keyboard and mouse" : kKinds[s.kind % 6], total);
    }

    struct Worker
    {
        std::atomic<bool> busy{false};
        State sent;
        bool haveSent = false;
        int64_t lastCheck = 0;
    } g_worker;
}

// The main (window) thread, every host frame (dod_pcsx2_gs.cpp hostTick): four times a second, which device is in use
// and whether the bindings changed; a change draws the cells again on a short-lived thread.
void ps2tkPromptsTick()
{
    // PS2TK_PROMPTS=off keeps the game's glyphs; xbox / dualshock / dualsense / switch / keys (tests) force a set.
    static const char *forced = std::getenv("PS2TK_PROMPTS");
    static const bool off = forced && (!std::strcmp(forced, "off") || !std::strcmp(forced, "0"));
    static const int forcedMode = !forced ? 0 : !std::strcmp(forced, "keys") ? 2 : !std::strcmp(forced, "xbox") ? 11
                                : !std::strcmp(forced, "dualshock") ? 12 : !std::strcmp(forced, "dualsense") ? 13
                                : !std::strcmp(forced, "switch") ? 14 : 0;
    static PromptFn send = [] {
        HMODULE m = GetModuleHandleA("pcsx2gs.dll");
        return m ? reinterpret_cast<PromptFn>(GetProcAddress(m, "pcsx2gs_doc_prompt_texture")) : nullptr;
    }();
    if (off || !send)
        return;
    const int64_t now = ps2tkInputNowMs();
    const bool movie = g_ps2tkMovieId.load(std::memory_order_relaxed) >= 0;
    // Stop 61: over a movie the game may not read the keyboard (its USB report is what marks it used), so a key
    // pressed with the game in front counts here (playtest 6: the movie's "skip" kept the pad's glyph after a key).
    // Mouse buttons, F8 (frame capture) and F9 (the metrics box) do not.
    if (movie)
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid == GetCurrentProcessId())
            for (int vk = 0x08; vk <= 0xFE; ++vk)
                if (vk != VK_F7 && vk != VK_F8 && vk != VK_F9 && (GetAsyncKeyState(vk) & 0x8000))
                {
                    g_ps2tkKbmInputMs.store(now, std::memory_order_relaxed);
                    break;
                }
    }
    if (g_worker.busy.load() || now - g_worker.lastCheck < 250)
        return;
    g_worker.lastCheck = now;

    // Not while a movie plays: asking for the controller's name polls the controllers (GLFW), and doing that on this
    // thread at a movie's start left the movie's fields presented ~60 ms late for the rest of it (the picture bounced;
    // playtest 2, then 4 of 5 test runs). The kind is asked every 2 s outside movies; over a movie the last kind is
    // kept and the prompts still follow the last device used (stop 61).
    static int kind = 0;
    static int64_t kindAt = -100000;
    if (!movie && now - kindAt >= 2000)
    {
        kind = ps2tkMenuPadKind(nullptr, 0);
        kindAt = now;
    }
    State s;
    s.kind = kind;
    const bool kbm = ps2tkKbmActive();
    const bool keysLast = g_ps2tkKbmInputMs.load() > g_ps2tkPadInputMs.load();
    s.mode = kbm && (s.kind == 0 || keysLast) ? 2 : (s.kind != 0 ? 1 : 0);
    if (forcedMode == 2)
        s.mode = 2;
    else if (forcedMode > 10)
        s.mode = 1, s.kind = forcedMode - 10;
    s.swapped = ps2tkSticksSwapped();
    s.config = ps2tkGameConfigOpen();
    s.stamp = s.mode == 0 ? 0u : ps2tkGameControlsStamp();
    if (s.mode == 0)
        s.kind = 0;
    if (g_worker.haveSent && s == g_worker.sent)
        return;
    g_worker.sent = s;
    g_worker.haveSent = true;
    g_worker.busy.store(true);
    std::thread([s] {
        // Low priority: never take time from the game or the GS (a movie's fields).
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
        static ULONG_PTR token = 0;
        if (!token)
        {
            Gdiplus::GdiplusStartupInput in;
            Gdiplus::GdiplusStartup(&token, &in, nullptr);
        }
        build(s, send);
        g_worker.busy.store(false);
    }).detach();
}
