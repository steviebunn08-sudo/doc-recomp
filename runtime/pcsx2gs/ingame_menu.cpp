// Stop 49: the in-game menu, opened with Insert (titled DoC Recomp, in the look of the settings window before the
// game, launcher.cpp: maroon panels, coral headings, a gold frame on the option in hand, Windows' Segoe UI).
//
// While it is open the game is frozen: the game thread waits in its vertical blank (pcsx2gs_glue.cpp countedVsync),
// presenting the same picture with the menu over it at 60 Hz, so nothing the player presses reaches the game and its
// clocks do not move (the EE timeline re-anchors afterwards, as after a long load; the sound pauses because the
// SPU2 runs on the EE's clock). It is drawn by pcsx2gs.dll's ImGui (pcsx2gs_api.h Pcsx2GsUi, version 4 from
// patches/pcsx2gs/0005; version 5, patch 0007, adds the Controls tab's pictures).
//
// Two layouts, the "Compact mode" setting: off = over the whole screen, on = a panel at the left edge (the picture
// stays visible). Tabs: Display, Graphics, Sound, Interface, Controls. Most settings change at once (display and
// vertical sync since stop 66, widescreen, the stats box, the volume); the others are saved in settings.ini for the
// next start (screen, resolution, the HD texture pack), as the settings window would save them.
//
// Keys: Insert or Esc closes it (or Back to the game), arrows move, Left / Right change a setting, Enter / Space
// choose, Q / E (or Page Up / Page Down) switch tabs. Controller: Home (PS / Xbox / Home button, stop 54) opens it, D-pad or left
// stick, A / cross, LB / RB (L1 / R1) for tabs, B / circle, Start or Home closes. The keys that closed it are let go of before the game goes on, so Enter (Start) or Esc
// never reach the game. PS2TK_MENU=off: no menu. PS2TK_MENU_OPEN=<field>:<tab>: opens by itself (tests).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "dod_pcsx2_gs.h"
#include "pcsx2gs_api.h"
#include "../ps2tk_settings.h"
#include "../translations.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

void ps2tkWidescreenSet(bool on); // widescreen.cpp
void ps2tkDofSet(int dof, int strength, bool glow); // dod_pcsx2_gs.cpp (stops 51 and 64)
int ps2tkDof();
int ps2tkDofStrength();
bool ps2tkGlow();
void ps2tkImageSet(int antiAlias, int sharpen); // pcsx2gs_glue.cpp (stop 63)
int ps2tkAntiAlias();
bool ps2tkGpuBehind(); // pcsx2gs_glue.cpp (stop 86)
int ps2tkGsScale();
int ps2tkSharpen();
void ps2tkFovSetTenths(int tenths); // widescreen.cpp (stop 64)
int ps2tkFovTenths();
void ps2tkFovCutscenesSet(bool on);
bool ps2tkFovCutscenes();
void ps2tkKbmSetMode(int mode);      // usb_hid_host.cpp (stop 52): 0 off, 1 auto, 2 always
int ps2tkKbmMode();
bool ps2tkWidescreenActive();
void ps2tkWidescreenField();
extern std::atomic<int> g_ps2tkOsdWant;    // pcsx2gs_glue.cpp
extern std::atomic<int> g_ps2tkOsdShown;  // 0 off, 1 compact, 2 detailed
uint32_t ps2tkMenuPadBits();               // ingame_menu_pad.cpp
void ps2tkMenuNoExitKey();
extern std::atomic<bool> g_ps2tkMenuOpen;  // stall_watchdog.cpp (no stall reports while the menu holds the game)
void ps2tkLauncherForgetSettings();        // launcher.cpp: unsets the PS2TK_* it set from settings.ini
void ps2tkHdMovieSaveSet(bool on);         // hd_movies.cpp (stop 50)
bool ps2tkHdMovieSaving();
void ps2tkHdMovieCounts(int &saved, int &hd);
void ps2tkTextureDumpSet(bool on);         // pcsx2gs_glue.cpp (stop 65)
void ps2tkVsyncSet(int mode);              // pcsx2gs_glue.cpp (stop 66)
void ps2tkScreenshotRequest();             // pcsx2gs_glue.cpp (stop 66): taken at the next host frame
void ps2tkReplaySave(int how);             // bug_replay.cpp (stop 68): 1 = from this menu
void ps2tkReplaySet(bool on);
bool ps2tkReplayOn();
int ps2tkVsync();
void ps2tkVolumeSet(int percent, bool mute); // pcsx2gs_glue.cpp (stop 66)
int ps2tkVolume();
bool ps2tkMuted();
bool ps2tkTextureDumping();
std::string ps2tkTextureDumpFolder();
int ps2tkTextureDumpCount();
struct Pcsx2GsUi;
const Pcsx2GsUi *ps2tkTranslatedUi(const Pcsx2GsUi *ui); // translated_ui.cpp (stop 84): the system's language
void ps2tkDrawControlsDiagram(const Pcsx2GsUi *ui, bool kbm, bool narrow, int padKind, const char *padName,
                              bool laptop); // stop 53 (laptop: stop 83)
bool ps2tkLooksLikeLaptop();               // controls_diagram.cpp (stop 83): a battery and a touchpad
bool ps2tkPortKeyHeld(int vk);             // usb_hid_host.cpp (stop 83): a port key, or its Ctrl one
int ps2tkMenuPadKind(char *name, int size); // ingame_menu_pad.cpp (stop 53)
bool ps2tkControlsPopupOpen();             // controls_diagram.cpp (stop 56)
bool ps2tkControlsTakeChanged();
bool ps2tkGameControlsReady();             // game_controls.cpp (stop 56): the game's own settings, in its memory
bool ps2tkGameControlsTakeDirty();
int ps2tkGamePadPresetCount();
const char *ps2tkGamePadPresetName(int i);
bool ps2tkGamePadPresetSticks(int i);
void ps2tkGamePadPresetApply(int i);
int ps2tkGamePadPresetNow(bool sticksSwapped);
int ps2tkGameKbmPresetCount();
const char *ps2tkGameKbmPresetName(int i);
void ps2tkGameKbmPresetApply(int i);
int ps2tkGameKbmPresetNow();
bool ps2tkSticksSwapped();                 // pad_options.cpp (stop 56)
void ps2tkSticksSwappedSet(bool on);
bool ps2tkZoomHoldOn();
void ps2tkZoomHoldSet(bool on);
int ps2tkDeadZone(int stick);               // pad_options.cpp (stop 59): 0 left, 1 right, percent
void ps2tkDeadZoneSet(int stick, int percent);
void ps2tkPadKeysReset();                  // pad_keys.cpp
std::vector<std::string> ps2tkPadKeyLines();
void ps2tkReportRefresh();                 // bug_report.cpp (stop 70): the Report tab
std::vector<std::pair<std::string, bool>> ps2tkReportAttachments();
void ps2tkReportAttachSet(int i, bool on);
bool ps2tkReportHasReplay();
bool ps2tkReportStart(const std::string &description);
int ps2tkReportStatus(std::string &text);
void ps2tkReportOpenFolder();
bool ps2tkReportHasPictures();               // bug_report.cpp (stop 72): sending the report
void ps2tkReportOnGitHub();
bool ps2tkReportCopyPictures();
int ps2tkReportSent();

namespace
{
    enum Tab { kTabDisplay, kTabGraphics, kTabSound, kTabInterface, kTabControls, kTabReport, kTabCount };
    const char *const kTabNames[kTabCount] = {"Display", "Graphics", "Sound", "Interface", "Controls", "Report"};

    std::mutex g_mutex; // the state below, shared by the game thread (keys, saving) and the GS thread (drawing)
    Ps2tkMenuSettings g_values;
    Ps2tkMenuSettings g_atStart; // what this run started with: a difference means "restart to apply"
    bool g_haveStart = false;
    int g_tab = kTabDisplay;
    int g_tabRequest = -1;       // a tab switched with keys: selected at the next frame
    int g_focusRow = -1;         // this row of the open tab takes the keyboard focus at the next frame (-1 none)
    int g_row = 0;               // rows drawn so far in this frame's tab
    bool g_quitArmed = false;    // Quit pressed once: the next press quits
    bool g_quitRequest = false;
    bool g_layoutChanged = false;
    bool g_restartArmed = false;
    bool g_restartRequest = false;

    // Restart: the same exe and command line again, reading settings.ini afresh (the settings this run took from it
    // are unset first; ones given from outside stay), straight into the game (no settings window).
    void startAgain()
    {
        ps2tkLauncherForgetSettings();
        SetEnvironmentVariableW(L"PS2TK_LAUNCHER", L"off");
        // The new one waits for this one to close (launcher.cpp), so the two never share the screen or the card.
        SetEnvironmentVariableW(L"PS2TK_WAIT_PID", std::to_wstring(GetCurrentProcessId()).c_str());
        wchar_t exe[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
        std::wstring dir(exe, n);
        dir = dir.substr(0, dir.find_last_of(L"\\/"));
        std::wstring cmd = GetCommandLineW();
        // Stop 80: started by a launcher that waits for the game's end (to send its log, if the player chose that): the
        // next run gets a launcher too.
        const std::wstring launcher = dir + L"\\DoC Recomp.exe";
        wchar_t logs[4] = L"";
        std::wstring exeToRun(exe, n);
        if (GetEnvironmentVariableW(L"DOC_LOGS", logs, 4) == 1 && logs[0] == L'1' &&
            GetFileAttributesW(launcher.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            exeToRun = launcher;
            cmd = L"\"" + launcher + L"\" --run-game";
        }
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(exeToRun.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi))
        {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            std::fprintf(stderr, "[menu] restarting\n");
        }
        else
            std::fprintf(stderr, "[menu] restart failed (error %lu)\n", GetLastError());
    }
    bool g_dirty = false;        // settings.ini to be written (by the game thread)
    int g_moviesSaved = 0, g_moviesHd = 0; // stop 50: counted when the menu opens
    int g_texturesSaved = 0;               // stop 65: files in the dumps folder, counted when the menu opens
    bool g_closeRequest = false; // "Back to the game"
    // Stop 70: the Report tab. The description stays typed across openings of the menu until a report is saved.
    char g_description[6000] = {};
    bool g_typing = false;       // the text box has the keyboard (its keys are not the menu's)
    bool g_emptyWarned = false;  // "Add a few words?" shown once for an empty box

    // The live settings, applied as they change.
    void applyLive(const Ps2tkMenuSettings &v)
    {
        ps2tkWidescreenSet(v.widescreen);
        g_ps2tkOsdWant.store(v.osd);
        ps2tkHdMovieSaveSet(v.saveMovies);
        ps2tkTextureDumpSet(v.saveTextures);
        ps2tkDofSet(v.dof, v.dofStrength, v.glow);
        if (v.antiAlias != ps2tkAntiAlias() || v.sharpen != ps2tkSharpen())
            ps2tkImageSet(v.antiAlias, v.sharpen);
        ps2tkFovSetTenths(v.fov);
        ps2tkFovCutscenesSet(v.fovCutscenes);
        if ((v.kbm != 0) != (ps2tkKbmMode() != 0))
            ps2tkKbmSetMode(v.kbm);
        // Stop 66: display (here 0 borderless, 1 window; the bridge's 0 is the window), vertical sync, sound.
        if ((v.display == 1) != (dodpcsx2::displayMode() == 0))
            dodpcsx2::switchDisplay(v.display == 1 ? 0 : 1);
        ps2tkVsyncSet(v.vsync);
        if (v.volume != ps2tkVolume() || v.mute != ps2tkMuted())
            ps2tkVolumeSet(v.volume, v.mute);
        ps2tkReplaySet(v.replay); // stop 68
    }

    bool restartPending(const Ps2tkMenuSettings &v)
    {
        return v.screen != g_atStart.screen || v.resolution != g_atStart.resolution || v.textures != g_atStart.textures;
    }

    // The option in hand (keyboard focus or mouse) and its help: shown in the help column (full screen) or as a
    // tooltip beside the panel (compact). Buttons are drawn after the column, so theirs shows from the next frame.
    std::string g_helpTitle, g_helpText;
    int g_padKind = 0;        // stop 53: the controller plugged in (ps2tkMenuPadKind), for the Controls tab
    char g_padName[96] = {};
    std::string g_buttonTitle, g_buttonHelp;
    bool g_compactNow = false;

    void inHand(const Pcsx2GsUi *ui, const char *title, const char *help)
    {
        if (!ui->item_in_hand())
            return;
        g_helpTitle = title;
        g_helpText = help;
        if (g_compactNow)
            ui->help_tooltip(help);
    }

    // One selector bound to an int; marks the settings dirty when it changes.
    bool choose(const Pcsx2GsUi *ui, const char *label, int &value, const char *const *items, int count, const char *help)
    {
        if (g_focusRow == g_row++)
        {
            ui->focus_next();
            g_focusRow = -1;
        }
        const bool changed = ui->selector(label, &value, items, count) != 0;
        inHand(ui, label, help);
        if (changed)
            g_dirty = true;
        return changed;
    }
    bool chooseBool(const Pcsx2GsUi *ui, const char *label, bool &value, const char *off, const char *on, const char *help)
    {
        const char *const items[2] = {off, on};
        int v = value ? 1 : 0;
        if (!choose(ui, label, v, items, 2, help))
            return false;
        value = v != 0;
        return true;
    }
    void restartNote(const Pcsx2GsUi *ui, bool changed)
    {
        if (changed)
            ui->text_colored(0xFF546CDEu, "Saved. Restart the game to apply this."); // coral (R in the low byte)
    }

    const char *const kHelpDisplay =
        "Borderless fullscreen covers the whole screen without changing its mode, so switching to other windows is "
        "quick. Window shows the game in a normal window.\n\nAlt+Enter switches between the two while you play. "
        "Changes at once, and the next start opens the same way.";
    const char *const kHelpVsync =
        "Vertical sync shows each picture when the screen is ready for it, so the picture never tears.\n\nOn: no "
        "tearing (as before). Off: the least delay between your hands and the picture, but a line can tear across it "
        "when the camera turns. Fast: no tearing with less delay than On (PCSX2's \"mailbox\"), if your screen and "
        "graphics card allow it; else it acts like On.\n\nThe game runs at its own speed whatever you choose. Changes "
        "at once.";
    const char *const kHelpReplay =
        "Keeps the last 5 seconds of pictures in memory (small ones, about 10 MB), so when something goes wrong you "
        "can save what led up to it: press F7 while you play, or \"Save the last 5 seconds\" below. It also records "
        "2 seconds more, then writes the pictures into the \"reports\" folder next to the game.\n\nThe pictures "
        "are the game's own art: never put them in a public post. The developer asks for them if they are needed. Changes at once.";
    const char *const kHelpVolume =
        "How loud the whole game is: music, voices, effects and movies. 100% is the game's own level.\n\nThe sound "
        "pauses while this menu is open, so you hear the change when you go back to the game.";
    const char *const kHelpMute =
        "On: no sound at all; the volume below is kept for when you turn it off again.\n\nChanges at once.";
    const char *const kHelpScreen =
        "The screen the game is shown on, for example a TV next to your monitor. Screens are listed by the names "
        "Windows gives them.\n\nTakes effect when you next start the game.";
    const char *const kHelpResolution =
        "How sharp the picture is. Fit the screen draws at your screen's own resolution. 1080p, 1440p and 4K draw at "
        "that size (a size larger than your screen is scaled down to it). Native is the PS2's own 640x448, scaled up, "
        "for the original look.\n\nHigher resolutions need a faster graphics card. Takes effect when you next start "
        "the game.";
    const char *const kHelpWidescreen =
        "On: a wider 16:9 view of the world, nothing stretched (from Gabominated's PCSX2 widescreen patch). The HUD "
        "and menus are drawn by the game for 4:3, so they come out a little wider. Movies stay 4:3.\n\nOff: the "
        "original 4:3 picture.\n\nChanges at once.";
    const char *const kHelpTextures =
        "Replaces the game's textures with a high-definition texture pack in PCSX2's format, if you have one. Put it "
        "in a \"textures\" folder next to the game, or choose it in the settings window before the game.\n\nTakes "
        "effect when you next start the game.";
    const char *const kHelpSaveMovies =
        "On: each movie is saved from your disc as it plays, to the \"movies_original\" folder next to the game "
        "(lossless, about 400 MB a minute). A skipped movie is saved up to the skip; watching it to the end later "
        "replaces it.\n\nUpscale the saved movies with the Upscale button in the settings window before the game (or "
        "any video upscaler) and the game plays the HD versions from \"movies_hd\" in their place.\n\nChanges from "
        "the next movie.";
    const char *const kHelpSaveTextures =
        "On: every texture the game draws is saved once, at its original size, as a PNG in the \"dumps\" folder shown "
        "below (PCSX2's own texture dump, with PCSX2's file names). Only what you see is saved, so play through the "
        "parts you want sharper. With an HD texture pack on, only the textures the pack lacks are saved.\n\n"
        "Upscale them with a tool such as Upscayl or chaiNNer, keep each file's name, and put the results in the "
        "\"replacements\" folder beside \"dumps\": the game then draws them in place of its own (HD textures on, "
        "from the next start).\n\nChanges at once.";
    const char *const kHelpDof =
        "The game's own depth of field: the blur that softens distant things in play and what is out of focus in the "
        "in-engine cutscenes.\n\nOriginal: as on the PS2. Off: no blur, a sharper picture (the blur also hid some of the "
        "PS2's rough edges in the distance). Custom: the blur in play at the strength below, 0 to 100% of the game's; "
        "cutscenes keep the game's own blur (it is set per pixel there, which cannot be scaled).\n\nChanges at once.";
    const char *const kHelpDofStrength =
        "How strong the blur in play is with Depth of field on Custom: 100% is the game's own, 0% none. Cutscenes keep "
        "the game's. Changes at once.";
    const char *const kHelpGlow =
        "The game's soft glow around bright lights and shiny things.\n\nOn: as on the PS2. Off: a plainer, sharper "
        "picture. Changes at once.";
    const char *const kHelpAntiAlias =
        "Smooths the jagged edges of 3D objects.\n\nFXAA: a quick filter over the finished picture; edges are smoother "
        "but the picture gets a little soft. Supersampling 2x: the game is drawn at twice the resolution and shrunk to "
        "your screen, the cleanest edges, but it needs a much faster graphics card. Both: supersampling with FXAA on "
        "top.\n\nPCSX2's own FXAA and supersampling. Changes at once (supersampling takes a moment).";
    const char *const kHelpSharpen =
        "Sharpens the finished picture with AMD FidelityFX CAS (contrast adaptive sharpening, as in PCSX2), the "
        "sharpening that AMD's FSR builds on. Good with FXAA or the game's soft look; too strong brings out the PS2's "
        "rough textures.\n\nChanges at once.";
    const char *const kHelpFov =
        "How much of the world the normal camera shows, as its angle. 73.5 degrees is the game's own view; higher "
        "shows more around Vincent, lower brings the view in closer.\n\nAiming, the sniper scope and the game's "
        "special cameras keep their own zoom. Works with widescreen on or off. Changes at once.";
    const char *const kHelpFovCutscenes =
        "Off: cutscenes keep the game's own view, as they were framed by hand (a wider view can show the edges of "
        "the sets).\n\nOn: the field of view above is used in cutscenes too. Changes at once.";
    const char *const kHelpStats =
        "Speed numbers at the top of the screen. Compact: frames per second, frame time, CPU use and sound gaps. "
        "Detailed adds a second row of numbers for testing.\n\nF1 switches between off, compact and detailed while "
        "you play. Changes at once.";
    const char *const kHelpCompact =
        "On: this menu is a panel at the left, so you can watch the game change while you try settings. Off: it "
        "covers the whole screen, with help beside each option.\n\nChanges at once.";
    const char *const kHelpOpacity =
        "How solid this menu's backgrounds are: lower lets more of the game show through, 100% is solid. The text "
        "stays solid.\n\nLeft / Right or drag. Changes at once.";
    const char *const kHelpPicture =
        "Which keyboard the pictures below show: a desktop one, or a laptop one (no number pad, the Fn key, a "
        "trackpad). Auto picks the laptop when this PC has a battery and a touchpad.\n\nOn a laptop, Ctrl+M opens this "
        "menu (for keyboards without Insert) and Ctrl with 1, 7, 8 or 0 stands for F1, F7, F8 and F10.";
    const char *const kHelpControls =
        "The keyboard works as a PS2 controller; any Xbox, PlayStation or other controller works as the PS2 pad.\n\n"
        "With Keyboard and mouse on Auto, the game's own keys and mouse buttons are set in its Options > Config. "
        "The pictures follow the controller plugged in.\n\nComing later: the game's own button prompts in the glyphs of "
        "the controller or keyboard you are using.";

    void drawDisplay(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        static const char *const displays[] = {"Borderless fullscreen", "Window"};
        if (choose(ui, "Display", v.display, displays, 2, kHelpDisplay))
            applyLive(v);
        ui->spacing();
        static const char *const vsyncs[] = {"Off (least delay, may tear)", "On (no tearing)", "Fast (no tearing, less delay)"};
        v.vsync = std::clamp(v.vsync, 0, 2);
        if (choose(ui, "Vertical sync", v.vsync, vsyncs, 3, kHelpVsync))
            applyLive(v);
        ui->spacing();
        std::vector<const char *> screens;
        for (const std::string &s : v.screens)
            screens.push_back(s.c_str());
        choose(ui, "Screen", v.screen, screens.data(), static_cast<int>(screens.size()), kHelpScreen);
        restartNote(ui, v.screen != g_atStart.screen);
        ui->spacing();
        std::vector<const char *> res;
        for (const std::string &s : v.resolutions)
            res.push_back(s.c_str());
        choose(ui, "Resolution", v.resolution, res.data(), static_cast<int>(res.size()), kHelpResolution);
        restartNote(ui, v.resolution != g_atStart.resolution);
    }

    void drawGraphics(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        if (chooseBool(ui, "Widescreen", v.widescreen, "Off (4:3, the original)", "On (16:9, wider view)", kHelpWidescreen))
            applyLive(v);
        ui->spacing();
        chooseBool(ui, "HD textures", v.textures, "Off (the game's own)", "On", kHelpTextures);
        restartNote(ui, v.textures != g_atStart.textures);
        if (v.textures)
        {
            const std::string where = v.texturesFolder.empty()
                                          ? std::string("No pack found: put one in a \"textures\" folder next to the game.")
                                          : ps2tkTr("Pack: ") + v.texturesFolder;
            ui->note(where.c_str());
        }
        ui->spacing();
        if (chooseBool(ui, "Save movies as they play", v.saveMovies, "Off", "On", kHelpSaveMovies))
            applyLive(v);
        {
            char line[160];
            std::snprintf(line, sizeof(line), ps2tkTr(g_moviesSaved == 1 ? "%d movie saved, %d with an HD version."
                                                                         : "%d movies saved, %d with an HD version."),
                          g_moviesSaved, g_moviesHd);
            ui->note(line);
        }
        ui->spacing();
        if (chooseBool(ui, "Save textures", v.saveTextures, "Off", "On", kHelpSaveTextures))
            applyLive(v);
        {
            const std::string where = std::to_string(g_texturesSaved) +
                                      ps2tkTr(g_texturesSaved == 1 ? " texture in " : " textures in ") + ps2tkTextureDumpFolder();
            ui->note(where.c_str());
        }
        ui->spacing();
        static const char *const dof[] = {"Original (the game's own)", "Off (no blur)", "Custom (choose the strength)"};
        v.dof = std::clamp(v.dof, 0, 2);
        if (choose(ui, "Depth of field", v.dof, dof, 3, kHelpDof))
            applyLive(v);
        // Stop 66: shown greyed, with the reason, when it does nothing (as in Rogue Galaxy Recompiled's menus).
        {
            const bool custom = v.dof == 2;
            ui->begin_disabled(custom ? 0 : 1);
            if (g_focusRow == g_row++)
            {
                ui->focus_next();
                g_focusRow = -1;
            }
            int strength = std::clamp(v.dofStrength, 0, 100) / 5;
            char strengthLabel[32];
            std::snprintf(strengthLabel, sizeof(strengthLabel), "%d%%%%%s", strength * 5,
                          ps2tkTr(strength == 20 ? " (the game's)" : strength == 0 ? " (none)" : ""));
            if (ui->slider("Blur strength", &strength, 0, 20, 1, strengthLabel))
            {
                v.dofStrength = strength * 5;
                g_dirty = true;
                applyLive(v);
            }
            inHand(ui, "Blur strength", kHelpDofStrength);
            ui->end_disabled();
            if (!custom)
                ui->note("Needs Depth of field on Custom.");
        }
        if (chooseBool(ui, "Glow", v.glow, "Off", "On (the game's own)", kHelpGlow))
            applyLive(v);
        ui->spacing();
        static const char *const aa[] = {"Off", "FXAA", "Supersampling 2x", "Supersampling 2x and FXAA"};
        v.antiAlias = std::clamp(v.antiAlias, 0, 3);
        if (choose(ui, "Anti-aliasing", v.antiAlias, aa, 4, kHelpAntiAlias))
            applyLive(v);
        // Stop 86: what supersampling costs, and a warning while the graphics card falls behind (players' logs).
        if (v.antiAlias >= 2)
        {
            char line[200];
            std::snprintf(line, sizeof(line),
                          ps2tkTr("Draws at GS scale %d, twice the work of the same resolution without it: needs about "
                                  "an RTX 4070 or RX 7800 XT."),
                          ps2tkGsScale());
            ui->note(line);
        }
        if (ps2tkGpuBehind())
            ui->note(v.antiAlias >= 2 ? "The graphics card is falling behind: FXAA or Off is lighter."
                                      : "The graphics card is falling behind: a lower Resolution in the settings window "
                                        "is lighter.");
        ui->spacing();
        static const int sharpLevels[] = {0, 25, 50, 75, 100};
        static const char *const sharp[] = {"Off", "Light (25%)", "Medium (50%)", "Strong (75%)", "Strongest (100%)"};
        int sharpNow = 0;
        for (int i = 1; i < 5; ++i)
            if (std::abs(sharpLevels[i] - v.sharpen) < std::abs(sharpLevels[sharpNow] - v.sharpen))
                sharpNow = i;
        if (choose(ui, "Sharpening", sharpNow, sharp, 5, kHelpSharpen))
        {
            v.sharpen = sharpLevels[sharpNow];
            applyLive(v);
        }
        ui->spacing();
        if (g_focusRow == g_row++)
        {
            ui->focus_next();
            g_focusRow = -1;
        }
        // Half degrees, so the game's 73.5 is on the slider; the label is written out (no number for ImGui to print).
        int half = (std::clamp(v.fov, 590, 1030) + 2) / 5;
        char fovLabel[64];
        std::snprintf(fovLabel, sizeof(fovLabel), half % 2 ? "%.1f" "\xC2\xB0" "%s" : "%.0f" "\xC2\xB0" "%s", half / 2.0,
                      half * 5 == 735 ? ps2tkTr(" (the game's own)") : "");
        if (ui->slider("Field of view", &half, 118, 206, 1, fovLabel))
        {
            v.fov = half * 5;
            g_dirty = true;
            applyLive(v);
        }
        inHand(ui, "Field of view", kHelpFov);
        ui->spacing();
        const bool fovOwn = v.fov == 735; // stop 66: the switch does nothing at the game's own view
        ui->begin_disabled(fovOwn ? 1 : 0);
        if (chooseBool(ui, "Field of view in cutscenes", v.fovCutscenes, "Off (the game's own view)", "On", kHelpFovCutscenes))
            applyLive(v);
        ui->end_disabled();
        if (fovOwn)
            ui->note("Does nothing at the game's own 73.5" "\xC2\xB0" ": choose another field of view first.");
    }

    void drawSound(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        // Mute first: the tab opens with the focus on its first row, and a slider given the focus that way turns into a
        // text box (ImGui), so Left / Right would not move it.
        if (chooseBool(ui, "Mute", v.mute, "Off", "On (no sound)", kHelpMute))
            applyLive(v);
        ui->spacing();
        if (g_focusRow == g_row++)
        {
            ui->focus_next();
            g_focusRow = -1;
        }
        ui->begin_disabled(v.mute ? 1 : 0); // stop 66: greyed while muted
        int step = std::clamp(v.volume, 0, 100) / 5;
        char volumeLabel[40];
        std::snprintf(volumeLabel, sizeof(volumeLabel), "%d%%%%%s", step * 5,
                      ps2tkTr(step == 20 ? " (full)" : step == 0 ? " (silent)" : ""));
        if (ui->slider("Volume", &step, 0, 20, 1, volumeLabel))
        {
            v.volume = step * 5;
            g_dirty = true;
            applyLive(v);
        }
        inHand(ui, "Volume", kHelpVolume);
        ui->end_disabled();
        if (v.mute)
            ui->note("Muted: turn Mute off to hear the game.");
    }

    void drawInterface(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        static const char *const stats[] = {"Off", "Compact", "Detailed"};
        if (choose(ui, "Stats", v.osd, stats, 3, kHelpStats))
            applyLive(v);
        ui->spacing();
        if (chooseBool(ui, "Compact mode", v.compact, "Off (full screen)", "On (side panel)", kHelpCompact))
            g_layoutChanged = true; // the other layout opens on this tab, on this row
        ui->spacing();
        if (chooseBool(ui, "Keep a replay for bug reports", v.replay, "Off", "On (the last 5 seconds)", kHelpReplay))
            applyLive(v); // stop 68
        ui->spacing();
        if (g_focusRow == g_row++)
        {
            ui->focus_next();
            g_focusRow = -1;
        }
        if (ui->slider("Menu opacity", &v.opacity, 20, 100, 5, "%d%%"))
            g_dirty = true;
        inHand(ui, "Menu opacity", kHelpOpacity);
    }

    const char *const kHelpKbm =
        "Auto: the game's own USB keyboard and mouse support. They are plugged into the game the first time you press "
        "a key or click in the game; then the Windows pointer is hidden and kept in the window while the game is in "
        "front, so the mouse aims (Alt+Tab or this menu gives it back). Set the keys and the mouse speed in the game's "
        "own Options. The game's mouse has three buttons and the wheel, so the side buttons reach it as keys: "
        "Back = F11, Forward = F12 (map them in the game's controls by pressing them; we recommend Reload and Melee on "
        "F11 and F12, to have them on the mouse). A controller always works."
        "\n\nOff: the keyboard works as a PS2 controller (when no controller is plugged in) and the game sees no "
        "keyboard or mouse.\n\nInsert, F1 and F8 stay this port's own keys. Changes at once.";

    const char *const kHelpPadPreset =
        "A layout for the controller's buttons. Default is the game's own. Modern shooter: R2 shoots, L2 zooms, R1 "
        "switches weapon, square reloads, circle crouches, R3 melee. Southpaw: the default buttons with the sticks "
        "swapped. Swap shoot and reload: R2 shoots, R1 reloads.\n\nOr pick any button in the picture below to give it "
        "another action. Goes into the game's own settings (saved on the memory card with them). Changes at once.";
    const char *const kHelpKbmPreset =
        "A layout for the keyboard and mouse. Default is the game's own. Modern shooter: right mouse zooms, "
        "C crouches, G magic, Tab main menu, X and the wheel press reset the camera, mouse Back melee and Forward "
        "reload (R and F do nothing). Left-handed: I J K L move, keys on the right of the keyboard. Side buttons: the default with Melee "
        "on the mouse's Back button and Reload on Forward.\n\nOr pick any key or mouse button in the pictures below. Goes into the game's own settings "
        "(saved on the memory card with them). Changes at once.";
    const char *const kHelpPadKeysPreset =
        "Default puts back this port's keyboard-as-controller keys (W A S D left stick, arrows right stick, I J K L "
        "the D-pad and so on). Pick any key in the picture below to change it (kept in settings.ini).";
    const char *const kHelpSticks =
        "Swapped (southpaw): walk with the right stick and aim with the left. This port's own setting (the game has "
        "none); kept in settings.ini. Changes at once.";
    const char *const kHelpZoom =
        "Toggle (the game's own): press Zoom to look through the scope, press again to stop.\n\nHold: look through the "
        "scope while the button, key or mouse button is held; letting go stops (the port sends the game a second "
        "press). Works on whatever Zoom is set to. Kept in settings.ini. Changes at once.";
    const char *const kHelpDeadZone =
        "How far the stick moves before the game sees it, in percent of its travel. Raise it if Vincent walks or the "
        "camera drifts with the stick let go. Round (the same in every direction); past it the rest of the travel is "
        "stretched back, so full tilt still reaches the edge.\n\n0 % = none of this port's own (the game's own dead "
        "zone still applies). Stays with the stick when the sticks are swapped. Kept in settings.ini. Changes at once.";

    // Stop 56: presets, the sticks and the zoom (the pictures below change single keys and buttons).
    void drawControlPresets(const Pcsx2GsUi *ui)
    {
        const bool live = ps2tkGameControlsReady();
        const auto presetRow = [&](const char *label, int count, const char *(*name)(int), int now, const char *help) {
            // The presets, and "Custom" while the layout matches none of them.
            std::vector<const char *> items;
            for (int i = 0; i < count; ++i)
                items.push_back(name(i));
            if (now < 0)
                items.push_back("Custom");
            int value = now < 0 ? count : now;
            if (g_focusRow == g_row++)
            {
                ui->focus_next();
                g_focusRow = -1;
            }
            const bool changed = ui->selector(label, &value, items.data(), static_cast<int>(items.size())) != 0;
            inHand(ui, label, help);
            return changed && value < count ? value : -1;
        };
        {
            const int pad = presetRow("Controller layout", ps2tkGamePadPresetCount(), ps2tkGamePadPresetName,
                                      ps2tkGamePadPresetNow(ps2tkSticksSwapped()), kHelpPadPreset);
            if (pad >= 0)
            {
                ps2tkGamePadPresetApply(pad);
                ps2tkSticksSwappedSet(ps2tkGamePadPresetSticks(pad));
                g_dirty = true;
                std::fprintf(stderr, "[controls] controller layout: %s\n", ps2tkGamePadPresetName(pad));
            }
        }
        if (g_values.kbm != 0)
        {
            const int kbm = presetRow("Keyboard and mouse layout", ps2tkGameKbmPresetCount(), ps2tkGameKbmPresetName,
                                      ps2tkGameKbmPresetNow(), kHelpKbmPreset);
            if (kbm >= 0)
            {
                ps2tkGameKbmPresetApply(kbm);
                g_dirty = true;
                std::fprintf(stderr, "[controls] keyboard and mouse layout: %s\n", ps2tkGameKbmPresetName(kbm));
            }
        }
        else if (g_values.kbm == 0)
        {
            static const char *(*const name)(int) = [](int) -> const char * { return "Default"; };
            const int keys = presetRow("Keyboard layout", 1, name, ps2tkPadKeyLines().empty() ? 0 : -1, kHelpPadKeysPreset);
            if (keys == 0)
            {
                ps2tkPadKeysReset();
                g_dirty = true;
            }
        }
        bool sticks = ps2tkSticksSwapped();
        if (chooseBool(ui, "Sticks", sticks, "Normal (walk left, aim right)", "Swapped (southpaw)", kHelpSticks))
            ps2tkSticksSwappedSet(sticks);
        bool hold = ps2tkZoomHoldOn();
        if (chooseBool(ui, "Zoom / scope", hold, "Toggle (press again to stop)", "Hold (look while held)", kHelpZoom))
            ps2tkZoomHoldSet(hold);
        static const char *const kDeadZoneRows[2] = {"Left stick dead zone", "Right stick dead zone"};
        for (int stick = 0; stick < 2; ++stick)
        {
            int dz = ps2tkDeadZone(stick);
            if (ui->slider(kDeadZoneRows[stick], &dz, 0, 50, 1, "%d%%"))
            {
                ps2tkDeadZoneSet(stick, dz);
                g_dirty = true;
            }
            inHand(ui, kDeadZoneRows[stick], kHelpDeadZone);
        }
        if (!live)
            ui->note("The game has not loaded its settings yet: a layout picked now is applied as soon as it does. Single "
                     "keys and buttons can be changed in the pictures once it has (from the title screen on).");
        ui->spacing();
    }

    const char *const kHelpReport =
        "Something went wrong? Write what happened in the box, then Save the report.\n\nIt goes into the "
        "\"reports\" folder next to the game as two zips. The \"report\" zip has your words, report.txt (this "
        "port's build, Windows, your CPU, memory and graphics card) and the settings and logs: it can go into a public "
        "GitHub issue. The \"pictures_private\" zip has the replays saved with F7 or \"Save the last 5 seconds\" and "
        "the F10 screenshots of this run (if there is no replay yet, the 5 seconds before this menu opened): they are "
        "the game's own art, so that one never goes on GitHub. Keep it: if it is needed, the developer asks for it in your "
        "GitHub issue and says how to send it privately. Then the button under \"Send the report\" opens the issue.";
    const char *const kHelpGitHub =
        "Opens a new bug report on the port's GitHub page in your browser, already filled in with your words and "
        "report.txt, and opens the report's folder with the report zip selected.\n\nCheck the text, drag the report "
        "zip into the box, then Submit. You need a GitHub account (free). The pictures zip never goes there.";
    const char *const kHelpCopyPictures =
        "Puts the pictures zip on the clipboard, to send it once the developer has asked for it in your GitHub issue and "
        "said where: paste it to attach it, or paste it as text to get where it is.\n\nIt has the replays and "
        "screenshots, which are the game's own art: never put it in the public GitHub issue.";
    const char *const kDescriptionHint =
        "What happened? (what you saw or heard)\n"
        "What were you doing just before? (where, what you pressed)\n"
        "What did you expect instead?\n"
        "Does it happen again? (every time, sometimes, once; how)\n"
        "Anything else? (also in PCSX2 or on a real PS2?)";

    bool onlySpaces(const char *s)
    {
        for (; *s; ++s)
            if (*s != ' ' && *s != '\n' && *s != '\r' && *s != '\t')
                return false;
        return true;
    }

    // Stop 80: which logs the launcher sends by itself after the game (launcher/log_sender.cpp); settings.ini send_logs=.
    const char *const kHelpSendLogs =
        "What the launcher may send to the developer, by itself over the internet, after the game has closed.\n\n"
        "Nothing: no log leaves this PC.\n\nErrors only: the port's version and the error lines, when there are any. "
        "After a crash, a freeze or a forced close also your Windows version, processor, graphics card, screen rate and "
        "the game's speed, and the log's last 40 lines.\n\n"
        "Only when it goes wrong: after a crash, a freeze or a failed build, the log, the port's version and settings, "
        "your Windows version, processor, graphics card and screen rate, and how the port was installed.\n\n"
        "After every session: the same, also when all went "
        "well.\n\nNever your user name, folder names, saves, pictures or anything of the game. Deleted after 30 days. "
        "The settings window before the game (Logs) shows what is sent and can delete it.";

    void drawSendLogs(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        if (!v.canSendLogs)
            return;
        ui->spacing();
        ui->separator_text("Logs sent by themselves");
        static const char *const choices[] = {"Do not send anything", "Errors only", "Only when it goes wrong",
                                              "After every session"};
        v.sendLogs = std::clamp(v.sendLogs, 0, 3);
        choose(ui, "Send logs", v.sendLogs, choices, 4, kHelpSendLogs);
    }

    void drawReport(const Pcsx2GsUi *ui)
    {
        if (ui->version >= 7u)
        {
            uint32_t flags = 0u;
            if (g_focusRow == g_row++)
            {
                flags |= PCSX2GS_TEXT_BOX_FOCUS; // focus_next would start the typing at once
                g_focusRow = -1;
            }
            const int box = ui->text_box("description", g_description, static_cast<int>(sizeof(g_description)), 5.0f,
                                         kDescriptionHint, flags);
            g_typing = (box & 2) != 0;
            if (box & 1)
                g_emptyWarned = false;
            inHand(ui, "Description",
                   "Your own words about the problem; any length, every question is optional.\n\nEnter or a click starts "
                   "typing, Esc stops it (the text stays). It stays here if you go back to the game, until the report "
                   "is saved.\n\nNo keyboard? Save the report now and type in description.txt in its folder later.");
            ui->note(g_typing ? "Typing: Esc when done." : "Enter or a click to type. No keyboard? Save now and write in "
                                                           "description.txt in the report's folder later.");
        }
        else
            ui->note("This pcsx2gs.dll has no text box: save the report and type in description.txt in its folder.");
        ui->spacing();
        ui->separator_text("Pictures attached (kept apart, not for GitHub)");
        const std::vector<std::pair<std::string, bool>> atts = ps2tkReportAttachments();
        static const char *const ticks[2] = {"Left out", "Attached"};
        const size_t first = atts.size() > 6u ? atts.size() - 6u : 0u; // the newest six; older ones keep their tick
        if (first)
            ui->note((std::to_string(first) + ps2tkTr(" older ones not shown (they stay as they were).")).c_str());
        for (size_t i = first; i < atts.size(); ++i)
        {
            int on = atts[i].second ? 1 : 0;
            ui->push_id(static_cast<int>(i));
            if (g_focusRow == g_row++)
            {
                ui->focus_next();
                g_focusRow = -1;
            }
            if (ui->selector(atts[i].first.c_str(), &on, ticks, 2))
                ps2tkReportAttachSet(static_cast<int>(i), on != 0);
            inHand(ui, atts[i].first.c_str(),
                   "Attached: in the pictures zip, which stays with you until the developer asks for it. Left out: not in this report (the files "
                   "stay in their folders).");
            ui->pop_id();
        }
        if (!ps2tkReportHasReplay())
            ui->note(ps2tkReplayOn() ? "No replay saved in this run yet: the 5 seconds before this menu opened are saved "
                                       "with the report."
                                     : "The replay is off (Interface tab), so no pictures of the last seconds.");
        else if (atts.empty())
            ui->note("A replay is being saved: it is attached when the report is saved.");
        ui->spacing();
        std::string status;
        const int state = ps2tkReportStatus(status);
        static int stateWas = 0;
        const bool justSaved = state == 2 && stateWas != 2; // the focus goes to "Open the reports folder" (scrolls to it)
        stateWas = state;
        if (g_emptyWarned)
            ui->text_colored(0xFF546CDEu, "Add a few words? They help a lot. Save again to save it as it is.");
        if (g_focusRow == g_row++)
        {
            ui->focus_next();
            g_focusRow = -1;
        }
        const bool saving = state == 1;
        ui->begin_disabled(saving ? 1 : 0);
        const bool save = ui->wide_button(saving ? "Saving the report...###savereport" : "Save the report###savereport", 0.0f) != 0;
        ui->end_disabled();
        inHand(ui, "Save the report", kHelpReport);
        if (save && !saving)
        {
            if (onlySpaces(g_description) && !g_emptyWarned)
                g_emptyWarned = true;
            else if (ps2tkReportStart(g_description))
            {
                g_description[0] = '\0';
                g_emptyWarned = false;
            }
        }
        if (state >= 2)
        {
            ui->spacing();
            if (state == 3)
                ui->text_colored(0xFF546CDEu, status.c_str());
            else
                ui->text_wrapped(status.c_str());
        }
        if (state == 2)
        {
            if (g_focusRow == g_row++ || justSaved)
            {
                ui->focus_next();
                g_focusRow = -1;
            }
            if (ui->wide_button("Open the reports folder###openreports", 0.0f))
                ps2tkReportOpenFolder();
            inHand(ui, "Open the reports folder",
                   "Opens the report's folder in Explorer (the game stays open behind it). The report zip goes into the "
                   "GitHub issue; keep the pictures zip until the developer asks for it.");
            // Stop 72: sending it (agreed 2026-11-30): a GitHub issue for the words and the report zip, the
            // pictures privately. Nothing is uploaded by the game.
            ui->spacing();
            ui->separator_text("Send the report");
            const int sent = ps2tkReportSent();
            if (g_focusRow == g_row++)
            {
                ui->focus_next();
                g_focusRow = -1;
            }
            if (ui->wide_button("Report on GitHub###reportgithub", 0.0f))
                ps2tkReportOnGitHub();
            inHand(ui, "Report on GitHub", kHelpGitHub);
            if (sent & 1)
                ui->note("Opened in your browser: check the text, drag the report zip from the folder into the box, "
                         "then Submit. (Needs a GitHub account; Alt+Tab if the browser is behind the game.)");
            if (ps2tkReportHasPictures())
            {
                if (g_focusRow == g_row++)
                {
                    ui->focus_next();
                    g_focusRow = -1;
                }
                if (ui->wide_button("Copy the pictures zip###copypictures", 0.0f))
                    ps2tkReportCopyPictures();
                inHand(ui, "Copy the pictures zip", kHelpCopyPictures);
                ui->note((sent & 2) ? "Copied: paste it where the developer asked for it (it attaches the zip), or paste "
                                      "its path as text. Never in the GitHub issue."
                                    : "The pictures zip is the game's own art, so it never goes in the GitHub issue. Keep it: "
                                      "the developer asks for it in the issue if it is needed, and says how to send it.");
            }
        }
    }

    void drawControls(const Pcsx2GsUi *ui, Ps2tkMenuSettings &v)
    {
        bool kbm = v.kbm != 0;
        if (chooseBool(ui, "Keyboard and mouse", kbm, "Off (keyboard as a PS2 controller)", "Auto (the game's own support)", kHelpKbm))
        {
            v.kbm = kbm ? 1 : 0;
            applyLive(v);
        }
        ui->spacing();
        if (ui->version >= 6u)
            drawControlPresets(ui);
        if (ui->version >= 5u)
        {
            // Stop 53: pictures (controls_diagram.cpp), the whole width of the tab (no help box beside them).
            if (!g_compactNow)
                ui->note(v.kbm ? "Auto: the game's own keyboard and mouse, plugged in at the first key or click in the game. "
                                 "A controller always works."
                               : "Off: the keyboard works as a PS2 controller (when no controller is plugged in); the "
                                 "game sees no keyboard or mouse.");
            // Stop 83: the keyboard picture, a desktop one or a laptop one (no number pad, Fn, a trackpad).
            static const char *const kPictures[2][3] = {{"Auto (desktop)", "Desktop", "Laptop"},
                                                        {"Auto (laptop)", "Desktop", "Laptop"}};
            const bool looksLaptop = ps2tkLooksLikeLaptop();
            if (choose(ui, "Keyboard picture", v.keyboardPicture, kPictures[looksLaptop ? 1 : 0], 3, kHelpPicture))
                std::fprintf(stderr, "[controls] keyboard picture: %s\n", kPictures[looksLaptop ? 1 : 0][v.keyboardPicture]);
            const bool laptop = v.keyboardPicture == 2 || (v.keyboardPicture == 0 && looksLaptop);
            ui->spacing();
            ps2tkDrawControlsDiagram(ui, v.kbm != 0, g_compactNow, g_padKind, g_padName, laptop);
            if (ps2tkControlsTakeChanged())
                g_dirty = true;
            return;
        }
        if (v.kbm)
        {
            ui->separator_text("Keyboard and mouse (the game's own)");
            ui->text("Keys and mouse speed     the game's Options > Config");
            ui->text("Mouse Back / Forward     F11 / F12 (map them there)");
            ui->spacing();
        }
        ui->separator_text("Keyboard (as a PS2 controller, with Keyboard and mouse off)");
        static const char *const rows[][2] = {
            // The default keys of runtime/pad_keys.cpp (stop 55; settings.ini key_* lines change them).
            {"Left stick", "W A S D"}, {"Right stick", "Arrow keys"}, {"D-pad", "I J K L"}, {"L3 / R3", "F / R"},
            {"Cross / Circle", "X or Space / C or Esc"},
            {"Square / Triangle", "Z / V"},     {"L1 / R1", "Q / E"},
            {"L2 / R2", "Left / Right Shift"},  {"Start / Select", "Enter / Tab"},
            {"This menu", "Insert (or a controller's Home)"}, {"Stats", "F1"},
            {"Fullscreen / window", "Alt+Enter"}, {"Screenshot", "F10 (into \"screenshots\")"},
            {"Save a bug replay", "F7 (the last 5 seconds, into \"reports\")"},
        };
        for (const auto &row : rows)
        {
            char line[128];
            std::snprintf(line, sizeof(line), "%-20s %s", row[0], row[1]);
            ui->text(line);
        }
        if (g_compactNow)
        {
            ui->spacing();
            ui->note(kHelpControls);
        }
    }

    // A button with a fixed id (its label may change: "Press again ..."), help, and the press.
    bool button(const Pcsx2GsUi *ui, const char *label, const char *id, const char *title, const char *help)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "%s###%s", label, id);
        const bool pressed = ui->wide_button(text, 0.0f) != 0;
        if (ui->item_in_hand())
        {
            g_buttonTitle = title;
            g_buttonHelp = help;
            if (g_compactNow)
                ui->help_tooltip(help);
        }
        return pressed;
    }

    void draw(const Pcsx2GsUi *ui, void *)
    {
        if (!ui || ui->version < 4u)
            return;
        ui = ps2tkTranslatedUi(ui);
        std::lock_guard<std::mutex> lock(g_mutex);
        Ps2tkMenuSettings &v = g_values;
        g_compactNow = v.compact;
        g_typing = false; // set again by the Report tab's text box while it has the keyboard
        ui->set_opacity(static_cast<float>(v.opacity) / 100.0f);
        if (v.compact)
            ui->begin_panel("DoC Recomp###ps2tkpanel", nullptr, 560.0f, 820.0f, PCSX2GS_PANEL_LEFT | PCSX2GS_PANEL_FOCUS);
        else
            ui->begin_screen("DoC Recomp###ps2tkscreen", nullptr);
        if (!v.compact)
            ui->heading("DoC Recomp");
        // Stop 54: the shoulder buttons' names on the controller in use (ps2tkMenuPadKind: 1 Xbox, 4 Switch, 5 other).
        const char *shoulders = g_padKind == 1 || g_padKind == 5 ? "LB / RB" : g_padKind == 4 ? "L / R" : "L1 / R1";
        char keysNote[160];
        std::snprintf(keysNote, sizeof(keysNote), ps2tkTr("Insert, Esc or Home: back to the game    Q / E or %s: switch tabs    "
                                                         "Left / Right: change"), shoulders);
        ui->note(keysNote);
        ui->spacing();
        // Help from last frame's button, else the tab's own; a row in hand this frame replaces it.
        const std::string buttonTitle = g_buttonTitle, buttonHelp = g_buttonHelp;
        g_buttonTitle.clear();
        g_buttonHelp.clear();
        if (ui->begin_tab_bar("##tabs"))
        {
            for (int i = 0; i < kTabCount; ++i)
            {
                if (!ui->begin_tab_selected(kTabNames[i], g_tabRequest == i))
                    continue;
                // A tab asked for with keys (or kept across a layout switch) can take a frame to open: until it
                // does, nothing else is drawn or focused.
                if (g_tabRequest >= 0 && g_tabRequest != i)
                {
                    ui->end_tab();
                    continue;
                }
                if (g_tabRequest == i)
                    g_tabRequest = -1; // its row to focus was set with the request
                else if (g_tab != i)
                    g_focusRow = 0; // clicked
                g_tab = i;
                g_row = 0;
                static const char *const tabHelp[kTabCount] = {
                    "How the game is shown: fullscreen or a window, which screen, and how sharp.",
                    "The picture: widescreen, HD textures and, later, more.",
                    "How loud the game is.",
                    "The speed numbers on screen and the look of this menu.", kHelpControls, kHelpReport};
                g_helpTitle = buttonTitle.empty() ? kTabNames[i] : buttonTitle;
                g_helpText = buttonTitle.empty() ? tabHelp[i] : buttonHelp;
                ui->spacing();
                // Stop 53: the Controls tab's pictures take the whole width.
                const bool columns = !v.compact && !(i == kTabControls && ui->version >= 5u);
                if (columns)
                    ui->begin_columns(0.58f, 4);
                switch (i)
                {
                case kTabDisplay: drawDisplay(ui, v); break;
                case kTabGraphics: drawGraphics(ui, v); break;
                case kTabSound: drawSound(ui, v); break;
                case kTabInterface: drawInterface(ui, v); break;
                case kTabReport: drawReport(ui); drawSendLogs(ui, v); break;
                default: drawControls(ui, v); break;
                }
                if (columns)
                    ui->help_column(g_helpTitle.c_str(), g_helpText.c_str());
                ui->end_tab();
            }
            ui->end_tab_bar();
        }
        if (g_layoutChanged)
        {
            g_layoutChanged = false;
            g_tabRequest = g_tab;
            g_focusRow = 1; // Compact mode
        }
        ui->spacing();
        ui->separator();
        if (restartPending(v))
            ui->text_colored(0xFF546CDEu, "Some changes take effect when you next start the game.");
        if (button(ui, "Back to the game", "back", "Back to the game", "Closes this menu; the game goes on where it stopped. Insert or Esc does the same."))
            g_closeRequest = true;
        if (button(ui, "Take a screenshot", "screenshot", "Take a screenshot",
                   "Closes this menu and saves the game's picture (without this menu) as a PNG in the \"screenshots\" folder "
                   "next to the game. F10 does the same while you play."))
        {
            ps2tkScreenshotRequest(); // stop 66
            g_closeRequest = true;
        }
        if (v.replay && button(ui, "Save the last 5 seconds (bug replay)", "replay", "Save the last 5 seconds",
                               "Closes this menu and saves the last 5 seconds before it opened, and the 2 seconds after "
                               "you go back to the game, into the \"reports\" folder next to the game. F7 does the "
                               "same while you play.\n\nThe pictures are the game's own art: never put them in a public post."))
        {
            ps2tkReplaySave(1); // stop 68
            g_closeRequest = true;
        }
        if (button(ui, g_restartArmed ? "Press again to restart (progress since your last save is lost)" : "Restart the game",
                   "restart", "Restart the game",
                   "Closes the game and starts it again with the settings saved here, straight into the game. Anything "
                   "since your last save is lost. Press twice."))
        {
            if (g_restartArmed)
                g_restartRequest = true;
            g_restartArmed = true;
            g_quitArmed = false;
        }
        if (button(ui, g_quitArmed ? "Press again to quit (progress since your last save is lost)" : "Quit the game", "quit",
                   "Quit the game", "Closes the game. Anything since your last save is lost. Press twice."))
        {
            if (g_quitArmed)
                g_quitRequest = true;
            g_quitArmed = true;
            g_restartArmed = false;
        }
        ui->end_window();
    }

    bool ourWindowInFront()
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }
    // Stop 83: Insert, or Ctrl+M (laptops without an Insert key, usb_hid_host.cpp).
    bool held(int vk) { return vk == VK_INSERT ? ps2tkPortKeyHeld(vk) : (GetAsyncKeyState(vk) & 0x8000) != 0; }

    // Stop 54: the Xbox button on any XInput pad. XInput's documented XInputGetState leaves it out, so this is the
    // unnamed export 100 of xinput1_4.dll (XInputGetStateEx, as SDL reads it), which reports it as bit 0x0400.
    bool xinputHomeHeld()
    {
        using GetStateEx = DWORD(WINAPI *)(DWORD, void *);
        static const GetStateEx getState = [] {
            HMODULE dll = LoadLibraryW(L"xinput1_4.dll");
            return dll ? reinterpret_cast<GetStateEx>(GetProcAddress(dll, reinterpret_cast<LPCSTR>(100))) : nullptr;
        }();
        if (!getState)
            return false;
        for (DWORD user = 0; user < 4; ++user)
        {
            struct { DWORD packet; WORD buttons; BYTE rest[64]; } state = {}; // XINPUT_STATE, with room to spare
            if (getState(user, &state) == ERROR_SUCCESS && (state.buttons & 0x0400u))
                return true;
        }
        return false;
    }
    // The pad bits with the Home button (bit 9) from XInput as well.
    uint32_t padBits() { return ps2tkMenuPadBits() | (xinputHomeHeld() ? 1u << 9 : 0u); }

    // The keys the menu reads (and that must be let go of before the game goes on).
    const int kMenuKeys[] = {VK_INSERT, VK_ESCAPE, VK_RETURN, VK_SPACE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT,
                             'Q', 'E', 'X', 'C', VK_PRIOR, VK_NEXT, VK_TAB};

    void open()
    {
        Ps2tkMenuSettings loaded = ps2tkMenuSettingsLoad();
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!g_haveStart)
        {
            g_atStart = loaded;
            g_haveStart = true;
        }
        // The live ones as they are now (F1, or an environment setting, may differ from the file).
        loaded.widescreen = ps2tkWidescreenActive();
        loaded.osd = g_ps2tkOsdShown.load();
        loaded.saveMovies = ps2tkHdMovieSaving();
        loaded.dof = ps2tkDof();
        loaded.dofStrength = ps2tkDofStrength();
        loaded.glow = ps2tkGlow();
        loaded.antiAlias = ps2tkAntiAlias();
        loaded.sharpen = ps2tkSharpen();
        loaded.fov = ps2tkFovTenths();
        loaded.fovCutscenes = ps2tkFovCutscenes();
        loaded.kbm = ps2tkKbmMode() != 0 ? 1 : 0;
        loaded.display = dodpcsx2::displayMode() == 0 ? 1 : 0; // stop 66: F11 may have switched it
        loaded.vsync = ps2tkVsync();
        loaded.volume = ps2tkVolume();
        loaded.mute = ps2tkMuted();
        loaded.replay = ps2tkReplayOn();
        ps2tkHdMovieCounts(g_moviesSaved, g_moviesHd);
        g_texturesSaved = ps2tkTextureDumpCount();
        ps2tkReportRefresh(); // stop 70
        g_values = loaded;
        g_tabRequest = g_tab;
        g_focusRow = 0;
        g_closeRequest = false;
        g_quitArmed = false;
        g_quitRequest = false;
        g_restartArmed = false;
        g_restartRequest = false;
        g_dirty = false;
    }

    void saveIfDirty()
    {
        Ps2tkMenuSettings copy;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (ps2tkGameControlsTakeDirty())
                g_dirty = true; // stop 56: a layout changed in the Controls tab (kept in settings.ini)
            if (!g_dirty)
                return;
            g_dirty = false;
            copy = g_values;
        }
        ps2tkMenuSettingsSave(copy);
    }
}

// Stop 66, main thread: Alt+Enter switched the display (pcsx2gs_glue.cpp, which also saves settings.ini), so an
// open menu shows it and a later save keeps it. display: 0 borderless fullscreen, 1 window.
void ps2tkMenuDisplaySwitched(int display)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_values.display = display;
    g_atStart.display = display;
}

// Game thread, at every vertical blank after the field went to the GS: opens the menu on Insert and holds the game
// here until it is closed. True when it was open.
bool ps2tkMenuPasteHooked(); // pcsx2gs_glue.cpp (stop 71)
bool ps2tkMenuVsync(const GSRegisters &regs)
{
    static const bool enabled = [] {
        const char *v = std::getenv("PS2TK_MENU");
        return !(v && (std::strcmp(v, "off") == 0 || std::strcmp(v, "0") == 0));
    }();
    static bool insertWas = false;
    static const bool noEscQuit = [] { ps2tkMenuNoExitKey(); return true; }(); // raylib quit the game on Esc
    (void)noEscQuit;
    if (!enabled || !dodpcsx2::active())
        return false;
    // Insert, or the controller's Home button (stop 54; the game never reads it).
    const bool insert = (held(VK_INSERT) || (padBits() & (1u << 9)) != 0u) && ourWindowInFront();
    const bool pressed = insert && !insertWas;
    insertWas = insert;
    // Stop 84, for tests without keys or focus: PS2TK_MENU_OPEN=<vertical blank>:<tab 0-5> opens it once by itself.
    static const char *const openAt = std::getenv("PS2TK_MENU_OPEN");
    static uint64_t fields = 0;
    const bool byItself = openAt && ++fields == std::strtoull(openAt, nullptr, 10);
    if (!pressed && !byItself)
        return false;

    if (const char *tab = byItself ? std::strchr(openAt, ':') : nullptr)
        g_tab = std::clamp(std::atoi(tab + 1), 0, kTabCount - 1);
    open();
    g_ps2tkMenuOpen.store(true);
    dodpcsx2::setMenu(&draw, nullptr);
    std::fprintf(stderr, "[menu] opened\n");
    const auto opened = std::chrono::steady_clock::now();
    constexpr auto kField = std::chrono::microseconds(16683);
    auto next = opened + kField;
    bool was[256] = {};
    for (int vk : kMenuKeys)
        was[vk] = true; // Insert is down now; the others count only once pressed in the menu
    uint32_t padWas = padBits();
    const auto edge = [&](int vk, bool front) {
        const bool now = front && held(vk);
        const bool hit = now && !was[vk];
        was[vk] = now;
        return hit;
    };
    bool quit = false, restart = false;
    for (;;)
    {
        const bool front = ourWindowInFront();
        uint32_t keys = 0u;
        if (front)
        {
            if (held(VK_UP)) keys |= PCSX2GS_KEY_UP;
            if (held(VK_DOWN)) keys |= PCSX2GS_KEY_DOWN;
            if (held(VK_LEFT)) keys |= PCSX2GS_KEY_LEFT;
            if (held(VK_RIGHT)) keys |= PCSX2GS_KEY_RIGHT;
            if (held(VK_RETURN)) keys |= PCSX2GS_KEY_ENTER;
            if (held(VK_SPACE)) keys |= PCSX2GS_KEY_SPACE;
            if (held(VK_SHIFT)) keys |= PCSX2GS_KEY_SHIFT;
            if (held(VK_CONTROL)) keys |= PCSX2GS_KEY_CTRL;
            // Stop 70: editing keys for the Report tab's text box (the characters come from the window, glue).
            if (held(VK_BACK)) keys |= PCSX2GS_KEY_BACKSPACE;
            if (held(VK_DELETE)) keys |= PCSX2GS_KEY_DELETE;
            if (held(VK_HOME)) keys |= PCSX2GS_KEY_HOME;
            if (held(VK_END)) keys |= PCSX2GS_KEY_END;
            if (held(VK_CONTROL))
            {
                if (held('A')) keys |= PCSX2GS_KEY_A;
                if (held('C')) keys |= PCSX2GS_KEY_C;
                if (held('V') && !ps2tkMenuPasteHooked()) keys |= PCSX2GS_KEY_V; // stop 71: the hook pastes (glue)
                if (held('X')) keys |= PCSX2GS_KEY_X;
                if (held('Z')) keys |= PCSX2GS_KEY_Z;
                if (held('Y')) keys |= PCSX2GS_KEY_Y;
            }
        }
        const uint32_t pad = front ? padBits() : 0u;
        char padName[96];
        const int padKind = ps2tkMenuPadKind(padName, sizeof(padName)); // the Controls tab's picture follows it
        const uint32_t padHit = pad & ~padWas;
        padWas = pad;
        // The pad's back button closes the menu here, so ImGui does not see it. Stop 56: while one of the Controls
        // tab's drop-downs is open, Esc and the back button go to it (they close it) and the tabs stay as they are.
        // Stop 70: while the Report tab's text box is typed in, Esc and the back button go to it (they stop the
        // typing, patch 0018) and the letters are text, not tab switches.
        bool popup, typing;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            popup = ps2tkControlsPopupOpen() && g_tab == kTabControls;
            typing = g_typing && g_tab == kTabReport;
        }
        if ((popup || typing) && front && held(VK_ESCAPE))
            keys |= PCSX2GS_KEY_ESCAPE;
        const bool held2 = popup || typing; // a drop-down or the text box has the keys
        dodpcsx2::menuInput(keys, pad & ~((held2 ? 0u : PCSX2GS_PAD_BACK) | PCSX2GS_PAD_L1 | PCSX2GS_PAD_R1 | (1u << 8) | (1u << 9)), 0.0f);

        const bool insertHit = edge(VK_INSERT, front), escHit = edge(VK_ESCAPE, front);
        bool close = insertHit || (!held2 && (escHit || (padHit & PCSX2GS_PAD_BACK) != 0u)) ||
                     ((padHit & ((1u << 8) | (1u << 9))) != 0u);
        int tabStep = 0;
        const bool tabLeft = edge('Q', front) | edge(VK_PRIOR, front) | ((padHit & PCSX2GS_PAD_L1) != 0u);
        const bool tabRight = edge('E', front) | edge(VK_NEXT, front) | ((padHit & PCSX2GS_PAD_R1) != 0u);
        if (tabLeft && !held2)
            tabStep = -1;
        if (tabRight && !held2)
            tabStep = 1;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_padKind = padKind;
            std::memcpy(g_padName, padName, sizeof(g_padName));
            if (tabStep != 0)
            {
                g_tabRequest = (g_tab + tabStep + kTabCount) % kTabCount;
                g_focusRow = 0;
            }
            close = close || g_closeRequest || g_quitRequest || g_restartRequest;
            quit = g_quitRequest;
            restart = g_restartRequest;
        }
        saveIfDirty();
        ps2tkWidescreenField(); // the picture's shape follows the widescreen setting while the menu is open
        if (close)
            break;
        dodpcsx2::vsync(regs);
        const auto now = std::chrono::steady_clock::now();
        if (next > now)
            std::this_thread::sleep_until(next);
        next = (now - next > std::chrono::milliseconds(100)) ? now + kField : next + kField;
    }
    dodpcsx2::setMenu(nullptr, nullptr);
    saveIfDirty();
    // Let go of every key and button first, so the one that closed the menu does not reach the game.
    for (int i = 0; i < 600; ++i) // at most 10 s
    {
        bool any = padBits() != 0u;
        for (int vk : kMenuKeys)
            any = any || held(vk);
        if (!any)
            break;
        dodpcsx2::vsync(regs);
        std::this_thread::sleep_for(kField);
    }
    insertWas = false;
    g_ps2tkMenuOpen.store(false);
    std::fprintf(stderr, "[menu] closed after %.1f s%s\n",
                 std::chrono::duration<double>(std::chrono::steady_clock::now() - opened).count(),
                 quit ? ", quit" : restart ? ", restart" : "");
    if (restart)
        startAgain();
    if (quit || restart)
        EnumWindows([](HWND wnd, LPARAM) -> BOOL {
            DWORD pid = 0;
            GetWindowThreadProcessId(wnd, &pid);
            if (pid == GetCurrentProcessId() && IsWindowVisible(wnd) && GetWindow(wnd, GW_OWNER) == nullptr)
                PostMessageW(wnd, WM_CLOSE, 0, 0); // the window closes and the port shuts down as usual
            return TRUE;
        }, 0);
    return true;
}
