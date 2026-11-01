#!/usr/bin/env python3
"""Name the hot functions in a profile.txt from runtime/profiler.cpp.

Usage: profile_report.py <profile.txt> <doc_recomp.map> [top]

The linker map (built with /MAP) lists every function's address; each sample
is credited to the function whose start is the nearest one below it.
Recompiled game functions appear as sub_XXXXXXXX_0x...; everything else is
runtime code (memory access, GS, VU1, scheduler).
"""
import bisect
import re
import sys
from collections import Counter


def load_map(path):
    starts, names = [], []
    pattern = re.compile(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s", re.I)
    base = None
    for line in open(path, errors="replace"):
        if base is None:
            m = re.search(r"Preferred load address is ([0-9a-f]+)", line, re.I)
            if m:
                base = int(m.group(1), 16)
            continue
        m = pattern.match(line)
        if m:
            starts.append(int(m.group(2), 16) - base)
            names.append(m.group(1))
    order = sorted(range(len(starts)), key=starts.__getitem__)
    return [starts[i] for i in order], [names[i] for i in order]


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    starts, names = load_map(sys.argv[2])
    top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    per_function = Counter()
    total = 0
    for line in open(sys.argv[1]):
        if line.startswith("dll "):
            name, count = line[4:].rstrip().rsplit(" ", 1)
            per_function[name] += int(count)
            total += int(count)
            continue
        rva, count = line.split()
        rva, count = int(rva, 16), int(count)
        total += count
        i = bisect.bisect_right(starts, rva) - 1
        per_function[names[i] if i >= 0 else "?"] += count
    game = sum(c for n, c in per_function.items() if "sub_" in n)
    print(f"{total} samples; recompiled game code {100 * game / max(total, 1):.1f}%")
    for name, count in per_function.most_common(top):
        print(f"{100 * count / total:5.1f}%  {name[:110]}")


if __name__ == "__main__":
    main()
