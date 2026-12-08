#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""No instruction a 68060 traps in VDEC.OVL's standard build (-m68040
-mtune=68060, for the CT63's 68060 and the V4SA's 68080): each object's
code read by objdump, and the build stopped on any

- 64-bit multiply or divide (mulu.l/muls.l to two registers, divu.l/divs.l
  from two: objdump -m m68k:68030 writes them with three operands; the
  32-bit divull with two registers is the 68060's). EWeb's tools/mkfirebee.py
  WIDE, which this takes;
- FPU instruction the 68060 leaves to its software (the transcendentals,
  fmovecr, fdbcc, fscc, ftrapcc).

The objects, not the linked overlay: there the read-only data sits among the
code and reads as instructions. A match that a relocation runs into is a
switch's table read as code (mkfirebee.py's wide_forms), and passed over.

    no060.py OBJECT ..."""
import re
import subprocess
import sys

WIDE = re.compile(r"\s(mulul|mulsl|divul|divsl)\s+.*,%d[0-7],%d[0-7]\s*$")
FPU = re.compile(r"\tf(sin|cos|tan|asin|acos|atan|atanh|sinh|cosh|tanh|etox|etoxm1|twotox|tentox|logn|lognp1|log10|log2|"
                 r"mod|rem|scale|getexp|getman|sincos|movecr)[bwlsdxp]?\s|\tf(db|s|trap)"
                 r"(eq|ne|gt|ngt|ge|nge|lt|nlt|le|nle|gl|ngl|gle|ngle|ogt|ule|oge|ult|olt|uge|ole|ugt|ogl|ueq|or|un|"
                 r"sf|st|seq|sne|f|t)[bwl]?\s")
RELOC = re.compile(r"\s*([0-9a-f]+): R_68K_(32|16|8|PC32|PC16|PC8)\b")
INSN = re.compile(r"\s*([0-9a-f]+):\t((?:[0-9a-f]{4} )+)")
SIZE = {"32": 4, "PC32": 4, "16": 2, "PC16": 2, "8": 1, "PC8": 1}


def traps(dump):
    """the lines a 68060 traps, but for a match a relocation runs into"""
    relocs, found = set(), []
    for line in dump.splitlines():
        m = RELOC.match(line)
        if m:
            a = int(m.group(1), 16)
            relocs.update(range(a, a + SIZE[m.group(2)]))
            continue
        m = INSN.match(line)
        if m and (WIDE.search(line) or FPU.search(line)):
            a = int(m.group(1), 16)
            found.append((a, a + 2 * len(m.group(2).split()), line.strip()))
    return [t for a, b, t in found if not any(x in relocs for x in range(a, b))]


def main(objs):
    bad = 0
    for o in objs:
        dump = subprocess.run(["m68k-linux-gnu-objdump", "-d", "-r", "-m", "m68k:68030", o],
                              capture_output=True, text=True, check=True).stdout
        for t in traps(dump):
            print("no060: %s: %s" % (o, t))
            bad += 1
    if bad:
        sys.exit("no060: %d instructions a 68060 traps" % bad)
    print("no060: %d objects, nothing a 68060 traps" % len(objs))


if __name__ == "__main__":
    main(sys.argv[1:])
