// Stop 49: settings.ini as the in-game (Insert) menu sees it. launcher.cpp owns the file; ingame_menu.cpp shows it.
#pragma once
#include <string>
#include <vector>

struct Ps2tkMenuSettings
{
    // Changed while playing.
    bool widescreen = true;
    int osd = 0;                        // stats: 0 off, 1 compact banner, 2 detailed
    bool compact = false;               // the menu as a side panel (on) or over the whole screen (off)
    int opacity = 65;                   // how solid the menu's backgrounds are, 20..100 %
    bool saveMovies = false;            // stop 50: save each movie as it plays (movies_original), from the next movie
    int dof = 0;                        // stop 64: depth of field: 0 the game's, 1 off, 2 custom (was stop 51's remove_blur)
    int dofStrength = 50;               // stop 64: Custom's strength of the gameplay blur, 0..100 % of the game's
    bool glow = true;                   // stop 64: the game's glow around bright lights (remove_blur=2 turned it off)
    int kbm = 1;                        // stop 52: keyboard and mouse (the game's own USB support): 0 off, 1 auto
    int keyboardPicture = 0;            // stop 83: the Controls tab's keyboard: 0 auto (a laptop is detected), 1 desktop, 2 laptop
    int antiAlias = 0;                  // stop 63: 0 off, 1 FXAA, 2 supersampling 2x, 3 supersampling 2x and FXAA
    int sharpen = 0;                    // stop 63: AMD CAS sharpening strength, 0 (off) .. 100
    int fov = 735;                      // stop 64: the normal camera's field of view, tenths of a degree (735 = the game's)
    bool fovCutscenes = false;          // stop 64: the field of view also in cutscenes
    bool saveTextures = false;          // stop 65: PCSX2's texture dump into <textures folder>\dumps
    int display = 0;                    // 0 borderless fullscreen, 1 window (live since stop 66; F11 / Alt+Enter too)
    int vsync = 1;                      // stop 66: vertical sync 0 off, 1 on, 2 fast (PCSX2's mailbox)
    int volume = 100;                   // stop 66: the game's sound, 0..100 %
    bool mute = false;                  // stop 66
    bool replay = true;                 // stop 68: keep the last 5 s for bug reports (F7 / the menu save them)
    bool canSendLogs = false;           // stop 80: a launcher that can send logs started the game
    int sendLogs = 0;                   // stop 80: 0 nothing, 1 errors only, 2 when it goes wrong, 3 every session
    // At the next start.
    int screen = 0;                     // index into screens (0 = the main screen)
    int resolution = 0;                 // index into resolutions
    bool textures = true;               // the HD texture pack, when one is found or chosen
    std::vector<std::string> screens;   // labels, as the settings window lists them
    std::vector<std::string> resolutions;
    std::string texturesFolder;         // the pack in use with textures on ("" = none found)
};

Ps2tkMenuSettings ps2tkMenuSettingsLoad();
void ps2tkMenuSettingsSave(const Ps2tkMenuSettings &values);
