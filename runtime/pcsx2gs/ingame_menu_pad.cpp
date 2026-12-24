// Stop 49: the controller for the in-game menu (ingame_menu.cpp), read through raylib like the game's pad
// (PS2Recomp's Pad.cpp). In a file of its own because raylib.h and windows.h do not mix.
#include "raylib.h"
#include "pcsx2gs_api.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

// GLFW, inside raylib (pad_options.cpp declares its button list the same way).
extern "C" const char *glfwGetJoystickGUID(int jid);
extern "C" const char *glfwGetJoystickName(int jid);
extern "C" int glfwJoystickPresent(int jid);
extern "C" int glfwJoystickIsGamepad(int jid);
extern "C" int glfwUpdateGamepadMappings(const char *string);

// raylib closes the window on Esc unless told otherwise; Esc is Circle on the keyboard and closes the Insert menu.
void ps2tkMenuNoExitKey()
{
    SetExitKey(KEY_NULL);
}

// PCSX2GS_PAD_* bits held on any controller, plus bit 8 = Start (closes the menu) and bit 9 = Home (opens and
// closes it; GLFW reads Xbox pads through XInput, which hides it, so ingame_menu.cpp asks XInput itself too).
uint32_t ps2tkMenuPadBits()
{
    uint32_t bits = 0u;
    for (int pad = 0; pad < 4; ++pad)
    {
        if (!IsGamepadAvailable(pad))
            continue;
        const auto down = [pad](int button) { return IsGamepadButtonDown(pad, button); };
        if (down(GAMEPAD_BUTTON_LEFT_FACE_UP) || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y) < -0.6f)
            bits |= PCSX2GS_PAD_UP;
        if (down(GAMEPAD_BUTTON_LEFT_FACE_DOWN) || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y) > 0.6f)
            bits |= PCSX2GS_PAD_DOWN;
        if (down(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X) < -0.6f)
            bits |= PCSX2GS_PAD_LEFT;
        if (down(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X) > 0.6f)
            bits |= PCSX2GS_PAD_RIGHT;
        if (down(GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
            bits |= PCSX2GS_PAD_ACCEPT;
        if (down(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
            bits |= PCSX2GS_PAD_BACK;
        if (down(GAMEPAD_BUTTON_LEFT_TRIGGER_1))
            bits |= PCSX2GS_PAD_L1;
        if (down(GAMEPAD_BUTTON_RIGHT_TRIGGER_1))
            bits |= PCSX2GS_PAD_R1;
        if (down(GAMEPAD_BUTTON_MIDDLE_RIGHT))
            bits |= 1u << 8;
        if (down(GAMEPAD_BUTTON_MIDDLE)) // stop 54: the Home button (PS, Xbox, Home), which the game never reads
            bits |= 1u << 9;
    }
    return bits;
}

// Issue #4: a controller GLFW sees but has no gamepad mapping for is "available" to raylib (glfwJoystickPresent) and
// gives its name, so its glyphs show, yet glfwGetGamepadState fails for it and the game (PS2Recomp's ps2_pad.cpp,
// pad 0) reads every button and stick as at rest. raylib 5.5's GLFW list knows the DualSense on Windows only as
// 054C:0CE6 through DirectInput; a DualSense Edge (0DF2), one whose GUID Windows builds from its name (some Bluetooth
// links) or a newer Sony pad is left out. So, on the main thread every 2 s outside movies (button_prompts.cpp):
//   - once: gamecontrollerdb.txt next to the game, if there, is added (SDL_GameControllerDB lines, for any pad);
//   - a PlayStation pad (Sony's vendor id in its GUID, or a PlayStation name) without a mapping gets the DualShock 4 /
//     DualSense DirectInput layout under its own GUID;
//   - a "[pad]" line names each controller, its GUID and whether it is mapped, whenever that list changes.
namespace
{
    // The layout of GLFW's "PS4 Controller" / "PS5 Controller" Windows lines (SDL_GameControllerDB).
    constexpr const char *kPlayStationLayout =
        "a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,"
        "lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,"
        "start:b9,x:b0,y:b3,platform:Windows,";

    bool hasWord(const char *text, const char *word)
    {
        std::string lower;
        for (const char *p = text; p && *p; ++p)
            lower += static_cast<char>(*p >= 'A' && *p <= 'Z' ? *p - 'A' + 'a' : *p);
        return lower.find(word) != std::string::npos;
    }

    bool isPlayStation(const char *guid, const char *name)
    {
        // GLFW's Windows GUIDs: "03000000" + vendor (little-endian) + "0000" + product + ...; Sony is 054C.
        if (guid && std::strlen(guid) >= 12 && std::strncmp(guid + 8, "4c05", 4) == 0)
            return true;
        if (hasWord(name, "xbox"))
            return false;
        // "Wireless Controller" is the name a DualShock 4 and a DualSense give themselves.
        for (const char *w : {"dualsense", "dualshock", "playstation", "ps4", "ps5", "wireless controller"})
            if (hasWord(name, w))
                return true;
        return false;
    }

    void loadUserMappings()
    {
        const char *dir = GetApplicationDirectory();
        std::ifstream in(std::string(dir ? dir : "") + "gamecontrollerdb.txt");
        if (!in)
            return;
        std::stringstream text;
        text << in.rdbuf();
        const int ok = glfwUpdateGamepadMappings(text.str().c_str());
        std::fprintf(stderr, "[pad] gamecontrollerdb.txt next to the game %s\n", ok ? "added" : "could not be read");
    }
}

void ps2tkPadMappingsTick()
{
    static bool userLoaded = false;
    if (!userLoaded)
    {
        userLoaded = true;
        loadUserMappings();
    }
    static std::string lastReport = "-";
    std::string report;
    for (int jid = 0; jid < 4; ++jid)
    {
        if (!glfwJoystickPresent(jid))
            continue;
        const char *guid = glfwGetJoystickGUID(jid);
        const char *name = glfwGetJoystickName(jid);
        const char *how = "mapped";
        if (!glfwJoystickIsGamepad(jid))
        {
            how = "NOT mapped: its buttons and sticks do not reach the game (an SDL mapping line for it in "
                  "gamecontrollerdb.txt next to the game fixes that)";
            if (guid && *guid && isPlayStation(guid, name))
            {
                const std::string line = std::string(guid) + ",PlayStation controller," + kPlayStationLayout;
                if (glfwUpdateGamepadMappings(line.c_str()) && glfwJoystickIsGamepad(jid))
                    how = "not in GLFW's list, mapped by this port as a PlayStation pad";
            }
        }
        char buf[512];
        std::snprintf(buf, sizeof(buf), "[pad] #%d \"%s\" %s: %s%s\n", jid, name ? name : "?", guid ? guid : "?", how,
                      jid == 0 ? "" : " (the game reads #0)");
        report += buf;
    }
    if (report.empty())
        report = "[pad] no controller\n";
    if (report != lastReport)
    {
        lastReport = report;
        std::fputs(report.c_str(), stderr);
    }
}

// Stop 53: the kind of controller the game reads (pad 0, as PS2Recomp's ps2_pad.cpp), for the Controls tab's picture:
// 0 none, 1 Xbox, 2 PlayStation (DualShock), 3 DualSense, 4 Nintendo Switch, 5 another kind. name gets the name
// raylib (GLFW's controller database) gives it.
int ps2tkMenuPadKind(char *name, int size)
{
    if (name && size > 0)
        name[0] = '\0';
    if (!IsGamepadAvailable(0))
        return 0;
    const char *raw = GetGamepadName(0);
    char lower[128] = {};
    for (int i = 0; raw && raw[i] && i < 127; ++i)
        lower[i] = static_cast<char>(raw[i] >= 'A' && raw[i] <= 'Z' ? raw[i] - 'A' + 'a' : raw[i]);
    if (name && size > 0 && raw)
    {
        int i = 0;
        for (; raw[i] && i < size - 1; ++i)
            name[i] = raw[i];
        name[i] = '\0';
    }
    const auto has = [&](const char *word) {
        for (const char *p = lower; *p; ++p)
        {
            const char *a = p, *b = word;
            while (*a && *b && *a == *b)
                ++a, ++b;
            if (!*b)
                return true;
        }
        return false;
    };
    if (has("dualsense") || has("ps5"))
        return 3;
    if (has("dualshock") || has("ps4") || has("ps3") || has("playstation") || has("sony") || has("wireless controller"))
        return 2;
    if (has("switch") || has("nintendo") || has("joy-con") || has("pro controller"))
        return 4;
    if (has("xbox") || has("xinput") || has("x-box") || has("microsoft"))
        return 1;
    return 5;
}
