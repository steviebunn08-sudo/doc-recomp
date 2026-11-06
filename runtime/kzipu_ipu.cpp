// PCSX2's IPU (the PS2's MPEG-2 decoder) as Dirge of Cerberus's IPU, through kzipu (KillzoneRecomp's ext/kzipu by
// drakolordx7, GPL-3.0+, external/kzipu here), built from PCSX2 646df006a4. The wiring follows KillzoneRecomp's
// src/kz_ipu.cpp: the game's own libmpeg and libipu run as recompiled code (overlay f68b7a81, see
// tools/recomp_overlays.py) and reach the IPU through its registers and DMA channels 3 and 4.
//
// kzipu runs nothing by itself. Every access runs all IPU work that is due, so to the game the IPU is a very fast
// decoder. PS2TK_IPU=off leaves the IPU unimplemented, as it was before patch 0055.
#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_host_ipu.h"
#include "kzipu.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace
{
    PS2Runtime *g_runtime = nullptr;

    uint8_t *dmaPtr(void *, uint32_t addr, uint32_t bytes, bool)
    {
        PS2Memory &mem = g_runtime->memory();
        if (addr & 0x80000000u) // SPR bit
        {
            const uint32_t off = addr & 0x3FF0u;
            return off + bytes <= PS2_SCRATCHPAD_SIZE ? mem.getScratchpad() + off : nullptr;
        }
        addr &= 0x1FFFFFF0u;
        return addr + bytes <= PS2_RAM_SIZE ? mem.getRDRAM() + addr : nullptr;
    }

    void onIntc(void *)
    {
        g_runtime->eeScheduler().dispatchIrq(false, 8u); // INTC_IPU
    }

    void onDmacIrq(void *, int channel)
    {
        g_runtime->memory().writeIORegister(kPs2HostIpuRaiseDmac, static_cast<uint32_t>(channel));
        g_runtime->drainCompletedDmacHandlers(g_runtime->memory().getRDRAM());
    }

    void onLog(void *, int level, const char *msg)
    {
        if (level <= 1)
            std::cerr << "[kzipu] " << msg << std::endl;
    }

    uint32_t read32(uint32_t a)
    {
        kzipuStep();
        return kzipuReadReg32(a);
    }
    void write32(uint32_t a, uint32_t v)
    {
        kzipuWriteReg32(a, v);
        kzipuStep();
    }
    uint64_t read64(uint32_t a)
    {
        kzipuStep();
        return kzipuReadReg64(a);
    }
    void write64(uint32_t a, uint64_t v)
    {
        kzipuWriteReg64(a, v);
        kzipuStep();
    }
    void fifoWrite(const void *qword)
    {
        kzipuWriteInFifo(qword, 1);
        kzipuStep();
    }
    void fifoRead(void *qword)
    {
        kzipuStep();
        if (kzipuReadOutFifo(qword, 1) == 0)
            std::memset(qword, 0, 16);
    }
    void dmacEnable(bool enabled)
    {
        kzipuSetDmacEnabled(enabled);
        kzipuStep();
    }
    void poll()
    {
        kzipuStep();
    }
}

bool ps2tkIpuInstall(PS2Runtime &runtime)
{
    const char *mode = std::getenv("PS2TK_IPU");
    if (mode && std::strcmp(mode, "off") == 0)
    {
        std::cerr << "[ipu] off (PS2TK_IPU=off)" << std::endl;
        return false;
    }
    g_runtime = &runtime;
    KzipuConfig cfg{};
    cfg.dmaPtr = &dmaPtr;
    cfg.intc = &onIntc;
    cfg.dmacIrq = &onDmacIrq;
    cfg.log = &onLog;
    if (!kzipuInit(cfg))
    {
        std::cerr << "[ipu] kzipu failed to start: no movies" << std::endl;
        return false;
    }
    PS2HostIpu hooks;
    hooks.handles = &kzipuHandlesAddress;
    hooks.read32 = &read32;
    hooks.write32 = &write32;
    hooks.read64 = &read64;
    hooks.write64 = &write64;
    hooks.fifoWrite = &fifoWrite;
    hooks.fifoRead = &fifoRead;
    hooks.dmacEnable = &dmacEnable;
    hooks.poll = &poll;
    ps2SetHostIpu(hooks);
    std::cerr << "[ipu] PCSX2 IPU through kzipu" << std::endl;
    return true;
}
