// Stop 55: the keyboard as a PS2 controller (Keyboard and mouse Off, no gamepad) can walk and aim. PS2Recomp's pad
// (patch 0069, ps2PadSetKeyboardMap) takes the keys; this file gives it this port's layout, chosen by the playtester:
//   W A S D left stick (walk / run), arrows right stick (camera / aim), I J K L the D-pad (I map, J / L pick / use
//   item), F L3 (reset camera), R R3 (zoom / scope); as before X / Space cross, C / Esc circle, Z / keypad 0 square,
//   V / keypad 1 triangle, Q L1, E R1, Left / Right Shift L2 / R2, Enter Start, Tab Select.
// settings.ini (next to the exe) can change any of them: key_<button>=<key>[,<key>] with the button names
// up down left right cross circle square triangle l1 r1 l2 r2 start select l3 r3 lstick_up lstick_down lstick_left
// lstick_right rstick_up rstick_down rstick_left rstick_right (as in PS2Recomp-Fixer's dod.ini, by She39), and keys
// by name (W, 5, Space, Enter, Tab, Esc, Up, LShift, RCtrl, F5, KP0, ...) or raylib key code; none = no key. This
// port's own keys (Insert, F1, F8, F9) cannot be used. Read once at start-up, before the game reads the pad.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

void ps2PadSetKeyboardMap(const int buttons[16][2], const int sticks[8][2]); // ps2_pad.cpp (patch 0069)

namespace
{
    // raylib (GLFW) key codes: letters and digits are their ASCII capitals.
    enum : int { kSpace = 32, kEsc = 256, kEnter = 257, kTab = 258, kBackspace = 259, kInsert = 260, kDelete = 261,
                 kRight = 262, kLeft = 263, kDown = 264, kUp = 265, kPgUp = 266, kPgDn = 267, kHome = 268, kEnd = 269,
                 kF1 = 290, kF8 = 297, kF9 = 298, kKp0 = 320, kLShift = 340, kLCtrl = 341, kLAlt = 342,
                 kRShift = 344, kRCtrl = 345, kRAlt = 346 };

    const char *const kNames[24] = {"up", "down", "left", "right", "cross", "circle", "square", "triangle", "l1", "r1",
                                    "l2", "r2", "start", "select", "l3", "r3", "lstick_up", "lstick_down",
                                    "lstick_left", "lstick_right", "rstick_up", "rstick_down", "rstick_left",
                                    "rstick_right"};

    int keyCode(std::string name)
    {
        for (char &c : name)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name.size() == 1 && std::isalnum(static_cast<unsigned char>(name[0])))
            return std::toupper(static_cast<unsigned char>(name[0]));
        static const struct { const char *name; int code; } kKeys[] = {
            {"none", 0}, {"space", kSpace}, {"esc", kEsc}, {"escape", kEsc}, {"enter", kEnter}, {"return", kEnter},
            {"tab", kTab}, {"backspace", kBackspace}, {"delete", kDelete}, {"right", kRight}, {"left", kLeft},
            {"down", kDown}, {"up", kUp}, {"pgup", kPgUp}, {"pgdn", kPgDn}, {"home", kHome}, {"end", kEnd},
            {"lshift", kLShift}, {"shift", kLShift}, {"rshift", kRShift}, {"lctrl", kLCtrl}, {"ctrl", kLCtrl},
            {"rctrl", kRCtrl}, {"lalt", kLAlt}, {"alt", kLAlt}, {"ralt", kRAlt}, {"altgr", kRAlt},
            {",", 44}, {"-", 45}, {".", 46}, {"/", 47}, {";", 59}, {"=", 61}, {"[", 91}, {"\\", 92}, {"]", 93},
            {"'", 39}, {"`", 96}};
        for (const auto &k : kKeys)
            if (name == k.name)
                return k.code;
        if (name.size() >= 2 && name[0] == 'f' && std::isdigit(static_cast<unsigned char>(name[1])))
        {
            const int n = std::atoi(name.c_str() + 1);
            if (n >= 1 && n <= 12)
                return kF1 + n - 1;
        }
        if (name.size() == 3 && name.rfind("kp", 0) == 0 && std::isdigit(static_cast<unsigned char>(name[2])))
            return kKp0 + (name[2] - '0');
        if (!name.empty() && std::isdigit(static_cast<unsigned char>(name[0])))
            return std::atoi(name.c_str()); // a raylib key code
        return -1;
    }

    std::string trim(const std::string &s)
    {
        const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }

    std::filesystem::path settingsFile()
    {
        wchar_t path[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        return std::filesystem::path(std::wstring(path, n)).parent_path() / "settings.ini";
    }

    struct PadKeys
    {
        PadKeys()
        {
            int keys[24][2] = {{'I', 0}, {'K', 0}, {'J', 0}, {'L', 0}, {'X', kSpace}, {'C', kEsc}, {'Z', kKp0},
                               {'V', kKp0 + 1}, {'Q', 0}, {'E', 0}, {kLShift, 0}, {kRShift, 0}, {kEnter, 0},
                               {kTab, 0}, {'F', 0}, {'R', 0},
                               {'W', 0}, {'S', 0}, {'A', 0}, {'D', 0}, {kUp, 0}, {kDown, 0}, {kLeft, 0}, {kRight, 0}};
            std::ifstream in(settingsFile());
            std::string line;
            int changed = 0;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                const size_t eq = line.find('=');
                if (line.rfind("key_", 0) != 0 || eq == std::string::npos)
                    continue;
                const std::string k = trim(line.substr(4, eq - 4)), v = line.substr(eq + 1);
                int slot = -1;
                for (int i = 0; i < 24; ++i)
                    if (k == kNames[i])
                        slot = i;
                int codes[2] = {0, 0};
                bool ok = slot >= 0;
                const size_t comma = v.find(',', 1); // a lone "," is the comma key
                const std::string parts[2] = {trim(v.substr(0, comma)), comma == std::string::npos ? "" : trim(v.substr(comma + 1))};
                for (int j = 0; j < 2 && ok; ++j)
                {
                    if (parts[j].empty())
                        continue;
                    codes[j] = keyCode(parts[j]);
                    ok = codes[j] >= 0 && codes[j] != kInsert && codes[j] != kF1 && codes[j] != kF8 && codes[j] != kF9;
                }
                if (!ok)
                {
                    std::fprintf(stderr, "[pad-keys] settings.ini: \"%s\" ignored (unknown button or key)\n", line.c_str());
                    continue;
                }
                // A key moved here leaves wherever it was, so one key never drives two things.
                for (int c : codes)
                    for (auto &other : keys)
                        for (int &o : other)
                            if (c && o == c)
                                o = 0;
                keys[slot][0] = codes[0];
                keys[slot][1] = codes[1];
                ++changed;
            }
            int buttons[16][2], sticks[8][2];
            std::memcpy(buttons, keys, sizeof(buttons));
            std::memcpy(sticks, keys[16], sizeof(sticks));
            ps2PadSetKeyboardMap(buttons, sticks);
            if (changed)
                std::fprintf(stderr, "[pad-keys] %d key setting(s) from settings.ini\n", changed);
        }
    } g_padKeys;
}
