#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""alertlen.py FILE...: the alerts shown by the AES's form_alert (the
wrong-machine messages, cpu_alert and cpu_cf_alert: common's cpucheck
shows them before any of EPlay's own code runs) within what TOS 1.x
draws: 5 lines of at most 30 characters, buttons of at most 10. On an
STE "This EPlay is for the Falcon and" (32) lost its "d" (10 Dec 2026).
The family's own alert (common's alert.c) draws wider and isn't checked."""
import re
import sys

bad = 0
n = 0
for path in sys.argv[1:]:
    text = open(path, encoding="latin-1").read()
    for name, body in re.findall(r'const char (cpu_(?:cf_)?alert)\[\] = "(\[[^"]*)";', text):
        n += 1
        parts = re.match(r"\[\d\]\[(.*)\]\[(.*)\]$", body)
        if not parts:
            print("FAIL %s: %s isn't an alert's [icon][text][buttons]" % (path, name))
            bad += 1
            continue
        lines, buttons = parts.group(1).split("|"), parts.group(2).split("|")
        for l in lines:
            if len(l) > 30:
                print("FAIL %s: %s's line %r is %d characters (TOS 1.x draws 30)" % (path, name, l, len(l)))
                bad += 1
        if len(lines) > 5:
            print("FAIL %s: %s has %d lines (5 at most)" % (path, name, len(lines)))
            bad += 1
        for b in buttons:
            if len(b) > 10:
                print("FAIL %s: %s's button %r is over 10 characters" % (path, name, b))
                bad += 1
print("alertlen: %d form_alert alerts, %s" % (n, "%d faults" % bad if bad else "all within TOS 1.x's lines"))
sys.exit(1 if bad or not n else 0)
