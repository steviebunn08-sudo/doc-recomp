// Movie sound diagnostics (stop 42). PS2TK_MOVIE_AUDIO_LOG=1 logs each call of the movie player's audioDecSendToIOP.
//
// The movie player (overlay f68b7a81) links Sony's movie sample's audio decoder. Its AudioDec is at 0xAC1D80:
// +0x00 state (0 preset, 1 header, 2 playing, 3 stopped), +0x30 EE ring, +0x34 its read position, +0x38 bytes in it,
// +0x3C its size (0x30000), +0x44 the IOP buffer (looped by the SPU2's AutoDMA), +0x48 its size (0xC000, 256 ms),
// +0x4C where the EE writes next, +0x54 bytes sent in all. audioDecSendToIOP (0xAA5588) asks sdrdrv where the SPU2
// is reading (sceSdRemote(1, 0x8100 = block transfer status, 0) at 0xAA5620) and fills the IOP buffer from +0x4C up to
// 1 KB short of that. Anything it does not refill in time is played again 256 ms later.
#include "ps2_runtime.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    constexpr uint32_t kSendToIop = 0xAA5588u;
    constexpr uint32_t kSdRemote = 0xAB1F58u;
    constexpr uint32_t kAudioDec = 0xAC1D80u;
    constexpr uint32_t kQueuePush = 0xAABA18u; // display queue (stop 39): push from the decoder, pop at GS FINISH
    constexpr uint32_t kQueuePop = 0xAABB48u;
    constexpr uint32_t kQueue = 0xAC1B40u;     // +28 count

    PS2Runtime::RecompiledFunction g_sendToIop = nullptr;
    PS2Runtime::RecompiledFunction g_sdRemote = nullptr;
    PS2Runtime::RecompiledFunction g_push = nullptr;
    PS2Runtime::RecompiledFunction g_pop = nullptr;
    uint32_t g_pushes = 0, g_pops = 0;
    uint32_t g_lastStatus = 0;
    bool g_statusFresh = false;

    uint32_t word(const uint8_t *rdram, uint32_t address)
    {
        uint32_t v;
        std::memcpy(&v, rdram + (address & 0x1FFFFFFu), 4u);
        return v;
    }

    double nowMs()
    {
        static const auto start = std::chrono::steady_clock::now();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }

    void sdRemote(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t command = getRegU32(ctx, 5);
        const uint32_t ra = getRegU32(ctx, 31);
        g_sdRemote(rdram, ctx, runtime);
        if (command == 0x8100u && ctx->pc == ra)
        {
            g_lastStatus = getRegU32(ctx, 2) & 0xFFFFFFu;
            g_statusFresh = true;
        }
    }

    void queuePush(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        ++g_pushes;
        g_push(rdram, ctx, runtime);
    }

    void queuePop(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        ++g_pops;
        g_pop(rdram, ctx, runtime);
    }

    void sendToIop(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t ad = getRegU32(ctx, 4);
        if (ad == kAudioDec)
        {
            const uint32_t state = word(rdram, ad + 0x00u), buffered = word(rdram, ad + 0x38u);
            const uint32_t iopBuff = word(rdram, ad + 0x44u), iopSize = word(rdram, ad + 0x48u);
            const uint32_t writePos = word(rdram, ad + 0x4Cu), total = word(rdram, ad + 0x54u);
            // The SPU2's position at the previous call and how far ahead of the write position it was.
            const int32_t readPos = g_statusFresh ? static_cast<int32_t>(g_lastStatus - iopBuff) : -1;
            const int32_t gap = (readPos >= 0 && iopSize != 0u)
                                    ? static_cast<int32_t>((static_cast<uint32_t>(readPos) + iopSize - writePos) % iopSize)
                                    : -1;
            std::fprintf(stderr, "[movie-audio] %.1f ms field %u state %u ee-ring %u write %u sent %u spu-read %d free %d pics %u/%u queue %u\n",
                         nowMs(), word(rdram, 0xAC0094u), state, buffered, writePos, total, readPos, gap, g_pushes, g_pops,
                         word(rdram, kQueue + 28u));
            g_statusFresh = false;
        }
        g_sendToIop(rdram, ctx, runtime);
    }
}

// Called by overlay_swap.cpp each time the movie player becomes the active overlay.
void ps2tkMovieAudioDiagInstall(PS2Runtime::RecompiledFunction *slots, uint32_t slotBase)
{
    static const bool on = std::getenv("PS2TK_MOVIE_AUDIO_LOG") != nullptr;
    if (!on)
        return;
    PS2Runtime::RecompiledFunction &send = slots[(kSendToIop - slotBase) / 4u];
    PS2Runtime::RecompiledFunction &remote = slots[(kSdRemote - slotBase) / 4u];
    if (send == nullptr || remote == nullptr)
        return;
    g_sendToIop = send;
    g_sdRemote = remote;
    send = sendToIop;
    remote = sdRemote;
    PS2Runtime::RecompiledFunction &push = slots[(kQueuePush - slotBase) / 4u];
    PS2Runtime::RecompiledFunction &pop = slots[(kQueuePop - slotBase) / 4u];
    if (push != nullptr && pop != nullptr)
    {
        g_push = push;
        g_pop = pop;
        push = queuePush;
        pop = queuePop;
    }
}
