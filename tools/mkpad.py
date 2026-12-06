#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""mkpad.py [--rodata MAP] [--data MAP] [--bss MAP] [--fix PADDED.map] BASE.map NEW.map [BASE-NAME] > atari/pad.S

The 68030's build keeps each function, table and variable at the place a
release had it, modulo the 68030's 256-byte caches: a pad after each
section whose size changed, so that every section both link maps hold sits
at BASE.map's address mod 256 in NEW.map once the pads are in. The code
for the instruction cache; the constants (.rodata, in the text), the data
and the BSS for the data cache (17 Nov 2026, EPlay 1.44: with the code at
1.41's places, 1.43's data, BSS and constants moved and a Falcon's start
with a WAV came out 610 -> 635 ms; the hub's reading, as EPDF 2.36's data
pad).

Why (16 Nov 2026, EPlay 1.42): the XBIOS path's code, never run on a
Falcon, shrank by 700 bytes, every function sorting after it moved, and a
Falcon's start under NVDI came out 15 to 30 ms slower in every pair against
1.41 with no work added. The tick's own code is pinned (src/tickcode.h);
the pads hold the rest. The hub's rule (AERA-Atari 098183d): code-placement
rows get a pad round before they go to Erez.

Each pad is a section named after the one it follows with "!" added: the
link sorts the sections by name (--sort-section=name), and "!" sorts
straight after a name, before any longer one ("run_fn" would come before
"run~"). Two sections of one name in two files share a section name, and
no pad goes between them (the pad goes after the last of them, which this
takes into account): name them apart. A plain ".data" or ".bss" (an
assembler file's) takes ".data.!": common/atari/link.ld's patterns are
".data" and ".data.*".

--rodata, --data, --bss: that kind's sections at another map's places (the
constants, in the text, are .rodata's), the rest at BASE.map's.

--fix PADDED.map: a further pass, from the pads PADDED.map was linked with
(NEW.map is not read then). NEW.map's sizes leave out the gap a section's
alignment adds, and that gap changes once pads move what comes before (6
Dec 2026: a table aligned to 4 after a 2-byte gap, the gap gone with the
pads, and every constant after it 2 bytes off): the first pad whose next
section is still off grows by that much; link and run it again until it
says every section is at its place.

Recheck at every change: link NEW.map without pads (make PADS=no), then
make this file again against the same BASE.map, and see each section at
its place (the map's shift, mod 256, is 0).
"""
import re
import sys


KINDS = (".text", ".data", ".bss")


def load(path, keep_pads=False):
    """the map's sections: (name, address, size, object), in the link's
    order, in the text (code and constants), the data and the BSS"""
    out, pend, osec = [], None, None
    for line in open(path):
        m = re.match(r"^(\.\S+)", line)
        if m:
            osec = m.group(1) if m.group(1) in KINDS else None
            continue
        if osec is None:
            continue
        m = re.match(r"^ (\.\S+)\s*$", line)
        if m:
            pend = m.group(1)
            continue
        m = re.match(r"^ (\.\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)", line)
        if m:
            out.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16), m.group(4).split("/")[-1]))
            pend = None
            continue
        m = re.match(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)", line)
        if m and pend:
            out.append((pend, int(m.group(1), 16), int(m.group(2), 16), m.group(3).split("/")[-1]))
        pend = None
    return [o for o in out if (o[2] > 0 and o[3] != "pad_s.o") or (keep_pads and o[3] == "pad_s.o")]


def kind(s):
    for k in (".rodata", ".data", ".bss"):
        if s == k or s.startswith(k + "."):
            return k[1:]
    return "text"


def pads(base, new, other=None):
    """(the section a pad follows, its bytes), in the link's order; other:
    {kind: that kind's base map's sections}"""
    olds = {"text": {(s, o): ad for s, ad, sz, o in base}}
    for k in ("rodata", "data", "bss"):
        src = (other or {}).get(k, base)
        olds[k] = {(s, o): ad for s, ad, sz, o in src}
    out, moved, prev = [], 0, None
    for s, ad, sz, o in new:
        if ad == 0:
            continue
        old = olds[kind(s)]
        # (no pad between sections of one name: it would sort after all)
        if (s, o) in old and prev and s != prev:
            d = (ad + moved - old[(s, o)]) % 256
            if d:
                x = (-d) % 256
                out.append((prev, x))
                moved += x
        prev = s
    return out


def fix(base, padded, other=None):
    """the pads PADDED.map was linked with, the first one whose next section
    is still off grown by what it is off: one step, as a gap an alignment
    adds or takes away further on can't be told before the link"""
    olds = {"text": {(s, o): ad for s, ad, sz, o in base}}
    for k in ("rodata", "data", "bss"):
        src = (other or {}).get(k, base)
        olds[k] = {(s, o): ad for s, ad, sz, o in src}
    p, last, done = [], None, False
    for s, ad, sz, o in padded:
        if o == "pad_s.o":
            if sz and s.endswith("!"):
                p.append([s[:-2] if s.endswith(".!") else s[:-1], sz])
                last = p[-1]
            continue
        old = olds[kind(s)]
        if (s, o) in old and ad and last is not None:
            d = (ad - old[(s, o)]) % 256
            if d and not done:
                last[1] = (last[1] - d) % 256
                done = True
            last = None
    return [(a_, x) for a_, x in p if x], done


def pad_section(after):
    """the pad's section: its name and its flags"""
    for k, flags in ((".text", '"ax"'), (".rodata", '"a"'), (".data", '"aw"'), (".bss", '"aw",@nobits')):
        if after == k:
            return k + ".!", flags
        if after.startswith(k + "."):
            return after + "!", flags
    sys.exit("mkpad.py: no pad after %s" % after)


def main():
    args, other = sys.argv[1:], {}
    padded = None
    while args and args[0] in ("--rodata", "--data", "--bss", "--fix") and len(args) > 1:
        if args[0] == "--fix":
            padded = load(args[1], True)
        else:
            other[args[0][2:]] = load(args[1])
        args = args[2:]
    if len(args) < 2:
        sys.exit(__doc__)
    base, new = load(args[0]), load(args[1])
    name = args[2] if len(args) > 2 else args[0]
    if padded:
        p, done = fix(base, padded, other)
        sys.stderr.write("mkpad.py: %s\n" % ("a pad grown: link and run again" if done else "every section at its place"))
    else:
        p = pads(base, new, other)
    print("| SPDX-License-Identifier: GPL-2.0-or-later")
    print("| Copyright (C) 2026 AERA | Erez Yaary")
    print("| pad.S - written by tools/mkpad.py against %s: do not edit." % name)
    print("| %d pads, %d bytes, each section at its place there, mod the 68030's" % (len(p), sum(x for _, x in p)))
    print("| 256-byte caches (the 68030's build alone; the Makefile keeps each one)")
    for i, (after, x) in enumerate(p):
        print('\t.section "%s",%s' % pad_section(after))
        print("\t.globl ep_pad_%d" % i)
        print("ep_pad_%d:" % i)
        print("\t.space %d" % x)


if __name__ == "__main__":
    main()
