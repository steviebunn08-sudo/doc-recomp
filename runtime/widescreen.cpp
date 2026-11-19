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
