# Branding: icon and installer art

Original art made for this project (drawn as SVG by Claude, chosen by Armored Wheels, 2026-11-25). Nothing here is
traced from or derived from the game, so it can ship in the repo under the project's licence.

| File | Use |
|------|-----|
| `cerberus_charm.svg` | The app icon: three snarling heads on a spiked iron medallion (crimson, black, gunmetal, brass) |
| `cerberus_small.svg` | The small-size icon: one head, filling a brass-rimmed disc (made 2026-11-25; the three heads turn to mush below 48 px) |
| `app_icon.ico` | The icon embedded in the launcher / game exe and the installer: 256, 64, 48 px from the three heads, 32 and 16 px from the single head |
| `app_icon_512.png` | The icon at 512 px (window icon, Steam shortcut, docs) |
| `cerberus_gun.svg`, `cerberus_gun_512.png` | A triple-barrel revolver in the same frame (an approximation, not the game's design) |
| `installer_banner.svg` | The installer's tall wizard image: the revolver on crimson with a brass border |
| `installer_banner_164x314.*`, `installer_banner_410x797.*` | Inno Setup `WizardImageFile` at 100 % and 250 % (PNG and 24-bit BMP) |
| `installer_backdrop.svg`, `installer_backdrop_1272x922.png` | The installer's page background (stop 77): near-black crimson, a brass frame, the revolver faint across the lower right (`src/gen_backdrop.py`) |
| `steam_cover_600x900`, `steam_capsule_920x430`, `steam_hero_1920x620`, `steam_logo_1280x400` (`.svg`, `.png`) | Steam library art for "Add to Steam" (stop 77): cover, wide capsule, hero, transparent logo; the title is plain text "DoC Recomp", never the game's logo (`src/gen_steam.py`) |
| `quiver_header_920x430`, `quiver_background_1920x620`, `quiver_logo_1280x400` (`.svg`, `.png`) | Quiver Launcher library art (2026-12-20): a Gothic triple-barrel hand cannon modelled from scratch in Blender (`src/blender_revolver.py`), under a blood moon over a misty spire skyline of our own; the title is plain text over the render (`src/gen_quiver.py`). The Cover slot is left empty on purpose, so Quiver shows its own catalog art there |
| `installer_small_55x58.*`, `installer_small_138x145.*` | Inno Setup `WizardSmallImageFile` (the icon; the single head at 55 px) at 100 % and 250 % |

The split (agreed 2026-11-25): **the heads are the icon** everywhere small (exe, shortcut, taskbar, installer
corner), **the revolver is the large artwork** (installer welcome / finish pages, possibly the settings window's
header).

## Regenerating

The SVGs come from the scripts in `src/` (Python 3), run from this folder in order; PNG, ICO and BMP files come from
`rsvg-convert` and ImageMagick:

```sh
python3 src/gen_charm_icon.py && python3 src/gen_gun.py && python3 src/gen_banner.py && python3 src/gen_small.py
for s in 256 64 48; do rsvg-convert -w $s cerberus_charm.svg -o /tmp/i$s.png; done
for s in 32 16; do rsvg-convert -w $s cerberus_small.svg -o /tmp/i$s.png; done
convert /tmp/i256.png /tmp/i64.png /tmp/i48.png /tmp/i32.png /tmp/i16.png app_icon.ico
rsvg-convert -w 512 cerberus_charm.svg -o app_icon_512.png
rsvg-convert -w 512 cerberus_gun.svg -o cerberus_gun_512.png
rsvg-convert -w 164 -h 314 installer_banner.svg -o installer_banner_164x314.png
rsvg-convert -w 410 -h 797 installer_banner.svg -o installer_banner_410x797.png
```

On Windows without rsvg-convert, `src\render_svg.ps1 <name>.svg` renders an SVG to a PNG of its own size with Edge in
headless mode (stop 77: `python src/gen_backdrop.py`, `python src/gen_steam.py`, then render each).

At 32 and 16 px the `.ico` uses the single-head version, so the icon still reads as a snarling dog there.

### The Blender revolver and the Quiver art (2026-12-20)

Made from scratch, not traced from or measured off the game: real revolver proportions, a plow-handle grip with a palm
swell and finger grooves, and our own Gothic details (pointed-arch windows, thorned-vine engraving, the inscription
"CUSTOS † PORTAE † INFERNI", "guardian of the gate of hell"). Needs Blender (tested with 5.3, GPU via OptiX).

```sh
python src/gen_gothic_textures.py          # then src\render_svg.ps1 src\tex_engrave.svg, tex_grip.svg, tex_shroud.svg
# The gun alone: POSE / VIEW / FILL / SHIFT / SAMPLES set the framing (see the script's head)
blender -b -P src/blender_revolver.py -- out.png 1600 1000
# The scenes behind the Quiver art, with the framing used
SAMPLES=200 POSE=0,-10,-14 VIEW=0.22,-1.0,0.06 FILL=1.0 SHIFT=-0.17,0.02 MOON=0.10,0.50 \
  blender -b -P src/blender_revolver.py -- src/renders/header.png 1840 860 scene
SAMPLES=200 POSE=0,-8,-12 VIEW=0.22,-1.0,0.06 FILL=0.95 SHIFT=-0.24,0.0 MOON=-0.20,0.45 \
  blender -b -P src/blender_revolver.py -- src/renders/background.png 1920 620 scene
python src/gen_quiver.py                    # then src\render_svg.ps1 on each quiver_*.svg
```
