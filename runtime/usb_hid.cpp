// Stop 52: keyboard and mouse, through the game's own USB keyboard and mouse support.
//
// The US disc supports a USB keyboard and mouse itself (its options have a keyboard set-up screen, and MobyGames lists
// PS2 USB keyboard and mouse support). The drivers are Square's own: squsb / sqmouse / sqkbd in hid000.erx (KEL.DAT),
// loaded by the PlayOnline memory manager. They run in the port and register their SIF RPC servers (0x1F00 mouse,
// 0x1F10 keyboard), but their USB driver registration (usbd:4, sceUsbdRegisterLdd) has no USB stack behind it, so no
// device ever attaches and the game sees no mouse or keyboard.
//
// The EE side, found in the executable (all calls go through the SIF call wrapper at 0x427B04, sceSifCallRpc with a
// default end function):
//   input set-up 0x2541E0: keyboard 0x427B28 (bind 0x1F10) and 0x427C60 (open port 0), mouse 0x42A048 (bind 0x1F00) and
//     0x42A1E8 (open: cursor x 8..504, y 8..440, wheel 0..256), cursor start 256,224.
//   every frame 0x254388: mouse 0x42A398, keyboard 0x428340, each "connected?", then the game's own handling
//     (0x255138 mouse: cursor and look deltas, scaled by the game's own sensitivity at 0x4DF828; 0x2555D0 keyboard).
//   mouse read: RPC fn = port, no wait, 64-byte reply at 0x48B100 + port*64:
//     +0 u32 count, +4 s16 dx, +6 s16 dy, +8 u16 buttons (1 left, 2 right, 4 middle), +A s16 wheel, +C u32 new data,
//     +14 u32 connected.
//   keyboard open: fn 0x100|port, waits. Keyboard reads, no wait, all with the same 64-byte reply at 0x48AEB0 + port*64:
//     fn port (every frame, 0x428340), 0x200|port (the first after the open), 0x300|port|lights<<16 (sets the lights):
//     +0 the 8-byte USB boot report (modifiers, 0, six key usages), +29 u8 report length (8), +2A u8 LEDs
//     (1 Num Lock, 2 Caps Lock, 4 Scroll Lock), +3C u8 connected, +3D u8 new report. The first read after the open has
//     end function 0x427EA8, which clears the port's busy byte at 0x48A5E8 + port.
//
// With keyboard and mouse on, this wrapper answers those calls itself, as the drivers would with a USB keyboard and
// mouse on port 0, from the PC's keyboard and mouse (usb_hid_host.cpp); everything else goes to sceSifCallRpc as before.
// Until they are plugged in (auto: the first key or click in the game, usb_hid_host.cpp), the drivers answer as
// before; turned off while playing, both read as unplugged. PS2TK_KBM=auto (default) | off | on.
// Addresses in comments are the US ones; each release's are in doc_region.h.
#include "doc_region.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

// usb_hid_host.cpp (Win32)
bool ps2tkKbmActive();
int ps2tkKbmMode();
bool ps2tkKbmTakeMouse(int &dx, int &dy, int &wheel, uint32_t &buttons);
void ps2tkKbmKeyboardReport(uint8_t report[8], uint8_t &leds);
// Stop 56: the game's settings in its RAM (game_controls.cpp), zoom held instead of toggled (pad_options.cpp).
extern std::atomic<uint8_t *> g_ps2tkRdram;
int ps2tkGameActionZoom();
int ps2tkGameKeysFor(int index, int *vks, int max);
int ps2tkGameMouseBitsFor(int index);
bool ps2tkZoomHold(int source, bool held);
int ps2tkKbmUsageForVk(int vk);
void ps2tkGameControlsInstall(PS2Runtime &runtime);

namespace
{
    constexpr uint32_t kCallRpcWrapper = DOC_HID_CALL_RPC;
    constexpr uint32_t kMouseClient = DOC_HID_MOUSE_CLIENT;
    constexpr uint32_t kKeyboardClient = DOC_HID_KEYBOARD_CLIENT;
    constexpr uint32_t kKeyboardOpenedEnd = DOC_HID_KEYBOARD_OPENED_END; // clears the port's busy byte
    constexpr uint32_t kKeyboardBusy = DOC_HID_KEYBOARD_BUSY;
    constexpr uint32_t kDefaultEnd = DOC_HID_DEFAULT_END; // jr ra

    PS2Runtime::RecompiledFunction g_callRpc = nullptr;
    std::atomic<bool> g_answering{false}; // set once keyboard and mouse has been on: from then on, we answer
    uint8_t g_lastReport[8] = {};
    bool g_reportSent = false;

    inline uint8_t *guest(uint8_t *rdram, uint32_t address)
    {
        return rdram + (address & 0x01FFFFFFu);
    }

    void put16(uint8_t *p, int v)
    {
        const int16_t s = static_cast<int16_t>(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));
        std::memcpy(p, &s, 2);
    }
    void put32(uint8_t *p, uint32_t v)
    {
        std::memcpy(p, &v, 4);
    }

    void mouseReply(uint8_t *reply, uint32_t port)
    {
        std::memset(reply, 0, 64);
        if (port != 0u || !ps2tkKbmActive())
            return; // unplugged
        int dx = 0, dy = 0, wheel = 0;
        uint32_t buttons = 0u;
        ps2tkKbmTakeMouse(dx, dy, wheel, buttons);
        // Stop 56: Zoom on a mouse button, held instead of toggled (pad_options.cpp).
        if (const uint32_t zoom = static_cast<uint32_t>(ps2tkGameMouseBitsFor(ps2tkGameActionZoom())))
        {
            const uint32_t low = zoom & (~zoom + 1u);
            buttons = ps2tkZoomHold(2, (buttons & zoom) != 0u) ? (buttons | low) : (buttons & ~zoom);
        }
        put32(reply + 0x0, 1u);
        put16(reply + 0x4, dx);
        put16(reply + 0x6, dy);
        put16(reply + 0x8, static_cast<int>(buttons & 0xFFFFu));
        put16(reply + 0xA, wheel);
        put32(reply + 0xC, 1u);
        put32(reply + 0x14, 1u);
    }

    void keyboardReply(uint8_t *reply, uint32_t port)
    {
        std::memset(reply, 0, 64);
        if (port != 0u || !ps2tkKbmActive())
        {
            g_reportSent = false;
            return; // unplugged
        }
        uint8_t report[8] = {};
        uint8_t leds = 0u;
        ps2tkKbmKeyboardReport(report, leds);
        // Stop 56: Zoom on a key, held instead of toggled (pad_options.cpp): the first zoom key's usage is taken out of
        // the report or put in.
        int zoomKeys[4];
        const int zoomCount = ps2tkGameKeysFor(ps2tkGameActionZoom(), zoomKeys, 4);
        if (zoomCount > 0)
        {
            bool held = false;
            int first = 0;
            for (int z = 0; z < zoomCount; ++z)
            {
                const int usage = ps2tkKbmUsageForVk(zoomKeys[z]);
                first = first ? first : usage;
                for (int i = 2; i < 8; ++i)
                    if (usage && report[i] == usage)
                    {
                        held = true;
                        report[i] = 0u;
                    }
            }
            if (ps2tkZoomHold(1, held) && first)
                for (int i = 2; i < 8; ++i)
                    if (report[i] == 0u)
                    {
                        report[i] = static_cast<uint8_t>(first);
                        break;
                    }
            // Keep the usages packed at the front, as a keyboard sends them.
            int out = 2;
            for (int i = 2; i < 8; ++i)
                if (report[i])
                    report[out++] = report[i];
            while (out < 8)
                report[out++] = 0u;
        }
        std::memcpy(reply, report, 8);
        reply[0x29] = 8u;
        reply[0x2A] = leds;
        reply[0x3C] = 1u;
        // A USB keyboard reports when something changes.
        reply[0x3D] = (!g_reportSent || std::memcmp(report, g_lastReport, 8) != 0) ? 1u : 0u;
        std::memcpy(g_lastReport, report, 8);
        g_reportSent = true;
    }

    // a0 client, a1 function, a2 mode, a3 send, t0 send size, t1 receive, t2 receive size, t3 end function,
    // 0(sp) end parameter.
    void callRpc(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t client = getRegU32(ctx, 4) & 0x01FFFFFFu;
        if (client == kMouseClient)
            g_ps2tkRdram.store(rdram, std::memory_order_relaxed);
        if (client != kMouseClient && client != kKeyboardClient)
        {
            g_callRpc(rdram, ctx, runtime);
            return;
        }
        if (!g_answering.load(std::memory_order_relaxed))
        {
            if (!ps2tkKbmActive())
            {
                g_callRpc(rdram, ctx, runtime); // never turned on: the drivers answer, as before stop 52
                return;
            }
            g_answering.store(true);
            std::fprintf(stderr, "[kbm] answering the game's USB mouse and keyboard calls\n");
        }
        const uint32_t function = getRegU32(ctx, 5);
        const uint32_t receive = getRegU32(ctx, 9);
        const uint32_t receiveSize = getRegU32(ctx, 10);
        const uint32_t endFunction = getRegU32(ctx, 11);
        const uint32_t endParameter = *reinterpret_cast<const uint32_t *>(guest(rdram, getRegU32(ctx, 29)));
        if (client == kMouseClient)
        {
            if (receive != 0u && receiveSize >= 64u)
                mouseReply(guest(rdram, receive), function);
        }
        else
        {
            const uint32_t kind = function & 0xFF00u, port = function & 0xFFu;
            if (kind != 0x100u && receive != 0u && receiveSize >= 64u)
                keyboardReply(guest(rdram, receive), port);
            else if (receive != 0u && receiveSize != 0u && receiveSize <= 64u)
                std::memset(guest(rdram, receive), 0, receiveSize); // open (0x100): nothing read back
            if (kind > 0x300u)
            {
                static int logged = 0;
                if (logged++ < 8)
                    std::fprintf(stderr, "[kbm] keyboard RPC fn=0x%x not known; answered with zeros\n", function);
            }
        }
        if (endFunction == kKeyboardOpenedEnd)
            *guest(rdram, kKeyboardBusy + (endParameter & 1u)) = 0u;
        else if (endFunction != 0u && endFunction != kDefaultEnd)
        {
            static int logged = 0;
            if (logged++ < 8)
                std::fprintf(stderr, "[kbm] end function 0x%x not run\n", endFunction);
        }
        SET_GPR_U32(ctx, 2, 0u);
        ctx->pc = getRegU32(ctx, 31);
    }
}

// Before the game runs (game_fixes.cpp).
void ps2tkUsbHidInstall(PS2Runtime &runtime)
{
    if (!runtime.hasFunction(kCallRpcWrapper))
        return;
    g_callRpc = runtime.lookupFunction(kCallRpcWrapper);
    runtime.replaceFunction(kCallRpcWrapper, callRpc);
    ps2tkGameControlsInstall(runtime); // stop 56: the game's settings block
    std::fprintf(stderr, "[kbm] keyboard and mouse: the game's own USB support, %s\n",
                 ps2tkKbmMode() == 0 ? "off" : (ps2tkKbmMode() == 1 ? "auto (plugged in at the first key or click)" : "on"));
}
