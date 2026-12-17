// The addresses the runtime hooks in the game's executable, one set per disc release (docs/plans/other-regions.md).
//
// The build is for one release, the player's disc: CMake defines DOC_REGION_<serial with _> on the files that include
// this (-DDOC_REGION=SLES-54185; default the US SLUS-21419). The other releases' addresses were found from the US ones
// with tools/match_functions.py (code by masked function hash, data from the lui/immediate pairs in matched
// functions) and checked one by one: every answer below had a single value. Addresses only.
//
// A feature whose addresses a release lacks is turned off there: a hook at 0u is not installed (there is no function at
// 0), and widescreen, which names generated functions, has DOC_HAS_WIDESCREEN 0.
// Log lines keep naming the US addresses (the camera paths), as the names of those paths in every release.
#pragma once
#include <cstdint>

#if defined(DOC_REGION_SLES_54185)
// ---- Europe (PAL), SLES-54185, SLES_541.85 ----------------------------------------------------------------------
#define DOC_REGION_SERIAL "SLES-54185"
#define DOC_GAME_LANGUAGES 1 // English, French, German, Spanish, Italian: the console's setting (game_fixes.cpp)
// The movies' picture rate (hd_movies.cpp): this disc runs at 50 fields/s only (no 60 Hz choice).
#define DOC_MOVIE_RATE_NUM 25
#define DOC_MOVIE_RATE_DEN 1

// widescreen.cpp
#define DOC_HAS_WIDESCREEN 1
#define DOC_WS_PROJECTION 0x40D340u                 // US 0x40C570
#define DOC_WS_PROJECTION_FILE "sub_0040D340_0x40d340.cpp"
#ifdef DOC_WS_PROJECTION_COPY // widescreen.cpp: the name its second copy of the function gets
#define sub_0040D340_0x40d340 DOC_WS_PROJECTION_COPY
#endif
#define DOC_WS_LUI_A 0x40D3A4u                      // US 0x40C5D4
#define DOC_WS_LUI_B 0x40D3C4u                      // US 0x40C5F4
#define DOC_WS_VIEW_FRAME 0x40CE28u                 // US 0x40C058
#define DOC_WS_VIEW_FRAME_FN sub_0040CE28_0x40ce28
#define DOC_WS_SET_FOV 0x40D470u                    // US 0x40C6A0
#define DOC_WS_CAM1 0x3EE468u                       // US 0x3ED7D0
#define DOC_WS_CAM1_FN sub_003EE468_0x3ee468
#define DOC_WS_CAM2 0x329DC8u                       // US 0x3299C8
#define DOC_WS_CAM2_FN sub_00329DC8_0x329dc8
#define DOC_WS_CAM3 0x3EEAF8u                       // US 0x3EDE60
#define DOC_WS_CAM3_FN sub_003EEAF8_0x3eeaf8
#define DOC_WS_MAIN_VIEW 0x4FC7D0u                  // US 0x4FAF50

// game_controls.cpp
#define DOC_GC_PAD 0x4E1080u                        // US 0x4DF840; the other tables and counts at the same distances
#define DOC_GC_APPLY_BLOCK 0x3D1988u                // US 0x3D0FE8
#define DOC_GC_STORE_BLOCK 0x3D19E0u                // US 0x3D1040
#define DOC_GC_CONFIG_ENTER 0x529AF8u               // US 0x5281E8
#define DOC_GC_CONFIG_LEAVE 0x529B28u               // US 0x528218
#define DOC_GC_CONFIG_BLOCK 0u                      // US 0x233208, where the game puts the Config screen's block: not
                                                    // known yet (0: game_controls.cpp takes it when
                                                    // the Config screen opens)

// usb_hid.cpp
#define DOC_HID_CALL_RPC 0x428904u                  // US 0x427B04
#define DOC_HID_DEFAULT_END 0x428900u               // US 0x427B00
#define DOC_HID_KEYBOARD_OPENED_END 0x428CA8u       // US 0x427EA8
#define DOC_HID_MOUSE_CLIENT 0x48BEC0u              // US 0x48AF80
#define DOC_HID_KEYBOARD_CLIENT 0x48B4F8u           // US 0x48A5B8
#define DOC_HID_KEYBOARD_BUSY 0x48B528u             // US 0x48A5E8

// game_fixes.cpp
#define DOC_FIX_DRAW_LOGO_SPRITE 0x243948u          // US 0x2437E0

// overlay_swap.cpp: the title functions the executable calls directly (its j/jal targets in .kel_title), and the
// movie player among tools/recomp_overlays.py's images (US f68b7a81).
#define DOC_OV_TITLE_ENTRIES 0xAA3290u, 0xAA3744u, 0xAA3AD8u, 0xAA3BE0u, 0xAA7BA4u
#define DOC_OV_MOVIE_PLAYER "b84fa5d5"

#elif defined(DOC_REGION_NOT_US)
#error "No addresses for this DOC_REGION in runtime/doc_region.h"

#else
// ---- North America, SLUS-21419, SLUS_214.19 (the default) -------------------------------------------------------
#define DOC_REGION_SERIAL "SLUS-21419"
#define DOC_REGION_US 1
#define DOC_GAME_LANGUAGES 0
#define DOC_MOVIE_RATE_NUM 30000
#define DOC_MOVIE_RATE_DEN 1001

#define DOC_HAS_WIDESCREEN 1
#define DOC_WS_PROJECTION 0x40C570u
#define DOC_WS_PROJECTION_FILE "sub_0040C570_0x40c570.cpp"
#ifdef DOC_WS_PROJECTION_COPY
#define sub_0040C570_0x40c570 DOC_WS_PROJECTION_COPY
#endif
#define DOC_WS_LUI_A 0x40C5D4u
#define DOC_WS_LUI_B 0x40C5F4u
#define DOC_WS_VIEW_FRAME 0x40C058u
#define DOC_WS_VIEW_FRAME_FN sub_0040C058_0x40c058
#define DOC_WS_SET_FOV 0x40C6A0u
#define DOC_WS_CAM1 0x3ED7D0u
#define DOC_WS_CAM1_FN sub_003ED7D0_0x3ed7d0
#define DOC_WS_CAM2 0x3299C8u
#define DOC_WS_CAM2_FN sub_003299C8_0x3299c8
#define DOC_WS_CAM3 0x3EDE60u
#define DOC_WS_CAM3_FN sub_003EDE60_0x3ede60
#define DOC_WS_MAIN_VIEW 0x4FAF50u

#define DOC_GC_PAD 0x4DF840u
#define DOC_GC_APPLY_BLOCK 0x3D0FE8u
#define DOC_GC_STORE_BLOCK 0x3D1040u
#define DOC_GC_CONFIG_ENTER 0x5281E8u
#define DOC_GC_CONFIG_LEAVE 0x528218u
#define DOC_GC_CONFIG_BLOCK 0x233208u

#define DOC_HID_CALL_RPC 0x427B04u
#define DOC_HID_DEFAULT_END 0x427B00u
#define DOC_HID_KEYBOARD_OPENED_END 0x427EA8u
#define DOC_HID_MOUSE_CLIENT 0x48AF80u
#define DOC_HID_KEYBOARD_CLIENT 0x48A5B8u
#define DOC_HID_KEYBOARD_BUSY 0x48A5E8u

#define DOC_FIX_DRAW_LOGO_SPRITE 0x2437E0u

#define DOC_OV_TITLE_ENTRIES 0xAA3100u, 0xAA3744u, 0xAA38E0u, 0xAA39E8u, 0xAA7BA4u
#define DOC_OV_MOVIE_PLAYER "f68b7a81"
#endif

// In every release so far the game's three controls tables and their counts keep the US distances from the first
// (checked for PAL: each one found on its own, all at +0x1840).
#define DOC_GC_PAD_COUNT (DOC_GC_PAD + 0x180u)
#define DOC_GC_MOUSE (DOC_GC_PAD + 0x1C8u)
#define DOC_GC_MOUSE_COUNT (DOC_GC_PAD + 0x210u)
#define DOC_GC_KEY (DOC_GC_PAD + 0x230u)
#define DOC_GC_KEY_COUNT (DOC_GC_PAD + 0x330u)
#define DOC_GC_SAVED_PAD_COUNT (DOC_GC_PAD + 0x334u)
#define DOC_GC_SAVED_KEY_COUNT (DOC_GC_PAD + 0x338u)
