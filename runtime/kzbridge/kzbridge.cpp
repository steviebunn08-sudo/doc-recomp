// kzbridge.dll (MSVC side): the C functions of kzbridge_c.h over kzvu.lib and kzipu.lib. See kzbridge_c.h.
// GPL-3.0+ (links PCSX2 code).
#define KZBRIDGE_BUILD 1
#include "kzbridge_c.h"

#include <cstring>
#include <string>

#include "kzipu.h"
#include "kzvu.h"

KZB_API int kzb_abi_version(void) { return 1; }

KZB_API int kzb_vu_init(const KzvuConfig* cfg, char* err, int errSize)
{
    std::string e;
    const bool ok = kzvuInit(*cfg, &e);
    if (err && errSize > 0)
    {
        std::strncpy(err, e.c_str(), static_cast<size_t>(errSize) - 1);
        err[errSize - 1] = '\0';
    }
    return ok ? 1 : 0;
}
KZB_API uint8_t* kzb_vu_code_mem(void) { return kzvuCodeMem(); }
KZB_API uint8_t* kzb_vu_data_mem(void) { return kzvuDataMem(); }
KZB_API void kzb_vu_micro_written(uint32_t offset, uint32_t size) { kzvuMicroWritten(offset, size); }
KZB_API void kzb_vu_set_top(uint32_t top, uint32_t itop) { kzvuSetTop(top, itop); }
KZB_API void kzb_vu_set_fbrst(uint32_t fbrst) { kzvuSetFBRST(fbrst); }
KZB_API uint32_t kzb_vu_execute(uint32_t startPcBytes, uint32_t maxCycles) { return kzvuExecute(startPcBytes, maxCycles); }
KZB_API uint32_t kzb_vu_continue(uint32_t maxCycles) { return kzvuContinue(maxCycles); }
KZB_API int kzb_vu_running(void) { return kzvuRunning() ? 1 : 0; }
KZB_API uint32_t kzb_vu_vpu_stat(void) { return kzvuVpuStat(); }
KZB_API uint8_t* kzb_vu0_code_mem(void) { return kzvu0CodeMem(); }
KZB_API uint8_t* kzb_vu0_data_mem(void) { return kzvu0DataMem(); }
KZB_API void kzb_vu0_micro_written(uint32_t offset, uint32_t size) { kzvu0MicroWritten(offset, size); }
KZB_API void kzb_vu0_call(const Kzvu0Host* host, uint32_t startPcBytes, uint32_t maxCycles, uint32_t fbrst,
                          uint32_t* tpc, uint32_t* vpuStat)
{
    const Kzvu0CallOut out = kzvu0Call(*host, startPcBytes, maxCycles, fbrst);
    *tpc = out.tpc;
    *vpuStat = out.vpuStat;
}

KZB_API int kzb_ipu_init(const KzipuConfig* cfg) { return kzipuInit(*cfg) ? 1 : 0; }
KZB_API int kzb_ipu_handles_address(uint32_t addr) { return kzipuHandlesAddress(addr) ? 1 : 0; }
KZB_API uint32_t kzb_ipu_read32(uint32_t addr) { return kzipuReadReg32(addr); }
KZB_API uint64_t kzb_ipu_read64(uint32_t addr) { return kzipuReadReg64(addr); }
KZB_API void kzb_ipu_write32(uint32_t addr, uint32_t value) { kzipuWriteReg32(addr, value); }
KZB_API void kzb_ipu_write64(uint32_t addr, uint64_t value) { kzipuWriteReg64(addr, value); }
KZB_API uint32_t kzb_ipu_write_in_fifo(const void* qwords, uint32_t count) { return kzipuWriteInFifo(qwords, count); }
KZB_API uint32_t kzb_ipu_read_out_fifo(void* qwords, uint32_t count) { return kzipuReadOutFifo(qwords, count); }
KZB_API void kzb_ipu_set_dmac_enabled(int enabled) { kzipuSetDmacEnabled(enabled != 0); }
KZB_API uint32_t kzb_ipu_step(uint32_t maxEvents) { return kzipuStep(maxEvents); }
