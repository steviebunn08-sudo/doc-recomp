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

// PCSX2GS_PAD_* bits held on any controller, plus bit 8 = Start (closes the menu).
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
    }
    return bits;
}
