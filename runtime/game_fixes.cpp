// Small fixes to this game's own code, applied by replacing a guest function.
#include "ps2_runtime.h"

#include <cstdlib>
#include <cstring>

namespace
{
    PS2Runtime::RecompiledFunction g_drawLogoSprite = nullptr;

    // The SQUARE ENIX logo at boot. Thread 0x2439B8 draws two sprites a frame through 0x2437E0: a full-screen one from the
    // image's black corner, then the logo. Both have Z 0xFFFFFF and the context's depth test is GREATER (TEST_1 0x70000,
    // the value the game's own library sets), so through PCSX2's GS the first sprite passes and the logo is rejected,
    // and the screen stays black. Why it shows on a PS2 and in PCSX2 itself is not known.
    // The first sprite adds nothing, since the frame was cleared to black, so skip it. 0x2437E0 has no other callers.
    // Arguments: a0-a3 x0, y0, x1, y1, t0-t3 u0, v0, u1, v1. PS2TK_LOGO_FIX=off leaves the game's calls alone.
    void drawLogoSprite(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t u1 = getRegU32(ctx, 10);
        const uint32_t v1 = getRegU32(ctx, 11);
        if (u1 == 2u && v1 == 2u)
        {
            ctx->pc = getRegU32(ctx, 31);
            return;
        }
        g_drawLogoSprite(rdram, ctx, runtime);
    }
}

void ps2tkWidescreenInstall(PS2Runtime &runtime); // widescreen.cpp (stop 47)
void ps2tkUsbHidInstall(PS2Runtime &runtime);     // usb_hid.cpp (stop 52)

void ps2tkGameFixesInstall(PS2Runtime &runtime)
{
    ps2tkWidescreenInstall(runtime);
    ps2tkUsbHidInstall(runtime);
    const char *v = std::getenv("PS2TK_LOGO_FIX");
    if (v != nullptr && std::strcmp(v, "off") == 0)
        return;
    constexpr uint32_t kDrawLogoSprite = 0x2437E0u;
    if (runtime.hasFunction(kDrawLogoSprite))
    {
        g_drawLogoSprite = runtime.lookupFunction(kDrawLogoSprite);
        runtime.replaceFunction(kDrawLogoSprite, drawLogoSprite);
    }
}
