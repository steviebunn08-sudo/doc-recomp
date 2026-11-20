// Stop 49: the controller for the in-game menu (ingame_menu.cpp), read through raylib like the game's pad
// (PS2Recomp's Pad.cpp). In a file of its own because raylib.h and windows.h do not mix.
#include "raylib.h"
#include "pcsx2gs_api.h"

#include <cstdint>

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
