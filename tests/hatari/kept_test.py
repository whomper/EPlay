#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""kept_test.py WORK [MACHINE]: the list kept for the next start (Erez,
13 Dec 2026: always, no setting). play_test's keptquit (a 10 s file played,
^Q after 4 s: EPLAY.M3U beside the program with its row and where it was),
then kept with that EPLAY.M3U and no files given (the list back, nothing
playing until Space, then from where it was), then keptgiven with it and
the file given (added at the end, played at once from its start). A WAV,
and where there is a DSP an MP3 too (its decoder's start at the place)."""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
sys.path.insert(0, HERE)
import machines  # noqa: E402
import play_test  # noqa: E402


def main():
    work = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "/tmp/eplay-kept")
    spec = sys.argv[2] if len(sys.argv) > 2 else machines.ERZ_MACHINE
    fails = 0
    kinds = [("wav", "TONE.WAV", ["-r", "24585", "-c", "2", "-b", "16"], None, 24585)]
    if not spec.startswith(("STE", "TT")):
        kinds.append(("mp3", "TONE.MP3", ["-r", "32000", "-c", "2", "-b", "16"], ["-b", "128", "-m", "s"], 32780))
    for kind, f, fmt, lame, rate in kinds:
        for c in ("keptquit", "kept", "keptgiven"):
            play_test.CASES[c] = (f, fmt, lame, rate, (1000, 1500), 10)
        w = os.path.join(work, kind)
        os.makedirs(w, exist_ok=True)
        os.environ.pop("EPLAY_RIG_KEPT", None)
        ok, what, found = play_test.run(w, "keptquit", spec)
        print("%s keptquit (%s) on %s: %s" % ("ok  " if ok else "FAIL", kind, what, found))
        fails += not ok
        kept = machines.ci_path(os.path.join(w, spec.replace(":", "-") + "-keptquit", "hd"), "EPLAY.M3U")
        if not ok or not os.path.exists(kept):
            fails += 1
            continue
        copy = os.path.join(w, "EPLAY.M3U")
        shutil.copy(kept, copy)
        os.environ["EPLAY_RIG_KEPT"] = copy
        for case in ("kept", "keptgiven"):
            ok, what, found = play_test.run(w, case, spec)
            print("%s %s (%s) on %s: %s" % ("ok  " if ok else "FAIL", case, kind, what, found))
            fails += not ok
    print("all passed" if not fails else "%d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
