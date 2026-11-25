# Plan: texture dumping (after FOV and depth of field)

Prepared 2026-11-25 without the PC or the ISO. The roadmap entry ("Planned: texture dumping") has the goals; this
file has the upscaler licence checks and the README section, ready to paste once the dumper works.

## Upscalers: licences checked 2026-11-25

We **recommend and link** these; we **ship none of them** (same rule as Video2X for movies). Players download them
and run them on their own PC, on textures from their own disc.

| Tool / model | Licence | Notes |
|---|---|---|
| [chaiNNer](https://github.com/chaiNNer-org/chaiNNer) | GPL-3.0 | Free node-based GUI; batch a folder with its "Load Images" node. Runs any model below. Check alpha handling with a HUD texture before recommending it for those |
| [Upscayl](https://github.com/upscayl/upscayl) | AGPL-3.0 (app and its ncnn backend) | Simplest: pick a folder, pick a model. Windows 10+, macOS 12+, Linux. Ships Real-ESRGAN, UltraSharp, Remacri and others. Rogue Galaxy Recompiled's pack script calls its `upscayl-bin.exe` with UltraSharp |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (ncnn-vulkan Windows build) | BSD-3-Clause (code) | Portable command-line exe, any GPU (Vulkan), no Python or CUDA. Models: `realesrgan-x4plus` (general), `realesrgan-x4plus-anime`, `realesr-animevideov3`. The only one permissive enough that the port could fetch it automatically later (check the weights' terms first: the page names no separate licence for them) |
| 4x-UltraSharp (Kim2091) | CC BY-NC-SA 4.0 | Sharp, good for HUD and text. Non-commercial: fine for players' own use; never bundle it |
| 4x Remacri (FoolhardyVEVO) | CC BY-NC-SA 4.0 | Softer, good for scenery. Same terms as UltraSharp |
| Topaz Gigapixel | Paid, proprietary | Mention only, as the paid option |

`OpenModelDB` (openmodeldb.info) lists more models with their licences; point players there rather than at a fixed
list.

## README section, ready to paste

Put it after "HD movies". Fix the setting names to what the code ends up using.

```markdown
## HD textures

The port can show sharper textures in place of the game's. It never ships any: you make them from your own disc,
or use a pack someone made for PCSX2 (they are the same format, see below).

**Use a pack:** put a PCSX2-format pack for SLUS-21419 in a `textures` folder next to the exe (or pick it in the
settings window). The port loads it itself; nothing is put into an emulator. Packs only share PCSX2's file names
and folders, so a pack for PCSX2 works here and one made here works in PCSX2.

**Make your own:**

1. **Save the game's textures.** Turn on "Save textures" (settings window or Insert > Graphics; `PS2TK_GS_TEXTURE_DUMP`)
   and play. Every texture the game draws is saved once, at its original size, in `textures\dumps`. Only what you
   see is saved, so play through the parts you want sharper.
2. **Upscale them** with a free tool:
   - [Upscayl](https://github.com/upscayl/upscayl): the simplest. Choose the `dumps` folder, a model and 4x.
   - [chaiNNer](https://github.com/chaiNNer-org/chaiNNer): more control, for example one model for the HUD and
     another for scenery.
   - [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN): a command-line tool for any graphics card.
   Good models: **4x-UltraSharp** for the HUD, menus and text, **4x Remacri** for scenery and characters
   ([OpenModelDB](https://openmodeldb.info) has more). Paid: Topaz Gigapixel.
3. **Put the results in** `textures\replacements`, keeping every file name as it is (the name is how the port finds
   the texture).

Tips: keep the transparency (save as PNG with alpha, or DDS); 2x to 4x is enough; check the HUD and the button
prompts after upscaling, where faint edges show first. Share what you made only as your own work: the textures are
from Square Enix's game, so share the pack the way PCSX2 pack makers do, at your own risk, never through this
project.
```

## For the dumper itself (the PC session)

- PCSX2's GS already has the dump code (its "Dump Textures", "Dump Mipmaps", "Dump FMV textures" options). Turn it
  on through our `pcsx2gs.dll` config, point it at `textures\dumps`, and check:
  1. a dumped texture dropped into `replacements` replaces itself (same hash);
  2. dumping does not drop the frame rate (PCSX2 writes on a worker thread: check);
  3. the movie textures are left out unless asked (PCSX2's FMV option off).
- Rogue Galaxy Recompiled's `tools/texture_pack/make-pack.bat` (GPL-3) is a model for an optional one-click
  "upscale my dumps" step: it runs Upscayl's binary with UltraSharp if Upscayl is installed, else Real-ESRGAN.
- Their per-pack switches and `textures\packs` folder of several packs (`docs/TEXTURE_PACKS.md`) are worth copying
  later, not in this stop.
