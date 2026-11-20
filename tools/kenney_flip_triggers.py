"""Stop 54: upside-down copies of Kenney's trigger glyphs (Input Prompts, CC0, www.kenney.nl) for the Controls tab's
controller picture, where each trigger sits above its bumper with its flat edge down (the playtester's choice).

    python tools/kenney_flip_triggers.py assets/input-prompts

Writes <name>_flipped.png next to each trigger glyph: the shape turned upside down, with Kenney's own letters (they
are holes cut into the shape) put back upright in the same place, so they keep the font, thickness and see-through
colour of the bumpers' letters. Needs Pillow.
"""
import os
import sys

from PIL import Image

# Each glyph's letters (left, top, right, bottom) in its 128 x 128 image, measured from the PNGs' see-through pixels
# that lie inside the shape.
LETTERS = {
    "xbox_lt": (36, 38, 92, 72),
    "xbox_rt": (36, 38, 94, 72),
    "playstation_trigger_l2": (46, 46, 98, 80),
    "playstation_trigger_r2": (30, 46, 84, 80),
    "switch_button_zl": (40, 60, 90, 94),
    "switch_button_zr": (38, 60, 92, 94),
}
PAD = 3  # pixels around the letters (their soft edges)


def flip(folder, name, box):
    src = Image.open(os.path.join(folder, name + ".png")).convert("RGBA")
    w, h = src.size
    out = src.transpose(Image.FLIP_TOP_BOTTOM)
    x0, y0, x1, y1 = box[0] - PAD, box[1] - PAD, box[2] + PAD, box[3] + PAD
    # The upside-down letters are at the mirrored rows: fill them in (solid shape colour), then paste the upright ones.
    fy0, fy1 = h - y1, h - y0
    solid = src.getpixel(((x0 + x1) // 2, y0))  # the shape just above the letters
    out.paste(Image.new("RGBA", (x1 - x0, fy1 - fy0), solid), (x0, fy0))
    out.paste(src.crop((x0, y0, x1, y1)), (x0, fy0))
    out.save(os.path.join(folder, name + "_flipped.png"))


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else "assets/input-prompts"
    for name, box in LETTERS.items():
        flip(folder, name, box)
        print(name + "_flipped.png")


if __name__ == "__main__":
    main()
