"""Stop 62: one-sided D-pad glyphs from Kenney's (Input Prompts, CC0, www.kenney.nl) for the Controls tab's D-pad left
and D-pad right rows. The pack copy here has only <kind>_dpad (no arm marked) and <kind>_dpad_horizontal (both side
arms marked), so the playtester saw both arms red on each row.

    python tools/kenney_dpad_sides.py assets/input-prompts

Writes <kind>_dpad_left.png (the horizontal glyph's left half, the plain D-pad's right half) and <kind>_dpad_right.png
(the other way round). The two source images differ only in the side arms (x 16..111, none within 6 pixels of the
middle), so the halves meet on unchanged pixels. Needs Pillow.
"""
import os
import sys

from PIL import Image


def sides(folder, kind):
    plain = Image.open(os.path.join(folder, kind + "_dpad.png")).convert("RGBA")
    marked = Image.open(os.path.join(folder, kind + "_dpad_horizontal.png")).convert("RGBA")
    w, h = plain.size
    for side, keep in (("left", (0, 0, w // 2, h)), ("right", (w // 2, 0, w, h))):
        out = plain.copy()
        out.paste(marked.crop(keep), keep[:2])
        out.save(os.path.join(folder, "%s_dpad_%s.png" % (kind, side)))


if __name__ == "__main__":
    folder = sys.argv[1] if len(sys.argv) > 1 else "assets/input-prompts"
    for kind in ("playstation", "xbox", "switch"):
        sides(folder, kind)
