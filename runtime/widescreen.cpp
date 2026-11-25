// Stop 47: true 16:9 widescreen (default since stop 48; PS2TK_WIDESCREEN=off for 4:3). The 3D world is drawn with a wider field of view and shown at
// 16:9, so it fills a 16:9 window without stretching; movies stay 4:3 (pillarboxed). The 2D HUD and menus are drawn
// by the game for 4:3, so at 16:9 they are widened like everything else (as with PCSX2's widescreen patch).
//
// The values come from the community PCSX2 widescreen patch for SLUS-21419 (CRC 44A5FA15) by Gabominated, shipped in
// PCSX2's patch collection (github.com/PCSX2/pcsx2_patches, patches/SLUS-21419_44A5FA15.pnach). Thank you. It changes:
//   0x4FB248 (word, a field-of-view value the game keeps in RAM)  1.18 -> 1.5733 (= 1.18 x 4/3)
//   0x4FB250 (word, "zoom")                                         73.5 -> 90.0
//   0x40C5D4 and 0x40C5F4 (lui $at, 0x3F80 -> 0x3FAB)               the 1.0 that 0x40C570 checks and stores as the
//                                                                   matrix's last element becomes 1.336 ("render y-fix")
// PCSX2 writes the two RAM words at every vertical blank; so do we. The code change is a second copy of the
// recompiled 0x40C570 with those two constants swapped, put in the function table when widescreen is on.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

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

namespace
{
    constexpr uint32_t kWideFunction = 0x40C570u;
    constexpr uint32_t kOneHi = 0x3F80u;  // 1.0f >> 16
    constexpr uint32_t kWideHi = 0x3FABu; // 1.336f >> 16
    std::atomic<bool> g_wide{false}; // stop 49: can change while playing (the Insert menu)
    inline int32_t wideLui(const R5900Context *ctx, int32_t value)
    {
        if (g_wide.load(std::memory_order_relaxed) && (ctx->pc == 0x40C5D4u || ctx->pc == 0x40C5F4u) && value == static_cast<int32_t>(kOneHi << 16))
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
#define sub_0040C570_0x40c570 ps2tk_widescreen_sub_0040C570
#include "sub_0040C570_0x40c570.cpp"
#undef sub_0040C570_0x40c570

namespace
{
    PS2Runtime *g_runtime = nullptr;
    int g_aspect = -1;
    // The game's own values of the two RAM words (stop 49: put back when widescreen is turned off while playing).
    uint32_t g_fovOriginal = 0x3F970A3Du, g_zoomOriginal = 0x42930000u; // 1.18, 73.5
    bool g_originalsRead = false, g_wroteWide = false;
    constexpr uint32_t kFovWide = 0x3FC962FCu, kZoomWide = 0x42B40000u; // 1.5733, 90.0
}

// Stop 64: the game's camera sets its horizontal field of view (degrees, 73.5 for the normal camera) each frame with
// 0x40C6A0 (one `swc1 $f12, 0x300($a0)` into the view at 0x4FAF50, so the word 0x4FB250). Replaced here so the FOV
// setting can widen the normal camera. PS2TK_FOV_LOG=1 logs each value the game sends.
// Seen in play64_1 (chapter 1): 73.5 the normal camera, 57 / 52 / 45 the closer aiming views, 37 / 25 the sniper
// scope, 52 once at start. Only angles from kFovMinScaled up are widened, so aiming and the scope stay the game's own.
// The setting is a percentage of the view's width (the tangent of half the angle): 100 % = the game's own.
namespace
{
    bool g_fovLog = false;
    float g_fovLastIn = -1.0f;
    uint32_t g_fovLastRa = 0u;
    std::atomic<int> g_fovPercent{100};
    constexpr float kFovMinScaled = 60.0f;
    constexpr int kFovMin = 75, kFovMax = 150;

    float fovFor(float gameDegrees)
    {
        const int pct = g_fovPercent.load(std::memory_order_relaxed);
        if (pct == 100 || !(gameDegrees >= kFovMinScaled) || gameDegrees >= 179.0f)
            return gameDegrees;
        constexpr float kRad = 3.14159265f / 180.0f;
        const float half = std::atan(std::tan(gameDegrees * 0.5f * kRad) * static_cast<float>(pct) / 100.0f);
        return std::fmin(2.0f * half / kRad, 170.0f);
    }
}

void ps2tkFovSet(int percent)
{
    g_fovPercent.store(percent < kFovMin ? kFovMin : percent > kFovMax ? kFovMax : percent);
}

int ps2tkFovPercent()
{
    return g_fovPercent.load();
}

void ps2tk_fov_sub_0040C6A0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    (void)runtime;
    const float in = ctx->f[12];
    const float out = fovFor(in);
    if (g_fovLog && (std::fabs(in - g_fovLastIn) > 0.01f || GPR_U32(ctx, 31) != g_fovLastRa))
    {
        uint32_t cur = 0u;
        std::memcpy(&cur, rdram + 0x4FB250u, 4);
        float curF = 0.0f;
        std::memcpy(&curF, &cur, 4);
        std::fprintf(stderr, "[fov] game %.3f -> %.3f (ra 0x%X, view 0x%X, word was %.3f)\n", in, out, GPR_U32(ctx, 31),
                     GPR_U32(ctx, 4), curF);
        g_fovLastIn = in;
        g_fovLastRa = GPR_U32(ctx, 31);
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
    if (runtime.hasFunction(kWideFunction))
        runtime.replaceFunction(kWideFunction, ps2tk_widescreen_sub_0040C570);
    if (runtime.hasFunction(0x40C6A0u))
        runtime.replaceFunction(0x40C6A0u, ps2tk_fov_sub_0040C6A0);
    if (const char *v = std::getenv("PS2TK_FOV_LOG"))
        g_fovLog = v[0] == '1';
    if (const char *v = std::getenv("PS2TK_FOV"))
        ps2tkFovSet(std::atoi(v));
    if (g_fovPercent.load() != 100)
        std::fprintf(stderr, "[fov] %d%% (normal camera %.1f -> %.1f degrees; aiming and the scope unchanged)\n",
                     g_fovPercent.load(), 73.5f, fovFor(73.5f));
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
        // Stop 64: the view's words as the game left them (0x2F4 base, 0x2F8 shape, 0x300 FOV degrees), on change.
        static float last[3] = {-1.0f, -1.0f, -1.0f};
        float now[3];
        std::memcpy(now, rdram + 0x4FB244u, 8);
        std::memcpy(&now[2], rdram + 0x4FB250u, 4);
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
            uint32_t fov = 0u, zoom = 0u;
            std::memcpy(&fov, rdram + 0x4FB248u, 4);
            std::memcpy(&zoom, rdram + 0x4FB250u, 4);
            if (fov != 0u && fov != kFovWide)
                g_fovOriginal = fov;
            if (zoom != 0u && zoom != kZoomWide)
                g_zoomOriginal = zoom;
            g_originalsRead = true;
        }
        std::memcpy(rdram + 0x4FB248u, &kFovWide, 4);
        std::memcpy(rdram + 0x4FB250u, &kZoomWide, 4);
        g_wroteWide = true;
    }
    else if (g_wroteWide)
    {
        std::memcpy(rdram + 0x4FB248u, &g_fovOriginal, 4);
        std::memcpy(rdram + 0x4FB250u, &g_zoomOriginal, 4);
        g_wroteWide = false;
    }
    const int aspect = (!wide || g_ps2tkMovieId.load(std::memory_order_relaxed) >= 0) ? 0 : 1;
    if (aspect != g_aspect && dodpcsx2::active())
    {
        dodpcsx2::setAspect(static_cast<uint32_t>(aspect));
        g_aspect = aspect;
    }
}
