// The game's side of kzbridge.dll: kzvu.h's and kzipu.h's C++ functions (the ones the port calls) as calls into the
// DLL's C interface. Built only when the game is compiled by something other than MSVC (llvm-mingw); the MSVC build
// links kzvu.lib and kzipu.lib directly. See kzbridge_c.h.
// GPL-3.0+ (calls PCSX2 code).
#include "kzbridge_c.h"

#include <string>

#include "kzipu.h"
#include "kzvu.h"

bool kzvuInit(const KzvuConfig& cfg, std::string* err)
{
    char buf[512] = {};
    const bool ok = kzb_vu_init(&cfg, buf, sizeof(buf)) != 0;
    if (err)
        *err = buf;
    return ok;
}
uint8_t* kzvuCodeMem() { return kzb_vu_code_mem(); }
uint8_t* kzvuDataMem() { return kzb_vu_data_mem(); }
void kzvuMicroWritten(uint32_t offset, uint32_t size) { kzb_vu_micro_written(offset, size); }
void kzvuSetTop(uint32_t top, uint32_t itop) { kzb_vu_set_top(top, itop); }
void kzvuSetFBRST(uint32_t fbrst) { kzb_vu_set_fbrst(fbrst); }
uint32_t kzvuExecute(uint32_t startPcBytes, uint32_t maxCycles) { return kzb_vu_execute(startPcBytes, maxCycles); }
uint32_t kzvuContinue(uint32_t maxCycles) { return kzb_vu_continue(maxCycles); }
bool kzvuRunning() { return kzb_vu_running() != 0; }
uint32_t kzvuVpuStat() { return kzb_vu_vpu_stat(); }
uint8_t* kzvu0CodeMem() { return kzb_vu0_code_mem(); }
uint8_t* kzvu0DataMem() { return kzb_vu0_data_mem(); }
void kzvu0MicroWritten(uint32_t offset, uint32_t size) { kzb_vu0_micro_written(offset, size); }
Kzvu0CallOut kzvu0Call(const Kzvu0Host& host, uint32_t startPcBytes, uint32_t maxCycles, uint32_t fbrst)
{
    Kzvu0CallOut out{};
    kzb_vu0_call(&host, startPcBytes, maxCycles, fbrst, &out.tpc, &out.vpuStat);
    return out;
}

bool kzipuInit(const KzipuConfig& cfg) { return kzb_ipu_init(&cfg) != 0; }
bool kzipuHandlesAddress(uint32_t addr) { return kzb_ipu_handles_address(addr) != 0; }
uint32_t kzipuReadReg32(uint32_t addr) { return kzb_ipu_read32(addr); }
uint64_t kzipuReadReg64(uint32_t addr) { return kzb_ipu_read64(addr); }
void kzipuWriteReg32(uint32_t addr, uint32_t value) { kzb_ipu_write32(addr, value); }
void kzipuWriteReg64(uint32_t addr, uint64_t value) { kzb_ipu_write64(addr, value); }
uint32_t kzipuWriteInFifo(const void* qwords, uint32_t count) { return kzb_ipu_write_in_fifo(qwords, count); }
uint32_t kzipuReadOutFifo(void* qwords, uint32_t count) { return kzb_ipu_read_out_fifo(qwords, count); }
void kzipuSetDmacEnabled(bool enabled) { kzb_ipu_set_dmac_enabled(enabled ? 1 : 0); }
uint32_t kzipuStep(uint32_t maxEvents) { return kzb_ipu_step(maxEvents); }
