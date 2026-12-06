#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""mint_share.py - under FreeMiNT and XaAES, where other programs share the
CPU: while the CPU makes the sound EPlay asks MiNT for a bigger share
(Pnice), gives it back as it stops, and logs its own CPU time against the
clock's (Prusage), so a log tells EPlay's work from what other programs
took (6 Dec 2026: a FireBee's station broke up while a browser was busy
beside it).

  python3 tests/hatari/mint_share.py WORK

The CT60's stand-in of common/tests/xaaes (_CPU 60: a VGM's chips made on
the CPU, as a FireBee makes an MP3), EmuTOS 512k: a VGM made here (the
SN76489's tone, 20 s) played, paused after 6 s. make in tests/hatari
(LAUNCH.PRG) and make base in common/tests/xaaes first, and make.
"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
XA = os.path.join(TOP, "common", "tests", "xaaes")
sys.path.insert(0, os.path.join(TOP, "common", "tools"))
sys.path.insert(0, HERE)
import machines  # noqa: E402
from play_test import make_vgm  # noqa: E402


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    work = os.path.abspath(sys.argv[1])
    files = work + "-files"
    shutil.rmtree(files, ignore_errors=True)
    os.makedirs(files)
    shutil.copy(os.path.join(TOP, "binary", "eplay.prg"), files)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), files)
    make_vgm(os.path.join(files, "TONE.VGM"), 20, False, sn=True)
    with open(os.path.join(files, "TAIL.TXT"), "w") as fh:
        fh.write("C:\\TONE.VGM\r\n")
    with open(os.path.join(files, "eplay.inf"), "w", newline="") as fh:
        fh.write("NATFEATS=1\r\n\r\nVGMCPU=1\r\n\r\n")
    copies = ["--copy"] + [os.path.join(files, f) for f in sorted(os.listdir(files)) if f != "LAUNCH.PRG"]
    steps = ("until LOG MiNT: EPlay's priority 240; until EPLAY playing 120; wait 6; key 0x39; "
             "until LOG MiNT: EPlay's priority given back 60; wait 1")
    r = subprocess.run([sys.executable, os.path.join(XA, "run.py"), work, machines.emutos(),
                        os.path.join(files, "LAUNCH.PRG"), *copies, "--machine", "ct60", "--wait", "20",
                        "--steps", steps], capture_output=True, text=True)
    log = open(os.path.join(work, "hatari.log"), errors="replace").read() if os.path.exists(
        os.path.join(work, "hatari.log")) else ""
    up = re.search(r"LOG MiNT: EPlay's priority (\d+) higher[^\n]*", log)
    cpu = re.search(r"LOG the CPU: EPlay's own (\d+) ms of the (\d+) ms[^\n]*", log)
    back = re.search(r"LOG MiNT: EPlay's priority given back[^\n]*", log)
    playing = re.search(r"EPLAY playing: [^\n]*", log)
    ok = bool(up and cpu and back and playing and int(cpu.group(1)) <= int(cpu.group(2)) + 40 and
              int(cpu.group(2)) > 3000 and up.start() < cpu.start() < back.start())
    print("%s  FreeMiNT 1.17.0 + XaAES, the CT60's stand-in, EmuTOS 512k" % ("ok  " if ok else "FAIL"))
    for m in (playing, up, cpu, back):
        print("     " + (m.group(0) if m else "(missing)"))
    if not ok:
        print(r.stdout[-2000:])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
