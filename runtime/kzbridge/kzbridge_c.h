// kzbridge: kzvu (VU0/VU1) and kzipu (IPU) behind a C interface, in one DLL built with MSVC (stop 74).
// The game itself can then be compiled by another compiler (llvm-mingw clang): C++ names and std::string do not
// cross the DLL boundary, only C functions, plain structs and pointers. The structs are kzvu.h's / kzipu.h's own
// (plain data, same layout on both compilers). kzbridge_client.cpp gives the game the C++ functions of kzvu.h and
// kzipu.h on top of these, so runtime/kzvu_vu1.cpp and runtime/kzipu_ipu.cpp do not change.
// GPL-3.0+ (links PCSX2 code).
#pragma once

#include <stdint.h>

#ifdef KZBRIDGE_BUILD
#define KZB_API extern "C" __declspec(dllexport)
#else
#define KZB_API extern "C" __declspec(dllimport)
#endif

struct KzvuConfig;
struct Kzvu0Host;
struct KzipuConfig;

KZB_API int kzb_abi_version(void); // 1

// kzvu
KZB_API int kzb_vu_init(const KzvuConfig* cfg, char* err, int errSize); // 1 = ok
KZB_API uint8_t* kzb_vu_code_mem(void);
KZB_API uint8_t* kzb_vu_data_mem(void);
KZB_API void kzb_vu_micro_written(uint32_t offset, uint32_t size);
KZB_API void kzb_vu_set_top(uint32_t top, uint32_t itop);
KZB_API void kzb_vu_set_fbrst(uint32_t fbrst);
KZB_API uint32_t kzb_vu_execute(uint32_t startPcBytes, uint32_t maxCycles);
KZB_API uint32_t kzb_vu_continue(uint32_t maxCycles);
KZB_API int kzb_vu_running(void);
KZB_API uint32_t kzb_vu_vpu_stat(void);
KZB_API uint8_t* kzb_vu0_code_mem(void);
KZB_API uint8_t* kzb_vu0_data_mem(void);
KZB_API void kzb_vu0_micro_written(uint32_t offset, uint32_t size);
KZB_API void kzb_vu0_call(const Kzvu0Host* host, uint32_t startPcBytes, uint32_t maxCycles, uint32_t fbrst,
                          uint32_t* tpc, uint32_t* vpuStat);

// kzipu
KZB_API int kzb_ipu_init(const KzipuConfig* cfg); // 1 = ok
KZB_API int kzb_ipu_handles_address(uint32_t addr);
KZB_API uint32_t kzb_ipu_read32(uint32_t addr);
KZB_API uint64_t kzb_ipu_read64(uint32_t addr);
KZB_API void kzb_ipu_write32(uint32_t addr, uint32_t value);
KZB_API void kzb_ipu_write64(uint32_t addr, uint64_t value);
KZB_API uint32_t kzb_ipu_write_in_fifo(const void* qwords, uint32_t count);
KZB_API uint32_t kzb_ipu_read_out_fifo(void* qwords, uint32_t count);
KZB_API void kzb_ipu_set_dmac_enabled(int enabled);
KZB_API uint32_t kzb_ipu_step(uint32_t maxEvents);
