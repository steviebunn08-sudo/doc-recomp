// Ours: what dod_pcsx2_gs.cpp expects from the rest of PS2Recomp-Fixer's runtime, which this port does not have (yet).
#include <atomic>
#include <cstdint>

std::atomic<uint64_t> g_dodIopEeCyclesTotal{0}; // Fixer counts EE cycles handed to the IOP; only a diagnostic here
extern "C" void ps2_ipu_report(void) {}         // Fixer's IPU (movies) report; no IPU here yet
