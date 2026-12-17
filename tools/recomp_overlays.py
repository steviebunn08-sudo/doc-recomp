#!/usr/bin/env python3
"""Find and recompile Dirge of Cerberus's runtime-loaded code overlays.

Some game code is not in the boot executable: the game inflates a code image from
KEL.DAT into RAM at 0xAA0000 (where the title code was) and enters it with
`jr a2` to 0xAA0000. Boss fights rely on this: Dragonfly GL's AI is in one (stop 33).
A static recompile of the ELF never sees that code, so this tool:

  1. walks the zlib streams in KEL.DAT on your disc and keeps the code images;
  2. wraps each in a minimal ELF and runs tools/find_functions.py and ps2_recomp on it;
  3. merges each result into one C++ file, in its own namespace because the images
     share addresses, plus a table runtime/overlay_swap.cpp uses to pick the image
     that is in RAM when the game enters 0xAA0000.

Usage: python -I tools/recomp_overlays.py <disc.iso> [ps2_recomp.exe] [--region SERIAL] [--out DIR] [--images DIR]
  --region  the disc's config folder, config/<SERIAL> (default SLUS-21419): its region.toml gives the images' version
            word and where they load; its overlay_calls.txt is written
  --out     the recompiled overlays (default generated_overlays)
  --images  the images themselves (default game/overlays)
Output: game code, never commit either.
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tomllib
import zlib
from bisect import bisect_right

# Where the images load (.kel_title up to .kel_net) and their version word, from config/<region>/region.toml (main).
BASE = 0xAA0000
END = 0xBBFF00
HASH_LEN = 0x400        # code and constants only: overlays write to their own data later
# Word at +0x40. Only images built against the region's boot executable match it: the disc also holds images built
# against other executables, whose calls land inside the wrong functions. The game rejects anything older (0x23BF90).
GAME_VERSION = 0x44991BB4
# Images left out of the swap. Their calls still go into the function map. None since the movie player, f68b7a81, runs.
NO_SWAP = set()
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def iso_find(iso, want):
    """Returns (byte offset, size) of a file in an ISO9660 image, by file name."""
    iso.seek(16 * 2048)
    pvd = iso.read(2048)
    stack = [(struct.unpack_from("<I", pvd, 156 + 2)[0], struct.unpack_from("<I", pvd, 156 + 10)[0])]
    while stack:
        lba, size = stack.pop()
        iso.seek(lba * 2048)
        d = iso.read(size)
        i = 0
        while i < len(d):
            length = d[i]
            if length == 0:
                i = (i // 2048 + 1) * 2048
                continue
            ext = struct.unpack_from("<I", d, i + 2)[0]
            sz = struct.unpack_from("<I", d, i + 10)[0]
            flags = d[i + 25]
            name = d[i + 33:i + 33 + d[i + 32]]
            if flags & 2:
                if name not in (b"\0", b"\1"):
                    stack.append((ext, sz))
            elif name.split(b";")[0] == want:
                return ext * 2048, sz
            i += length
    sys.exit(f"{want!r} not found on the disc image")


def overlay_entry(img):
    """The `j` target of the overlay entry stub, or None when this is not a code image."""
    if len(img) < 0x100 or img[:8] != b"\0" * 8:
        return None
    b = struct.unpack_from("<I", img, 8)[0]
    if b >> 16 != 0x1000:
        return None
    off = 12 + ((b & 0xFFFF) << 2)
    if off + 4 > len(img):
        return None
    j = struct.unpack_from("<I", img, off)[0]
    if j >> 26 != 2:
        return None
    target = (j & 0x3FFFFFF) << 2
    return target if BASE <= target < END else None


def extract(iso_path):
    """Returns every distinct overlay image in KEL.DAT, by CRC."""
    seen = {}
    with open(iso_path, "rb") as iso:
        kel, size = iso_find(iso, b"KEL.DAT")
        pos = 0
        while pos < size:
            iso.seek(kel + pos)
            if iso.read(2) not in (b"\x78\xda", b"\x78\x9c", b"\x78\x01", b"\x78\x5e"):
                pos += 0x800
                continue
            iso.seek(kel + pos)
            d = zlib.decompressobj()
            parts = []
            read = 0
            try:
                while not d.eof:
                    chunk = iso.read(1 << 20)
                    if not chunk:
                        break
                    parts.append(d.decompress(chunk))
                    read += len(chunk)
            except zlib.error:
                pos += 0x800
                continue
            used = read - len(d.unused_data)
            img = b"".join(parts)
            if overlay_entry(img) is not None and END - BASE >= len(img):
                seen.setdefault(zlib.crc32(img), img)
            pos = (pos + used + 0x7FF) & ~0x7FF
    return seen


def wrap_elf(img, path):
    """A one-section ELF, so the existing tools can read the image."""
    names = b"\0.text\0.shstrtab\0"
    off_text = 0x1000
    off_str = off_text + len(img)
    off_sh = (off_str + len(names) + 3) & ~3
    out = bytearray(b"\x7fELF\x01\x01\x01" + b"\0" * 9)
    out += struct.pack("<HHIIIIIHHHHHH", 2, 8, 1, BASE, 52, off_sh, 0x20924001, 52, 32, 1, 40, 3, 2)
    out += struct.pack("<8I", 1, off_text, BASE, BASE, len(img), len(img), 7, 0x1000)
    out += b"\0" * (off_text - len(out)) + img + names
    out += b"\0" * (off_sh - len(out))
    out += struct.pack("<10I", *([0] * 10))
    out += struct.pack("<10I", 1, 1, 6, BASE, off_text, len(img), 0, 0, 16, 0)
    out += struct.pack("<10I", 7, 3, 0, 0, off_str, len(names), 0, 0, 1, 0)
    with open(path, "wb") as f:
        f.write(out)


def pointed_functions(img):
    """Functions the image only reaches through pointers in its own data: handler tables such as libmpeg's extension
    table (a jalr to 0xABC060 in f68b7a81). The tool sees one section, so find_functions.py cannot tell that data from
    code. A word counts when it points at the first instruction after padding, and that instruction opens a frame or
    builds an address, as a function's first instruction does."""
    words = struct.unpack_from(f"<{len(img) // 4}I", img)
    found = set()
    for v in words:
        o = v - BASE
        if v & 3 or o < 8 or o >= len(img) - 4:
            continue
        first, before = words[o // 4], words[o // 4 - 1]
        opens_frame = first >> 16 == 0x27BD and first & 0x8000
        if before == 0 and (opens_frame or first >> 26 == 0x0F):
            found.add(v)
    return found


def add_hand_written_tails(img, csv_path):
    """find_functions.py drops a start when it meets a word that does not decode before any return. libmpeg's hand-written
    MMX-style routines keep constants in their instruction stream (0xABA4F8 in f68b7a81: four 0x00FF00FF words, which
    execute as no-ops, then `jr ra`). A `j` from mapped code that lands in unmapped code after padding is such a routine:
    it runs up to the next mapped function, as long as that stretch has a return."""
    words = struct.unpack_from(f"<{len(img) // 4}I", img)
    with open(csv_path) as f:
        header = f.readline()
        rows = [line.strip() for line in f if line.strip()]
    spans = sorted((int(r.split(",")[1], 16), int(r.split(",")[2], 16)) for r in rows)
    starts = [a for a, _ in spans]
    added = []
    for start, end in spans:
        for a in range(start, end, 4):
            w = words[(a - BASE) // 4]
            t = (w & 0x3FFFFFF) << 2
            if w >> 26 != 2 or not BASE + 8 <= t < BASE + len(img) - 4 or words[(t - BASE) // 4 - 1] != 0:
                continue
            i = bisect_right(starts, t)
            if i and t < spans[i - 1][1]:
                continue  # already mapped
            stop = spans[i][0] if i < len(spans) else BASE + len(img)
            last = next((x for x in range(t, stop, 4) if words[(x - BASE) // 4] == 0x03E00008), None)
            if last is not None and (t, last + 8) not in added:
                added.append((t, last + 8))
    if added:
        with open(csv_path, "a") as f:
            f.writelines(f"sub_{t:08X},0x{t:08X},0x{e:08X},{e - t}\n" for t, e in added)


def recompile(crc, img, recomp, work):
    """Returns (merged C++ source, slot list [(address, function name)])."""
    tag = f"{crc:08x}"
    d = os.path.join(work, tag)
    shutil.rmtree(d, ignore_errors=True)
    gen = os.path.join(d, "gen")
    os.makedirs(gen)
    elf = os.path.join(d, "o.elf")
    csv = os.path.join(d, "o.csv")
    # The header word at +0x40 (the version) sits in the entry stub and never runs. Where it does not decode (PAL's),
    # find_functions.py would cut the stub in two there, and runtime/overlay_swap.cpp would see the movie player's entry
    # return at once.
    img = img[:0x40] + b"\0" * 4 + img[0x44:]
    wrap_elf(img, elf)
    extra = os.path.join(d, "pointers.txt")
    with open(extra, "w") as f:
        f.writelines(f"{t:08x}\n" for t in sorted(pointed_functions(img)))
    subprocess.run([sys.executable, "-I", os.path.join(REPO, "tools", "find_functions.py"), elf, csv, extra],
                   check=True, stdout=subprocess.DEVNULL)
    add_hand_written_tails(img, csv)
    toml = os.path.join(d, "o.toml")
    with open(toml, "w") as f:
        f.write(f'[general]\ninput = "{elf}"\nghidra_output = "{csv}"\noutput = "{gen}/"\n'.replace("\\", "/"))
        f.write("single_file_output = false\npatch_syscalls = false\npatch_cop0 = true\npatch_cache = true\n"
                "stubs = []\n[patches]\ninstructions = []\n")
    subprocess.run([recomp, toml], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    slots = []
    with open(os.path.join(gen, "register_functions.cpp")) as f:
        for m in re.finditer(r"= (\w+); // 0x([0-9a-f]+)", f.read()):
            slots.append((int(m.group(2), 16), m.group(1)))
    decls = []
    bodies = []
    for name in sorted(os.listdir(gen)):
        if not name.endswith(".cpp") or name == "register_functions.cpp":
            continue
        with open(os.path.join(gen, name)) as f:
            text = f.read()
        # Everything up to the first function comment is the same include block.
        at = text.index("// Function:")
        bodies.append(text[at:])
        decls += re.findall(r"^void (\w+)\(uint8_t\* rdram", text, re.M)
    src = ['#include <stdexcept>\n#include "ps2_runtime_macros.h"\n#include "ps2_runtime.h"\n'
           '#include "ps2_syscalls.h"\n#include "ps2_stubs.h"\n#include "overlay_swap.h"\n\n'
           f"namespace ov_{tag} {{\n"]
    src += [f"void {n}(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime);\n" for n in decls]
    src += bodies
    src.append(f"\n}} // namespace ov_{tag}\n\n")
    src.append(f"extern const unsigned ov_{tag}_slot_count = {len(slots)}u;\n")
    src.append(f"extern const Ps2tkOverlaySlot ov_{tag}_slots[] = {{\n")
    src += [f"    {{0x{a:x}u, ov_{tag}::{n}}},\n" for a, n in slots]
    src.append("};\n")
    return "".join(src), slots


def overlay_calls(img, csv_path):
    """Main-executable addresses this image calls or jumps to, read only from its real functions."""
    found = set()
    with open(csv_path) as f:
        next(f)
        for line in f:
            _, start, end, _ = line.strip().split(",")
            for a in range(int(start, 16), int(end, 16), 4):
                o = a - BASE
                if o + 4 > len(img):
                    break
                w = struct.unpack_from("<I", img, o)[0]
                if w >> 26 in (2, 3):
                    t = (w & 0x3FFFFFF) << 2
                    if 0x100000 <= t < BASE:
                        found.add(t)
    return found


def main():
    global BASE, END, GAME_VERSION
    args, opts = [], {"--region": "SLUS-21419", "--out": None, "--images": None}
    argv = sys.argv[1:]
    while argv:
        a = argv.pop(0)
        if a in opts and argv:
            opts[a] = argv.pop(0)
        else:
            args.append(a)
    if not args:
        sys.exit(__doc__)
    config = os.path.join(REPO, "config", opts["--region"])
    with open(os.path.join(config, "region.toml"), "rb") as f:
        region = tomllib.load(f)
    BASE, END, GAME_VERSION = region["overlay_base"], region["overlay_end"], region["overlay_version"]
    iso = args[0]
    recomp = args[1] if len(args) > 1 else os.path.join(REPO, "out", "tools", "ps2xRecomp", "Release", "ps2_recomp.exe")
    images = extract(iso)
    images = {c: i for c, i in images.items() if struct.unpack_from("<I", i, 0x40)[0] == GAME_VERSION}
    print(f"{len(images)} overlay images")
    hashes = {}
    for crc, img in images.items():
        h = zlib.crc32(img[:HASH_LEN])
        if h in hashes:
            sys.exit(f"two overlays share their first {HASH_LEN:#x} bytes: raise HASH_LEN")
        hashes[h] = crc

    us = opts["--region"] == "SLUS-21419"
    img_dir = opts["--images"] or os.path.join(REPO, "game", "overlays")
    out_dir = opts["--out"] or os.path.join(REPO, "generated_overlays")
    work = os.path.join(REPO, "out", "overlays" if us else "overlays-" + opts["--region"])
    os.makedirs(img_dir, exist_ok=True)
    shutil.rmtree(out_dir, ignore_errors=True)
    os.makedirs(out_dir)
    os.makedirs(work, exist_ok=True)

    calls = set()
    table = []
    for crc in sorted(images):
        img = images[crc]
        tag = f"{crc:08x}"
        with open(os.path.join(img_dir, tag + ".bin"), "wb") as f:
            f.write(img)
        src, slots = recompile(crc, img, recomp, work)
        calls |= overlay_calls(img, os.path.join(work, tag, "o.csv"))
        if crc in NO_SWAP:
            print(f"  {tag}: {len(img)} bytes, not swapped in")
            continue
        with open(os.path.join(out_dir, f"ov_{tag}.cpp"), "w") as f:
            f.write(src)
        table.append((tag, zlib.crc32(img[:HASH_LEN]), len(img)))
        print(f"  {tag}: {len(img)} bytes, {len(slots)} table slots")

    with open(os.path.join(out_dir, "overlay_table.cpp"), "w") as f:
        f.write('#include "ps2_runtime.h"\n#include "overlay_swap.h"\n\n')
        for tag, _, _ in table:
            f.write(f"extern const unsigned ov_{tag}_slot_count;\n")
            f.write(f"extern const Ps2tkOverlaySlot ov_{tag}_slots[];\n")
        f.write(f"\nextern const uint32_t g_ps2tkOverlayHashLen = 0x{HASH_LEN:x}u;\n")
        f.write(f"extern const unsigned g_ps2tkOverlayCount = {len(table)}u;\n")
        f.write("extern const Ps2tkOverlay g_ps2tkOverlays[] = {\n")
        for tag, h, size in table:
            f.write(f'    {{"{tag}", 0x{h:08x}u, {size}u, ov_{tag}_slots, &ov_{tag}_slot_count}},\n')
        f.write("};\n")
    calls_path = os.path.join(config, "overlay_calls.txt")
    text = "# Addresses in the boot executable that only runtime-loaded overlays call. Written by\n" \
           "# tools/recomp_overlays.py, read by tools/find_functions.py. Addresses only, no game code.\n"
    text += "".join(f"{t:08x}\n" for t in sorted(calls))
    old = open(calls_path).read() if os.path.exists(calls_path) else ""
    if old != text:
        with open(calls_path, "w", newline="\n") as f:
            f.write(text)
        print(f"{calls_path} changed ({len(calls)} addresses): rerun scripts/recomp to apply it")
    print(f"wrote {len(table)} overlays to {out_dir}")


if __name__ == "__main__":
    main()
