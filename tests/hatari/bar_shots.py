#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""bar_shots.py - the player's window in states that hold still, taken in
Hatari, to compare two builds pixel for pixel (the bar's controls moved to
common's transport.c on 6 Dec 2026, to draw byte for byte as before):

  python3 tests/hatari/bar_shots.py WORK BINDIR SPEC...
  python3 tests/hatari/bar_shots.py --compare WORK_A WORK_B

BINDIR holds the build's eplay.prg and eplayst.prg (the STE's edition is
the one an STE runs). The states, each a screenshot:
  empty   started with nothing to play;
  paused  two WAV files (tones made here), the first paused at once (Play
          bright, Previous dim);
  next    then Shift+Right: the second file playing, its first two seconds
          (Pause's bars, Previous bright, Next dim; the time can differ by
          a second between runs, so a difference in its digits alone is
          taken again).
make in tests/hatari first (LAUNCH.PRG).
"""
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(TOP, "common", "tools"))
import machines  # noqa: E402
from natfeats import natfeats  # noqa: E402
from docs_shots import wait_line, cmd, shot  # noqa: E402


def boot(work, bindir, spec, files):
    w = os.path.join(work, spec.replace(":", "_") + ("_" + files[0] if files else "_empty"))
    shutil.rmtree(w, ignore_errors=True)
    hd = os.path.join(w, "hd")
    os.makedirs(hd)
    st = spec.split(":")[0].startswith("STE")
    shutil.copy(os.path.join(bindir, "eplayst.prg" if st else "eplay.prg"), hd)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), hd)
    for i, name in enumerate(files):
        subprocess.run(["sox", "-n", "-r", "12517" if st else "44100", "-c", "2", "-b", "16",
                        os.path.join(hd, name), "synth", "40", "sine", str(330 + 110 * i), "gain", "-9"], check=True)
    with open(os.path.join(hd, "TAIL.TXT"), "w") as fh:
        fh.write(" ".join("C:\\" + n for n in files) + "\r\n")
    with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
        fh.write("VOLUME=12\r\n\r\nWINDOW=40,60,560,300\r\n\r\n")
    natfeats(hd)
    m = machines.Machine(spec, hd)
    fifo, shots, log = os.path.join(w, "cmd.fifo"), os.path.join(w, "shots"), os.path.join(w, "hatari.log")
    os.makedirs(shots)
    args = ["hatari"] + m.args() + ["--sound", "48000", "--fast-boot", "yes", "--natfeats", "yes",
                                    "--cmd-fifo", fifo, "--screenshot-dir", shots, "--log-level", "warn",
                                    "--statusbar", "no", "--auto", "C:\\LAUNCH.PRG"]
    p = subprocess.Popen(args, env=m.env(), stdout=open(log, "w"), stderr=subprocess.STDOUT)
    return m, p, fifo, shots, log


def key(fifo, scan, shift=False):
    if shift:
        cmd(fifo, "hatari-event", "keydown", "0x2a")
        time.sleep(0.3)
    cmd(fifo, "hatari-event", "keypress", scan)
    if shift:
        time.sleep(0.3)
        cmd(fifo, "hatari-event", "keyup", "0x2a")


def run(work, bindir, spec):
    got = {}
    m, p, fifo, shots, log = boot(work, bindir, spec, [])
    try:
        if not wait_line(log, lambda l: l.startswith("EPLAY window"), 120):
            raise RuntimeError("no window: see " + log)
        time.sleep(6)
        got["empty"] = shot(fifo, shots, 0)
    finally:
        p.kill()
        p.wait()
    m, p, fifo, shots, log = boot(work, bindir, spec, ["A1.WAV", "A2.WAV"])
    try:
        if not wait_line(log, lambda l: l.startswith("EPLAY playing"), 120):
            raise RuntimeError("nothing played: see " + log)
        key(fifo, "0x39")                                   # Space: pause
        if not wait_line(log, lambda l: l.startswith("EPLAY paused at"), 20):
            raise RuntimeError("never paused: see " + log)
        time.sleep(4)
        got["paused"] = shot(fifo, shots, 0)
        key(fifo, "0x4d", True)                             # Shift+Right: the next file
        if not wait_line(log, lambda l: l.startswith("EPLAY playing: A2"), 20):
            raise RuntimeError("never went on: see " + log)
        time.sleep(1.5)
        got["next"] = shot(fifo, shots, 1)
    finally:
        p.kill()
        p.wait()
    print("%s: %s" % (spec, m.describe()))
    for k, v in got.items():
        dst = os.path.join(work, "%s_%s.png" % (spec.replace(":", "_"), k))
        shutil.copy(v, dst)
        print("  %s: %s" % (k, dst))


def compare(a, b):
    from PIL import Image, ImageChops
    names = sorted(n for n in os.listdir(a) if n.endswith(".png"))
    bad = 0
    for n in names:
        pb = os.path.join(b, n)
        if not os.path.exists(pb):
            print("%s: missing in %s" % (n, b))
            bad += 1
            continue
        ia, ib = Image.open(os.path.join(a, n)).convert("RGB"), Image.open(pb).convert("RGB")
        if ia.size != ib.size:
            print("%s: sizes differ" % n)
            bad += 1
            continue
        box = ImageChops.difference(ia, ib).getbbox()
        print("%s: %s" % (n, "the same, %dx%d" % ia.size if not box else "differs in %s" % (box,)))
        bad += bool(box)
    return bad


def main():
    if len(sys.argv) >= 4 and sys.argv[1] == "--compare":
        sys.exit(1 if compare(sys.argv[2], sys.argv[3]) else 0)
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    work = os.path.abspath(sys.argv[1])
    os.makedirs(work, exist_ok=True)
    for spec in sys.argv[3:]:
        run(work, os.path.abspath(sys.argv[2]), spec)


if __name__ == "__main__":
    main()
