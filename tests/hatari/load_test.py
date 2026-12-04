#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""load_test.py WORK MACHINE [CASE...]: the Performance window (View >
Performance; the Load window, 3 Dec 2026). EPLAY.INF says LOADWINDOW=x,y,1, so it opens at the start where it
was; a file plays 20 s, and the window's figures each second (its
"EPLAY load" console lines) are checked:

  wav    a WAV: the processor's share 1 to 99 %; on a Falcon the DSP's 1
         to 99 % (its resampler, to 49,170 Hz); the music ready more than
         1 s ahead
  mp3    an MP3 on the DSP (Falcon): the DSP's share 5 to 99 %, "MP3
         decoder"; elsewhere not tried
  mp3lo  the same at 32 kbit/s: the queue holds minutes of it, as of a
         station (4 Dec 2026), and the scale is still the step over the
         most ahead
  mid    a MIDI file on the internal synth on the DSP (Falcon): the DSP's
         share 1 to 99 %, "synth"; on the MIDI port or the CPU, not tried
  vgm    a VGM on the YM2612 on the DSP (Falcon): the DSP's share 1 to 99 %,
         "VGM chips" (4 Dec 2026); no music ready (nothing made ahead)
  vgmsn  the same on the SN76489
  vgmopl the same on the OPL2
  line   a WAV, the window one line (LOADWINDOW=x,y,1,1: 4 Dec 2026): it
         opens so, its figures as wav's; a click in it, the whole window;
         a click again, one line; EPLAY.INF keeps x,y,1,1

In every case the music ready's scale (its "EPLAY load scale" lines) is the
next of 1, 2, 5, 10, 20, 30 s and on at or over the most ahead, and no more
than the queue (4 Dec 2026: a station's showed the whole queue, some 500 s);
and the window leaves the VDI's text at the system font's height ("EPLAY
load height": the list's rows came out in the small size after the scale's
figures, 4 Dec 2026).

Then Control+Q, and EPLAY.INF must keep LOADWINDOW=x,y,1,0 (x,y,1,1 for
line). Screenshots in
WORK/CASE/shots. Exits 1 when a case failed."""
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
import menu_test  # noqa: E402  (its MIDI file)
import play_test  # noqa: E402  (its VGM files)
import machines  # noqa: E402

CASES = ("wav", "line", "mp3", "mp3lo", "mid", "vgm", "vgmsn", "vgmopl")
VGMS = {"vgm": dict(opn=True), "vgmsn": dict(sn=True), "vgmopl": dict(opl=True)}
LONG = 20
PLACE = (47, 200)          # (on every screen: the STE's is 400 lines)


def wait(r, text, secs):
    t_end = time.time() + secs
    while time.time() < t_end:
        if text in r.console():
            return True
        time.sleep(0.5)
    return False


def session(work, spec, case):
    r = speed.Rig(os.path.join(work, case), spec, nvdi=os.environ.get("AERA_WITH_NVDI") == "1",
                  display=os.environ.get("EPLAY_SPEED_DISPLAY", ":91"))
    fails = []
    try:
        st = r.m.name.startswith("STE")
        falcon = r.m.name.startswith("Falcon")
        prg = os.path.join(r.work, "eplay.prg")
        shutil.copy(os.path.join(TOP, "binary", "eplayst.prg" if st else "eplay.prg"), prg)
        r.put(prg)
        for f in ("synth.ovl", "synth.dat", "midi.ovl"):
            r.put(os.path.join(TOP, "binary", f))
        r.put(os.path.join(HERE, "build", "LAUNCH.PRG"))
        r.write("eplay.inf", "MIDI=SYNTH\r\nLOG=1\r\nLOADWINDOW=%d,%d,1%s\r\n" % (PLACE + (",1" if case == "line" else "",)))
        if case == "mid":
            with open(os.path.join(r.hd, "SONG.MID"), "wb") as f:
                f.write(menu_test.chords(LONG))
            r.write("TAIL.TXT", "C:\\SONG.MID\n")
        elif case in VGMS:
            play_test.make_vgm(os.path.join(r.hd, "A.VGM"), LONG, False, **VGMS[case])
            r.write("TAIL.TXT", "C:\\A.VGM\n")
        elif case in ("mp3", "mp3lo"):
            src = os.path.join(r.work, "a.wav")
            subprocess.run(["sox", "-n", "-r", "44100", "-c", "2", "-b", "16", src, "synth", str(LONG), "sine", "440",
                            "synth", str(LONG), "pinknoise", "mix", "gain", "-9"], check=True)
            subprocess.run(["lame", "--quiet", "-t", "--noreplaygain", "-b", "32" if case == "mp3lo" else "320", src,
                            os.path.join(r.hd, "A.MP3")],
                           check=True)
            r.write("TAIL.TXT", "C:\\A.MP3\n")
        else:
            subprocess.run(["sox", "-n", "-r", "44100", "-c", "2", "-b", "16", os.path.join(r.hd, "A.WAV"), "synth",
                            str(LONG), "sine", "440", "gain", "-6"], check=True)
            r.write("TAIL.TXT", "C:\\A.WAV\n")
        r.start("C:\\LAUNCH.PRG", ready="EPLAY playing")
        time.sleep(10)
        r.shot("1-playing")
        con = r.console()
        playing = ([l for l in con.splitlines() if l.startswith("EPLAY playing")] or [""])[-1]
        opened = ([l for l in con.splitlines() if l.startswith("EPLAY load window")] or [""])[0]
        looks = [l for l in con.splitlines() if l.startswith("EPLAY load cpu")]
        if opened.split()[3:5] != [str(PLACE[0]), str(PLACE[1])]:
            fails.append("%s: the window not opened at %d,%d (%s)" % (case, PLACE[0], PLACE[1], opened or "none"))
        form = opened.split()[7:8]
        if form != ["line" if case == "line" else "full"]:
            fails.append("%s: the window opened as %s" % (case, form))
        if case == "line" and len(opened.split()) >= 7:
            # (a click in it: the whole window; again: one line, where it was)
            x, y, w, h = [int(v) for v in opened.split()[3:7]]
            for want in ("full", "line"):
                n0 = con.count("EPLAY load window")
                super(speed.Rig, r).click(x + w // 2, y + h - 8, "1")	# (the screen's place, not EPlay's window's)
                t_end = time.time() + 10
                while time.time() < t_end and r.console().count("EPLAY load window") == n0:
                    time.sleep(0.5)
                last = [l for l in r.console().splitlines() if l.startswith("EPLAY load window")][-1]
                if last.split()[3:5] != [str(x), str(y)] or last.split()[7:8] != [want]:
                    fails.append("line: a click gave %r, wanted %s at %d,%d" % (last, want, x, y))
                    break
                time.sleep(2)
                r.shot("2-" + want)
                con = r.console()
        figs = []
        for l in looks:
            m = re.match(r"EPLAY load cpu (-?\d+) dsp (-?\d+) \((.*)\) lead (-?\d+) of (-?\d+)", l)
            if m and int(m.group(1)) >= 0:
                figs.append((int(m.group(1)), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))))
        heights = [l.split()[3:6] for l in con.splitlines() if l.startswith("EPLAY load height")]
        bad = [h for h in heights if h[0] != h[2]]
        if not heights or bad:
            fails.append("%s: the text height left %s (of %d looks)" % (case, bad[:3] or "unknown", len(heights)))
        steps = (1000, 2000, 5000, 10000, 20000, 30000, 60000, 120000, 300000, 600000)
        seen, last, scales = 0, None, []
        for l in con.splitlines():
            m = re.match(r"EPLAY load cpu .* lead (-?\d+) of (-?\d+)", l)
            if m:
                last = (int(m.group(1)), int(m.group(2)))
            elif l.startswith("EPLAY load scale") and last and last[0] >= 0 and last[1] > 0:
                lead, cap = last
                seen = max(seen, lead)
                sc = int(l.split()[3])
                want = min(min([x for x in steps if x >= seen] or [seen]), cap)
                scales.append(sc)
                if sc != want:
                    fails.append("%s: the music ready's scale %d ms for %d ms ahead (the most %d) of %d, wanted %d"
                                 % (case, sc, lead, seen, cap, want))
                    break
        if len(figs) < 5:
            fails.append("%s: %d looks with figures in 10 s" % (case, len(figs)))
        skip = None
        if case in ("mp3", "mp3lo") and not falcon:
            skip = "no DSP"
        if case == "mid" and (playing.endswith("MIDI port") or not falcon or "the MIDI port" in con):
            # (a 4 MB Falcon at 16 MHz: too slow for the synth, measured as
            # it starts; the port from there)
            skip = "the synth not on the DSP: the MIDI port"
        if figs and not skip:
            last = figs[-3:]
            cpu = [f[0] for f in last]
            dspv = [f[1] for f in last]
            what = last[-1][2]
            if not all(1 <= c <= 99 for c in cpu):
                fails.append("%s: the processor's share %s" % (case, cpu))
            if falcon:
                # (a 44.1 kHz WAV: the DSP resamples it to the Falcon's 49,170 Hz)
                want = {"wav": ("resampler", 1, 99), "line": ("resampler", 1, 99), "mp3": ("MP3 decoder", 5, 99), "mp3lo": ("MP3 decoder", 1, 99), "mid": ("synth", 1, 99),
                        "vgm": ("VGM chips", 1, 99), "vgmsn": ("VGM chips", 1, 99), "vgmopl": ("VGM chips", 1, 99)}[case]
                if what != want[0] or not all(want[1] <= d <= want[2] for d in dspv):
                    fails.append("%s: the DSP's %s (%s), wanted %d to %d (%s)" % (case, dspv, what, want[1], want[2],
                                                                                 want[0] or "not in use"))
            if case in VGMS:
                if not all(f[3] == -1 for f in last):
                    fails.append("%s: the music ready %s, wanted none" % (case, [(f[3], f[4]) for f in last]))
            elif not all(f[3] > 1000 and f[4] >= f[3] for f in last):
                fails.append("%s: the music ready %s" % (case, [(f[3], f[4]) for f in last]))
        r.key("ctrl+q")
        wait(r, "LOG quit: out of the AES", 30)
        time.sleep(1)
        inf = open(machines.ci_path(r.hd, "EPLAY.INF"), errors="replace").read()
        kept = re.findall(r"(?m)^LOADWINDOW=(.*?)\s*$", inf)
        if kept != ["%d,%d,1,%d" % (PLACE + (case == "line",))]:
            fails.append("%s: EPLAY.INF after the quit: LOADWINDOW=%s" % (case, kept))
        for d, _, fs in os.walk(r.hd):
            if any(f.upper() == "CRASH.LOG" for f in fs):
                fails.append("%s: CRASH.LOG in %s" % (case, d))
        print("%-4s on %s: %s%s; looks %s" % (case, r.describe(), "ok" if not fails else "; ".join(fails),
                                             " (not tried: %s)" % skip if skip else "", figs[-3:]), "scale", scales[-1:],
              flush=True)
    finally:
        r.stop()
    return fails


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        print(__doc__)
        return 2
    work, spec = os.path.abspath(a[0]), a[1]
    fails = []
    for c in a[2:] or list(CASES):
        if (c in ("mp3", "mp3lo") or c in VGMS) and not spec.startswith("Falcon"):
            # (an MP3 plays on the Falcon's DSP or through the FDI: the STE
            # and the TT have neither, and EPlay says so rather than plays;
            # a VGM's chips there are the CPU's, no DSP's figure to see)
            print("%-4s on %s: not tried (no DSP)" % (c, spec), flush=True)
            continue
        fails += session(work, spec, c)
    for f in fails:
        print("FAIL  " + f)
    print("all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
