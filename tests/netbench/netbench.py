#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""netbench.py: the Pi's side of NETTEST (the NetUSBee measured without
STinG). Standard Python 3, nothing installed, no root. Run it on the Pi
while NETTEST runs on the Atari:

    python3 netbench.py

It listens on UDP port 8799 until Ctrl+C and answers the Atari's
commands, printing what each test saw:
    HELLO                  -> HELLO netbench 1
    SINK / SINKEND         count the Atari's 'D' datagrams -> SINKSTAT bytes datagrams ms
    SOURCE kbs ms size     send 'D' datagrams at kbs KB/s for ms -> SOURCEEND sent ms
    ECHO / ECHOEND         send each 'E' datagram back
"""
import socket
import sys
import time

PORT = 8799
VERSION = 1


class Bench:
    def __init__(self, send, log=print):
        self.send = send          # send(bytes, addr)
        self.log = log
        self.sink = None          # [bytes, datagrams, first, last]
        self.echo = False

    def handle(self, data, addr):
        """one datagram from the Atari; a SOURCE runs to its end here"""
        if data[:1] == b"D" and self.sink is not None:
            now = time.monotonic()
            s = self.sink
            if not s[1]:
                s[2] = now
            s[0] += len(data)
            s[1] += 1
            s[3] = now
            return
        if data[:1] == b"E" and self.echo:
            self.send(data, addr)
            return
        cmd = data.decode("ascii", "replace").split()
        if not cmd:
            return
        if cmd[0] == "HELLO":
            self.send(b"HELLO netbench %d" % VERSION, addr)
            self.log("HELLO from %s" % addr[0])
        elif cmd[0] == "SINK":
            if self.sink is None or self.sink[1]:
                self.sink = [0, 0, 0.0, 0.0]
            self.send(b"SINKING", addr)
        elif cmd[0] == "SINKEND":
            s = self.sink or [0, 0, 0.0, 0.0]
            ms = max(1, int((s[3] - s[2]) * 1000))
            self.send(b"SINKSTAT %d %d %d" % (s[0], s[1], ms), addr)
            if self.sink is not None:
                self.log("received %d datagrams, %d bytes in %d ms: %.1f KB/s"
                         % (s[1], s[0], ms, s[0] / 1024 / (ms / 1000)))
            self.sink = None
        elif cmd[0] == "SOURCE" and len(cmd) == 4:
            self.source(addr, int(cmd[1]), int(cmd[2]), int(cmd[3]))
        elif cmd[0] == "ECHO":
            self.echo = True
            self.send(b"ECHOING", addr)
        elif cmd[0] == "ECHOEND":
            self.echo = False
            self.send(b"ECHOSTOP", addr)

    def source(self, addr, kbs, ms, size):
        size = max(16, min(size, 1472))
        self.send(b"SOURCING", addr)
        time.sleep(0.05)
        body = bytearray(b"\x5a" * size)
        body[0:1] = b"D"
        rate = kbs * 1024.0
        t0 = time.monotonic()
        sent = 0
        while True:
            now = time.monotonic() - t0
            if now >= ms / 1000.0:
                break
            due = int(now * rate / size) + 1
            while sent < due:
                body[1:5] = sent.to_bytes(4, "big")
                self.send(bytes(body), addr)
                sent += 1
            time.sleep(0.0005)
        took = int((time.monotonic() - t0) * 1000)
        time.sleep(0.2)
        for _ in range(3):
            self.send(b"SOURCEEND %d %d" % (sent, took), addr)
            time.sleep(0.05)
        self.log("sent %d datagrams of %d bytes at %d KB/s asked" % (sent, size, kbs))


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else PORT
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 21)
    s.bind(("", port))
    b = Bench(lambda d, a: s.sendto(d, a))
    print("netbench %d: listening on UDP port %d (Ctrl+C to stop)" % (VERSION, port), flush=True)
    try:
        while True:
            data, addr = s.recvfrom(2048)
            b.handle(data, addr)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
