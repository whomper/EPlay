#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Every Devconnect in atari/snd.c that can play on the external clock and
names the codec (DAC) goes through snd_to_dac (atari/sndroute.h), but for
the two that are not the music: the external clock's measure (its codec's
adder off, measure()) and the FDI's lines set as Cubase Audio sets them
(snd_fdi_set). A WAV or AIFF the DMA played on the FDI's clock went to the
codec as well, and the Falcon's analogue output gave digital noise."""
import re
import sys

src = open(sys.argv[1] if len(sys.argv) > 1 else "atari/snd.c").read()
bad = 0
for m in re.finditer(r"Devconnect\(([^;]*)\);", src):
    args = m.group(1)
    line = src.count("\n", 0, m.start()) + 1
    if "DAC" not in args or ("ext" not in args and "CLKEXT" not in args):
        continue
    if "snd_to_dac(" in args:
        print("ok    line %d: through snd_to_dac" % line)
    elif "feed == 2" in args:
        print("ok    line %d: the external clock's measure (the codec's adder off)" % line)
    elif args.startswith("DSPXMIT, DAC | EXTOUT, CLKEXT, 1,"):
        print("ok    line %d: the FDI's lines set, as Cubase Audio does" % line)
    else:
        print("FAIL  line %d: the codec on the external clock: %s" % (line, args))
        bad += 1
n = src.count("snd_route(DMAPLAY,") + src.count("snd_route(DSPXMIT,")
if n < 2:
    print("FAIL  the DMA's and the DSP's plays not both through snd_route (%d)" % n)
    bad += 1
else:
    print("ok    the DMA's and the DSP's plays through snd_route (the DAC given the ADC, its adder off, on the port alone)")
print("route: %s" % ("%d failed" % bad if bad else "all passed"))
sys.exit(1 if bad else 0)
