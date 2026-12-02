#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""settings_test.py WORK [MACHINE]: Settings' pages (the guidelines' Settings,
2 Dec 2026: a row of air above Cancel and OK, and nothing of a page left
behind on a page switch). EPLAY.INF's RIGSET=0 opens Settings on its first
page, then on the next at each opening, so each page is seen opened fresh;
on the fullest page (Library) each other page is chosen in the list, and
Library chosen again between them. Passes when:
  - each page chosen from Library looks as that page opened fresh, over
    the whole dialog (the mouse moved off it for each picture);
  - EPLAY.LOG says 0 of the pages' objects are in the row above the
    buttons or outside the pages' area, at every opening (settings_crowded);
  - no CRASH.LOG.
MACHINE: Falcon-4:256 (the reference configuration) unless given; the STE's
edition on an STE. Screenshots in WORK/shots. Exits 1 when it failed."""
import os
import re
import shutil
import subprocess
import sys
import time

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
sys.path.insert(0, HERE)
import speed  # noqa: E402  (EPlay's Rig)

PAGES = ("Playing", "Library", "Files", "Gateway")
FULLEST = 1
CW, CH = 8, 16          # the dialog's cell (640 wide, 16-pixel font: the Falcon's VGA, an STE's mono)


def opened(r, n, secs=20):
    """the n-th "EPLAY settings x y w h" line (the dialog drawn), as numbers"""
    t_end = time.time() + secs
    while time.time() < t_end:
        m = re.findall(r"EPLAY settings (-?\d+) (-?\d+) (\d+) (\d+)", r.console())
        if len(m) >= n:
            return tuple(int(v) for v in m[n - 1])
        time.sleep(0.5)
    raise speed.RigWaitFailed("Settings never drawn (opening %d)" % n)


def away(r):
    """the mouse to the screen's bottom left corner, off the dialog"""
    g = dict(l.split("=") for l in r.xdo("getwindowgeometry", "--shell", r.win()).split())
    r.xdo("mousemove", str(int(g["X"]) + 4), str(int(g["Y"]) + 390))
    time.sleep(0.6)


def tab(r, d, k):
    """page k chosen in the list (settings.c: row 2 + 2k, k half rows lower)"""
    speed.speed.Rig.click(r, d[0] + 5 * CW, d[1] + (2 + 2 * k) * CH + k * (CH // 2) + CH // 2)
    time.sleep(2)
    away(r)


def cancel(r, d):
    speed.speed.Rig.click(r, d[0] + d[2] - 24 * CW + 5 * CW, d[1] + d[3] - 2 * CH + CH // 2)
    time.sleep(2)


def differ(a, b, d):
    """pixels that differ inside the dialog, and their bounding box"""
    box = (d[0], d[1], d[0] + d[2], d[1] + d[3])
    ia, ib = Image.open(a).convert("RGB").crop(box), Image.open(b).convert("RGB").crop(box)
    diff = ImageChops.difference(ia, ib).convert("L").point(lambda v: 255 if v else 0)
    n = sum(diff.histogram()[1:])
    return n, diff.getbbox()


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        return 2
    work = os.path.abspath(a[0])
    spec = a[1] if len(a) > 1 else "Falcon-4:256"
    st = spec.upper().startswith("STE")
    fails = []
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    r = speed.Rig(work, spec, display=os.environ.get("EPLAY_SPEED_DISPLAY", ":93"))
    fresh, switched = {}, {}
    try:
        prg = os.path.join(r.work, "eplay.prg")
        shutil.copy(os.path.join(TOP, "binary", "eplayst.prg" if st else "eplay.prg"), prg)
        r.put(prg)
        r.put(os.path.join(HERE, "build", "LAUNCH.PRG"))
        r.write("eplay.inf", "LOG=1\r\nRIGSET=0\r\n")
        subprocess.run(["sox", "-n", "-r", "25033" if st else "49170", "-c", "2", "-b", "16",
                        os.path.join(r.hd, "A.WAV"), "synth", "300", "sine", "440", "gain", "-6"], check=True)
        r.write("TAIL.TXT", "C:\\A.WAV\n")
        r.start("C:\\LAUNCH.PRG", ready="EPLAY playing")
        time.sleep(3)
        for n, page in enumerate(PAGES):
            r.key("ctrl+comma")
            d = opened(r, n + 1)
            time.sleep(2)
            away(r)
            fresh[n] = r.shot("fresh-%d-%s" % (n, page))
            if n == FULLEST:
                for k in range(len(PAGES)):
                    if k == FULLEST:
                        continue
                    tab(r, d, k)
                    switched[k] = (r.shot("from-%s-to-%s" % (PAGES[FULLEST], PAGES[k])), d)
                    tab(r, d, FULLEST)
            cancel(r, d)
        r.key("ctrl+q")
        t_end = time.time() + 40
        while time.time() < t_end and "LOG quit: out of the AES" not in r.console():
            time.sleep(0.5)
        time.sleep(1)
    finally:
        r.stop()
    said = []
    for k, (shot, d) in sorted(switched.items()):
        n, bbox = differ(shot, fresh[k], d)
        said.append("%s %d" % (PAGES[k], n))
        if n:
            fails.append("%s chosen from %s differs from it opened fresh: %d pixels, at %s" % (
                PAGES[k], PAGES[FULLEST], n, bbox))
    elog = ""
    for f in ("EPLAY.LOG", "eplay.log"):
        if os.path.exists(os.path.join(r.hd, f)):
            elog = open(os.path.join(r.hd, f), errors="replace").read()
    crowd = re.findall(r"Settings: (\d+) of the pages' objects in the row above the buttons", elog)
    if len(crowd) != len(PAGES) or any(c != "0" for c in crowd):
        fails.append("settings_crowded: %s (one 0 for each of %d openings)" % (crowd or "never said", len(PAGES)))
    for dd, _, fs in os.walk(r.hd):
        if any(f.upper() == "CRASH.LOG" for f in fs):
            fails.append("CRASH.LOG in %s" % dd)
    print("settings on %s: %s (pixels differing, chosen from %s against opened fresh: %s; crowded: %s)" % (
        r.describe(), "ok" if not fails else "failed", PAGES[FULLEST], ", ".join(said) or "-",
        ",".join(crowd) or "-"), flush=True)
    for f in fails:
        print("FAIL  " + f)
    print("all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
