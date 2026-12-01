#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""font_test.py WORK [MACHINE]: Options > Font... (Erez, 1 Dec 2026: fonts
as in the other AERA programs). Under NVDI (its Bitstream fonts), a WAV
playing: Options > Font... opened from the menu, Down (the family after
the system font: the first GDOS font the dialog lists) and Return (OK).
Passes when:
  - EPLAY.LOG says the lists' font is that font, not the system font,
    with its cell;
  - EPLAY.INF keeps FONT= with its id after Control+Q;
  - a second start takes it again ("the lists' font: a GDOS font") and
    draws its window;
  - the WAV played on through the dialog with no underrun (the dialog
    loads the GDOS fonts while it is open: the music is fed meanwhile);
  - no CRASH.LOG.
MACHINE: Falcon-4:256 (the reference configuration) unless given; NVDI is
needed and installed whatever AERA_WITH_NVDI says. Screenshots in
WORK/shots. Exits 1 when it failed."""
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
sys.path.insert(0, HERE)
import speed  # noqa: E402  (EPlay's Rig)

OPTIONS = (306, 44)     # Options' title (View's 190, two titles of 6 on) and Font..., its second item
LONG = 60               # seconds of music


def wait(r, text, secs):
    t_end = time.time() + secs
    while time.time() < t_end:
        if text in r.console():
            return True
        time.sleep(0.5)
    return False


def boot(work, spec, hd_from=None):
    r = speed.Rig(work, spec, nvdi=True, display=os.environ.get("EPLAY_SPEED_DISPLAY", ":92"))
    if hd_from:
        for n in os.listdir(hd_from):
            p = os.path.join(hd_from, n)
            if os.path.isfile(p) and n.upper() not in ("EPLAY.LOG", "CRASH.LOG"):
                shutil.copy(p, os.path.join(r.hd, n))
    return r


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        return 2
    work = os.path.abspath(a[0])
    spec = a[1] if len(a) > 1 else "Falcon-4:256"
    fails = []
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    # the first start: the system font, the dialog, a GDOS font chosen
    r = boot(os.path.join(work, "first"), spec)
    try:
        prg = os.path.join(r.work, "eplay.prg")
        shutil.copy(os.path.join(TOP, "binary", "eplay.prg"), prg)
        r.put(prg)
        r.put(os.path.join(HERE, "build", "LAUNCH.PRG"))
        r.write("eplay.inf", "LOG=1\r\n")
        subprocess.run(["sox", "-n", "-r", "44100", "-c", "2", "-b", "16", os.path.join(r.hd, "A.WAV"), "synth",
                        str(LONG), "sine", "440", "gain", "-6"], check=True)
        r.write("TAIL.TXT", "C:\\A.WAV\n")
        r.start("C:\\LAUNCH.PRG", ready="EPLAY playing")
        time.sleep(3)
        r.shot("1-system")
        r.menu(*OPTIONS)
        time.sleep(8)                       # (the dialog: the GDOS fonts loaded and measured)
        r.shot("2-dialog")
        r.key("Down")
        time.sleep(2)
        r.shot("3-picked")
        r.key("Return")
        time.sleep(6)
        r.shot("4-font")
        r.key("ctrl+q")
        wait(r, "LOG quit: out of the AES", 40)
        time.sleep(1)
    finally:
        r.stop()
    hd1 = r.hd
    elog = ""
    for n in ("EPLAY.LOG", "eplay.log"):
        if os.path.exists(os.path.join(hd1, n)):
            elog = open(os.path.join(hd1, n), errors="replace").read()
    took = re.findall(r"the lists' font: (.*?) \((\d+) at (\d+) points, a cell of (\d+) x (\d+)\)", elog)
    inf = ""
    for n in ("EPLAY.INF", "eplay.inf"):
        if os.path.exists(os.path.join(hd1, n)):
            inf = open(os.path.join(hd1, n), errors="replace").read()
    kept = re.findall(r"(?m)^FONT=(\d+),(\d+)\s*$", inf)
    under = re.findall(r"(\d+) underruns", elog)
    if not took or took[-1][1] == "1":
        fails.append("the dialog's OK took no GDOS font (the log: %s)" % (took or "no font line"))
    if not kept or kept[0][0] == "1" or (took and kept[0][0] != took[-1][1]):
        fails.append("EPLAY.INF's FONT=: %s" % (kept or "none"))
    if any(u != "0" for u in under):
        fails.append("underruns while the dialog was open: %s" % under)
    # the second start: the font taken again
    r2 = boot(os.path.join(work, "second"), spec, hd_from=hd1)
    try:
        r2.write("TAIL.TXT", "C:\\A.WAV\n")
        r2.start("C:\\LAUNCH.PRG", ready="EPLAY playing")
        time.sleep(3)
        r2.shot("5-again")
        r2.key("ctrl+q")
        wait(r2, "LOG quit: out of the AES", 40)
        time.sleep(1)
    finally:
        r2.stop()
    elog2 = ""
    for n in ("EPLAY.LOG", "eplay.log"):
        if os.path.exists(os.path.join(r2.hd, n)):
            elog2 = open(os.path.join(r2.hd, n), errors="replace").read()
    again = re.findall(r"its id (\d+) at (\d+) points, a cell of (\d+) x (\d+)", elog2)
    if "the lists' font: a GDOS font" not in elog2 or not again or (kept and again[-1][0] != kept[0][0]):
        fails.append("the second start: %s" % (again or "the system font, or no font line"))
    for d in (hd1, r2.hd):
        for dd, _, fs in os.walk(d):
            if any(f.upper() == "CRASH.LOG" for f in fs):
                fails.append("CRASH.LOG in %s" % dd)
    print("font on %s: %s (chosen: %s; FONT=%s; again: %s; underruns %s)" % (
        r.describe(), "ok" if not fails else "; ".join(fails), took[-1] if took else "-",
        ",".join(kept[0]) if kept else "-", again[-1] if again else "-", under or "none said"), flush=True)
    for f in fails:
        print("FAIL  " + f)
    print("all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
