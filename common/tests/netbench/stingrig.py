#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""NETTEST3 under real STinG 1.26 in Hatari with an EtherNEC on the
cartridge port (common/net/enec's Hatari and wire.py, root: a TAP
interface), against netbench.py on this computer's side of the TAP, with
each driver:

    sudo python3 stingrig.py --sting DIR --enec FILE [--hatari HATARI]
                             [--machine ST|Falcon-4]... [--driver enec|aeranec]...

The floppy: AUTO\\STING.PRG then AUTO\\NETTEST3.PRG (build/NETTEST3.TTP),
STING\\ with TCP.STX, UDP.STX, the driver, DEFAULT.CFG and ROUTE.TAB as
common/net/enec/test/run.py makes them (MSS 1460, window 5840, Delay 10),
and NETTEST.INF with RIG=1, NATFEATS=1, PI= and PORTIP= (the port's
address, which STinG's CPX would set). NETTEST3's lines come through
NatFeats. NETDROP=N loses every Nth frame each way (wire.py).
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ENEC = os.path.join(HERE, "..", "..", "net", "enec")
sys.path.insert(0, os.path.join(ENEC, "hatari"))
sys.path.insert(0, os.path.join(ENEC, "test"))
import wire  # noqa: E402
import run as enecrun  # noqa: E402
import netbench  # noqa: E402

INF = "PI=%s\r\nPORTIP=%s\r\nRIG=1\r\nNATFEATS=1\r\n" % (wire.PI, wire.ATARI)


def floppy(path, sting, driver_file, driver_name, prg):
    subprocess.run(["mkfs.fat", "-C", "-F", "12", "-f", "2", "-r", "112", "-s", "2", "-S", "512",
                    path, "720"], check=True, capture_output=True)
    work = tempfile.mkdtemp()
    for d in ("AUTO", "STING"):
        os.makedirs(os.path.join(work, d))
    shutil.copy(os.path.join(sting, "AUTO", "STING.PRG"), os.path.join(work, "AUTO", "STING.PRG"))
    shutil.copy(prg, os.path.join(work, "AUTO", "NETTEST3.PRG"))
    with open(os.path.join(work, "AUTO", "STING.INF"), "w") as f:
        f.write("A:\\STING\\\r\n")
    for x in ("TCP.STX", "UDP.STX"):
        shutil.copy(os.path.join(sting, "STING", x), os.path.join(work, "STING", x))
    shutil.copy(driver_file, os.path.join(work, "STING", driver_name))
    with open(os.path.join(work, "STING", "DEFAULT.CFG"), "w") as f:
        f.write(enecrun.CFG.replace("\n", "\r\n"))
    with open(os.path.join(work, "STING", "ROUTE.TAB"), "w") as f:
        f.write("0.0.0.0\t\t0.0.0.0\t\tEtherNet\t0.0.0.0\r\n")
    with open(os.path.join(work, "NETTEST.INF"), "w") as f:
        f.write(INF)
    env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
    subprocess.run(["mmd", "-i", path, "::AUTO", "::STING"], check=True, env=env)
    subprocess.run(["mcopy", "-i", path, os.path.join(work, "NETTEST.INF"), "::NETTEST.INF"], check=True, env=env)
    for d, names in (("AUTO", ["STING.PRG", "STING.INF", "NETTEST3.PRG"]),
                     ("STING", ["TCP.STX", "UDP.STX", driver_name, "DEFAULT.CFG", "ROUTE.TAB"])):
        for n in names:
            subprocess.run(["mcopy", "-i", path, os.path.join(work, d, n), "::%s/%s" % (d, n)],
                           check=True, env=env)
    shutil.rmtree(work)


def run(machine, driver, hatari, sting, enec, timeout=900):
    args, tos = enecrun.MACHINES[machine]
    tmp = tempfile.mkdtemp()
    img = os.path.join(tmp, "boot.st")
    if driver == "enec":
        floppy(img, sting, enec, "ENEC.STX", os.path.join(HERE, "build", "NETTEST3.TTP"))
    else:
        floppy(img, sting, os.path.join(ENEC, "build", "AERANEC.STX"), "AERANEC.STX",
               os.path.join(HERE, "build", "NETTEST3.TTP"))
    env = dict(os.environ, HOME=tmp, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               HATARI_ENEC="%d,%d" % (wire.HATARI_PORT, wire.OUR_PORT))
    cmd = [hatari, "--confirm-quit", "no", "--natfeats", "yes", "--sound", "off", "--fast-forward", "no",
           "--tos", os.path.join(enecrun.TOS, tos), "--disk-a", img, "--log-level", "error",
           "--statusbar", "no", "-z", "1"] + args
    t0 = time.time()
    p = subprocess.Popen(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
    out = []
    try:
        while time.time() - t0 < timeout:
            line = p.stdout.readline()
            if not line:
                break
            line = line.rstrip()
            if line:
                out.append(line)
                print("  %s/%s %.0f: %s" % (machine, driver, time.time() - t0, line), flush=True)
            if "NETTEST3 done" in line:
                break
    finally:
        p.terminate()
        try:
            p.wait(5)
        except subprocess.TimeoutExpired:
            p.kill()
    shutil.rmtree(tmp)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--machine", action="append")
    ap.add_argument("--driver", action="append")
    ap.add_argument("--hatari", default=os.path.join(ENEC, "build", "hatari-src", "hatari", "build", "src", "hatari"))
    ap.add_argument("--sting", required=True)
    ap.add_argument("--enec", required=True)
    a = ap.parse_args()
    stats = wire.start(lambda m: print("  wire:", m, flush=True))
    t = threading.Thread(target=netbench.serve, kwargs={"host": wire.PI, "log": lambda m: print("  netbench:", m, flush=True)},
                         daemon=True)
    t.start()
    time.sleep(0.5)
    res = {}
    for m in a.machine or ["ST", "Falcon-4"]:
        for d in a.driver or ["enec", "aeranec"]:
            print("== %s, %s" % (m, d), flush=True)
            before = dict(stats)
            res[(m, d)] = run(m, d, a.hatari, a.sting, a.enec)
            print("  wire: %s" % {k: stats[k] - before[k] for k in stats if isinstance(stats[k], int)}, flush=True)
    print("== summary")
    fail = 0
    for (m, d), out in res.items():
        done = any("NETTEST3 done" in x for x in out)
        tcp = [x for x in out if x.startswith("TCP, the fastest")]
        udp = [x for x in out if x.startswith("UDP from the Pi")]
        ping = [x for x in out if "50 pings" in x]
        print("%-9s %-8s %s" % (m, d, "finished" if done else "DID NOT FINISH"))
        for x in ping + udp + tcp:
            print("          %s" % x.strip())
        fail += not done or not tcp
    sys.exit(1 if fail else 0)


if __name__ == "__main__":
    main()
