// Stop 56: the game's own control settings, read and changed by the Insert menu's Controls tab.
//
// Dirge of Cerberus keeps three tables in EE RAM, its Options > Config's settings (found with a RAM dump
// and the generated code; the save routine 0x256358 copies all three into the save data, so they go onto the memory
// card with the game's settings, and loading a save puts its own back):
//   controller 0x4DF840, 6-byte entries, count u32 at 0x4DF9C0 (37 at the start, room for 64):
//     +0 u16 buttons (the game's order, pressed = 1: bit 0 L2, 1 R2, 2 L1, 3 R1, 4 triangle, 5 circle, 6 cross,
//     7 square, 8 select, 9 L3, 10 R3, 11 start, 12 up, 13 right, 14 down, 15 left: the PS2 pad's two bytes swapped),
//     +2 u8 0xFF = in menus (0 = while playing), +3 u8 sub-action, +4 u8 action (lookup 0x254F70).
//   keyboard 0x4DFA70, 4-byte entries [Windows key code, action, flags, sub-action], count u32 at 0x4DFB70 (52; 64).
//   mouse 0x4DFA08, 3-byte entries [buttons (1 left, 2 right, 4 middle, 0x40 / 0x80 the wheel), sub-action, action],
//     count u32 at 0x4DFA50 (18; room for 24).
// Actions (while playing): 09 shoot, 0a reload, 0c melee, 0d jump, 0e / 0f switch weapon (next / back), 10 crouch,
// 11 zoom, 12 reset camera, 13 sub 1 main menu, 13 sub 8 map, 24 pause, 1d / 1e / 29 use / next / previous
// shortcut item, 1f magic, 16-19 move (keyboard), 2a-2d weapons 1-4 (keyboard). Menu entries (0xFF, actions 00-08,
// 25, 27, 28) and the others (1a walk, 22, 23, 25) are left as they are.
//
// Changed only while the Insert menu holds the game (the GS thread draws the menu, the game thread waits), so the
// game never reads a table half written.
//
// The game's settings block (playtest 1: changes made at the title were lost when a save was loaded): the game keeps
// its settings in a block it saves on the card, and 0x3D0FE8 (block in a0) rebuilds the three tables from it
// (0x255FE8; byte 0 = 0: its defaults, 0x255F08), for example when a save is loaded; 0x3D1040 stores the tables into it
// (0x256358, byte 0 = 1), when its Config is left. Both are wrapped here: they tell us where the block is, and the
// newest layout wins: one changed in the Controls tab is written into the block at once (so the game saves it), and if
// the game then applies an older block, the tab's layout is put back (the game's own Config, stored later, wins
// over it again).
// Addresses in comments are the US ones; each release's are in doc_region.h.
#include "doc_region.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <initializer_list>

#include <string>
#include <mutex>
#include <vector>

void ps2tkSettingsSaveControls(); // launcher.cpp: settings.ini's control lines as they are now

std::atomic<uint8_t *> g_ps2tkRdram{nullptr}; // set by usb_hid.cpp's SIF call wrapper (the game's thread)

namespace
{
    constexpr uint32_t kPad = DOC_GC_PAD, kPadCount = DOC_GC_PAD_COUNT, kPadMax = 64u;
    constexpr uint32_t kKey = DOC_GC_KEY, kKeyCount = DOC_GC_KEY_COUNT, kKeyMax = 64u;
    constexpr uint32_t kMouse = DOC_GC_MOUSE, kMouseCount = DOC_GC_MOUSE_COUNT, kMouseMax = 24u;

    struct Action { const char *name; uint8_t action, sub; bool keyboardOnly; const char *cap; }; // cap: on a key cap
    // Index 0 = nothing. The order of the drop-down lists.
    const Action kActions[] = {
        {"Nothing", 0, 0, false, ""},
        {"Shoot", 0x09, 0, false, "Shoot"},
        {"Reload", 0x0A, 0, false, "Reload"},
        {"Melee / lower weapon", 0x0C, 0, false, "Melee"},
        {"Jump / action", 0x0D, 0, false, "Jump\naction"},
        {"Crouch / stand", 0x10, 0, false, "Crouch\nstand"},
        {"Zoom / scope", 0x11, 0, false, "Zoom"},
        {"Magic", 0x1F, 0, false, "Magic"},
        {"Next weapon", 0x0E, 0, false, "Next\nweapon"},
        {"Previous weapon", 0x0F, 0, false, "Prev.\nweapon"},
        {"Reset camera", 0x12, 0, false, "Reset\ncamera"},
        {"Main menu", 0x13, 1, false, "Main\nmenu"},
        {"Map", 0x13, 8, false, "Map"},
        // Stop 62: named as the game's Config names them (playtester: "Pick item" was really the next shortcut item);
        // 0x29, the previous shortcut item (no button by default), was missing.
        {"Use shortcut item", 0x1D, 0, false, "Use\nitem"},
        {"Next shortcut item", 0x1E, 0, false, "Next\nitem"},
        {"Previous shortcut item", 0x29, 0, false, "Prev.\nitem"},
        {"Pause", 0x24, 0, false, "Pause"},
        {"Forward", 0x16, 0, true, "Forward"},
        {"Back", 0x17, 0, true, "Back"},
        {"Left", 0x18, 0, true, "Left"},
        {"Right", 0x19, 0, true, "Right"},
        {"Weapon 1", 0x2A, 0, true, "Weapon 1"},
        {"Weapon 2", 0x2B, 0, true, "Weapon 2"},
        {"Weapon 3", 0x2C, 0, true, "Weapon 3"},
        {"Weapon 4", 0x2D, 0, true, "Weapon 4"},
    };
    constexpr int kActionCount = static_cast<int>(sizeof(kActions) / sizeof(kActions[0]));
    enum : int { aNone, aShoot, aReload, aMelee, aJump, aCrouch, aZoom, aMagic, aSwitch, aSwitchBack, aCamera, aMenu,
                 aMap, aUse, aNextItem, aPrevItem, aPause, aForward, aBack, aLeft, aRight, aWeapon1, aWeapon2, aWeapon3, aWeapon4 };

    uint8_t *ram(); // the game's RAM, or a stand-in before the game has its settings (below)
    uint32_t get32(const uint8_t *r, uint32_t a) { uint32_t v; std::memcpy(&v, r + a, 4); return v; }
    void put32(uint8_t *r, uint32_t a, uint32_t v) { std::memcpy(r + a, &v, 4); }
    uint16_t get16(const uint8_t *r, uint32_t a) { uint16_t v; std::memcpy(&v, r + a, 2); return v; }
    void put16(uint8_t *r, uint32_t a, uint16_t v) { std::memcpy(r + a, &v, 2); }

    // The list index of a playing action (action, sub), or -1 for one this list leaves alone.
    int actionIndex(uint8_t action, uint8_t sub)
    {
        for (int i = 1; i < kActionCount; ++i)
            if (kActions[i].action == action && (kActions[i].action != 0x13 || kActions[i].sub == sub))
                return i;
        return -1;
    }

    bool ready(const uint8_t *r)
    {
        if (!r)
            return false;
        const uint32_t p = get32(r, kPadCount), k = get32(r, kKeyCount), m = get32(r, kMouseCount);
        return p >= 1u && p <= kPadMax && k >= 1u && k <= kKeyMax && m >= 1u && m <= kMouseMax;
    }

    // ---- Controller ----
    int padEntry(const uint8_t *r, int index) // the playing entry of an action, -1 none
    {
        const uint32_t n = get32(r, kPadCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            if (r[a + 2] == 0u && actionIndex(r[a + 4], r[a + 3]) == index)
                return static_cast<int>(i);
        }
        return -1;
    }
    int padAction(const uint8_t *r, int bit)
    {
        const uint32_t n = get32(r, kPadCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            const int index = actionIndex(r[a + 4], r[a + 3]);
            if (r[a + 2] == 0u && index > 0 && (get16(r, a) & (1u << bit)))
                return index;
        }
        return aNone;
    }
    // Stop 57: a playing entry with two or more buttons becomes one entry per button (same action; the game reads them
    // all), so the game's own Config shows the first instead of a blank. Layouts from stop 56 had such masks.
    bool splitMasks(uint8_t *r)
    {
        bool split = false;
        uint32_t n = get32(r, kPadCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            uint16_t mask = get16(r, a);
            if (r[a + 2] != 0u || actionIndex(r[a + 4], r[a + 3]) <= 0 || (mask & (mask - 1u)) == 0u)
                continue;
            const uint16_t first = static_cast<uint16_t>(mask & (~mask + 1u));
            put16(r, a, first);
            for (uint16_t rest = static_cast<uint16_t>(mask & ~first); rest != 0u && n < kPadMax;)
            {
                const uint16_t bit = static_cast<uint16_t>(rest & (~rest + 1u));
                rest = static_cast<uint16_t>(rest & ~bit);
                const uint32_t b = kPad + n * 6u;
                std::memcpy(r + b, r + a, 6);
                put16(r, b, bit);
                ++n;
            }
            put32(r, kPadCount, n);
            split = true;
        }
        // Stop 62: the game's Config shows an action's FIRST entry only (0x528318), so a button that moved to a later
        // entry of the same action (an emptied first one left before it) showed as a blank row (playtest 2: next
        // shortcut item). Per action: the buttons go into its first entries, and its emptied entries after the first
        // are dropped (the first stays even when empty: the Config can only set an entry that exists).
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            if (r[a + 2] != 0u || actionIndex(r[a + 4], r[a + 3]) <= 0)
                continue;
            for (uint32_t j = i + 1u; j < n;)
            {
                const uint32_t b = kPad + j * 6u;
                if (r[b + 2] != 0u || r[b + 4] != r[a + 4] || r[b + 3] != r[a + 3])
                {
                    ++j;
                    continue;
                }
                if (get16(r, a) == 0u && get16(r, b) != 0u)
                {
                    put16(r, a, get16(r, b));
                    put16(r, b, 0u);
                }
                if (get16(r, b) != 0u)
                {
                    ++j;
                    continue;
                }
                std::memmove(r + b, r + b + 6u, (n - j - 1u) * 6u);
                std::memset(r + kPad + (n - 1u) * 6u, 0, 6);
                --n;
                split = true;
            }
        }
        put32(r, kPadCount, n);
        return split;
    }

    void padSet(uint8_t *r, int bit, int index)
    {
        const uint32_t n = get32(r, kPadCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            if (r[a + 2] == 0u && actionIndex(r[a + 4], r[a + 3]) > 0)
                put16(r, a, static_cast<uint16_t>(get16(r, a) & ~(1u << bit)));
        }
        if (index <= aNone || index >= kActionCount || kActions[index].keyboardOnly)
            return;
        // Stop 57: one button per entry. The game reads an action from every entry it has (any button of the mask), but
        // its own Config shows an entry's mask as one button and a blank for two, so a second button gets an entry of
        // its own (an emptied one of the same action first).
        int e = -1;
        for (uint32_t i = 0; i < n && e < 0; ++i)
        {
            const uint32_t a = kPad + i * 6u;
            if (r[a + 2] == 0u && actionIndex(r[a + 4], r[a + 3]) == index && get16(r, a) == 0u)
                e = static_cast<int>(i);
        }
        if (e < 0 && n < kPadMax)
        {
            const uint32_t a = kPad + n * 6u;
            std::memset(r + a, 0, 6);
            r[a + 3] = kActions[index].sub;
            r[a + 4] = kActions[index].action;
            put32(r, kPadCount, n + 1u);
            e = static_cast<int>(n);
        }
        if (e < 0)
            e = padEntry(r, index); // the table is full: share the action's entry as before
        if (e >= 0)
        {
            const uint32_t a = kPad + static_cast<uint32_t>(e) * 6u;
            put16(r, a, static_cast<uint16_t>(get16(r, a) | (1u << bit)));
        }
    }

    // ---- Keyboard ----
    void keyRemove(uint8_t *r, uint32_t i)
    {
        const uint32_t n = get32(r, kKeyCount);
        std::memmove(r + kKey + i * 4u, r + kKey + (i + 1u) * 4u, (n - i - 1u) * 4u);
        std::memset(r + kKey + (n - 1u) * 4u, 0, 4);
        put32(r, kKeyCount, n - 1u);
    }
    int keyAction(const uint8_t *r, int vk)
    {
        const uint32_t n = get32(r, kKeyCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint8_t *e = r + kKey + i * 4u;
            const int index = actionIndex(e[1], e[3]);
            if (e[0] == vk && e[2] == 0u && index > 0)
                return index;
        }
        return aNone;
    }
    void keySet(uint8_t *r, int vk, int index)
    {
        for (uint32_t i = 0; i < get32(r, kKeyCount);)
        {
            const uint8_t *e = r + kKey + i * 4u;
            if (e[0] == vk && e[2] == 0u && actionIndex(e[1], e[3]) > 0)
                keyRemove(r, i);
            else
                ++i;
        }
        const uint32_t n = get32(r, kKeyCount);
        if (index <= aNone || index >= kActionCount || n >= kKeyMax)
            return;
        uint8_t *e = r + kKey + n * 4u;
        e[0] = static_cast<uint8_t>(vk);
        e[1] = kActions[index].action;
        e[2] = 0u;
        e[3] = kActions[index].sub;
        put32(r, kKeyCount, n + 1u);
    }

    // ---- Mouse ----
    int mouseAction(const uint8_t *r, int bits)
    {
        const uint32_t n = get32(r, kMouseCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint8_t *e = r + kMouse + i * 3u;
            const int index = actionIndex(e[2], e[1]);
            if (index > 0 && (e[0] & bits))
                return index;
        }
        return aNone;
    }
    void mouseSet(uint8_t *r, int bits, int index)
    {
        const uint32_t n = get32(r, kMouseCount);
        int target = -1;
        for (uint32_t i = 0; i < n; ++i)
        {
            uint8_t *e = r + kMouse + i * 3u;
            const int at = actionIndex(e[2], e[1]);
            if (at > 0)
                e[0] = static_cast<uint8_t>(e[0] & ~bits);
            if (at == index && target < 0)
                target = static_cast<int>(i);
        }
        if (index <= aNone || index >= kActionCount)
            return;
        if (target < 0 && n < kMouseMax)
        {
            uint8_t *e = r + kMouse + n * 3u;
            e[0] = 0u;
            e[1] = kActions[index].sub;
            e[2] = kActions[index].action;
            put32(r, kMouseCount, n + 1u);
            target = static_cast<int>(n);
        }
        if (target >= 0)
            r[kMouse + static_cast<uint32_t>(target) * 3u] |= static_cast<uint8_t>(bits);
    }

    // ---- The game's settings block ----
    constexpr uint32_t kApplyBlock = DOC_GC_APPLY_BLOCK, kStoreBlock = DOC_GC_STORE_BLOCK;
    PS2Runtime::RecompiledFunction g_apply = nullptr, g_store = nullptr;
    std::atomic<uint32_t> g_block{0u}; // the block's address (0 = not seen yet)
    // Stop 57: the game's Options > Config works on this block (stop 56 logs: stored into on entering, applied on
    // leaving; the boot block is 0xA07680, a loaded save's 0x4B6300).
#if DOC_GC_CONFIG_BLOCK
    constexpr uint32_t kConfigBlock = DOC_GC_CONFIG_BLOCK;
#else
    uint32_t kConfigBlock = 0xFFFFFFFFu; // not known for this release: taken when the Config screen opens
#endif
    // Playtest 2: a preset picked before the game has its settings in memory (the menu opened at boot) waits here and
    // is applied right after the game applies its block.
    int g_pendingPad = -1, g_pendingKbm = -1;
    void applyPadPreset(uint8_t *r, int i);
    void applyKbmPreset(uint8_t *r, int i);
    // The tab's layout (the three tables and their counts), kept while it is the newest.
    struct Snapshot
    {
        bool have = false;
        uint8_t pad[kPadMax * 6], mouse[kMouseMax * 3], key[kKeyMax * 4];
        uint32_t padCount, mouseCount, keyCount;
    } g_tab;

    void takeSnapshot(const uint8_t *r)
    {
        std::memcpy(g_tab.pad, r + kPad, sizeof(g_tab.pad));
        std::memcpy(g_tab.mouse, r + kMouse, sizeof(g_tab.mouse));
        std::memcpy(g_tab.key, r + kKey, sizeof(g_tab.key));
        g_tab.padCount = get32(r, kPadCount);
        g_tab.mouseCount = get32(r, kMouseCount);
        g_tab.keyCount = get32(r, kKeyCount);
        g_tab.have = true;
    }
    void putSnapshot(uint8_t *r)
    {
        std::memcpy(r + kPad, g_tab.pad, sizeof(g_tab.pad));
        std::memcpy(r + kMouse, g_tab.mouse, sizeof(g_tab.mouse));
        std::memcpy(r + kKey, g_tab.key, sizeof(g_tab.key));
        put32(r, kPadCount, g_tab.padCount);
        put32(r, kMouseCount, g_tab.mouseCount);
        put32(r, kKeyCount, g_tab.keyCount);
    }
    // As 0x256358 does for the three tables: each list and the entry after it (the end mark) into a block of the game's
    // RAM (dest; the tables r may be a copy, see ram()).
    void writeBlockAt(const uint8_t *r, uint8_t *dest, uint32_t block)
    {
        const uint32_t b = block & 0x01FFFFFFu;
        if (!b || !dest)
            return;
        const uint32_t p = get32(r, kPadCount), m = get32(r, kMouseCount), k = get32(r, kKeyCount);
        std::memcpy(dest + b + 0x7Eu, r + kPad, std::min(p + 1u, kPadMax) * 6u);
        std::memcpy(dest + b + 0x2FEu, r + kMouse, std::min(m + 1u, kMouseMax) * 3u);
        std::memcpy(dest + b + 0x1FEu, r + kKey, std::min(k + 1u, kKeyMax) * 4u);
        dest[b] = 1u;
    }
    void writeBlock(uint8_t *r) { writeBlockAt(r, r, g_block.load()); }

    // Stop 62 (playtester: the game's Config and the Controls tab did not show each other's changes, both ways, with the
    // Insert menu opened over the Config screen). Two reasons:
    // - The Config screen (0x5281E8 on entering: stores the tables into its working block, object + 0x58 = 0x233208;
    //   0x528218 on leaving: applies the block only if its "changed" word, object + 0x1558, is set) reads and edits that
    //   block directly (0x528318 / 0x528458 controller, 0x5283B8 / 0x528518 mouse), not the tables.
    // - In the game's menus 0x256710(0) hides the keyboard table and all but the two menu entries of the controller table
    //   (keyboard count 0, controller count 2; the real counts are kept at 0x4DFB78 / 0x4DFB74 until 0x256710(1) puts
    //   them back). ready() failed on that, so the tab worked on its stand-in copy, which the Config's leaving overwrote.
    // So ram() now picks where the tab reads and writes: the Config's block while that screen is open, the tables with
    // their kept counts while hidden, or the tables themselves. A copy is laid out like the tables (per thread: the menu,
    // the pad thread and the prompts read at the same time); changed() writes it back where it came from.
    enum class Source : int { StandIn, Live, Hidden, Config };
    thread_local Source t_source = Source::StandIn;
    std::atomic<int> g_sourceLogged{-1};
    constexpr uint32_t kSavedPadCount = DOC_GC_SAVED_PAD_COUNT, kSavedKeyCount = DOC_GC_SAVED_KEY_COUNT;
    constexpr uint32_t kConfigEnter = DOC_GC_CONFIG_ENTER, kConfigLeave = DOC_GC_CONFIG_LEAVE, kConfigBlockAt = 0x58u, kConfigChanged = 0x1558u;
    PS2Runtime::RecompiledFunction g_configEnter = nullptr, g_configLeave = nullptr;
    std::atomic<uint32_t> g_configObject{0u}; // the Config screen's object while it is open (0 = closed)
    uint8_t *copyBuffer()
    {
        thread_local std::vector<uint8_t> buffer;
        if (buffer.empty())
            buffer.assign(kKeyCount + 16u, 0u);
        return buffer.data();
    }
    // A block's three lists (ending as 0x255FE8 reads them) into a copy of the tables.
    void blockToTables(const uint8_t *rd, uint32_t block, uint8_t *c)
    {
        const uint8_t *b = rd + (block & 0x01FFFFFFu);
        std::memset(c + kPad, 0, kKeyCount + 4u - kPad);
        uint32_t p = 0, m = 0, k = 0;
        while (p < kPadMax && (get16(b, 0x7Eu + p * 6u) != 0u || b[0x82u + p * 6u] != 0u))
            ++p;
        while (m < kMouseMax && (b[0x2FEu + m * 3u] != 0u || b[0x300u + m * 3u] != 0u))
            ++m;
        while (k < kKeyMax && (b[0x1FEu + k * 4u] | b[0x1FFu + k * 4u] | b[0x200u + k * 4u]) != 0u)
            ++k;
        std::memcpy(c + kPad, b + 0x7Eu, p * 6u);
        std::memcpy(c + kMouse, b + 0x2FEu, m * 3u);
        std::memcpy(c + kKey, b + 0x1FEu, k * 4u);
        put32(c, kPadCount, p);
        put32(c, kMouseCount, m);
        put32(c, kKeyCount, k);
    }
    bool hidden(const uint8_t *rd)
    {
        const uint32_t p = get32(rd, kSavedPadCount), k = get32(rd, kSavedKeyCount);
        return get32(rd, kKeyCount) == 0u && p >= 1u && p <= kPadMax && k >= 1u && k <= kKeyMax;
    }
    // After a change on the copy (t_source says where it came from).
    void writeBack(const uint8_t *c)
    {
        uint8_t *rd = g_ps2tkRdram.load(std::memory_order_relaxed);
        if (!rd || c == rd)
            return;
        if (t_source == Source::Config)
        {
            if (const uint32_t o = g_configObject.load() & 0x01FFFFFFu)
            {
                writeBlockAt(c, rd, o + kConfigBlockAt);
                put32(rd, o + kConfigChanged, 1u); // so leaving the Config applies the block
            }
        }
        else if (t_source == Source::Hidden)
        {
            std::memcpy(rd + kPad, c + kPad, kPadMax * 6u);
            std::memcpy(rd + kMouse, c + kMouse, kMouseMax * 3u);
            std::memcpy(rd + kKey, c + kKey, kKeyMax * 4u);
            put32(rd, kMouseCount, get32(c, kMouseCount));
            put32(rd, kSavedPadCount, get32(c, kPadCount));
            put32(rd, kSavedKeyCount, get32(c, kKeyCount));
            writeBlockAt(c, rd, g_block.load());
        }
    }
    // After a change in the tab.
    // Playtest 3: the save files carry their own copy of the settings, so loading an older save put its layout back,
    // and the tab's layout was forgotten when the game closed. The newest layout (the tab's, or the game's own Config
    // when it stores) is now kept in settings.ini (pad_game_tables=<hex>) and put back after every apply.
    std::atomic<bool> g_iniDirty{false};
    std::string &savedLine() // settings.ini's pad_game_tables hex until the first apply
    {
        static std::string line;
        return line;
    }
    void changed(uint8_t *r)
    {
        splitMasks(r);
        takeSnapshot(r);
        if (t_source == Source::Live)
            writeBlock(r);
        else
            writeBack(r);
        g_iniDirty.store(true);
    }

    const char kHex[] = "0123456789abcdef";
    std::string snapshotLine()
    {
        if (!g_tab.have)
            return {};
        std::string line = "pad_game_tables=";
        const auto add = [&](const uint8_t *p, size_t n) {
            for (size_t i = 0; i < n; ++i)
            {
                line += kHex[p[i] >> 4];
                line += kHex[p[i] & 15];
            }
        };
        const uint32_t counts[3] = {g_tab.padCount, g_tab.mouseCount, g_tab.keyCount};
        add(reinterpret_cast<const uint8_t *>(counts), sizeof(counts));
        add(g_tab.pad, sizeof(g_tab.pad));
        add(g_tab.mouse, sizeof(g_tab.mouse));
        add(g_tab.key, sizeof(g_tab.key));
        return line;
    }
    bool snapshotFromHex(const std::string &hex)
    {
        Snapshot s;
        uint32_t counts[3] = {};
        const size_t need = (sizeof(counts) + sizeof(s.pad) + sizeof(s.mouse) + sizeof(s.key)) * 2;
        if (hex.size() != need)
            return false;
        size_t at = 0;
        bool ok = true;
        const auto take = [&](uint8_t *p, size_t n) {
            for (size_t i = 0; i < n; ++i, at += 2)
            {
                const char *hi = std::strchr(kHex, hex[at]), *lo = std::strchr(kHex, hex[at + 1]);
                ok = ok && hi && lo && *hi && *lo;
                p[i] = ok ? static_cast<uint8_t>((hi - kHex) << 4 | (lo - kHex)) : 0u;
            }
        };
        take(reinterpret_cast<uint8_t *>(counts), sizeof(counts));
        take(s.pad, sizeof(s.pad));
        take(s.mouse, sizeof(s.mouse));
        take(s.key, sizeof(s.key));
        if (!ok || counts[0] < 1u || counts[0] > kPadMax || counts[1] < 1u || counts[1] > kMouseMax || counts[2] < 1u ||
            counts[2] > kKeyMax)
            return false;
        s.padCount = counts[0];
        s.mouseCount = counts[1];
        s.keyCount = counts[2];
        s.have = true;
        g_tab = s;
        return true;
    }

    // The game's default tables, 0x4DF840..0x4DFB73 (from a RAM dump at the title, out\s56\ram, stop 56).
    const uint8_t kDefaultTables[0x334] = {
        0x40, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x20, 0x00, 0xFF, 0x00, 0x01, 0x00, 0x00, 0x10, 0xFF, 0x00, 0x02, 0x00, 0x00, 0x40, 0xFF, 0x00, 0x03, 0x00,
        0x00, 0x80, 0xFF, 0x00, 0x04, 0x00, 0x00, 0x20, 0xFF, 0x00, 0x05, 0x00, 0x01, 0x00, 0xFF, 0x00, 0x07, 0x00, 0x02, 0x00, 0xFF, 0x00, 0x08, 0x00,
        0x08, 0x00, 0x00, 0x00, 0x09, 0x00, 0x02, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x20, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x40, 0x00, 0x00, 0x00, 0x0D, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x80, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x04, 0x00, 0x00, 0x11, 0x00,
        0x00, 0x02, 0x00, 0x00, 0x12, 0x00, 0x10, 0x00, 0x00, 0x01, 0x13, 0x00, 0x00, 0x08, 0x00, 0x00, 0x24, 0x00, 0x00, 0x20, 0x00, 0x00, 0x1D, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x29, 0x00, 0x00, 0x80, 0x00, 0x00, 0x1E, 0x00, 0x04, 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x22, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x00, 0x80, 0x00, 0xFF, 0x00, 0x25, 0x00,
        0x00, 0x10, 0x00, 0x08, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x25, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x02, 0x00, 0x01, 0x01, 0x00, 0x09, 0x02, 0x00, 0x0C, 0x40, 0x00, 0x0E, 0x80, 0x00, 0x0F, 0x04, 0x01, 0x13, 0x00, 0x00, 0x11,
        0x00, 0x00, 0x0A, 0x00, 0x00, 0x24, 0x00, 0x00, 0x0D, 0x00, 0x00, 0x10, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x1D, 0x00, 0x00, 0x1E, 0x00, 0x00, 0x29,
        0x00, 0x00, 0x12, 0x00, 0x08, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x25, 0x27, 0x08, 0x0D, 0x1C, 0x1B, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x26, 0x27, 0x28, 0x25,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x00, 0x00, 0x00, 0x1B, 0x01, 0x00, 0x00, 0x26, 0x02, 0x00, 0x00, 0x28, 0x03, 0x00, 0x00,
        0x25, 0x04, 0x00, 0x00, 0x27, 0x05, 0x00, 0x00, 0x09, 0x08, 0x00, 0x00, 0x09, 0x07, 0x04, 0x00, 0x21, 0x27, 0x00, 0x00, 0x22, 0x28, 0x00, 0x00,
        0x0D, 0x09, 0x00, 0x00, 0x52, 0x0A, 0x00, 0x00, 0x42, 0x0C, 0x00, 0x00, 0x20, 0x0D, 0x00, 0x00, 0x4E, 0x0E, 0x00, 0x00, 0x58, 0x10, 0x00, 0x00,
        0x5A, 0x11, 0x00, 0x00, 0x09, 0x12, 0x00, 0x00, 0x56, 0x13, 0x00, 0x01, 0x13, 0x24, 0x00, 0x00, 0x57, 0x16, 0x00, 0x00, 0x53, 0x17, 0x00, 0x00,
        0x41, 0x18, 0x00, 0x00, 0x44, 0x19, 0x00, 0x00, 0x00, 0x1A, 0x04, 0x00, 0x45, 0x1D, 0x00, 0x00, 0x51, 0x1E, 0x00, 0x00, 0x46, 0x1F, 0x00, 0x00,
        0x30, 0x25, 0x00, 0x00, 0x31, 0x2A, 0x00, 0x00, 0x32, 0x2B, 0x00, 0x00, 0x33, 0x2C, 0x00, 0x00, 0x34, 0x2D, 0x00, 0x00, 0x43, 0x22, 0x00, 0x00,
        0x53, 0x22, 0x01, 0x01, 0x48, 0x22, 0x01, 0x02, 0x54, 0x22, 0x01, 0x03, 0x47, 0x22, 0x01, 0x04, 0x59, 0x22, 0x01, 0x05, 0x4D, 0x22, 0x01, 0x06,
        0x52, 0x22, 0x01, 0x07, 0x49, 0x23, 0x00, 0x00, 0x70, 0x23, 0x00, 0x01, 0x71, 0x23, 0x00, 0x02, 0x72, 0x23, 0x00, 0x03, 0x73, 0x23, 0x00, 0x04,
        0x74, 0x23, 0x00, 0x05, 0x75, 0x23, 0x00, 0x06, 0x76, 0x23, 0x00, 0x07, 0x77, 0x23, 0x00, 0x08, 0x78, 0x23, 0x00, 0x09, 0x4D, 0x13, 0x00, 0x08,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x34, 0x00, 0x00, 0x00,
    };

    // Playtest 6: with the menu opened at boot (before the game has its settings in memory) only this port's own
    // options could be changed. Until then the tab works on a stand-in: the game's default tables (or the layout kept
    // in settings.ini) at their own addresses in a buffer; a change there is the tab's layout, put into the game when
    // it applies its settings.
    uint8_t *standIn()
    {
        static std::vector<uint8_t> buffer;
        static std::mutex once; // the pad's thread (zoom hold) and the menu may ask first together
        std::lock_guard<std::mutex> lock(once);
        if (buffer.empty())
        {
            buffer.assign(kKeyCount + 16u, 0u);
            std::memcpy(buffer.data() + kPad, kDefaultTables, sizeof(kDefaultTables));
            if (std::string &saved = savedLine(); !saved.empty())
            {
                if (!g_tab.have)
                    snapshotFromHex(saved);
                saved.clear();
            }
            if (g_tab.have)
                putSnapshot(buffer.data());
        }
        return buffer.data();
    }
    uint8_t *ram()
    {
        uint8_t *r = g_ps2tkRdram.load(std::memory_order_relaxed);
        uint8_t *out = nullptr;
        if (const uint32_t o = g_configObject.load() & 0x01FFFFFFu; r && o)
        {
            uint8_t *c = copyBuffer();
            blockToTables(r, o + kConfigBlockAt, c);
            if (ready(c))
                t_source = Source::Config, out = c;
        }
        if (!out && ready(r))
            t_source = Source::Live, out = r;
        if (!out && r && hidden(r))
        {
            uint8_t *c = copyBuffer();
            std::memcpy(c + kPad, r + kPad, kKeyCount + 4u - kPad);
            put32(c, kPadCount, get32(r, kSavedPadCount));
            put32(c, kKeyCount, get32(r, kSavedKeyCount));
            if (ready(c))
                t_source = Source::Hidden, out = c;
        }
        if (!out)
            t_source = Source::StandIn, out = standIn();
        if (const int s = static_cast<int>(t_source); g_sourceLogged.exchange(s) != s)
        {
            static const char *const kNames[] = {"its stand-in copy (the game has no settings in memory yet)",
                                                 "the game's tables", "the game's tables hidden in a menu",
                                                 "the game's Config screen (its working block)"};
            std::fprintf(stderr, "[controls] the Controls tab now works on %s\n", kNames[s]);
        }
        return out;
    }

    void applyHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_block.store(getRegU32(ctx, 4));
        g_ps2tkRdram.store(rdram, std::memory_order_relaxed);
        // settings.ini's layout, read at start-up (pad_options.cpp), taken in at the first apply (no start-up order
        // between the two files' statics).
        if (std::string &saved = savedLine(); !saved.empty())
        {
            if (!g_tab.have && snapshotFromHex(saved))
                std::fprintf(stderr, "[controls] the layout kept in settings.ini is put back after the game applies its settings\n");
            saved.clear();
        }
        g_apply(rdram, ctx, runtime);
        if (g_block.load() == kConfigBlock && ready(rdram))
        {
            // Stop 57: leaving the game's Options > Config applies its working copy: that layout is the newest now (the
            // tab shows it, settings.ini keeps it), instead of the tab's older one being put back over it.
            splitMasks(rdram);
            takeSnapshot(rdram);
            writeBlock(rdram);
            g_iniDirty.store(true);
            g_pendingPad = g_pendingKbm = -1;
            std::fprintf(stderr, "[controls] the game's Config applied its layout (block 0x%x): kept\n", g_block.load());
        }
        else if ((g_pendingPad >= 0 || g_pendingKbm >= 0) && ready(rdram))
        {
            if (g_tab.have)
                putSnapshot(rdram);
            if (g_pendingPad >= 0)
                applyPadPreset(rdram, g_pendingPad);
            if (g_pendingKbm >= 0)
                applyKbmPreset(rdram, g_pendingKbm);
            std::fprintf(stderr, "[controls] the game applied its settings block 0x%x: the presets picked before it applied\n",
                         g_block.load());
            g_pendingPad = g_pendingKbm = -1;
        }
        else if (g_tab.have && ready(rdram))
        {
            putSnapshot(rdram);
            if (splitMasks(rdram))
            {
                takeSnapshot(rdram);
                g_iniDirty.store(true);
            }
            writeBlock(rdram);
            std::fprintf(stderr, "[controls] the game applied its settings block 0x%x: the Controls tab's layout put back\n",
                         g_block.load());
        }
        else
            std::fprintf(stderr, "[controls] the game applied its settings block 0x%x\n", g_block.load());
        // Playtest 6: kept in settings.ini at once (not only at the menu's next save), so quitting keeps it.
        if (g_iniDirty.exchange(false))
            ps2tkSettingsSaveControls();
    }
    void storeHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_block.store(getRegU32(ctx, 4));
        g_store(rdram, ctx, runtime);
        // The game's own Config is the newest now: kept as the layout to put back (settings.ini at once).
        if (ready(rdram))
        {
            const std::string before = snapshotLine();
            takeSnapshot(rdram);
            if (snapshotLine() != before)
                ps2tkSettingsSaveControls();
        }
        std::fprintf(stderr, "[controls] the game stored its settings into block 0x%x\n", g_block.load());
    }
    // Stop 62: the game's Options > Config screen opened / left (see writeBack).
    void configEnterHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t o = getRegU32(ctx, 4);
        g_configEnter(rdram, ctx, runtime);
        g_configObject.store(o);
#if !DOC_GC_CONFIG_BLOCK
        kConfigBlock = o + kConfigBlockAt;
#endif
        std::fprintf(stderr, "[controls] the game's Config screen opened (block 0x%x)\n", o + kConfigBlockAt);
    }
    void configLeaveHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t o = g_configObject.exchange(0u) & 0x01FFFFFFu;
        std::fprintf(stderr, "[controls] the game's Config screen left (%s)\n",
                     o && get32(rdram, o + kConfigChanged) ? "changed: applied" : "unchanged");
        g_configLeave(rdram, ctx, runtime);
    }

    // ---- Presets ----
    // Controller: the action of each of the game's 16 button bits (L2 R2 L1 R1 tri circle cross square select L3 R3
    // start up right down left).
    struct PadPreset { const char *name; int actions[16]; bool sticksSwapped; };
    const PadPreset kPadPresets[] = {
        {"Default", {aSwitch, aReload, aMagic, aShoot, aMenu, aMelee, aJump, aCrouch, aNone, aCamera, aZoom, aPause, aMap,
                     aUse, aNone, aNextItem}, false},
        {"Modern shooter", {aZoom, aShoot, aMagic, aSwitch, aMenu, aCrouch, aJump, aReload, aNone, aCamera, aMelee, aPause,
                            aMap, aUse, aSwitchBack, aNextItem}, false},
        {"Southpaw", {aSwitch, aReload, aMagic, aShoot, aMenu, aMelee, aJump, aCrouch, aNone, aCamera, aZoom, aPause, aMap,
                      aUse, aNone, aNextItem}, true},
        {"Swap shoot and reload", {aSwitch, aShoot, aMagic, aReload, aMenu, aMelee, aJump, aCrouch, aNone, aCamera, aZoom,
                                   aPause, aMap, aUse, aNone, aNextItem}, false},
    };
    constexpr int kPadPresetCount = static_cast<int>(sizeof(kPadPresets) / sizeof(kPadPresets[0]));

    // Keyboard and mouse: keys (Windows key codes) with their actions, then the mouse's left, right, middle, wheel up,
    // wheel down (the side buttons are keys: F11 Back, F12 Forward).
    struct KeyBind { int vk, action; };
    struct KbmPreset { const char *name; KeyBind keys[24]; int mouse[5]; };
    const KbmPreset kKbmPresets[] = {
        {"Default", {{'W', aForward}, {'S', aBack}, {'A', aLeft}, {'D', aRight}, {0x0D, aShoot}, {'R', aReload},
                     {'B', aMelee}, {0x20, aJump}, {'N', aSwitch}, {'X', aCrouch}, {'Z', aZoom}, {0x09, aCamera},
                     {'V', aMenu}, {'M', aMap}, {0x13, aPause}, {'E', aUse}, {'Q', aNextItem}, {'F', aMagic},
                     {'1', aWeapon1}, {'2', aWeapon2}, {'3', aWeapon3}, {'4', aWeapon4}},
         {aShoot, aMelee, aMenu, aSwitch, aSwitchBack}},
        {"Modern shooter", {{'W', aForward}, {'S', aBack}, {'A', aLeft}, {'D', aRight}, {0x0D, aShoot},
                            {0x20, aJump}, {'N', aSwitch}, {'C', aCrouch}, {'Z', aZoom}, {'X', aCamera},
                            {0x09, aMenu}, {'M', aMap}, {0x13, aPause}, {'E', aUse}, {'Q', aNextItem}, {'G', aMagic},
                            {'1', aWeapon1}, {'2', aWeapon2}, {'3', aWeapon3}, {'4', aWeapon4},
                            {0x7A, aMelee}, {0x7B, aReload}}, // playtester: melee / reload only on the side buttons
         {aShoot, aZoom, aCamera, aSwitch, aSwitchBack}},
        {"Left-handed", {{'I', aForward}, {'K', aBack}, {'J', aLeft}, {'L', aRight}, {0x0D, aShoot}, {'P', aReload},
                         {'B', aMelee}, {0x20, aJump}, {'N', aSwitch}, {'H', aCrouch}, {'Z', aZoom}, {0x09, aCamera},
                         {'Y', aMenu}, {'M', aMap}, {0x13, aPause}, {'O', aUse}, {'U', aNextItem}, {'G', aMagic},
                         {'6', aWeapon1}, {'7', aWeapon2}, {'8', aWeapon3}, {'9', aWeapon4}},
         {aShoot, aMelee, aMenu, aSwitch, aSwitchBack}},
        {"Side buttons", {{'W', aForward}, {'S', aBack}, {'A', aLeft}, {'D', aRight}, {0x0D, aShoot}, {'R', aReload},
                          {'B', aMelee}, {0x20, aJump}, {'N', aSwitch}, {'X', aCrouch}, {'Z', aZoom}, {0x09, aCamera},
                          {'V', aMenu}, {'M', aMap}, {0x13, aPause}, {'E', aUse}, {'Q', aNextItem}, {'F', aMagic},
                          {'1', aWeapon1}, {'2', aWeapon2}, {'3', aWeapon3}, {'4', aWeapon4}, {0x7A, aMelee},
                          {0x7B, aReload}},
         {aShoot, aMelee, aMenu, aSwitch, aSwitchBack}},
    };
    constexpr int kKbmPresetCount = static_cast<int>(sizeof(kKbmPresets) / sizeof(kKbmPresets[0]));
    const int kMouseBits[5] = {1, 2, 4, 0x40, 0x80};

    bool kbmMatches(const uint8_t *r, const KbmPreset &p)
    {
        for (int m = 0; m < 5; ++m)
            if (mouseAction(r, kMouseBits[m]) != p.mouse[m])
                return false;
        // Every playing key entry must be in the preset, and every preset key bound so.
        int bound = 0;
        const uint32_t n = get32(r, kKeyCount);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint8_t *e = r + kKey + i * 4u;
            const int index = actionIndex(e[1], e[3]);
            if (e[2] != 0u || index <= 0)
                continue;
            bool found = false;
            for (const KeyBind &k : p.keys)
                found = found || (k.vk && k.vk == e[0] && k.action == index);
            if (!found)
                return false;
            ++bound;
        }
        int want = 0;
        for (const KeyBind &k : p.keys)
            want += k.vk ? 1 : 0;
        return bound == want;
    }
}

bool ps2tkGameControlsReady() { return ready(ram()); }
// Stop 62: the game's Options > Config screen is open (button_prompts.cpp: its rows draw the HUD cells by button).
bool ps2tkGameConfigOpen() { return g_configObject.load() != 0u; }
// Stop 57: changes whenever any of the three tables changes (the button prompts are drawn again then). Any thread.
uint32_t ps2tkGameControlsStamp()
{
    const uint8_t *r = ram();
    if (!ready(r))
        return 0u;
    // During movies and cutscenes the game cuts the controller table to its two menu entries (0x256710) and puts it
    // back afterwards: not a change of bindings (rebuilding the prompts at a movie's first fields made it jump).
    static std::atomic<uint32_t> last{0u};
    if (get32(r, kPadCount) <= 2u)
        return last.load();
    uint32_t h = 2166136261u;
    const auto add = [&](uint32_t a, uint32_t n) {
        for (uint32_t i = 0; i < n; ++i)
            h = (h ^ r[a + i]) * 16777619u;
    };
    add(kPadCount, 4u);
    add(kPad, get32(r, kPadCount) * 6u);
    add(kKeyCount, 4u);
    add(kKey, get32(r, kKeyCount) * 4u);
    add(kMouseCount, 4u);
    add(kMouse, get32(r, kMouseCount) * 3u);
    last.store(h | 1u);
    return h | 1u;
}
int ps2tkGameActionCount() { return kActionCount; }
const char *ps2tkGameActionCap(int index) { return index >= 0 && index < kActionCount ? kActions[index].cap : ""; }
const char *ps2tkGameActionName(int index) { return index >= 0 && index < kActionCount ? kActions[index].name : ""; }
bool ps2tkGameActionKeyboardOnly(int index) { return index >= 0 && index < kActionCount && kActions[index].keyboardOnly; }
int ps2tkGameActionZoom() { return aZoom; }

// bit = the game's button bit (see above). 0 = nothing (or not ready).
int ps2tkGamePadAction(int bit)
{
    const uint8_t *r = ram();
    return ready(r) && bit >= 0 && bit < 16 ? padAction(r, bit) : aNone;
}
void ps2tkGamePadSet(int bit, int index)
{
    if (uint8_t *r = ram(); ready(r) && bit >= 0 && bit < 16)
    {
        padSet(r, bit, index);
        changed(r);
    }
}
// The game's button bits bound to an action (zoom held, pad_options.cpp).
uint16_t ps2tkGamePadBitsFor(int index)
{
    const uint8_t *r = ram();
    if (!ready(r))
        return 0u;
    uint16_t bits = 0u;
    for (int b = 0; b < 16; ++b)
        if (padAction(r, b) == index)
            bits = static_cast<uint16_t>(bits | (1u << b));
    return bits;
}

// vk = Windows key code (letters / digits as capitals).
int ps2tkGameKeyAction(int vk)
{
    const uint8_t *r = ram();
    return ready(r) ? keyAction(r, vk) : aNone;
}
void ps2tkGameKeySet(int vk, int index)
{
    if (uint8_t *r = ram(); ready(r) && vk > 0 && vk < 256)
    {
        keySet(r, vk, index);
        changed(r);
    }
}
// The keys bound to an action (up to max), returns how many.
int ps2tkGameKeysFor(int index, int *vks, int max)
{
    const uint8_t *r = ram();
    if (!ready(r))
        return 0;
    int count = 0;
    const uint32_t n = get32(r, kKeyCount);
    for (uint32_t i = 0; i < n && count < max; ++i)
    {
        const uint8_t *e = r + kKey + i * 4u;
        if (e[2] == 0u && actionIndex(e[1], e[3]) == index)
            vks[count++] = e[0];
    }
    return count;
}

// bits = 1 left, 2 right, 4 middle, 0x40 / 0x80 the wheel.
int ps2tkGameMouseAction(int bits)
{
    const uint8_t *r = ram();
    return ready(r) ? mouseAction(r, bits) : aNone;
}
void ps2tkGameMouseSet(int bits, int index)
{
    if (uint8_t *r = ram(); ready(r))
    {
        mouseSet(r, bits, index);
        changed(r);
    }
}
int ps2tkGameMouseBitsFor(int index)
{
    const uint8_t *r = ram();
    if (!ready(r))
        return 0;
    int bits = 0;
    for (const int b : {1, 2, 4})
        if (mouseAction(r, b) == index)
            bits |= b;
    return bits;
}

int ps2tkGamePadPresetCount() { return kPadPresetCount; }
const char *ps2tkGamePadPresetName(int i) { return i >= 0 && i < kPadPresetCount ? kPadPresets[i].name : "Custom"; }
bool ps2tkGamePadPresetSticks(int i) { return i >= 0 && i < kPadPresetCount && kPadPresets[i].sticksSwapped; }
void ps2tkGamePadPresetApply(int i)
{
    uint8_t *r = ram();
    if (i < 0 || i >= kPadPresetCount)
        return;
    if (!ready(r))
    {
        g_pendingPad = i;
        return;
    }
    applyPadPreset(r, i);
}
namespace
{
void applyPadPreset(uint8_t *r, int i)
{
    for (int b = 0; b < 16; ++b)
        padSet(r, b, kPadPresets[i].actions[b]);
    changed(r);
}
}
// The preset the buttons and sticks match now, -1 = custom.
int ps2tkGamePadPresetNow(bool sticksSwapped)
{
    const uint8_t *r = ram();
    if (!ready(r))
        return g_pendingPad >= 0 ? g_pendingPad : 0;
    for (int i = 0; i < kPadPresetCount; ++i)
    {
        bool same = kPadPresets[i].sticksSwapped == sticksSwapped;
        for (int b = 0; b < 16 && same; ++b)
            same = padAction(r, b) == kPadPresets[i].actions[b];
        if (same)
            return i;
    }
    return -1;
}

int ps2tkGameKbmPresetCount() { return kKbmPresetCount; }
const char *ps2tkGameKbmPresetName(int i) { return i >= 0 && i < kKbmPresetCount ? kKbmPresets[i].name : "Custom"; }
void ps2tkGameKbmPresetApply(int i)
{
    uint8_t *r = ram();
    if (i < 0 || i >= kKbmPresetCount)
        return;
    if (!ready(r))
    {
        g_pendingKbm = i;
        return;
    }
    applyKbmPreset(r, i);
}
namespace
{
void applyKbmPreset(uint8_t *r, int i)
{
    for (uint32_t e = 0; e < get32(r, kKeyCount);)
    {
        const uint8_t *k = r + kKey + e * 4u;
        if (k[2] == 0u && actionIndex(k[1], k[3]) > 0)
            keyRemove(r, e);
        else
            ++e;
    }
    for (const KeyBind &k : kKbmPresets[i].keys)
        if (k.vk)
            keySet(r, k.vk, k.action);
    for (int m = 0; m < 5; ++m)
        mouseSet(r, kMouseBits[m], kKbmPresets[i].mouse[m]);
    changed(r);
}
}
int ps2tkGameKbmPresetNow()
{
    const uint8_t *r = ram();
    if (!ready(r))
        return g_pendingKbm >= 0 ? g_pendingKbm : 0;
    for (int i = 0; i < kKbmPresetCount; ++i)
        if (kbmMatches(r, kKbmPresets[i]))
            return i;
    return -1;
}

// Before the game runs (usb_hid.cpp's install): wraps the game's settings block apply / store (see the top).
void ps2tkGameControlsInstall(PS2Runtime &runtime)
{
    if (runtime.hasFunction(kApplyBlock) && runtime.hasFunction(kStoreBlock))
    {
        g_apply = runtime.lookupFunction(kApplyBlock);
        g_store = runtime.lookupFunction(kStoreBlock);
        runtime.replaceFunction(kApplyBlock, applyHook);
        runtime.replaceFunction(kStoreBlock, storeHook);
    }
    if (runtime.hasFunction(kConfigEnter) && runtime.hasFunction(kConfigLeave))
    {
        g_configEnter = runtime.lookupFunction(kConfigEnter);
        g_configLeave = runtime.lookupFunction(kConfigLeave);
        runtime.replaceFunction(kConfigEnter, configEnterHook);
        runtime.replaceFunction(kConfigLeave, configLeaveHook);
    }
}

// settings.ini's pad_game_tables line (pad_options.cpp reads the file at start-up and writes the lines back).
void ps2tkGameControlsLoadLine(const std::string &hex)
{
    savedLine() = hex;
}
// Playtest 6: presets picked before the game had its settings in memory, kept in settings.ini (pad_pending_pad=,
// pad_pending_kbm=; pad_options.cpp reads and writes the file) until the game applies its settings.
void ps2tkGameControlsSetPending(int pad, int kbm)
{
    if (pad >= 0 && pad < kPadPresetCount)
        g_pendingPad = pad;
    if (kbm >= 0 && kbm < kKbmPresetCount)
        g_pendingKbm = kbm;
}
std::vector<std::string> ps2tkGameControlsPendingLines()
{
    std::vector<std::string> lines;
    if (g_pendingPad >= 0)
        lines.push_back("pad_pending_pad=" + std::to_string(g_pendingPad));
    if (g_pendingKbm >= 0)
        lines.push_back("pad_pending_kbm=" + std::to_string(g_pendingKbm));
    return lines;
}
std::string ps2tkGameControlsLine()
{
    // Before the first apply, the line read at start-up stays as it was.
    if (!g_tab.have && !savedLine().empty())
        return "pad_game_tables=" + savedLine();
    return snapshotLine();
}
// A change in the tab since the last call (settings.ini to be written).
bool ps2tkGameControlsTakeDirty() { return g_iniDirty.exchange(false); }
