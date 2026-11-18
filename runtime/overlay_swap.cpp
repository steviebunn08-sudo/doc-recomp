// Runtime-loaded code overlays (Dirge of Cerberus stop 33).
//
// The game inflates code images from KEL.DAT into RAM at 0xAA0000 and enters them with `jr a2` to 0xAA0000
// (0x241A30 -> 0x23BFA4). In the ELF that address holds .kel_title, so without this file the entry ran the
// title's recompiled function. The overlay's own start-up never ran, and whatever it provides was missing: for
// Dragonfly GL, the AI behaviour for native 0x143(0x100), since the provider global 0x46D780 stayed null.
//
// tools/recomp_overlays.py recompiles every image. Each time the game enters 0xAA0000 this identifies the image
// now in RAM and points the function table's overlay range at its functions. The ELF's title functions go back in
// when the title is what is in RAM. Hashing only happens at that entry, so nothing here costs anything per frame.
#include "ps2_runtime.h"
#include "overlay_swap.h"

#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <utility>
#include <vector>

void ps2tkSetGuestEntryHook(uint32_t pc, void (*hook)(uint8_t *)); // patch 0054
void ps2tkMovieAudioDiagInstall(PS2Runtime::RecompiledFunction *slots, uint32_t slotBase); // movie_audio_diag.cpp

std::atomic<int> g_ps2tkMovieId{-1}; // stop 46: the movie playing (0xAA0000's a0), -1 when none

extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[];
extern const uint32_t g_ps2RecompiledFunctionTableBase;

extern const uint32_t g_ps2tkOverlayHashLen;
extern const unsigned g_ps2tkOverlayCount;
extern const Ps2tkOverlay g_ps2tkOverlays[];

namespace
{
    constexpr uint32_t kOverlayBase = 0xAA0000u;
    constexpr uint32_t kOverlayEnd = 0xBBFF00u; // .kel_net starts here
    constexpr uint32_t kSlotCount = (kOverlayEnd - kOverlayBase) / 4u;

    uint32_t crc32(const uint8_t *data, uint32_t size)
    {
        static const std::array<uint32_t, 256> table = []
        {
            std::array<uint32_t, 256> t{};
            for (uint32_t i = 0; i < 256u; ++i)
            {
                uint32_t c = i;
                for (int k = 0; k < 8; ++k)
                    c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                t[i] = c;
            }
            return t;
        }();
        uint32_t c = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < size; ++i)
            c = table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
        return c ^ 0xFFFFFFFFu;
    }

    // The executable also calls title functions directly, without going through 0xAA0000. After the movie player
    // (f68b7a81) the game reloads the title and its next call lands here, so while an overlay is active these slots hold
    // thunks that look at what is in RAM first (found with a scan of the executable's j/jal targets in .kel_title).
    constexpr uint32_t kTitleEntries[] = {0xAA3100u, 0xAA3744u, 0xAA38E0u, 0xAA39E8u, 0xAA7BA4u};
    constexpr size_t kTitleEntryCount = sizeof(kTitleEntries) / sizeof(kTitleEntries[0]);
    PS2Runtime::RecompiledFunction g_overlayAtTitleEntry[kTitleEntryCount] = {};

    template <size_t I>
    void titleEntryThunk(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

    void onOverlayEntry(uint8_t *rdram);

    template <size_t... Is>
    void installTitleEntryThunks(PS2Runtime::RecompiledFunction *slots, std::index_sequence<Is...>)
    {
        (((g_overlayAtTitleEntry[Is] = slots[(kTitleEntries[Is] - kOverlayBase) / 4u]),
          (slots[(kTitleEntries[Is] - kOverlayBase) / 4u] = &titleEntryThunk<Is>)),
         ...);
    }

    template <size_t I>
    void titleEntryThunk(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        onOverlayEntry(rdram);
        PS2Runtime::RecompiledFunction fn =
            g_ps2RecompiledFunctionTable[(kTitleEntries[I] - g_ps2RecompiledFunctionTableBase) / 4u];
        if (fn == &titleEntryThunk<I>)
            fn = g_overlayAtTitleEntry[I]; // the overlay stayed: it has its own function here, or none
        if (fn != nullptr)
            fn(rdram, ctx, runtime);
        else
            std::cerr << "[overlay] call to 0x" << std::hex << kTitleEntries[I] << std::dec
                      << " while an overlay without that function is in RAM" << std::endl;
    }

    PS2Runtime::RecompiledFunction g_moviePlayerEntry = nullptr;
    void moviePlayerEntry(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const int id = static_cast<int>(getRegU32(ctx, 4));
        std::cerr << "[movie] start id " << id << std::endl;
        g_ps2tkMovieId.store(id);
        g_moviePlayerEntry(rdram, ctx, runtime);
        g_ps2tkMovieId.store(-1);
        std::cerr << "[movie] end id " << id << std::endl;
    }

    void onOverlayEntry(uint8_t *rdram)
    {
        PS2Runtime::RecompiledFunction *slots =
            g_ps2RecompiledFunctionTable + (kOverlayBase - g_ps2RecompiledFunctionTableBase) / 4u;
        static const std::vector<PS2Runtime::RecompiledFunction> titleSlots(slots, slots + kSlotCount);
        static const Ps2tkOverlay *active = nullptr;

        const uint8_t *image = rdram + kOverlayBase;
        const uint32_t hash = crc32(image, g_ps2tkOverlayHashLen);
        const Ps2tkOverlay *found = nullptr;
        for (unsigned i = 0; i < g_ps2tkOverlayCount; ++i)
        {
            if (g_ps2tkOverlays[i].hash == hash)
            {
                found = &g_ps2tkOverlays[i];
                break;
            }
        }
        // PS2TK_MOVIES=off: the movie player's entry runs the title's function, as before patch 0055: no movies, and the
        // game goes straight on (comparisons, tests that do not want to sit through the opening).
        static const bool noMovies = []
        {
            const char *v = std::getenv("PS2TK_MOVIES");
            return v != nullptr && std::strcmp(v, "off") == 0;
        }();
        if (noMovies && found != nullptr && std::strcmp(found->name, "f68b7a81") == 0)
            found = nullptr;
        if (found == active)
            return;

        // Every overlay starts with eight zero bytes and a branch; the title starts with its first function.
        uint64_t head = 0u;
        std::memcpy(&head, image, sizeof(head));
        if (found == nullptr && head == 0u && !noMovies)
        {
            std::cerr << "[overlay] unknown image at 0xaa0000 (hash 0x" << std::hex << hash << std::dec
                      << "): keeping the current functions; rerun tools/recomp_overlays.py" << std::endl;
            return;
        }

        std::copy(titleSlots.begin(), titleSlots.end(), slots);
        if (found != nullptr)
        {
            std::fill(slots, slots + kSlotCount, nullptr);
            for (unsigned i = 0; i < *found->slotCount; ++i)
                slots[(found->slots[i].address - kOverlayBase) / 4u] = found->slots[i].fn;
            installTitleEntryThunks(slots, std::make_index_sequence<kTitleEntryCount>{});
            if (std::strcmp(found->name, "f68b7a81") == 0)
            {
                ps2tkMovieAudioDiagInstall(slots, kOverlayBase);
                // Ours (stop 46, HD movies): the movie player's entry 0xAA0000(id, ..) runs for the whole movie;
                // g_ps2tkMovieId holds its id meanwhile (runtime/pcsx2gs/hd_movies.cpp), -1 otherwise.
                if (slots[0] != nullptr && slots[0] != moviePlayerEntry)
                {
                    g_moviePlayerEntry = slots[0];
                    slots[0] = moviePlayerEntry;
                }
            }
        }
        active = found;
        std::cerr << "[overlay] " << (found != nullptr ? found->name : "title") << " active" << std::endl;
    }

    const bool g_installed = []
    {
        ps2tkSetGuestEntryHook(kOverlayBase, onOverlayEntry);
        return true;
    }();
}
