#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""make test: nettest.c's host build (on model.c, a DP8390) against a Pi
played here: this script is the wire's other end and the Pi's kernel
(ARP, ICMP echo, IPv4, UDP with its checksum checked when there is one),
with netbench.py's own Bench answering on port 8799. Passes when every
part of NETTEST ran and its numbers agree with what was seen here.

    python3 fakewire.py build/nettest_host
"""
import os
import socket
import struct
import subprocess
import sys
import threading

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import netbench  # noqa: E402

FALCON_IP = bytes([192, 168, 1, 20])
PI_IP = bytes([192, 168, 1, 10])
PI_MAC = bytes([0x02, 0x00, 0x00, 0x00, 0x00, 0x10])
OURS, THEIRS = 47012, 47011        # (the model's NETWIRE=THEIRS,OURS)

seen = {"arp": 0, "ping": 0, "udp": 0, "bad_ip_sum": 0, "bad_udp_sum": 0, "udp_sum": 0}


def csum(b):
    if len(b) % 2:
        b += b"\0"
    s = sum(struct.unpack("!%dH" % (len(b) // 2), b))
    while s >> 16:
        s = (s & 0xffff) + (s >> 16)
    return ~s & 0xffff


def main():
    prog = sys.argv[1]
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 22)
    s.bind(("127.0.0.1", OURS))
    model = ("127.0.0.1", THEIRS)
    falcon_mac = [None]

    def frame(dst_mac, etype, body):
        f = dst_mac + PI_MAC + struct.pack("!H", etype) + body
        s.sendto(f, model)

    def ip_out(proto, body):
        h = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(body), 0, 0x4000, 64, proto, 0, PI_IP, FALCON_IP)
        h = h[:10] + struct.pack("!H", csum(h)) + h[12:]
        frame(falcon_mac[0], 0x0800, h + body)

    def udp_send(data, addr):
        u = struct.pack("!HHHH", netbench.PORT, netbench.PORT, 8 + len(data), 0) + data
        ip_out(17, u)

    bench = netbench.Bench(udp_send, log=lambda m: print("  pi:", m, flush=True))

    def loop():
        while True:
            f, _ = s.recvfrom(4096)
            etype = struct.unpack("!H", f[12:14])[0]
            if etype == 0x0806:
                op = struct.unpack("!H", f[20:22])[0]
                if op == 1 and f[38:42] == PI_IP:
                    seen["arp"] += 1
                    falcon_mac[0] = f[22:28]
                    body = struct.pack("!HHBBH", 1, 0x0800, 6, 4, 2) + PI_MAC + PI_IP + f[22:28] + f[28:32]
                    frame(f[22:28], 0x0806, body)
                continue
            if etype != 0x0800:
                continue
            ip = f[14:]
            hl = (ip[0] & 15) * 4
            if csum(ip[:hl]) != 0:
                seen["bad_ip_sum"] += 1
                continue
            tot = struct.unpack("!H", ip[2:4])[0]
            body = ip[hl:tot]
            if ip[9] == 1 and body[0] == 8:
                seen["ping"] += 1
                r = b"\0\0\0\0" + body[4:]
                r = r[:2] + struct.pack("!H", csum(r)) + r[4:]
                ip_out(1, r)
            elif ip[9] == 17:
                seen["udp"] += 1
                if body[6:8] != b"\0\0":
                    seen["udp_sum"] += 1
                    ph = ip[12:20] + struct.pack("!BBH", 0, 17, len(body))
                    if csum(ph + body) != 0:
                        seen["bad_udp_sum"] += 1
                bench.handle(body[8:], ("192.168.1.20", netbench.PORT))

    threading.Thread(target=loop, daemon=True).start()
    env = dict(os.environ, NETWIRE="%d,%d" % (THEIRS, OURS))
    os.makedirs("build", exist_ok=True)
    out = subprocess.run([prog, "192.168.1.20", "192.168.1.10"], env=env, capture_output=True, text=True,
                         timeout=300).stdout
    print(out)
    ok = []

    def check(cond, what):
        print("%s  %s" % ("ok  " if cond else "FAIL", what))
        ok.append(cond)

    check("RTL8019AS, address 00:00:E8:12:34:56" in out, "the card found, its address from the PROM")
    check(out.count("the bytes read back the same") == 2, "the card's buffer read back as written, both ways")
    check("50 pings: 50 answered, 0 lost" in out and seen["ping"] == 50, "50 pings answered")
    check("the Pi: HELLO netbench 1" in out, "netbench.py answered")
    check(out.count("the Pi got") == 3, "three sending tests counted by the Pi")
    check(seen["udp_sum"] > 0 and seen["bad_udp_sum"] == 0 and seen["bad_ip_sum"] == 0,
          "IP checksums right, UDP checksums right (%d checked)" % seen["udp_sum"])
    check(" 50 KB/s asked" in out and "0 of " in out.split(" 50 KB/s asked")[1].split("\n")[0],
          "the Pi's 50 KB/s arrived whole")
    check("round trips (0 lost)" in out, "echo with nothing lost")
    check("The fastest the Pi's sending arrived with nothing lost:" in out, "the summary")
    print("netbench: %s" % ("all passed" if all(ok) else "%d failed" % ok.count(False)))
    sys.exit(0 if all(ok) else 1)


if __name__ == "__main__":
    main()
