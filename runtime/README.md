# runtime/

Our side of the port: everything the recompiled EE code expects the PS2 to provide.

Planned modules: memory map, BIOS syscalls, threads, SIF RPC / IOP HLE (CDVD, memcard, pad, sound), DMA, VU1, GS backend, SPU2, IPU, input.

Empty until the licence decision in `docs/roadmap.md` is made, since it decides whether we build on PS2Recomp's GPL-3 runtime or write our own.
