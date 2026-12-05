#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""scroll_test.py WORK [MACHINE]: one click on the list's scroll bar, one
step (common's gem_emu.c, linked last since 1.70: TOS's own AES and
EmuTOS's repeat WM_ARROWED while the button is held, at once and with no
delay, so a click moved the list two or more steps, 4 Dec 2026).

EPlay's machines: a Falcon, a TT, an STE (an ST has no DMA sound).
Forty files are given at the start, more than the window shows. Then, each
read from EPlay's "EPLAY list top N" lines:

  track  a click (100 ms) on the scroll bar's track below the slider: one
         page, the list's top one line short of a window further down
  arrow  a click (100 ms) on the down arrow: one line
  clicks five separate clicks (100 ms) on the same arrow, 0.6 s apart, then
         0.15 s apart: a line each
  held   the down arrow held 1.5 s: the AES's repeats still come (more
         than one step), at most one each 60 ms

The places are found from the window's work area (its "EPLAY window" line):
the scroll bar is the column to its right, the down arrow at its foot above
the sizer. Screenshots in WORK/shots. Exits 1 when a step was wrong."""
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

FILES = 60
CLICKS = 5


def tops(r):
    return [int(m) for m in re.findall(r"^EPLAY list top (-?\d+)", r.console(), re.M)]


def hold(r, x, y, ms):
    """the button held ms over the screen's x, y (not EPlay's window's)"""
    g = dict(l.split("=") for l in r.xdo("getwindowgeometry", "--shell", r.win()).split())
    r.xdo("mousemove", str(int(g["X"]) + x), str(int(g["Y"]) + y))
    time.sleep(0.4)
    r.xdo("mousedown", "1")
    time.sleep(ms / 1000)
    r.xdo("mouseup", "1")


def settle(r, n0, secs=6):
    """the new top lines once none has come for 2 s"""
    t_end, last, seen = time.time() + secs, time.time(), len(tops(r))
    while time.time() < t_end:
        time.sleep(0.5)
        now = len(tops(r))
        if now != seen:
            seen, last = now, time.time()
        elif time.time() - last > 2:
            break
    return tops(r)[n0:]


def main():
    work = os.path.abspath(sys.argv[1])
    spec = sys.argv[2] if len(sys.argv) > 2 else "Falcon-4:16"
    shutil.rmtree(work, ignore_errors=True)
    r = speed.Rig(work, spec, nvdi=os.environ.get("AERA_WITH_NVDI") == "1",
                  display=os.environ.get("EPLAY_SPEED_DISPLAY", ":91"))
    fails = []
    try:
        st = r.m.name.startswith("ST")	# (the STE: EPLAYST.PRG)
        if st and not r.m.name.startswith("STE"):
            fails.append("an ST has no DMA sound: EPlay refuses it (the STE is its 68000)")
            raise RuntimeError
        prg = os.path.join(r.work, "eplay.prg")
        shutil.copy(os.path.join(TOP, "binary", "eplayst.prg" if st else "eplay.prg"), prg)
        r.put(prg)
        r.put(os.path.join(HERE, "build", "LAUNCH.PRG"))
        src = os.path.join(r.work, "a.wav")
        subprocess.run(["sox", "-n", "-r", "22050", "-c", "1", "-b", "16", src, "synth", "60", "sine", "440",
                        "gain", "-12"], check=True)
        names = ["T%02d.WAV" % i for i in range(FILES)]
        for n in names:
            shutil.copy(src, os.path.join(r.hd, n))
        r.write("eplay.inf", "LOG=1\r\n")
        r.write("TAIL.TXT", " ".join("C:\\" + n for n in names) + "\n")
        r.start("C:\\LAUNCH.PRG", ready="EPLAY playing")
        time.sleep(8)		# (the list's lengths read)
        r.shot("1-start")
        m = re.findall(r"^EPLAY window (-?\d+) (-?\d+) (\d+) (\d+)", r.console(), re.M)
        if not m:
            fails.append("no EPLAY window line")
            raise RuntimeError
        x, y, w, h = [int(v) for v in m[-1]]
        bar = x + w + 9		# (the scroll bar's column, beside the work area)
        # (the slider at the top with 40 rows: the track's lower half below it;
        # the down arrow above the sizer at the column's foot: TOS 4's AES has
        # the sizer in the column, beside the work area; TOS 1 and 3's below it)
        tos4 = r.m.name.startswith("Falcon")
        track, arrow = (bar, y + h * 3 // 4), (bar, y + h - (35 if tos4 else 10))
        n0 = len(tops(r))
        hold(r, *track, 100)
        got = settle(r, n0)
        r.shot("2-track")
        if len(got) != 1 or got[0] < 2:
            fails.append("track: a click gave tops %s, wanted one page" % got)
        else:
            print("ok    track: a click, one page (the top %d)" % got[0])
        page = got[-1] if got else 0
        n0 = len(tops(r))
        hold(r, *arrow, 100)
        got = settle(r, n0)
        r.shot("3-arrow")
        if got != [page + 1]:
            fails.append("arrow: a click gave tops %s, wanted [%d]" % (got, page + 1))
        else:
            print("ok    arrow: a click, one line (the top %d)" % got[0])
        # (separate short clicks on that same arrow, each its own line: a
        # click on the same arrow as the last could be taken for the last
        # press's echo and dropped, 5 Dec 2026)
        for gap in (0.6, 0.15):
            n0, at = len(tops(r)), (tops(r) or [page])[-1]
            for _ in range(CLICKS):
                hold(r, *arrow, 100)
                time.sleep(gap)
            got = settle(r, n0)
            r.shot("3-clicks-%d" % int(gap * 1000))
            want = list(range(at + 1, at + 1 + CLICKS))
            if got != want:
                fails.append("clicks: %d on the arrow %.2f s apart gave tops %s, wanted %s" % (CLICKS, gap, got, want))
            else:
                print("ok    clicks: %d on the arrow %.2f s apart, one line each (the top %d)" % (CLICKS, gap, got[-1]))
        n0 = len(tops(r))
        hold(r, *arrow, int(os.environ.get("SCROLL_HOLD", "1500")))
        got = settle(r, n0)
        r.shot("4-held")
        if len(got) < 2:
            fails.append("held: 1.5 s gave tops %s, wanted the AES's repeats" % got)
        else:
            print("ok    held: 1.5 s, %d steps (the top %d)" % (len(got), got[-1]))
    except RuntimeError:
        pass
    except (Exception, SystemExit) as e:	# (EPlay not started: never an ok)
        fails.append("the rig stopped: %r" % (e,))
    finally:
        r.stop()
    for f in fails:
        print("FAIL  " + f)
    print("%s: %s" % (r.describe(), "FAIL" if fails else "ok"))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
