# Plan: FOV and depth of field (next stop)

Written 2026-11-25 from the repo and from reading Rogue Galaxy Recompiled's source, without the PC or the ISO, so
everything marked **check** needs the game running. Agreed in the roadmap: one session for both, FOV first.

## FOV

### What we already have

`runtime/widescreen.cpp` already changes the game's field of view: at every vertical blank it writes two RAM words
(from Gabominated's PCSX2 widescreen patch) and swaps in a copy of 0x40C570 with one constant changed:

| Address | Game's value | Widescreen | Meaning (from the patch's notes) |
|---|---|---|---|
| 0x4FB248 | 1.18 | 1.5733 (= 1.18 × 4/3) | a field-of-view value |
| 0x4FB250 | 73.5 | 90.0 | "zoom" |
| 0x40C5D4 / 0x40C5F4 | 1.0 | 1.336 | the projection matrix's last element ("render y-fix") |

So the FOV option is most likely **one more factor on 0x4FB248**, written in the same per-vblank function, on top of
the widescreen value. That keeps it live (no restart), like widescreen.

### Steps

1. **Find what 0x4FB248 and 0x4FB250 are** (check). In the generated code, find every read of the two words and the
   body of 0x40C570. Questions: is 1.18 a tangent of half the angle, a width ratio or a focal length? Why does the
   patch move "zoom" from 73.5 to 90 (a ratio of 1.22, not 4/3)? Is "zoom" the aim / scope view or the normal camera?
   Log both values while walking, aiming, zooming the scope, in a cutscene and in a menu: whatever changes them tells
   us who owns them.
2. **Only touch the gameplay camera.** Rogue Galaxy Recompiled does this well (`src/camera_view.cpp`,
   `viewSetProjection`): it hooks the game's projection setter and changes the angle **only when the game passes its
   own default value, and only in the field and battle modes**, so scenes, menus and special cameras keep theirs.
   Same idea here: scale 0x4FB248 only while it holds the game's normal value (1.18, or the widescreen 1.5733), and
   leave it alone when the game has set something else (scope, cutscene). If the game writes the value only once, hook
   the function that reads it (0x40C570) instead and scale there, under the same condition. Their code is GPL-3 like
   ours: reuse is fine, with credit to victor-takai.
3. **The option:** "Field of view" as a slider in degrees, with the game's own angle marked as default (work out the
   default from step 1). A sensible range is about 0.8× to 1.4× the game's. Off-default values stay off in cutscenes
   unless a second switch "Also in cutscenes" is on (cutscenes are framed by hand; a wider view can show the edges of
   sets).
4. **Where:** settings window and Insert > Graphics (or a new "Camera" group there), changed at once; `settings.ini`
   `fov=<degrees>`; `PS2TK_FOV=<degrees>` for tests.
5. **Things to check in game:**
   - The crosshair and lock-on still land on what they aim at (they should: the aim is the screen's centre).
   - The scope / zoom still magnifies the same amount (if it uses 0x4FB250 or its own value, leave that untouched).
   - Objects at the edges: a wider view can show things the game culls or pops in at the sides. Walk the Kalm
     streets and the first chapter 2 area at the widest setting.
   - The HUD is untouched (it is 2D).
   - Widescreen on and off, both.
6. **Camera distance** (Rogue Galaxy has it, 0.7× to 1.6×) is a natural companion. Only if the camera's distance is
   easy to find; otherwise leave it for later.

## Depth of field

### What the game does (from patch 0006)

The game's own depth of field is a full-screen pass in PCSX2's GS: a half-width copy of the frame drawn back over it.

- **Gameplay:** blended by the copy's alpha with a GEQUAL depth test, so only far pixels go soft (ALPHA 44, TEST 51001).
- **Cutscenes:** blended by a focus amount the game left in the frame's alpha, depth test ALWAYS (ALPHA 54, TEST 31001).
- **Glow** is a separate pass (a copy of the bright pixels added on).

`GSRendererHW::Draw` already recognises all three (patch 0006, `DocIsSkippedPostEffect`) and can skip them.

### The setting (agreed 2026-11-24)

One **"Depth of field"** setting replaces "Remove blur":

| Choice | What it does |
|---|---|
| **Original** | The game's own blur, as on the PS2 (today's "Remove blur: off") |
| **Off** | No blur (today's "depth blur") |
| **Custom** | The blur with a **strength** slider, and later a mode: "Cutscenes only" or "Always" |

**Glow** becomes its own on/off switch. `settings.ini` carries over: `remove_blur=0` → `dof=original`, `glow=on`;
`1` → `dof=off`, `glow=on`; `2` → `dof=off`, `glow=off`. `PS2TK_REMOVE_BLUR` keeps working.

### Custom, in two phases

**Phase A (this stop): strength of the game's own blur.** No new effect, just turning the existing one down or up:

- Gameplay: the copy is a 24-bit texture, so its alpha comes from the GS's TEXA register (TA0). Scaling TA0 in the
  same hook scales the blend: 0 % = off, 100 % = the game's (check that TA0 is where that alpha comes from).
- Cutscenes: the amount is in the frame's alpha, so it needs the blend changed in the draw instead (a constant
  factor on the destination alpha in the HW renderer). Check how hard this is; if it is, phase A covers gameplay only
  and cutscenes stay Original or Off.
- "Cutscenes only" is cheap in phase A: skip the gameplay pass and keep the cutscene one.

**Phase B (later, its own stop): our own pass**, for "Always" with the focus on what the crosshair points at, so
aiming is not hurt. Needs PCSX2's depth buffer, a blur shader, and the moment the 3D is done and the HUD not yet
drawn. **The game's own blur pass marks that moment** (it runs after the 3D, before the HUD), so that draw is the
place to run ours. Off by default. Only if phase A is not enough for the playtester.

### Things to check in game

- The Flames of Kalm boss area (gameplay blur) and Reeve's cutscene (cutscene blur): the scenes patch 0006 was found in.
- That 100 % looks exactly like Original, side by side.
- Speed at 4K with phase A (should cost nothing: it changes a value, not the drawing).
