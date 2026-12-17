// Stop 47: true 16:9 widescreen (default since stop 48; PS2TK_WIDESCREEN=off for 4:3). The 3D world is drawn with a wider field of view and shown at
// 16:9, so it fills a 16:9 window without stretching; movies stay 4:3 (pillarboxed). The 2D HUD and menus are drawn
// by the game for 4:3, so at 16:9 they are widened like everything else (as with PCSX2's widescreen patch).
//
// The values come from the community PCSX2 widescreen patch for SLUS-21419 (CRC 44A5FA15) by Gabominated, shipped in
// PCSX2's patch collection (github.com/PCSX2/pcsx2_patches, patches/SLUS-21419_44A5FA15.pnach). Thank you. It changes:
//   0x4FB248 (word, a field-of-view value the game keeps in RAM)  1.18 -> 1.5733 (= 1.18 x 4/3)
//   0x4FB250 (word, "zoom")                                         73.5 -> 90.0 (stop 67: widened as drawn instead, below)
//   0x40C5D4 and 0x40C5F4 (lui $at, 0x3F80 -> 0x3FAB)               the 1.0 that 0x40C570 checks and stores as the
//                                                                   matrix's last element becomes 1.336 ("render y-fix")
// PCSX2 writes the two RAM words at every vertical blank; so do we. The code change is a second copy of the
// recompiled 0x40C570 with those two constants swapped, put in the function table when widescreen is on.
// Addresses in comments are the US ones; each release's are in doc_region.h (a release without them has no widescreen).
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#define DOC_WS_PROJECTION_COPY ps2tk_widescreen_sub_0040C570
#include "doc_region.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace dodpcsx2
{
    bool active();
    void setAspect(uint32_t mode); // 0 = 4:3, 1 = 16:9 (dod_pcsx2_gs.cpp)
}
extern std::atomic<int> g_ps2tkMovieId; // overlay_swap.cpp: the movie playing, -1 when none

#if DOC_HAS_WIDESCREEN
namespace
{
    constexpr uint32_t kWideFunction = DOC_WS_PROJECTION;
    constexpr uint32_t kOneHi = 0x3F80u;  // 1.0f >> 16
    constexpr uint32_t kWideHi = 0x3FABu; // 1.336f >> 16
    std::atomic<bool> g_wide{false}; // stop 49: can change while playing (the Insert menu)
    inline int32_t wideLui(const R5900Context *ctx, int32_t value)
    {
        if (g_wide.load(std::memory_order_relaxed) && (ctx->pc == DOC_WS_LUI_A || ctx->pc == DOC_WS_LUI_B) && value == static_cast<int32_t>(kOneHi << 16))
            return static_cast<int32_t>(kWideHi << 16);
        return value;
    }
}

// The widescreen copy of 0x40C570: the generated function compiled again under another name, with its two
// `lui $at, 0x3F80` loading 0x3FAB instead. Checked by pc, so anything else in it is left as it is.
#undef SET_GPR_S32
#define SET_GPR_S32(ctx_ptr, reg_idx, val)                                                        \
    do                                                                                            \
    {                                                                                             \
        if ((reg_idx) != 0)                                                                       \
        {                                                                                         \
            __m128i _newVal = _mm_cvtsi64_si128((int64_t)wideLui((ctx_ptr), (int32_t)(val)));    \
            Ps2SetGprLow64(ctx_ptr, reg_idx, _newVal);                                            \
        }                                                                                         \
    } while (0)
#include DOC_WS_PROJECTION_FILE // under the name DOC_WS_PROJECTION_COPY (doc_region.h)
#endif

namespace
{
    PS2Runtime *g_runtime = nullptr;
    int g_aspect = -1;
    // The game's own values of the two RAM words (stop 49: put back when widescreen is turned off while playing).
    uint32_t g_fovOriginal = 0x3F970A3Du; // 1.18
    bool g_originalsRead = false, g_wroteWide = false;
    constexpr uint32_t kFovWide = 0x3FC962FCu; // 1.5733
}

// Stop 64: the game's camera sets its horizontal field of view (degrees, 73.5 for the normal camera) each frame with
// 0x40C6A0 (one `swc1 $f12, 0x300($a0)` into the view at 0x4FAF50, so the word 0x4FB250). Replaced here so the FOV
// setting can widen the normal camera. PS2TK_FOV_LOG=1 logs each value the game sends, with the path it came by.
// Seen in play64_1 (chapter 1): 73.5 the normal camera, 57 / 52 / 45 the closer aiming views, 37 / 25 the sniper
// scope, 52 once at start, all through 0x3ED7D0 -> 0x3ED540 (ra 0x3ED6B8).
// As Rogue Galaxy Recompiled does (victor-takai, src/camera_view.cpp, viewSetProjection; the idea only, no code): only
// the game's own default angle is changed, to the chosen one, so aiming, the scope and special cameras keep theirs.
// Cutscenes keep it too unless "Also in cutscenes" is on. play64_3: in play BOTH 0x3ED7D0 and 0x3299C8 set 73.5
// every frame (0x3299C8 last, so its angle is the one drawn: widening only 0x3ED7D0 changed nothing). Both are
// gameplay. What a cutscene runs is still being checked: the log names the paths seen in each field when they change.
namespace
{
    bool g_fovLog = false;
    float g_fovLastIn = -1.0f;
    int g_fovLastPath = -1;
    constexpr int kFovGame = 735;                  // the game's normal camera, tenths of a degree
    constexpr int kFovMinTenths = 590, kFovMaxTenths = 1030; // about 0.8x to 1.4x the game's
    std::atomic<int> g_fovTenths{kFovGame};
    std::atomic<bool> g_fovCutscenes{false};
    int g_camPath = 0; // 0 none, 1 0x3ED7D0 (gameplay and cutscenes), 2 0x3299C8 (gameplay), 3 0x3EDE60 (game thread only)
    std::atomic<unsigned> g_pathsThisField{0u}; // bit per path that asked for the default angle since the last vblank
    unsigned g_pathsLogged = ~0u;
    const char *const kPathName[] = {"other", "0x3ED7D0", "0x3299C8", "0x3EDE60"};

    float fovFor(float gameDegrees)
    {
        const int tenths = g_fovTenths.load(std::memory_order_relaxed);
        if (tenths == kFovGame || std::fabs(gameDegrees - kFovGame / 10.0f) > 0.25f)
            return gameDegrees;
        // play64_6: in gameplay both 0x3ED7D0 and then 0x3299C8 ask for 73.5 each frame (the later one is drawn);
        // in an in-engine cutscene only 0x3ED7D0 does. So 0x3299C8 alone means "gameplay".
        if (g_camPath != 2 && !g_fovCutscenes.load(std::memory_order_relaxed))
            return gameDegrees;
        return static_cast<float>(tenths) / 10.0f;
    }
}

#if DOC_HAS_WIDESCREEN
void DOC_WS_CAM1_FN(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
void DOC_WS_CAM2_FN(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
void DOC_WS_CAM3_FN(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
#endif
namespace
{
    template <int Path, void (*Original)(uint8_t *, R5900Context *, PS2Runtime *)>
    void cameraPath(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const int before = g_camPath;
        g_camPath = Path;
        Original(rdram, ctx, runtime);
        g_camPath = before;
    }
}

// Stop 67: the angle with widescreen on. 0x40C058 (once a frame for each view) reads the view's angle at 0x300, keeps a
// copy at 0x2FC and turns it into the projection (0x304 = half the width / tan(angle / 2)). PCSX2's patch writes 90 into
// the main view's 0x300 at every vblank, and here the game reads it just after the vblank (play66_4: 0x300 held 103,
// 59, 45 as the game set it at each vblank, yet the slider changed nothing), so 90 was drawn whatever the game asked
// for: the Field of view setting, and also aiming and the scope. Instead the angle the game set is widened here, just
// for this call, the way the patch widens 73.5 into 90: the same height of view, 16:9 instead of 4:3
// (2 x atan(tan(angle / 2) x 4/3): 73.5 -> 90 as before, 103 -> 118, 59 -> 74, aiming 45 -> 58, the scope 25 -> 33).
// Only the main view (0x4FAF50, the one the patch writes). The widened angle stays in 0x300 (as the patch's 90 did;
// only 0x40C058 reads it there): putting the game's back after the call does not work, as the call can be left and
// resumed later (scheduler unwinds), and the title then widened its own widened angle each frame (52 -> 66 -> 82 ...).
// So the value written is remembered: while 0x300 still holds it, the game has not set a new angle since.
#if DOC_HAS_WIDESCREEN
void DOC_WS_VIEW_FRAME_FN(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
#endif
namespace
{
    constexpr uint32_t kMainView = DOC_WS_MAIN_VIEW;
    float g_drawnLogged = -1.0f;
    bool g_angleWidened = false;              // 0x300 holds g_angleWritten, written here for the game's g_angleGame
    uint32_t g_angleWritten = 0u, g_angleGame = 0u;

    float widened(float degrees)
    {
        if (!(degrees > 0.0f && degrees < 170.0f))
            return degrees;
        const double half = degrees * (3.14159265358979 / 360.0);
        return static_cast<float>(2.0 * std::atan(std::tan(half) * 4.0 / 3.0) * (180.0 / 3.14159265358979));
    }

    void viewFrame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (GPR_U32(ctx, 4) != kMainView || !g_wide.load(std::memory_order_relaxed))
        {
            DOC_WS_VIEW_FRAME_FN(rdram, ctx, runtime);
            return;
        }
        uint8_t *const word = rdram + kMainView + 0x300u;
        uint32_t bits = 0u;
        std::memcpy(&bits, word, 4);
        if (!g_angleWidened || bits != g_angleWritten)
            g_angleGame = bits; // the game set a new angle
        float game = 0.0f;
        std::memcpy(&game, &g_angleGame, 4);
        const float drawn = widened(game);
        std::memcpy(&g_angleWritten, &drawn, 4);
        std::memcpy(word, &g_angleWritten, 4);
        g_angleWidened = true;
        if (g_fovLog && std::fabs(drawn - g_drawnLogged) > 0.01f)
        {
            std::fprintf(stderr, "[fov] drawn %.3f (the game's %.3f widened for 16:9)\n", drawn, game);
            g_drawnLogged = drawn;
        }
        DOC_WS_VIEW_FRAME_FN(rdram, ctx, runtime);
    }
}

void ps2tkFovSetTenths(int tenths)
{
    g_fovTenths.store(tenths < kFovMinTenths ? kFovMinTenths : tenths > kFovMaxTenths ? kFovMaxTenths : tenths);
}

int ps2tkFovTenths()
{
    return g_fovTenths.load();
}

void ps2tkFovCutscenesSet(bool on)
{
    g_fovCutscenes.store(on);
}

bool ps2tkFovCutscenes()
{
    return g_fovCutscenes.load();
}

void ps2tk_fov_sub_0040C6A0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    (void)runtime;
    const float in = ctx->f[12];
    const float out = fovFor(in);
    if (std::fabs(in - kFovGame / 10.0f) <= 0.25f)
        g_pathsThisField.fetch_or(1u << (g_camPath & 3), std::memory_order_relaxed);
    if (g_fovLog && std::fabs(in - g_fovLastIn) > 0.01f)
    {
        std::fprintf(stderr, "[fov] game %.3f -> %.3f (path %s, ra 0x%X)\n", in, out, kPathName[g_camPath & 3],
                     GPR_U32(ctx, 31));
        g_fovLastIn = in;
        g_fovLastPath = g_camPath;
    }
    uint32_t bits = 0u;
    std::memcpy(&bits, &out, 4);
    WRITE32(ADD32(GPR_U32(ctx, 4), 768), bits);
    ctx->pc = GPR_U32(ctx, 31);
}

// On by default since stop 48 (the playtester's choice); PS2TK_WIDESCREEN=off (or 0, 4:3) gives the original 4:3.
// Read from the environment, so the GS set-up gets the same answer whichever is installed first.
bool ps2tkWidescreenOn()
{
    const char *v = std::getenv("PS2TK_WIDESCREEN");
    return !(v && (std::strcmp(v, "off") == 0 || std::strcmp(v, "0") == 0 || std::strcmp(v, "4:3") == 0));
}

// Before the game runs (game_fixes.cpp).
// The copy of 0x40C570 is always in the table since stop 49 (it runs as the game's own code while widescreen is off),
// so the Insert menu can switch widescreen while playing.
void ps2tkWidescreenInstall(PS2Runtime &runtime)
{
    const bool on = ps2tkWidescreenOn();
    g_wide.store(on);
    g_runtime = &runtime;
    g_aspect = on ? -1 : 0; // 4:3 is the GS's own shape: nothing to send until it changes
#if DOC_HAS_WIDESCREEN
    if (runtime.hasFunction(kWideFunction))
        runtime.replaceFunction(kWideFunction, ps2tk_widescreen_sub_0040C570);
    if (runtime.hasFunction(DOC_WS_VIEW_FRAME))
        runtime.replaceFunction(DOC_WS_VIEW_FRAME, viewFrame);
    if (runtime.hasFunction(DOC_WS_SET_FOV))
        runtime.replaceFunction(DOC_WS_SET_FOV, ps2tk_fov_sub_0040C6A0);
    if (runtime.hasFunction(DOC_WS_CAM1))
        runtime.replaceFunction(DOC_WS_CAM1, cameraPath<1, DOC_WS_CAM1_FN>);
    if (runtime.hasFunction(DOC_WS_CAM2))
        runtime.replaceFunction(DOC_WS_CAM2, cameraPath<2, DOC_WS_CAM2_FN>);
    if (runtime.hasFunction(DOC_WS_CAM3))
        runtime.replaceFunction(DOC_WS_CAM3, cameraPath<3, DOC_WS_CAM3_FN>);
#else
    (void)runtime;
    g_wide.store(false); // no addresses for this release: always 4:3
#endif
    if (const char *v = std::getenv("PS2TK_FOV_LOG"))
        g_fovLog = v[0] == '1';
    if (const char *v = std::getenv("PS2TK_FOV")) // degrees, as settings.ini fov=
        ps2tkFovSetTenths(static_cast<int>(std::lround(std::atof(v) * 10.0)));
    if (const char *v = std::getenv("PS2TK_FOV_CUTSCENES"))
        g_fovCutscenes.store(v[0] == '1');
    if (g_fovTenths.load() != kFovGame)
        std::fprintf(stderr, "[fov] %.1f degrees (the game's 73.5; aiming and the scope unchanged; cutscenes %s)\n",
                     g_fovTenths.load() / 10.0, g_fovCutscenes.load() ? "too" : "kept");
    std::fprintf(stderr, "[widescreen] %s\n", on ? "16:9 on (field of view from Gabominated's PCSX2 patch)" : "off (4:3)");
}

// Stop 49: the Insert menu (ingame_menu.cpp). Takes effect at the next vertical blank.
void ps2tkWidescreenSet(bool on)
{
    g_wide.store(on);
}

bool ps2tkWidescreenActive()
{
    return g_wide.load();
}

// Every vertical blank (pcsx2gs_glue.cpp): the two RAM values, as PCSX2's patch engine writes them, and the picture's
// shape: 4:3 while a movie plays, 16:9 otherwise.
void ps2tkWidescreenField()
{
    if (g_runtime == nullptr)
        return;
    uint8_t *rdram = g_runtime->memory().getRDRAM();
    const bool wide = g_wide.load(std::memory_order_relaxed);
    if (g_fovLog)
    {
        const unsigned paths = g_pathsThisField.exchange(0u, std::memory_order_relaxed);
        if (paths != g_pathsLogged)
        {
            std::fprintf(stderr, "[fov] default angle this field from:%s%s%s%s\n", paths ? "" : " none", (paths & 2u) ? " 0x3ED7D0" : "",
                         (paths & 4u) ? " 0x3299C8" : "", (paths & 8u) ? " 0x3EDE60" : (paths & 1u) ? " other" : "");
            g_pathsLogged = paths;
        }
        // Stop 64: the view's words as the game left them (0x2F4 base, 0x2F8 shape, 0x300 FOV degrees), on change.
        static float last[3] = {-1.0f, -1.0f, -1.0f};
        float now[3];
        std::memcpy(now, rdram + kMainView + 0x2F4u, 8);
        std::memcpy(&now[2], rdram + kMainView + 0x300u, 4);
        if (std::fabs(now[0] - last[0]) > 0.001f || std::fabs(now[1] - last[1]) > 0.001f || std::fabs(now[2] - last[2]) > 0.01f)
        {
            std::fprintf(stderr, "[fov] vblank 2F4 %.4f 2F8 %.4f 300 %.3f\n", now[0], now[1], now[2]);
            std::memcpy(last, now, sizeof(now));
        }
    }
    if (wide)
    {
        if (!g_originalsRead)
        {
            // The game's values, unless it has not set them yet (then the known ones above).
            uint32_t fov = 0u;
            std::memcpy(&fov, rdram + kMainView + 0x2F8u, 4);
            if (fov != 0u && fov != kFovWide)
                g_fovOriginal = fov;
            g_originalsRead = true;
        }
        // Stop 67: 0x4FB250 (the angle) is no longer written here; viewFrame above widens the angle the game set.
        std::memcpy(rdram + kMainView + 0x2F8u, &kFovWide, 4);
        g_wroteWide = true;
    }
    else if (g_wroteWide)
    {
        std::memcpy(rdram + kMainView + 0x2F8u, &g_fovOriginal, 4);
        g_wroteWide = false;
    }
    if (!wide && g_angleWidened)
    {
        // Widescreen turned off while playing: the game's own angle back, unless it has set a new one since.
        uint32_t bits = 0u;
        std::memcpy(&bits, rdram + kMainView + 0x300u, 4);
        if (bits == g_angleWritten)
            std::memcpy(rdram + kMainView + 0x300u, &g_angleGame, 4);
        g_angleWidened = false;
    }
    const int aspect = (!wide || g_ps2tkMovieId.load(std::memory_order_relaxed) >= 0) ? 0 : 1;
    if (aspect != g_aspect && dodpcsx2::active())
    {
        dodpcsx2::setAspect(static_cast<uint32_t>(aspect));
        g_aspect = aspect;
    }
}
