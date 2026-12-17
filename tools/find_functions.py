#!/usr/bin/env python3
"""Build a function map for a stripped PS2 (R5900) ELF.

Writes a CSV in the format PS2Recomp reads via `general.ghidra_output`:
    name,start,end,size

Why: PS2Recomp's own analyzer lets some functions run on into embedded data
(tables, packets, strings), which then decode as garbage instructions. This
script finds function starts from call targets, function pointers in data and
prologues after returns, then cuts each function at the point where its code
turns into data.

Usage:
    python3 tools/find_functions.py game/SLUS_214.19 config/SLUS-21419/functions.csv [config/SLUS-21419/overlay_calls.txt]

The optional third file lists addresses called from code the game loads at runtime
(tools/recomp_overlays.py writes it). Nothing in the ELF calls those functions, so they
would otherwise run on inside their neighbours and have no entry to call.

Only reads your own ELF; the CSV contains addresses, not game code.
"""
import struct
import sys
from bisect import bisect_right

# ---------------------------------------------------------------- ELF reading

def load_elf(path):
    d = open(path, "rb").read()
    if d[:4] != b"\x7fELF":
        sys.exit("not an ELF file")
    entry, = struct.unpack_from("<I", d, 0x18)
    shoff, = struct.unpack_from("<I", d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    secs = []
    for i in range(shnum):
        nm, typ, flags, addr, off, size = struct.unpack_from("<IIIIII", d, shoff + i * shentsize)
        secs.append([nm, typ, flags, addr, off, size])
    stroff = secs[shstrndx][4]
    out = []
    for nm, typ, flags, addr, off, size in secs:
        name = d[stroff + nm: d.index(b"\0", stroff + nm)].decode()
        out.append(dict(name=name, type=typ, flags=flags, addr=addr, off=off, size=size))
    return d, entry, out


SHF_ALLOC, SHF_EXEC = 0x2, 0x4
SHT_PROGBITS = 1

# ------------------------------------------------------- R5900 decode helpers

BAD_OP = {0x13, 0x1D, 0x30, 0x32, 0x34, 0x35, 0x38, 0x3A, 0x3B, 0x3C, 0x3D}
BAD_SPECIAL = {0x01, 0x05, 0x0E, 0x15, 0x1C, 0x1D, 0x1E, 0x1F, 0x35, 0x37, 0x39, 0x3D}
OK_REGIMM = {0x00, 0x01, 0x02, 0x03, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0E,
             0x10, 0x11, 0x12, 0x13, 0x18, 0x19}
OK_COP0_RS = {0x00, 0x04, 0x08, 0x10}
OK_COP1_RS = {0x00, 0x02, 0x04, 0x06, 0x08, 0x10, 0x14}


def valid(w):
    op = w >> 26
    if op in BAD_OP:
        return False
    if op == 0x00:
        f = w & 0x3F
        if f in BAD_SPECIAL:
            return False
        # shifts with rs != 0 are not valid encodings
        if f in (0x00, 0x02, 0x03, 0x38, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F) and (w >> 21) & 0x1F:
            return False
        return True
    if op == 0x01:
        return ((w >> 16) & 0x1F) in OK_REGIMM
    if op == 0x10:
        return ((w >> 21) & 0x1F) in OK_COP0_RS
    if op == 0x11:
        return ((w >> 21) & 0x1F) in OK_COP1_RS
    return True


ZERO_RUN = 32  # this many zero words in a row ends a function


def is_jr_ra(w):
    return w == 0x03E00008


def is_jr(w):
    return (w >> 26) == 0 and (w & 0x3F) == 0x08


def is_j(w):
    return (w >> 26) == 0x02


def is_jal(w):
    return (w >> 26) == 0x03


def is_uncond_branch(w):
    # beq $zero,$zero,off  (b)  /  bgez $zero (also always taken)
    return (w & 0xFFFF0000) == 0x10000000 or (w & 0xFFFF0000) == 0x04010000


def is_prologue(w):
    # addiu/daddiu $sp,$sp,-N
    return (w >> 16) in (0x27BD, 0x67BD) and (w & 0x8000)


def jump_target(addr, w):
    return ((addr + 4) & 0xF0000000) | ((w & 0x03FFFFFF) << 2)


BRANCH_OPS = {0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17}  # beq bne blez bgtz (+likely)
BRANCH_REGIMM = {0x00, 0x01, 0x02, 0x03, 0x10, 0x11, 0x12, 0x13}  # bltz bgez (+likely, +al)


def branch_target(addr, w):
    """Target of a PC-relative branch (conditional or not), else None."""
    op = w >> 26
    if (op in BRANCH_OPS
            or (op == 0x01 and ((w >> 16) & 0x1F) in BRANCH_REGIMM)
            or (op in (0x10, 0x11, 0x12) and ((w >> 21) & 0x1F) == 0x08)):  # bc0/bc1/bc2
        off = w & 0xFFFF
        if off & 0x8000:
            off -= 0x10000
        return addr + 4 + (off << 2)
    return None


# ---------------------------------------------------------------------- main

def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    elf_path, out_path = sys.argv[1], sys.argv[2]
    extra_path = sys.argv[3] if len(sys.argv) == 4 else None
    d, entry, secs = load_elf(elf_path)

    code = []  # (start, end, file_off)
    data = []
    for s in secs:
        if not (s["flags"] & SHF_ALLOC) or s["type"] != SHT_PROGBITS or s["size"] == 0:
            continue
        if s["name"].startswith(".vu") or s["name"].startswith(".DVP"):
            continue  # VU microcode is not R5900 code
        rng = (s["addr"], s["addr"] + s["size"], s["off"])
        (code if s["flags"] & SHF_EXEC else data).append(rng)
        if s["flags"] & SHF_EXEC and s["flags"] & 0x1:
            data.append(rng)  # writable+exec sections may hold pointers too
    code.sort()

    def word(a):
        for st, en, off in code:
            if st <= a < en:
                return struct.unpack_from("<I", d, off + a - st)[0]
        return None

    def in_code(a):
        return a % 4 == 0 and any(st <= a < en for st, en, _ in code)

    def looks_like_code(a, n=3):
        for i in range(n):
            w = word(a + 4 * i)
            if w is None or not valid(w):
                return False
        return True

    def in_delay_slot(a):
        """True if the instruction before `a` is a jump or branch, so `a` is its delay slot.
        A function never starts there: splitting it off drops the delay slot from the
        branch (DoC stop 18: a `jr ra` lost its `addiu sp, sp, 16`)."""
        p = word(a - 4)
        return p is not None and p != 0 and (is_j(p) or is_jal(p) or is_jr(p) or (p >> 26 == 0 and p & 0x3F == 0x09)
                                            or branch_target(a - 4, p) is not None)

    def in_conditional_delay_slot(a):
        """True if `a` is the delay slot of a call or conditional branch, so execution carries
        on past it. Nothing real calls such a word; only false jal reads land there. (A delay
        slot after `jr ra` or `b` is different: compilers do share those, see stop 18.)"""
        p = word(a - 4)
        return (in_delay_slot(a) and not (is_j(p) or is_jr(p) or is_uncond_branch(p)))

    starts = {entry}

    # 1. jal targets
    for st, en, _ in code:
        for a in range(st, en, 4):
            w = word(a)
            if is_jal(w):
                # A real call has a real delay slot. Tables inside .text can read as jal: DoC's
                # 0x2df694.. holds 0x0C090001, 0x0C090002.. with undecodable words between, which
                # cut the save routine at 0x23ffd8 into one-word functions, one of them on a
                # branch delay slot, so the fall-through had nowhere to go (stop 31).
                t = jump_target(a, w)
                d_slot = word(a + 4)
                if (in_code(t) and looks_like_code(t) and d_slot is not None and valid(d_slot)
                        and not in_conditional_delay_slot(t)):
                    starts.add(t)

    # 1b. functions only overlays call (DoC stop 33: the title overlay's call to 0x30B138 had no entry)
    if extra_path:
        with open(extra_path) as f:
            for line in f:
                line = line.split("#")[0].strip()
                if line:
                    t = int(line, 16)
                    if in_code(t) and looks_like_code(t) and not in_conditional_delay_slot(t):
                        starts.add(t)

    # 2. function pointers stored in data, accepted only if they look like a prologue
    for st, en, off in data:
        for o in range(0, en - st - 3, 4):
            p, = struct.unpack_from("<I", d, off + o)
            if in_code(p) and p not in starts:
                if any(is_prologue(word(p + 4 * i) or 0) for i in range(4)) and looks_like_code(p, 4):
                    starts.add(p)

    # 3. a prologue directly after a return (skipping nop padding)
    for st, en, _ in code:
        a = st
        while a < en - 8:
            if is_jr_ra(word(a)):
                b = a + 8
                while b < en and word(b) == 0:
                    b += 4
                if b < en and is_prologue(word(b)) and looks_like_code(b):
                    starts.add(b)
                a = b
            else:
                a += 4

    # 4. cut each function where it turns into data, then look for code after the data
    def cut(s, limit):
        """End address for a function starting at s and bounded by limit."""
        last_term = None
        zeros = 0
        a = s
        while a < limit:
            w = word(a)
            if w is None or not valid(w):
                break
            # long runs of zero words are reserved buffers / padding, not nops
            zeros = zeros + 1 if w == 0 else 0
            if zeros >= ZERO_RUN:
                break
            if is_jr_ra(w) or is_j(w) or is_jr(w) or is_uncond_branch(w):
                last_term = a + 8
            a += 4
        else:
            return limit
        # hit data before the next start: end after the last terminator seen
        return min(last_term, limit) if last_term and last_term > s else None

    changed = True
    rounds = 0
    while changed and rounds < 8:
        changed = False
        rounds += 1
        order = sorted(starts)
        for i, s in enumerate(order):
            sec_end = next(en for st, en, _ in code if st <= s < en)
            limit = min(order[i + 1] if i + 1 < len(order) else sec_end, sec_end)
            e = cut(s, limit)
            if e is None or e >= limit:
                continue
            # scan past the data for the next prologue
            a = e
            while a < limit:
                w = word(a)
                if is_prologue(w) and looks_like_code(a, 4):
                    if a not in starts:
                        starts.add(a)
                        changed = True
                    break
                a += 4

    def build_rows():
        order = sorted(starts)
        rows, dropped = [], 0
        for i, s in enumerate(order):
            sec_end = next(en for st, en, _ in code if st <= s < en)
            limit = min(order[i + 1] if i + 1 < len(order) else sec_end, sec_end)
            e = cut(s, limit)
            if e is None:
                dropped += 1
                continue
            # The next start sits in this function's last delay slot (e.g. `jr ra` with
            # `addiu sp, sp, N` after it, and something `jal`s to that word): keep the delay
            # slot in this function too, overlapping by one instruction. Cutting it off makes
            # the recompiled return skip it (DoC boot stop 18: sp drifted 16 bytes per call).
            if e == limit and limit < sec_end and in_delay_slot(limit):
                e = limit + 4
            rows.append((s, e))
        return rows, dropped

    def after_return(a):
        """True if `a` directly follows `jr $ra` + delay slot (allowing nop padding)."""
        if in_delay_slot(a):
            return False  # `a` *is* the delay slot (DoC boot stop 18)
        b = a - 4
        while word(b) == 0 and b > a - 64:
            b -= 4
        # b is the last non-nop word before a: either the delay slot (jr ra just before it) or,
        # when the delay slot was a nop we skipped, the jr ra itself.
        return word(b - 4) == 0x03E00008 or (word(b) == 0x03E00008 and b < a - 4)

    data_words = []  # (list of words) per data section, for pointer scans
    for st, en, off in data:
        data_words.append([struct.unpack_from("<I", d, off + o)[0] for o in range(0, en - st - 3, 4)])
    # Read-only executable sections can hold vtables too (DoC: .kel_extended_program_section, flags AX, has
    # gcc-2 vtables of {0, method} pairs). A frameless method there (`jr ra` + `move v0, a0` at 0x54d4b0) was
    # reached only through such a vtable; it stayed glued to the function before it and the game hung in the
    # prologue on a jalr to it. Pass 6 below checks each pointer (lands right after a return, decodes as code),
    # so scanning code words as possible pointers is safe enough there.
    for st, en, off in code:
        if not any(st == ds and en == de for ds, de, _ in data):
            data_words.append([struct.unpack_from("<I", d, off + o)[0] for o in range(0, en - st - 3, 4)])

    # 5. tail calls: a plain `j` that leaves its own function lands on the start
    #    of another one (the recompiler can only dispatch to registered starts)
    # 6. function pointers (constructor lists, vtables, callbacks) that point
    #    directly after a return: functions with no stack frame have no prologue,
    #    so pass 2 misses them. Jump-table case labels can also follow a return,
    #    but their table neighbours point into the same function, so skip those.
    # 7. branches (b, beq, bnez, ...) that leave their own function and land in
    #    code no function covers: shared tails and alternate entries that sit
    #    after a long zero run (which `cut` treats as a buffer) and are never
    #    called. Branches landing inside an existing function are left alone:
    #    splitting it would break its own control flow.
    # 8. addresses built in code with lui+addiu (or lui+ori) that start right
    #    after the end of other code: frameless functions reached only through
    #    jalr (handler tables filled in at runtime, function-pointer variables)
    #    and computed-jump labels. "End of code" is a `jr $ra` + delay slot
    #    (nop padding allowed), or any unconditional j/b/jr + delay slot that
    #    itself lies in a known function, so nothing falls through into the
    #    new start. The recompiler only registers starts, call-return points
    #    and branch targets, so a jalr to an unregistered interior address fails.
    built = set()
    for st, en, _ in code:
        hi = {}
        for a in range(st, en, 4):
            w = word(a)
            op, rs, rt = w >> 26, (w >> 21) & 31, (w >> 16) & 31
            if op == 0x0F:  # lui
                hi[rt] = (w & 0xFFFF) << 16
                continue
            if op in (0x09, 0x0D) and rs in hi:  # addiu / ori
                lo = w & 0xFFFF
                if op == 0x09 and lo & 0x8000:
                    lo -= 0x10000
                t = (hi[rs] + lo) & 0xFFFFFFFF
                if in_code(t) and word(t) != 0 and looks_like_code(t):
                    built.add(t)
            if is_jr_ra(w):
                hi = {}

    def after_tail_jump(a, owner):
        p = word(a - 8)
        return (p is not None and (is_j(p) or is_jr(p) or is_uncond_branch(p))
                and owner(a - 8) is not None)

    rows, dropped = build_rows()
    for _ in range(4):
        bounds = sorted(rows)
        bstarts = [s for s, _ in bounds]

        def owner(a):
            i = bisect_right(bstarts, a) - 1
            return bstarts[i] if i >= 0 and a < bounds[i][1] else None

        ends = dict(bounds)

        def has_computed_jump(f):
            # A switch dispatches through `jr <reg>` (not $ra). Tiny methods merged
            # into one range have none, so their table is not a jump table (DoC: a
            # method table at 0x46c750 whose entries all fell into one range).
            return any(is_jr(word(a)) and (word(a) >> 21) & 31 != 31 for a in range(f, ends[f], 4))

        added = 0
        for s, e in bounds:
            for a in range(s, e, 4):
                w = word(a)
                if is_j(w):
                    t = jump_target(a, w)
                    if not (s <= t < e) and t not in starts and in_code(t) and looks_like_code(t):
                        starts.add(t)
                        added += 1
                    continue
                t = branch_target(a, w)
                if (t is not None and not (s <= t < e) and owner(t) is None
                        and t not in starts and in_code(t) and looks_like_code(t)):
                    starts.add(t)
                    added += 1
        for words in data_words:
            for i, p in enumerate(words):
                if p in starts or not in_code(p) or not after_return(p) or not looks_like_code(p):
                    continue
                f = owner(p)
                neighbours = [words[j] for j in (i - 1, i + 1) if 0 <= j < len(words)]
                if (f is not None and any(n != p and owner(n) == f for n in neighbours)
                        and has_computed_jump(f)):
                    continue  # jump-table case label
                starts.add(p)
                added += 1
        for t in built:
            if t not in starts and (after_return(t) or after_tail_jump(t, owner)):
                starts.add(t)
                added += 1
        if not added:
            break
        rows, dropped = build_rows()

    with open(out_path, "w") as f:
        f.write("name,start,end,size\n")
        for s, e in rows:
            f.write(f"sub_{s:08X},0x{s:08X},0x{e:08X},{e - s}\n")

    covered = sum(e - s for s, e in rows)
    total = sum(en - st for st, en, _ in code)
    print(f"functions: {len(rows)}  (dropped {dropped} starts that were data)")
    print(f"code bytes covered: {covered} / {total} ({100 * covered / total:.1f}%)")


if __name__ == "__main__":
    main()
