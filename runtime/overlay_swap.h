// Runtime-loaded code overlays: see tools/recomp_overlays.py and overlay_swap.cpp.
#pragma once

#include <cstdint>

class PS2Runtime;
struct R5900Context;

struct Ps2tkOverlaySlot
{
    uint32_t address;
    void (*fn)(uint8_t *, R5900Context *, PS2Runtime *);
};

struct Ps2tkOverlay
{
    const char *name;
    uint32_t hash; // CRC-32 of the image's first g_ps2tkOverlayHashLen bytes
    uint32_t size;
    const Ps2tkOverlaySlot *slots;
    const unsigned *slotCount;
};
