#!/usr/bin/env python3
"""Find the US executable's addresses in another release's executable (docs/plans/other-regions.md).

Each function is hashed with the parts that move between builds masked out (`j`/`jal` targets and the 16-bit
immediates of `lui`, `addiu`, `ori` and loads and stores that are not relative to the stack pointer; branch offsets
stay). Functions whose masked hash is unique on both sides are matched, then the matches grow into unmatched
neighbours that sit at the same distance or have the same masked code at the shift of the nearest match below.

Usage:
    python -I tools/match_functions.py US_ELF US_CSV OTHER_ELF OTHER_CSV [options]

    --map OUT.csv              write the US -> other function map (us,other), addresses only
    --code ADDR [ADDR ...]     print where US code addresses (function starts or inside a function) are
    --data ADDR [ADDR ...]     print where US data addresses are, from the lui/immediate pairs that build them in
                               matched functions (votes: how many sites agree)
    --toml US_TOML OUT_TOML    write the other release's doc.toml from the US one: stubs and entry points, MMIO
        --boot NAME            sites, jump tables and the performance list through the map; input and ghidra_output
        --serial SERIAL        point at game/<NAME> and config/<SERIAL>/functions.csv

The CSVs are tools/find_functions.py's. Reads only your own executables; prints and writes addresses, no code.
"""
import argparse
import bisect
import hashlib
import re
import struct
import sys

# ----------------------------------------------------------------------------------------------------- the ELFs


class Elf:
    def __init__(self, path):
        d = open(path, "rb").read()
        if d[:4] != b"\x7fELF":
            sys.exit(f"{path}: not an ELF file")
        phoff, = struct.unpack_from("<I", d, 0x1C)
        phnum, = struct.unpack_from("<H", d, 0x2C)
        self.data = d
        self.segs = []
        for i in range(phnum):
            typ, off, va, _pa, fsz, _msz, _fl, _al = struct.unpack_from("<8I", d, phoff + 32 * i)
            if typ == 1 and fsz:
                self.segs.append((va, off, fsz))

    def word(self, a):
        for va, off, fsz in self.segs:
            if va <= a < va + fsz - 3:
                return struct.unpack_from("<I", self.data, off + a - va)[0]
        return 0

    def find_words(self, words):
        """Every address where this run of words is, word aligned."""
        pat = struct.pack(f"<{len(words)}I", *words)
        found = []
        for va, off, fsz in self.segs:
            seg = self.data[off:off + fsz]
            i = seg.find(pat)
            while i >= 0:
                if i % 4 == 0:
                    found.append(va + i)
                i = seg.find(pat, i + 4)
        return found


def load_functions(csv_path):
    """[(start, end)], sorted."""
    out = []
    with open(csv_path) as f:
        next(f)
        for line in f:
            parts = line.strip().split(",")
            if len(parts) >= 3:
                out.append((int(parts[1], 16), int(parts[2], 16)))
    return sorted(out)


# ----------------------------------------------------------------------------------------------------- matching

ADDR_OPS = {0x0F, 0x09, 0x0D, 0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2B, 0x31, 0x39, 0x37, 0x3F, 0x1E,
            0x1F, 0x35, 0x3D}
LOADS_STORES = {0x1E, 0x1F, 0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2B, 0x31, 0x35, 0x37, 0x39, 0x3D, 0x3F}
STORES = {0x1F, 0x28, 0x29, 0x2B, 0x39, 0x3D, 0x3F}


def mask(w):
    op = w >> 26
    if op in (2, 3):
        return w & 0xFC000000
    if op in ADDR_OPS and ((w >> 21) & 31) != 29:  # not sp-relative
        return w & 0xFFFF0000
    return w


def masked_hash(elf, start, end):
    return hashlib.sha1(b"".join(struct.pack("<I", mask(elf.word(a))) for a in range(start, end, 4))).digest()


def same_code(ea, a, eb, b, n):
    return all(mask(ea.word(a + k)) == mask(eb.word(b + k)) for k in range(0, n, 4))


def match(ea, fa, eb, fb):
    """{us start: other start}."""
    ha = {s: (masked_hash(ea, s, e), e - s) for s, e in fa}
    hb = {s: (masked_hash(eb, s, e), e - s) for s, e in fb}
    inv = {}
    for s, (h, _) in hb.items():
        inv.setdefault(h, []).append(s)
    count = {}
    for h, _ in ha.values():
        count[h] = count.get(h, 0) + 1
    m = {s: inv[h][0] for s, (h, _) in ha.items() if count[h] == 1 and len(inv.get(h, ())) == 1}
    order = [s for s, _ in fa]
    # An unmatched function between two matched neighbours with the same gap on both sides.
    for i in range(1, len(order) - 1):
        p, x, q = order[i - 1], order[i], order[i + 1]
        if x not in m and p in m and q in m and m[q] - m[p] == q - p:
            m[x] = m[p] + (x - p)
    # The same masked code at the shift of the nearest match below, until nothing more is found.
    for _ in range(8):
        keys = sorted(m)
        added = 0
        for x in order:
            if x in m:
                continue
            i = bisect.bisect_left(keys, x) - 1
            if i < 0:
                continue
            y = x + (m[keys[i]] - keys[i])
            n = ha[x][1]
            if (y in hb and hb[y][0] == ha[x][0]) or (n >= 8 and same_code(ea, x, eb, y, n)):
                m[x] = y
                added += 1
        if not added:
            break
    return m


class Matcher:
    def __init__(self, us_elf, us_csv, other_elf, other_csv):
        self.ea, self.eb = Elf(us_elf), Elf(other_elf)
        self.fa, self.fb = load_functions(us_csv), load_functions(other_csv)
        self.map = match(self.ea, self.fa, self.eb, self.fb)
        self.starts = [s for s, _ in self.fa]

    def function_of(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0 and self.fa[i][0] <= addr < self.fa[i][1]:
            return self.fa[i]
        return None

    def code(self, addr):
        """The other release's address for a US code address, or None."""
        if addr in self.map:
            return self.map[addr]
        f = self.function_of(addr)
        if f is None or f[0] not in self.map:
            return None
        y = self.map[f[0]] + addr - f[0]
        n = min(16, f[1] - addr)
        return y if same_code(self.ea, addr, self.eb, y, n) else None

    def data(self, addr, near=0x1000):
        """{other address: votes} for a US data address, from the lui + immediate pairs in matched functions that build
        it (or an address up to `near` below it: a structure the code reaches at an offset)."""
        votes = {}
        for s, e in self.fa:
            if s not in self.map:
                continue
            t = self.map[s]
            hi = {}
            for k in range(0, e - s, 4):
                w = self.ea.word(s + k)
                op, rs, rt = w >> 26, (w >> 21) & 31, (w >> 16) & 31
                if op == 0x0F:
                    hi[rt] = (w & 0xFFFF) << 16, k
                    continue
                if (op in (0x09, 0x0D) or op in LOADS_STORES) and rs in hi:
                    base, k_lui = hi[rs]
                    imm = w & 0xFFFF
                    value = (base + (imm if op == 0x0D else (imm ^ 0x8000) - 0x8000)) & 0xFFFFFFFF
                    if value <= addr < value + near:
                        w2, lui2 = self.eb.word(t + k), self.eb.word(t + k_lui)
                        imm2 = w2 & 0xFFFF
                        v2 = (((lui2 & 0xFFFF) << 16) + (imm2 if op == 0x0D else (imm2 ^ 0x8000) - 0x8000)) & 0xFFFFFFFF
                        if lui2 >> 26 == 0x0F and w2 >> 26 == op:
                            got = v2 + (addr - value)
                            votes[got] = votes.get(got, 0) + 1
                # forget a register this instruction writes
                if op == 0 or op == 0x1C:
                    hi.pop((w >> 11) & 31, None)
                elif op not in STORES and op not in (1, 2, 3, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17):
                    hi.pop(rt, None)
        return votes


# ----------------------------------------------------------------------------------------------------- doc.toml


def translate_toml(mt, src, boot, serial):
    s = open(src).read()
    missing = {"stubs": [], "mmio": 0, "jump tables": 0, "performance": 0}
    s = re.sub(r"^# PS2Recomp configuration for: .*$",
               f"# PS2Recomp configuration for: {boot}\n"
               f"# Written by tools/match_functions.py from config/SLUS-21419/doc.toml: its addresses through the US -> {serial}\n"
               f"# map. Comments still name the US addresses.", s, count=1, flags=re.M)
    s = re.sub(r'^input = .*$', f'input = "game/{boot}"', s, count=1, flags=re.M)
    s = re.sub(r'^ghidra_output = .*$', f'ghidra_output = "config/{serial}/functions.csv"', s, count=1, flags=re.M)

    def stub(mo):
        name, addr = mo.group(1), int(mo.group(2), 16)
        t = mt.code(addr)
        if t is None:
            missing["stubs"].append(name)
            return f'# no match: "{name}"'
        return f'"{name}@0x{t:08X}"'
    s = re.sub(r'"([A-Za-z_$][\w.$]*)@0x([0-9A-Fa-f]+)"', stub, s)

    def mmio(mo):
        t = mt.code(int(mo.group(1), 16))
        if t is None:
            missing["mmio"] += 1
            return f"# no match: {mo.group(0)}"
        return f'"{t:#x}" = "{mo.group(2)}"'
    head, sep, rest = s.partition("[mmio]")
    body, sep2, tail = rest.partition("[jump_tables]")
    s = head + sep + re.sub(r'^"(0x[0-9a-fA-F]+)" = "(0x[0-9a-fA-F]+)"', mmio, body, flags=re.M) + sep2 + tail

    def table(mo):
        entries = [(int(i), int(t, 16)) for i, t in re.findall(r'index = (\d+), target = "(0x[0-9a-fA-F]+)"', mo.group(2))]
        targets = [mt.code(t) for _, t in entries]
        found = []
        if None not in targets and [i for i, _ in entries] == list(range(len(entries))):
            found = mt.eb.find_words(targets)
        if len(found) != 1:
            missing["jump tables"] += 1
            return "# no match: the jump table at " + mo.group(1) + "\n"
        lines = "".join(f'  {{ index = {i}, target = "{t:#x}" }},\n' for (i, _), t in zip(entries, targets))
        return f'[[jump_tables.table]]\naddress = "{found[0]:#x}"\nentries = [\n{lines}]\n'
    s = re.sub(r'\[\[jump_tables\.table\]\]\naddress = "(0x[0-9a-fA-F]+)"\nentries = \[\n(.*?)\]\n', table, s, flags=re.S)

    def perf(mo):
        t = mt.code(int(mo.group(1), 16))
        if t is None:
            missing["performance"] += 1
            return ""
        return f'  "sub_{t:08X}",{mo.group(2)}\n'
    s = re.sub(r'^  "sub_([0-9A-F]{8})",(.*)\n', perf, s, flags=re.M)
    return s, missing


# ----------------------------------------------------------------------------------------------------- main


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("us_elf")
    ap.add_argument("us_csv")
    ap.add_argument("other_elf")
    ap.add_argument("other_csv")
    ap.add_argument("--map")
    ap.add_argument("--code", nargs="*", default=[])
    ap.add_argument("--data", nargs="*", default=[])
    ap.add_argument("--toml", nargs=2, metavar=("US_TOML", "OUT_TOML"))
    ap.add_argument("--boot")
    ap.add_argument("--serial")
    a = ap.parse_args()

    mt = Matcher(a.us_elf, a.us_csv, a.other_elf, a.other_csv)
    n = len(mt.fa)
    print(f"{len(mt.map)} of {n} US functions matched ({100 * len(mt.map) / n:.1f}%)")
    if a.map:
        with open(a.map, "w", newline="\n") as f:
            f.write("us,other\n")
            f.writelines(f"{s:#x},{mt.map[s]:#x}\n" for s in sorted(mt.map))
    for x in a.code:
        t = mt.code(int(x, 16))
        print(f"code {int(x, 16):#x} -> " + (f"{t:#x}" if t is not None else "none"))
    for x in a.data:
        v = mt.data(int(x, 16))
        best = sorted(v.items(), key=lambda kv: -kv[1])
        shown = ", ".join(f"{k:#x} ({c})" for k, c in best[:3]) or "none"
        print(f"data {int(x, 16):#x} -> {shown}")
    if a.toml:
        if not a.boot or not a.serial:
            sys.exit("--toml needs --boot and --serial")
        text, missing = translate_toml(mt, a.toml[0], a.boot, a.serial)
        with open(a.toml[1], "w", newline="\n") as f:
            f.write(text)
        print(f"{a.toml[1]}: without a match: stubs {len(missing['stubs'])} {missing['stubs'][:20]}, "
              f"MMIO sites {missing['mmio']}, jump tables {missing['jump tables']}, performance {missing['performance']}")


if __name__ == "__main__":
    main()
