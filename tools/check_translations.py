#!/usr/bin/env python3
"""Checks runtime/translations.cpp against the sources: every English text is still written there, the printf parts are
the same in every language, and only Latin-1 characters are used (the Insert menu's font has no others).

usage: check_translations.py"""
import glob
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(REPO, "runtime", "translations.cpp")
LITERAL = r'L?"(?:[^"\\\n]|\\.)*"'
JOINED = re.compile(LITERAL + r"(?:\s*" + LITERAL + ")*")
LANGUAGES = ("French", "German", "Spanish", "Italian")


def value(literals):
    out = bytearray()
    for m in re.finditer(LITERAL, literals):
        t = m.group(0)
        t = t[t.index('"') + 1:-1]
        i = 0
        while i < len(t):
            if t[i] != "\\":
                out += t[i].encode()
                i += 1
            elif t[i + 1] == "x":
                out.append(int(t[i + 2:i + 4], 16))
                i += 4
            else:
                out += {"n": b"\n", "t": b"\t", "r": b"\r", "0": b"\0"}.get(t[i + 1], t[i + 1].encode())
                i += 2
    return out.decode("utf-8", "replace")


def texts(path):
    with open(path, encoding="utf-8") as f:
        source = re.sub(r"(?m)^\s*//.*$", "", f.read())
    if path == TABLE:
        source = source[source.index("kRows[] = {"):source.index("const char *ps2tkTr")]
    return [value(m.group(0)) for m in JOINED.finditer(source)]


def main():
    table = texts(TABLE)
    if len(table) % 5:
        sys.exit("a row does not have five texts")
    rows = [table[i:i + 5] for i in range(0, len(table), 5)]
    runtime = os.path.join(REPO, "runtime")
    sources = [p for p in glob.glob(os.path.join(runtime, "**", "*.cpp"), recursive=True) + [os.path.join(runtime, "themed_box.h")]
               if p != TABLE]
    known = {t for p in sources for t in texts(p)}
    bad = 0
    seen = set()
    for row in rows:
        english, problems = row[0], []
        if english in seen:
            problems.append("is in the table twice")
        seen.add(english)
        if english not in known:
            problems.append("is not in the sources any more")
        formats = re.findall(r"%[-0-9.]*[a-z%]", english) if re.search(r"%[-0-9.]*[sd]", english) else []
        for language, text in zip(LANGUAGES, row[1:]):
            if formats and re.findall(r"%[-0-9.]*[a-z%]", text) != formats:
                problems.append(f"{language}: other printf parts")
            if any(ord(c) > 255 for c in text):
                problems.append(f"{language}: characters outside Latin-1")
        for p in problems:
            print(f"{english[:70]!r}: {p}")
        bad += len(problems)
    print(f"{len(rows)} texts, {bad} problems")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
