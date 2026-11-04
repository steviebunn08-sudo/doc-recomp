// Ours: what dod_pcsx2_gs.cpp expects from the rest of PS2Recomp-Fixer's runtime, which this port does not have (yet).
#include <atomic>
#include <cstdint>

std::atomic<uint64_t> g_dodIopEeCyclesTotal{0}; // Fixer counts EE cycles handed to the IOP; only a diagnostic here
extern "C" void ps2_ipu_report(void) {}         // Fixer's IPU (movies) report; no IPU here yet

// Ours: DoC's external-GS install (main.cpp patch 0035 calls it before PS2Runtime::run). PCSX2's GS is used when
// pcsx2gs.dll sits next to the exe and PS2TK_GS=pcsx2 is set (opt-in for now). Settings:
//   PS2TK_GS_SCALE   internal resolution 1..8 (default 4)
//   PS2TK_GS_VSYNC   0 off / 1 on (default) / 2 mailbox
//   PS2TK_GS_TEXTURES  folder holding replacements/ (an HD texture pack in PCSX2's layout, e.g. ...\SLUS-21419)
// PCSX2's GameIndex GS fixes for SLUS-21419 are always applied.
#include "dod_pcsx2_gs.h"
#include "runtime/ps2tk_gs_hooks.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <chrono>
#include <vector>

namespace
{
    int envInt(const char *name, int fallback, int lo, int hi)
    {
        const char *v = std::getenv(name);
        if (!v || !*v)
            return fallback;
        const int n = std::atoi(v);
        return n < lo ? lo : (n > hi ? hi : n);
    }

    // PS2TK_GS_SNAPSHOT=250,340,... (tests): PCSX2's picture as gs_<s>.bmp at those seconds after start.
    void hostTickWithSnapshots()
    {
        dodpcsx2::hostTick();
        static std::vector<int> at = [] {
            std::vector<int> v;
            if (const char *e = std::getenv("PS2TK_GS_SNAPSHOT"))
                for (const char *c = e; *c;)
                {
                    v.push_back(std::atoi(c));
                    while (*c && *c != ',')
                        ++c;
                    if (*c)
                        ++c;
                }
            return v;
        }();
        static const auto start = std::chrono::steady_clock::now();
        const int sec = static_cast<int>(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        for (int &t : at)
            if (t >= 0 && sec >= t)
            {
                char name[64];
                std::snprintf(name, sizeof(name), "gs_%d.bmp", t);
                dodpcsx2::requestSnapshot(name);
                t = -1;
            }
    }

    bool attachGs(void *window)
    {
        if (!dodpcsx2::attach(window))
            return false;
        ps2tk_gs::Hooks &h = ps2tk_gs::hooks();
        h.gif = &dodpcsx2::gif;
        h.vsync = &dodpcsx2::vsync;
        h.reset = &dodpcsx2::reset;
        std::fprintf(stderr, "[gs] PCSX2's GS presents (pcsx2gs.dll)\n");
        return true;
    }
}

void ps2tkGsInstall()
{
    // Opt-in while it is being brought up (the toolkit's docs/pcsx2gs-plan.md: the picture is still black).
    const char *mode = std::getenv("PS2TK_GS");
    if (!mode || std::strcmp(mode, "pcsx2") != 0)
        return;
    // PCSX2 GameIndex, SLUS-21419: autoFlush 1 (lighting), halfPixelOffset 5 (ghosting), nativeScaling 2
    // (post-processing), recommendedBlendingLevel 4 (light brightness).
    std::string options = "autoflush=1;half_pixel_offset=5;native_scaling=2;blending=4;anisotropy=16";
    if (const char *tex = std::getenv("PS2TK_GS_TEXTURES"); tex && *tex)
        options += std::string(";texture_dir=") + tex + ";texture_precache=1";
    dodpcsx2::configure("pcsx2", envInt("PS2TK_GS_SCALE", 4, 1, 8), envInt("PS2TK_GS_VSYNC", 1, 0, 2), options.c_str());
    ps2tk_gs::Hooks &h = ps2tk_gs::hooks();
    h.attach = &attachGs;
    h.hostTick = &hostTickWithSnapshots;
    h.shutdown = &dodpcsx2::shutdown;
}
