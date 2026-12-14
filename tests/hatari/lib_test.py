#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""lib_test.py - EPlay's library (LIBRARY.OVL, ui/libhost.c) in Hatari
against a stand-in Jellyfin server of this repo's on 127.0.0.1, through
common's fakesting as stream_test.py's stations. EPlay alone (guidelines
1.2: the stand-in is this repo's, no other program of the family).

  python3 tests/hatari/lib_test.py WORK [CASE...] [SPEC]

The account is in EPLAY.INF as a sign-in leaves it (LIBRARY=1, the server,
the user's id and the key); the stand-in answers only that key.

Cases:
  play    a saved playlist of two library songs (jellyfin:<id> lines, as
          EPlay writes them): the first plays from the stand-in's
          /Audio/<id>/stream.mp3 with the key as ApiKey, its end is the
          song's end (not a lost connection: no connecting again), the
          second follows; the tone without a gap, the key nowhere in the
          log
  window  File > Library... by its keys (Shift+Control+L), Down and Return
          open the first artist, Down and Return open its album (its songs
          listed, nothing played), Down and the window's Play play its
          first song, the bar asking for its album's picture
  dblclick the window case by double clicks alone: the first row's, the
          artist (opened), its album (opened, its songs listed), its first
          song (played): each row's default (Erez, 30 Nov 2026: under TOS
          the window's double click did nothing)
  keep    LIBWINDOW=39,64,400,300,1 in EPLAY.INF: the library window opens
          as EPlay starts, there and that size (Erez, 30 Nov 2026), and
          Control+Q writes the same place back, open
  The stand-in answers EPlay's songs as Jellyfin's universal audio does
  (/Audio/<id>/universal, 2 Dec 2026): an MP3 original its file as it is,
  with its length, a Range taken and StartTimeTicks passed over (every case
  but seek); a song it makes MP3 anew no length, from StartTimeTicks, each
  request a conversion of its own (seek).
  seek    a 30 s library song the server converts: Right 3 s in (10 s on)
          asks for the song from there (StartTimeTicks), the time shown going
          on from it; Space pauses, Space again asks for it from where it
          paused; then the tone without a gap, no connecting again, the key
          nowhere in the log
  whole   a 30 s MP3 original (the file as it is, with its length): Right
          asks for its bytes from the place at once (Range, 206), never by
          its time; Space, Space: its bytes from where it paused
  episode a podcast's 30 s episode in a saved playlist (podcast:<its
          address>): Right 3 s in asks its server for its bytes from there
          (Range, answered 206), the time shown going on from it; Space,
          then Space again: from where it paused
  norange the same with a server that sends only the whole (200): Right
          plays it from its start, and the bar goes nowhere after
  picplay a station plays (the stand-in's /live.mp3, sent at the music's
          own pace after a 3 s burst, as a radio does), then File >
          Library... by its keys on twelve artists, each with its own
          colourful picture: the sound recorded while the rows' pictures
          come has no gap (1.65 unpacked and made each in one go, the
          station not fed meanwhile, and it stuttered: Erez, 1 Dec 2026)
  gallery the Artists tab kept as a gallery (EPLAY.INF's LIBVIEW=1, Erez
          1 Dec 2026): File > Library... on twelve artists shows their
          pictures as tiles, at least six of them red and blue on the
          screen; Control+Q keeps LIBVIEW=1
  pictures File > Library... by its keys: the artists' row shows the
          stand-in's picture (red and blue), fetched once in the
          background after the rows (/Items/<id>/Images/Primary), made into
          the screen's colours
  web     a playlist as EWeb hands over a web track (Bandcamp's, 29 Nov
          2026): #EXTINF's length and "Artist - Title", #EXTIMG's picture,
          a plain http address to a whole MP3 file: it plays as a track
          (its length on the bar, not "Live"), keeps the playlist's name,
          asks for the picture, and Right, Space, Space ask its bytes from
          those places (Range), as an episode's
  longhead the window case with each of the stand-in's answers' heads
          padded to some 3.9 KB and sent with the body at once: the read
          that ends a head fills EPlay's 4 KB buffer; 1.63 called that
          "no answer" (a real Jellyfin on a LAN, 29 Nov 2026)
  signin  (7 Dec 2026: a bare address refused at the sign-in, "not an
          address") no account in EPLAY.INF but the user; Settings opens on
          Library (RIGSET=1), the server typed as a bare address, 127.0.0.1
          (the stand-in on Jellyfin's 8096), the password, Sign in: the
          stand-in asked at /Users/AuthenticateByName, EPlay says it signed
          in, and OK and Control+Q keep LIBSERVER=http://127.0.0.1:8096 and
          the stand-in's key
  gateway the play case with Through the Gateway chosen (EPLAY.INF's
          FALCON=0, GATE and GATEPORT) and a stand-in Gateway that refuses
          every address as the Gateway's radio service refuses one on the
          home network (403): the songs go to the library's server directly,
          the Gateway asked nothing (1.75 sent them through it, and a
          Jellyfin song never played: 14 Dec 2026)
  resume  the episode heard to 12 s before (PODHEARD.TXT, with its bytes a
          second): its first request asks for its bytes from there, the
          time shown from 12 s; Space pauses, and PODHEARD.TXT then holds
          the place it paused at

On an STE (STE:mono) the 68000's edition (EPLAYST.PRG) runs keep, pictures
and gallery; the rest play the library's MP3s, a Falcon's DSP's work, and
are not tried. On a mono screen the pictures are dithered: their colours
aren't counted, the requests and the INF are, and the screenshots are kept.
"""
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(TOP, "common", "tools"))
sys.path.insert(0, HERE)
import machines  # noqa: E402
from natfeats import natfeats  # noqa: E402
from play_test import cmd, wait_line, REC_RATE  # noqa: E402
from stream_test import analyse, said  # noqa: E402

def key(fifo, code):
    """a key pressed and let go: down, 0.1 s, up (LIBKEY=press: Hatari's
    keypress, the two at once). The two at once lost the key-up now and
    then while FAKESTNG streamed: Hatari hands the serial port the bridge's
    bytes back to back (an interrupt every ~200 cycles, hundreds in a
    row), the MFP's receive interrupt outranks the keyboard's ACIA, and
    the key-up came in over the key-down not yet read (an overrun); TOS
    then repeated the key as held (one Right, three seeks: 8 Dec 2026,
    Hatari's ikbd_acia and mfp_exception traces). A real serial line
    brings a byte each 0.5 ms at most; one byte alone waits out a burst"""
    if os.environ.get("LIBKEY") == "press":
        cmd(fifo, "hatari-event", "keypress", code)
    else:
        cmd(fifo, "hatari-event", "keydown", code)
        time.sleep(0.1)
        cmd(fifo, "hatari-event", "keyup", code)


PASSWORD = "rigpass"        # (letters alone: xdotool's "-" came out another key through Hatari)
PLAY_AT = ("432", "385")
ROW1_AT = ("200", "122")               # (the window's first row, as it first opens)               # (the library window's Play button, as it first opens)
CASES = ["play", "window", "dblclick", "keep", "seek", "whole", "episode", "norange", "resume", "pictures", "gallery", "picplay", "web", "longhead", "vbrhead", "vbrnohead", "signin", "gateway"]
UID = "0a1b2c3d4e5f60718293a4b5c6d7e8f9"
KEY = "f00dfeedf00dfeedf00dfeedf00dfeed"
ARTIST = "aa00000000000000000000000000000a"
ALBUM = "bb00000000000000000000000000000b"
SONGS = ["cc000000000000000000000000000001", "cc000000000000000000000000000002"]
SECS = 7                                # (each song's length)
SEEKSECS = 30                           # (the seek case's one song)


class Jellyfin(threading.Thread):
    """the stand-in: Jellyfin's answers as libjf.c asks for them"""

    def __init__(self, mp3, port=0):
        super().__init__(daemon=True)
        self.mp3 = mp3
        self.sock = socket.socket()
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", port))
        self.sock.listen(4)
        self.port = self.sock.getsockname()[1]
        self.log = []
        self.ranges = True              # (False: Range passed over, the whole sent)
        self.ticks = False              # (True: a song converted, from StartTimeTicks, no length; else the MP3 file, its Range taken)
        self.pictures = False           # (the items' pictures: a JPEG, left red and right blue)
        self.padhead = 0                # (the longhead case: each answer's head padded to this many bytes)
        self.jpeg = b""
        self.artists = 1                # (the picplay case: twelve, each its own picture)

    def stop(self):
        """the listening socket shut (its accept woken) and its thread ended
        before it is closed: a socket closed under a waiting accept leaves
        its number to the next case's stand-in, whose connections that
        thread then takes (the pictures case after another: a 401 from the
        stand-in before)"""
        try:
            self.sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.join(5)
        self.sock.close()

    def run(self):
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            threading.Thread(target=self.serve, args=(c,), daemon=True).start()

    def item(self, kind, i, name, **more):
        d = {"Name": name, "Id": i, "Type": kind, "ServerId": "rig",
             "ImageTags": {"Primary": "tag%s" % i[:4]} if self.pictures and kind != "Audio" else {}}
        if self.pictures and kind == "Audio":
            # (a song: its album's picture, none of its own, as Jellyfin gives most)
            d.update({"AlbumId": ALBUM, "AlbumPrimaryImageTag": "tagbb00"})
        d.update(more)
        return d

    def answer(self, path, head):
        if path.startswith("/Audio/"):
            m = re.match(r"/Audio/([0-9a-f]+)/universal\?(.*)", path)
            if not m or ("ApiKey=" + KEY) not in m.group(2) or m.group(1) not in SONGS:
                return 401, "text/plain", b"no"
            t = re.search(r"StartTimeTicks=(\d+)", m.group(2))
            if not t or not self.ticks:
                return 200, "audio/mpeg", self.mp3
            # (from that place: the CBR file's bytes a second, at a frame's
            # start as the decoder finds it again)
            at = int(t.group(1)) // 10 ** 4 * 24000 // 1000
            k = self.mp3.find(b"\xff\xfb", at)
            return 200, "audio/mpeg", self.mp3[k if k >= 0 else len(self.mp3):]
        if ('Token="%s"' % KEY) not in head:
            return 401, "text/plain", b"no"
        if path.startswith("/Artists/AlbumArtists"):
            items = [self.item("MusicArtist", ARTIST, "Test Card")] + [
                self.item("MusicArtist", "ac%030d" % k, "Test Card %d" % k) for k in range(1, self.artists)]
        elif "AlbumArtistIds=" + ARTIST in path:
            items = [self.item("MusicAlbum", ALBUM, "Signals", AlbumArtist="Test Card", ProductionYear=2025,
                               ChildCount=2)]
        elif "ParentId=" + ALBUM in path:
            items = [self.item("Audio", s, "Song %d" % (k + 1), AlbumArtist="Test Card", Album="Signals",
                               RunTimeTicks=SECS * 10 ** 7, IndexNumber=k + 1) for k, s in enumerate(SONGS)]
        else:
            items = []
        return 200, "application/json", json.dumps({"Items": items, "TotalRecordCount": len(items),
                                                    "StartIndex": 0}).encode()

    def episode(self, head):
        """the episode's file, its bytes from a Range's first if asked (206)"""
        r = re.search(r"(?im)^range: bytes=(\d+)-\s*$", head)
        if r and self.ranges and int(r.group(1)) < len(self.mp3):
            at = int(r.group(1))
            return 206, "audio/mpeg", self.mp3[at:], "Content-Range: bytes %d-%d/%d\r\n" % (
                at, len(self.mp3) - 1, len(self.mp3))
        return 200, "audio/mpeg", self.mp3, ""

    def serve(self, c):
        try:
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                d = c.recv(1024)
                if not d:
                    return
                req += d
            head = req.split(b"\r\n\r\n")[0].decode(errors="replace")
            line = head.split("\r\n")[0]
            path = line.split()[1] if len(line.split()) > 1 else "/"
            r = re.search(r"(?im)^range: (.*?)\s*$", head)
            self.log.append(line + (" [range %s]" % r.group(1) if r else ""))
            more = ""
            if line.startswith("POST /Users/AuthenticateByName"):
                # (the sign-in: its JSON body after the head, as long as it says)
                n = re.search(r"(?im)^content-length: (\d+)", head)
                body = req.split(b"\r\n\r\n", 1)[1]
                while n and len(body) < int(n.group(1)):
                    d = c.recv(1024)
                    if not d:
                        break
                    body += d
                try:
                    j = json.loads(body.decode(errors="replace"))
                except ValueError:
                    j = {}
                self.log.append("sign-in as %r, a password of %d" % (j.get("Username"), len(j.get("Pw") or "")))
                if j.get("Username") == "listener" and j.get("Pw") == PASSWORD:
                    self.log.append("signed in")
                    a = json.dumps({"AccessToken": KEY, "User": {"Id": UID, "Name": "listener"}}).encode()
                    c.sendall(b"HTTP/1.0 200 OK\r\nContent-Type: application/json\r\nContent-Length: %d\r\n"
                              b"Connection: close\r\n\r\n" % len(a) + a)
                else:
                    c.sendall(b"HTTP/1.0 401 Refused\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")
                return
            if path.startswith("/live.mp3"):
                # (a station: no length, the first 3 s at once, then the
                # music's own bytes a second, round and round)
                c.sendall(b"HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\nicy-name: Rig Radio\r\n\r\n")
                rate = len(self.mp3) / SEEKSECS
                t0, sent, k = time.time(), 0, 0
                while True:
                    piece = self.mp3[k:k + 4096]
                    if not piece:
                        k = 0
                        continue
                    c.sendall(piece)
                    k += len(piece)
                    sent += len(piece)
                    ahead = sent / rate - 3 - (time.time() - t0)
                    if ahead > 0:
                        time.sleep(ahead)
            if path.startswith("/ep.mp3") or (path.startswith("/Audio/") and not self.ticks and
                                              ("ApiKey=" + KEY) in path):
                status, kind, body, more = self.episode(head)
            elif "/Images/Primary" in path and self.jpeg:
                status, kind, body = 200, "image/jpeg", self.jpeg
            else:
                status, kind, body = self.answer(path, head)
            hb = ("HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\n%sConnection: close\r\n" %
                  (status, {200: "OK", 206: "Partial Content"}.get(status, "Refused"), kind, len(body),
                   more)).encode()
            if path.startswith("/Audio/") and self.ticks and status == 200:
                # (a song converted as it is sent: no length, as Jellyfin's)
                hb = re.sub(rb"Content-Length: \d+\r\n", b"", hb)
            if self.padhead and len(hb) + 12 < self.padhead:
                # (a long head, sent with the body's start at once: the
                # read that ends the head fills EPlay's 4 KB buffer, as a
                # real Jellyfin's did on a LAN, 29 Nov 2026)
                hb += b"X-Pad: " + b"p" * (self.padhead - len(hb) - 11) + b"\r\n"
                c.sendall(hb + b"\r\n" + body)
            else:
                c.sendall(hb + b"\r\n")
                for k in range(0, len(body), 4096):
                    c.sendall(body[k:k + 4096])
        except OSError:
            pass
        finally:
            c.close()


def first_frame_64(mp3, xing):
    """the song's first frame (LAME's Info frame) made a 64 kbit/s one, as
    a VBR file's often is (2 Dec 2026: a library song's 256 kbit/s file
    taken at 64, its queue's lead at four times what it held): with
    xing, a Xing frame (no sound, no fields); else a silent frame of sound,
    as a VBR file with no header frame starts"""
    at = 0
    if mp3[:3] == b"ID3":
        at = 10 + ((mp3[6] & 127) << 21 | (mp3[7] & 127) << 14 | (mp3[8] & 127) << 7 | (mp3[9] & 127))
    h = mp3[at:at + 4]
    brs = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320]
    length = 144000 * brs[h[2] >> 4] // 44100 + ((h[2] >> 1) & 1)
    f = bytearray(208)                  # (64 kbit/s at 44.1 kHz, no padding)
    f[0:4] = bytes([0xFF, 0xFB, 0x50, h[3]])
    if xing:
        side = 4 + (32 if (h[3] >> 6) != 3 else 17)
        f[side:side + 8] = b"Xing\0\0\0\0"
    return mp3[:at] + bytes(f) + mp3[at + length:]


def fnv(s):
    """pod.c's pod_hash: FNV-1a, 32 bits"""
    h = 2166136261
    for c in s.encode():
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h


class RefusingGate(threading.Thread):
    """a stand-in for the Gateway's radio service that refuses every
    address as it refuses one on the home network, its requests kept"""

    def __init__(self):
        super().__init__(daemon=True)
        self.sock = socket.socket()
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(4)
        self.port = self.sock.getsockname()[1]
        self.log = []
        self.start()

    def run(self):
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            with c:
                c.settimeout(5)
                try:
                    self.log.append(c.recv(4096).split(b"\r\n")[0].decode("latin-1"))
                    body = b"radiogate: that station is on the home network\n"
                    c.sendall(b"HTTP/1.0 403 Forbidden\r\nContent-Type: text/plain\r\nContent-Length: %d\r\n\r\n"
                              % len(body) + body)
                except OSError:
                    pass

    def stop(self):
        self.sock.close()


def run(work, case, spec):
    w = os.path.join(work, spec.replace(":", "-") + "-" + case)
    longhead = case == "longhead"       # (the window case, every answer's head ~3.9 KB)
    if longhead:
        case = "window"
    gw = case == "gateway"              # (the play case, Through the Gateway)
    if gw:
        case = "play"
    shutil.rmtree(w, ignore_errors=True)
    hd = os.path.join(w, "hd")
    os.makedirs(hd)
    bin_dir = os.environ.get("EPLAY_RIG_BIN") or os.path.join(TOP, "binary")
    # (an STE: the 68000's edition, under the same name, as speed.py and
    # load_test.py give it; the 68030's says there to use EPLAYST.PRG)
    st = spec.startswith("STE")
    mono = spec.endswith(":mono")
    shutil.copy(os.path.join(bin_dir, "eplayst.prg" if st else "eplay.prg"), os.path.join(hd, "eplay.prg"))
    shutil.copy(os.path.join(bin_dir, "library.ovl"), os.path.join(hd, "library.ovl"))  # (the episodes' places too)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), hd)
    wav, mp3 = os.path.join(w, "tone.wav"), os.path.join(w, "tone.mp3")
    secs = SEEKSECS if case in ("seek", "whole", "episode", "norange", "resume", "web", "picplay") else SECS
    subprocess.run(["sox", "-n", "-r", "44100", "-c", "2", "-b", "16", wav, "synth", str(secs), "sine", "1000",
                    "sine", "1500", "remix", "1", "2", "gain", "-6"], check=True)
    subprocess.run(["lame", "--quiet", "--noreplaygain", "-b", "256" if case.startswith("vbr") else "192", "--cbr",
                    wav, mp3], check=True)
    song = open(mp3, "rb").read()
    if case.startswith("vbr"):
        song = first_frame_64(song, case == "vbrhead")
    jf = Jellyfin(song, 8096 if case == "signin" else 0)	# (signin: Jellyfin's own port, the one a bare address takes)
    jf.ranges = case != "norange"
    jf.ticks = case == "seek"
    jf.padhead = 3900 if longhead else 0
    if case in ("pictures", "gallery", "window", "dblclick", "web"):
        # (the window case too: the song played from it shows its album's
        # picture in the bar, asked at the bar's size, not a row's 32)
        from PIL import Image
        import io
        im = Image.new("RGB", (64, 64), (220, 20, 20))
        im.paste((20, 20, 220), (32, 0, 64, 64))
        b = io.BytesIO()
        im.save(b, "JPEG", quality=90)
        jf.jpeg = b.getvalue()
        jf.pictures = True
        if case == "gallery":
            jf.artists = 12
    if case == "picplay":
        # (a cover's worth of colour: 400 x 400 of gradients and noise, so
        # that it takes the 68030 a while and uses many of the pens)
        from PIL import Image
        import io
        import random
        rnd = random.Random(7)
        im = Image.new("RGB", (400, 400))
        px = im.load()
        for yy in range(400):
            for xx in range(400):
                px[xx, yy] = ((xx * 255 // 399 + rnd.randrange(40)) % 256, (yy * 255 // 399 + rnd.randrange(40)) % 256,
                              ((xx + yy) * 255 // 798 + rnd.randrange(40)) % 256)
        b = io.BytesIO()
        im.save(b, "JPEG", quality=92)
        jf.jpeg = b.getvalue()
        jf.pictures = True
        jf.artists = 12
    jf.start()
    gate = RefusingGate() if gw else None
    if case == "signin":
        with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
            fh.write("LIBRARY=1\r\nLIBUSER=listener\r\nLIBDEVICE=atari-rig\r\nLOG=1\r\nRIGSET=1\r\n"
                     "WINDOW=87,89,472,251\r\n\r\n")
    else:
      with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
        fh.write("LIBRARY=1\r\nLIBSERVER=http://127.0.0.1:%d\r\nLIBUSER=listener\r\nLIBUID=%s\r\nLIBKEY=%s\r\n"
                 "LIBDEVICE=atari-rig\r\nLIBKBPS=192\r\nLOG=1\r\nWINDOW=87,89,472,251\r\n%s\r\n" % (
                     jf.port, UID, KEY, "LIBWINDOW=39,64,400,300,1\r\n" if case == "keep" else
                     "LIBVIEW=1\r\n" if case == "gallery" else
                     "FALCON=0\r\nGATE=127.0.0.1\r\nGATEPORT=%d\r\n" % gate.port if gw else ""))
    ep_url = "http://127.0.0.1:%d/ep.mp3" % jf.port
    if case == "resume":
        with open(os.path.join(hd, "PODHEARD.TXT"), "w", newline="") as fh:
            fh.write("%08x\t12000\t%d\r\n" % (fnv(ep_url), len(jf.mp3) // SEEKSECS))
    if case in ("episode", "norange", "resume"):
        with open(os.path.join(hd, "LIB.M3U"), "w", newline="") as fh:
            fh.write("#EXTM3U\r\n#EXTINF:%d,Test Card - Song 1\r\npodcast:http://127.0.0.1:%d/ep.mp3\r\n" %
                     (secs, jf.port))
    elif case == "web":
        with open(os.path.join(hd, "LIB.M3U"), "w", newline="") as fh:
            # (EWeb 1.32's order: #EXTIMG, then #EXTINF, then the address)
            fh.write("#EXTM3U\r\n#EXTIMG:http://127.0.0.1:%d/Items/%s/Images/Primary?format=Jpg\r\n"
                     "#EXTINF:%d,Test Card - Track 1\r\n"
                     "http://127.0.0.1:%d/ep.mp3\r\n" % (jf.port, ALBUM, secs, jf.port))
    elif case == "picplay":
        with open(os.path.join(hd, "LIB.M3U"), "w", newline="") as fh:
            fh.write("#EXTM3U\r\nhttp://127.0.0.1:%d/live.mp3\r\n" % jf.port)
    elif case in ("play", "seek", "whole", "vbrhead", "vbrnohead"):
        with open(os.path.join(hd, "LIB.M3U"), "w", newline="") as fh:
            fh.write("#EXTM3U\r\n")
            for k, s in enumerate(SONGS[:1] if case in ("seek", "whole", "vbrhead", "vbrnohead") else SONGS):
                fh.write("#EXTINF:%d,Test Card - Song %d\r\njellyfin:%s\r\n" % (secs, k + 1, s))
    with open(os.path.join(hd, "TAIL.TXT"), "w") as fh:
        fh.write(("C:\\LIB.M3U" if case not in ("window", "dblclick", "keep", "pictures", "gallery", "signin") else "") +
                 "\r\n")
    natfeats(hd)
    m = machines.Machine(spec, hd)
    net = m.network(40000)
    margs = m.args()
    rec = os.path.join(w, "rec.wav")
    with open(os.path.join(m.home, ".config", "hatari", "hatari.cfg"), "w") as fh:
        fh.write("[Sound]\nszYMCaptureFileName = %s\n" % rec)
    fifo, log = os.path.join(w, "cmd.fifo"), os.path.join(w, "hatari.log")
    shots = os.path.join(w, "shots")
    os.makedirs(shots)
    args = ["hatari"] + margs + net + ["--sound", str(REC_RATE), "--fast-boot", "yes", "--natfeats", "yes",
                                          "--cmd-fifo", fifo, "--screenshot-dir", shots, "--log-level", "warn",
                                          "--statusbar", "no", "--auto", "C:\\LAUNCH.PRG"]
    env = m.env()
    x = None
    if case in ("window", "dblclick", "pictures", "gallery", "picplay", "signin"):
        disp = ":%d" % (60 + os.getpid() % 30)
        x = machines.xvfb(disp)
        env = m.env(dict(os.environ, DISPLAY=disp, SDL_VIDEODRIVER="x11"))
    p = subprocess.Popen(args, env=env, stdout=open(log, "w"), stderr=subprocess.STDOUT)
    try:
        if not wait_line(log, lambda l: l.startswith("LAUNCH shel_write"), 120):
            return False, m.describe(), "the launcher never ran"
        if case == "keep":
            opened = wait_line(log, lambda l: l.startswith("EPLAY library window"), 60) or ""
            time.sleep(3)
            cmd(fifo, "hatari-shortcut", "screenshot")
            cmd(fifo, "hatari-event", "keydown", "0x1d")
            cmd(fifo, "hatari-event", "keypress", "0x10")      # Control+Q
            cmd(fifo, "hatari-event", "keyup", "0x1d")
            wait_line(log, lambda l: l.startswith("LOG quit: out of the AES"), 30)
            time.sleep(1)
            inf = open(machines.ci_path(hd, "EPLAY.INF"), errors="replace").read()
            kept = re.findall(r"(?m)^LIBWINDOW=(.*?)\s*$", inf)
            ok = opened.split()[3:7] == ["39", "64", "400", "300"] and kept == ["39,64,400,300,1"]
            return ok, m.describe(), "opened at start: %s; EPLAY.INF after the quit: LIBWINDOW=%s" % (
                opened.strip() or "no library window", kept)
        if case == "signin":
            def xdo(*a):
                return subprocess.run(["xdotool", *a], env=env, capture_output=True, text=True).stdout
            wait_line(log, lambda l: l.startswith("EPLAY window"), 60)
            time.sleep(4)
            win = []
            for _ in range(50):
                win = (xdo("search", "--name", "Hatari") or xdo("search", "--class", "hatari")).split()
                if win:
                    break
                time.sleep(0.2)
            xdo("windowfocus", win[0])
            xdo("key", "--delay", "120", "ctrl+comma")
            at = {}
            for _ in range(60):
                text = open(log, errors="replace").read()
                at = {k: (x_, y_) for k, x_, y_ in re.findall(r"EPLAY settings (server|password|signin) (\d+) (\d+)", text)}
                if len(at) == 3:
                    break
                time.sleep(0.5)
            if len(at) < 3:
                return False, m.describe(), "Settings' Library page never drawn"
            time.sleep(2)

            def click(k):
                xdo("mousemove", "--window", win[0], *at[k])
                time.sleep(0.3)
                xdo("click", "1")
                time.sleep(1)
            click("server")
            xdo("type", "--delay", "150", "127.0.0.1")
            time.sleep(1)
            click("password")
            xdo("type", "--delay", "150", PASSWORD)
            time.sleep(1)
            cmd(fifo, "hatari-shortcut", "screenshot")
            click("signin")
            done = wait_line(log, lambda l: l.startswith("LOG Settings: signed in") or
                             l.startswith("LOG Settings: the library's sign-in refused"), 60) or ""
            time.sleep(2)
            cmd(fifo, "hatari-shortcut", "screenshot")
            if "refused" in done:
                xdo("key", "Return")        # (the alert)
                time.sleep(2)
            xdo("key", "Return")            # (OK)
            time.sleep(3)
            xdo("key", "--delay", "120", "ctrl+q")
            wait_line(log, lambda l: l.startswith("LOG quit: out of the AES"), 30)
            time.sleep(1)
            inf = open(machines.ci_path(hd, "EPLAY.INF"), errors="replace").read()
            server = re.findall(r"(?m)^LIBSERVER=(.*?)\s*$", inf)
            keyk = re.findall(r"(?m)^LIBKEY=(.*?)\s*$", inf)
            asked = [r for r in jf.log if r.startswith("POST /Users/AuthenticateByName")]
            ok = done.startswith("LOG Settings: signed in") and bool(asked) and "signed in" in jf.log and \
                server == ["http://127.0.0.1:8096"] and keyk == [KEY]
            return ok, m.describe(), "typed 127.0.0.1; %s; asked %d time(s); EPLAY.INF after the quit: LIBSERVER=%s, " \
                "the key %s" % (done[4:].strip() or "nothing said", len(asked), server, "kept" if keyk == [KEY] else
                                "not kept")
        if case == "picplay":
            played = wait_line(log, said, 120)
            if not played or not played.startswith("EPLAY playing"):
                return False, m.describe(), (played or "nothing played") + "; asked: " + " | ".join(jf.log[-4:])
            time.sleep(3)
        if case in ("window", "dblclick", "pictures", "gallery", "picplay"):
            def xdo(*a):
                return subprocess.run(["xdotool", *a], env=env, capture_output=True, text=True).stdout
            wait_line(log, lambda l: l.startswith("EPLAY window"), 60)
            time.sleep(4)
            win = ""
            for _ in range(50):
                win = (xdo("search", "--name", "Hatari") or xdo("search", "--class", "hatari")).split()
                if win:
                    break
                time.sleep(0.2)
            xdo("windowfocus", win[0])
            xdo("keydown", "shift")
            xdo("keydown", "ctrl")
            time.sleep(0.3)
            xdo("key", "--delay", "120", "l")
            time.sleep(0.3)
            xdo("keyup", "ctrl")
            xdo("keyup", "shift")
            for _ in range(60):             # (the window's rows asked for)
                if any("/Artists/AlbumArtists" in r for r in jf.log):
                    break
                time.sleep(0.5)
            if case == "picplay":
                cmd(fifo, "hatari-shortcut", "recsound")
                for _ in range(80):         # (the shown rows' pictures asked, one a turn)
                    if len([r for r in jf.log if "/Images/Primary" in r]) >= 2:
                        break
                    time.sleep(0.5)
                time.sleep(10)
                cmd(fifo, "hatari-shortcut", "recsound")
                time.sleep(1)
                cmd(fifo, "hatari-shortcut", "screenshot")
                ok, what, gaps = analyse(rec, 0, 60)
                pics = [r for r in jf.log if "/Images/Primary" in r]
                elog = ""
                for name in ("EPLAY.LOG", "eplay.log"):
                    if os.path.exists(os.path.join(hd, name)):
                        elog = open(os.path.join(hd, name), errors="replace").read()
                under = re.findall(r"(\d+) underruns", elog)
                ok = ok and gaps == 0 and len(pics) >= 2
                return ok, m.describe(), "%s; %d pictures asked; underruns in the log: %s" % (
                    what, len(pics), under or "none said")
            if case == "gallery":
                for _ in range(120):        # (the tiles' pictures, one a turn)
                    if len([r for r in jf.log if "/Images/Primary" in r]) >= 6:
                        break
                    time.sleep(0.5)
                time.sleep(4)
                cmd(fifo, "hatari-shortcut", "screenshot")
                time.sleep(1)
                from PIL import Image
                shot = sorted(os.listdir(shots))[-1]
                im = Image.open(os.path.join(shots, shot)).convert("RGB")
                px = im.load()
                reds = blues = 0
                for yy in range(im.size[1]):
                    for xx in range(im.size[0]):
                        r_, g_, b_ = px[xx, yy]
                        reds += r_ > 150 and g_ < 90 and b_ < 90
                        blues += b_ > 150 and r_ < 90 and g_ < 90
                pics = [r for r in jf.log if "/Images/Primary" in r]
                sized = [r for r in pics if "maxWidth=64" in r]
                cmd(fifo, "hatari-event", "keydown", "0x1d")
                cmd(fifo, "hatari-event", "keypress", "0x10")      # Control+Q
                cmd(fifo, "hatari-event", "keyup", "0x1d")
                wait_line(log, lambda l: l.startswith("LOG quit: out of the AES"), 30)
                time.sleep(1)
                inf = open(machines.ci_path(hd, "EPLAY.INF"), errors="replace").read()
                kept = re.findall(r"(?m)^LIBVIEW=(.*?)\s*$", inf)
                # (a tile's picture: 64 x 64, half red and half blue, 2,048 of each)
                # (a mono screen: the pictures dithered, no colour to count;
                # the requests and the INF checked, the screenshot kept)
                colours = mono or (reds >= 6 * 1800 and blues >= 6 * 1800)
                ok = len(pics) >= 6 and len(sized) == len(pics) and colours and kept == ["1"]
                return ok, m.describe(), "%d pictures asked (%d at 64 pixels); %d red, %d blue pixels (%s); " \
                    "LIBVIEW after the quit: %s" % (len(pics), len(sized), reds, blues, shot, kept)
            time.sleep(2)
            cmd(fifo, "hatari-shortcut", "screenshot")
            if case == "pictures":
                for _ in range(60):         # (the rows' pictures, after the rows)
                    if any("/Images/Primary" in r for r in jf.log):
                        break
                    time.sleep(0.5)
                time.sleep(3)
                cmd(fifo, "hatari-shortcut", "screenshot")
                time.sleep(1)
                from PIL import Image
                shot = sorted(os.listdir(shots))[-1]
                im = Image.open(os.path.join(shots, shot)).convert("RGB")
                px = im.load()
                reds = blues = 0
                for yy in range(im.size[1]):
                    for xx in range(im.size[0]):
                        r_, g_, b_ = px[xx, yy]
                        reds += r_ > 150 and g_ < 90 and b_ < 90
                        blues += b_ > 150 and r_ < 90 and g_ < 90
                pics = [r for r in jf.log if "/Images/Primary" in r]
                text = open(log, errors="replace").read()
                ok = len(pics) == 1 and (mono or (reds > 150 and blues > 150)) and "THE KEY" not in text
                return ok, m.describe(), "%d pictures asked; %d red, %d blue pixels (%s)%s" % (
                    len(pics), reds, blues, shot,
                    "" if ok else "; the stand-in on %d asked: %s" % (jf.port, " | ".join(jf.log)))
            # (Return on an artist opens it, on an album opens it too (Erez,
            # 29 Nov 2026: a double click opens it, its songs listed); then Down
            # and the window's Play button: the album's first song played)
            for want in ("AlbumArtistIds=", "ParentId=", "/Audio/") if case == "dblclick" else ():
                xdo("mousemove", "--window", win[0], *ROW1_AT)
                time.sleep(0.5)
                xdo("click", "--repeat", "2", "--delay", "120", "1")
                for _ in range(60):
                    if any(want in r for r in jf.log):
                        break
                    time.sleep(0.5)
                time.sleep(2)
                cmd(fifo, "hatari-shortcut", "screenshot")
            for want in ("AlbumArtistIds=", "ParentId=") if case == "window" else ():
                xdo("key", "--delay", "150", "Down")
                time.sleep(0.8)
                xdo("key", "--delay", "150", "Return")
                for _ in range(60):
                    if any(want in r for r in jf.log):
                        break
                    time.sleep(0.5)
                time.sleep(2)
                cmd(fifo, "hatari-shortcut", "screenshot")
            if case == "window" and not any("/Audio/" in r for r in jf.log):
                xdo("key", "--delay", "150", "Down")
                time.sleep(0.8)
                xdo("mousemove", "--window", win[0], *PLAY_AT)
                time.sleep(0.5)
                xdo("click", "1")
        moves = case in ("seek", "whole", "episode", "norange", "web")
        if not moves and case != "resume":
            cmd(fifo, "hatari-shortcut", "recsound")
        played = wait_line(log, said, 120)
        if not played or not played.startswith("EPLAY playing"):
            return False, m.describe(), (played or "nothing played") + "; asked: " + " | ".join(jf.log[-4:])
        went = paused = None
        if moves:
            time.sleep(3)
            key(fifo, "0x4d")      # Right: 10 s on
            went = wait_line(log, lambda l: l.startswith("EPLAY went to "), 60)
            time.sleep(3)
            key(fifo, "0x39")      # Space: Pause
            paused = wait_line(log, lambda l: l.startswith("EPLAY paused at "), 20)
            time.sleep(1)
            key(fifo, "0x39")      # Space: Play, from there
            # (recorded once it plays again: Hatari's network is slower
            # than the music, so the queue it filled is what plays)
            wait_line(log, lambda l: l.startswith("EPLAY resumed at "), 60)
            time.sleep(0.5)
            cmd(fifo, "hatari-shortcut", "recsound")
        if case == "resume":
            time.sleep(3)
            cmd(fifo, "hatari-shortcut", "recsound")
            time.sleep(4)
            cmd(fifo, "hatari-shortcut", "recsound")
            key(fifo, "0x39")      # Space: Pause
            paused = wait_line(log, lambda l: l.startswith("EPLAY paused at "), 20)
            time.sleep(3)                   # (PODHEARD.TXT written)
        if case != "resume":
            time.sleep(5)
            cmd(fifo, "hatari-shortcut", "recsound")
        if case == "play":
            # (the second song after the first's end)
            wait_line(log, lambda l: l.startswith("EPLAY playing") and "Song 2" in l, SECS + 40)
        time.sleep(1)
        cmd(fifo, "hatari-shortcut", "screenshot")
        text = open(log, errors="replace").read()
        plays = [l for l in text.split("\n") if l.startswith("EPLAY playing")]
        ok, what, gaps = analyse(rec, 0, 4)
        streams = [r for r in jf.log if "/Audio/" in r or "/ep.mp3" in r]
        elog = ""
        for name in ("EPLAY.LOG", "eplay.log"):
            if os.path.exists(os.path.join(hd, name)):
                elog = open(os.path.join(hd, name), errors="replace").read()
        note = "%s; %d played (%s); %d streams asked" % (what, len(plays), " / ".join(
            l.split("|")[0][len("EPLAY playing: "):].strip() for l in plays), len(streams))
        ok = ok and gaps == 0 and streams and all("ApiKey=" + KEY in r for r in streams if "/Audio/" in r)
        if KEY in elog or KEY in text:
            ok, note = False, note + "; THE KEY IS IN THE LOG"
        if "connecting again" in elog:
            ok, note = False, note + "; a song's end taken for a lost connection"
        if case not in ("window", "dblclick") and ("EPLAY bar: live" in text or "EPLAY bar: a length" not in text):
            # (the window case: the library's window covers the bar, which
            # draws nothing hidden)
            # (a library's song and an episode show their length on the bar,
            # its buttons bright: not a station's "Live" (Erez, 29 Nov 2026))
            ok, note = False, note + "; the bar: %s" % " / ".join(
                l[len("EPLAY bar: "):] for l in text.split("\n") if l.startswith("EPLAY bar: "))
        if case.startswith("vbr"):
            # (a 256 kbit/s song whose first frame says 64: the rate taken
            # from the frame after its Xing frame, or from its frames as
            # they come; the start's 3 s in the queue at 256)
            pre = re.findall(r"the station: (\d+) KB in the queue before it plays", elog)
            came = re.findall(r"the stream's bit rate as its frames come: (\d+) kbit/s \(taken as (\d+)\)", elog)
            first = re.findall(r"MP3 at \d+: MPEG-1, (\d+) kbit/s first frame", elog)
            note += "; first frame %s kbit/s; %s KB before it plays; as its frames came: %s" % (
                first, pre, came or "not changed")
            if case == "vbrhead":
                ok = ok and first[:1] == ["64"] and pre and int(pre[0]) >= 64 and not came
            else:
                ok = ok and first[:1] == ["64"] and any(240 <= int(k) <= 272 and t == "64" for k, t in came)
        if case == "resume":
            asked = [int(b) for r in streams for b in re.findall(r"\[range bytes=(\d+)-\]", r)]
            p_ms = int(paused.split()[3]) if paused else -1
            kept = ""
            for name in ("PODHEARD.TXT", "podheard.txt"):
                if os.path.exists(os.path.join(hd, name)):
                    kept = open(os.path.join(hd, name)).read().strip()
            rate = len(jf.mp3) // SEEKSECS
            note += "; bytes asked from %s; paused at %s ms; PODHEARD.TXT: %s" % (asked, p_ms, kept)
            want = "%08x\t" % fnv(ep_url)
            line = [l for l in kept.split("\n") if l.startswith(want)]
            got_ms = int(line[0].split("\t")[1]) if line else -1
            ok = ok and len(streams) == 1 and asked and abs(asked[0] - rate * 12) <= rate // 10 and \
                p_ms >= 14000 and abs(got_ms - p_ms) <= 1
        elif case in ("whole", "episode", "norange", "web"):
            asked = [int(b) for r in streams for b in re.findall(r"\[range bytes=(\d+)-\]", r)]
            w_ms = int(went.split()[3]) if went else -1
            p_ms = int(paused.split()[3]) if paused else -1
            note += "; went to %s ms, paused at %s ms; bytes asked from %s" % (w_ms, p_ms, asked)
            rate = len(jf.mp3) // SEEKSECS          # (the file's bytes a second, as EPlay reckons it)
            if case == "web":
                pic = [r for r in jf.log if "/Items/%s/Images/Primary" % ALBUM in r]
                note += "; %s; the picture %s" % (plays[0][len("EPLAY playing: "):].split("|")[0].strip() if plays
                                                  else "nothing played", "asked" if pic else "not asked")
                ok = ok and len(streams) == 3 and len(asked) == 2 and 10000 <= w_ms <= 16000 and \
                    abs(asked[0] - rate * w_ms // 1000) <= rate // 10 and \
                    abs(asked[1] - rate * p_ms // 1000) <= rate // 10 and p_ms >= w_ms + 500 and \
                    plays and "Test Card - Track 1" in plays[0] and bool(pic) and "a whole file at a web address" in elog
            elif case == "whole":
                # (the first answer the file with its length; Right and Play
                # after Pause by its bytes at once, never by its time: three
                # answers, two ranges, no StartTimeTicks asked)
                ticked = [r for r in streams if "StartTimeTicks=" in r]
                ok = ok and len(streams) == 3 and len(asked) == 2 and not ticked and 10000 <= w_ms <= 16000 and \
                    abs(asked[0] - rate * w_ms // 1000) <= rate // 10 and \
                    abs(asked[1] - rate * p_ms // 1000) <= rate // 10 and p_ms >= w_ms + 500
            elif case == "episode":
                # (half a second on at least: Hatari's network is slow to
                # fill the queue after the Range, so the 3 s before Space
                # can hold less than a second of playing; the two places
                # asked are 12 KB and more apart, the bound 2.4 KB)
                ok = ok and len(streams) == 3 and len(asked) == 2 and 10000 <= w_ms <= 16000 and \
                    abs(asked[0] - rate * w_ms // 1000) <= rate // 10 and \
                    abs(asked[1] - rate * p_ms // 1000) <= rate // 10 and p_ms >= w_ms + 500
            else:
                # (asked once, sent whole: from the start; Space, Space: the
                # whole again, no range asked, the time from 0)
                ok = ok and len(asked) == 1 and 0 <= w_ms <= 3000 and "the server sent the whole" in elog \
                    and p_ms < 15000
        elif case == "seek":
            ticks = [int(t) // 10 ** 4 for r in streams for t in re.findall(r"StartTimeTicks=(\d+)", r)]
            w_ms = int(went.split()[3]) if went else -1
            p_ms = int(paused.split()[3]) if paused else -1
            note += "; went to %s ms, paused at %s ms; asked from %s" % (w_ms, p_ms, ticks)
            # (Right 3 s or so after the start: 10 s on from where it was, the place asked the one gone to;
            # Play after Pause: from where it paused, half a second or more on, as
            # in the episode case)
            ok = ok and len(streams) == 3 and len(ticks) == 2 and 10000 <= w_ms <= 16000 and \
                abs(ticks[0] - w_ms) <= 100 and abs(ticks[1] - p_ms) <= 1 and p_ms >= w_ms + 500
        elif case.startswith("vbr"):
            ok = ok and len(plays) >= 1 and "Song 1" in plays[0]	# (its rate's checks above)
        elif case == "play":
            ok = ok and len(plays) >= 2 and "Song 1" in plays[0] and "Song 2" in plays[1] and \
                "the song's stream ended" in elog
            if gw:
                note += "; the Gateway asked %d time(s)" % len(gate.log)
                ok = ok and not gate.log
        else:
            bar_pic = [r for r in jf.log if "/Items/%s/Images/Primary" % ALBUM in r and "maxWidth=32&" not in r]
            note += "; the bar's picture %s" % ("asked" if bar_pic else "not asked")
            ok = ok and len(plays) >= 1 and "Song 1" in plays[0] and \
                any("ParentId=" + ALBUM in r for r in jf.log) and bool(bar_pic)
        return ok, m.describe(), note
    finally:
        p.kill()
        p.wait()
        m.stop()                        # (its serial bridge: not left to the next case)
        jf.stop()
        if gate:
            gate.stop()
        if x:
            x.kill()


# the cases that play nothing, tried on an STE (its edition, EPLAYST.PRG)
STE_CASES = ("keep", "pictures", "gallery")


def main():
    work = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "/tmp/eplay-lib")
    cases = [a for a in sys.argv[2:] if a in CASES] or CASES
    specs = [a for a in sys.argv[2:] if a not in CASES] or [machines.ERZ_MACHINE]
    nvdi_src = os.environ.get("AERA_NVDI", os.path.join(os.path.expanduser("~"), ".aera", "nvdi", "x"))
    if specs == [machines.ERZ_MACHINE] and os.path.exists(os.path.join(nvdi_src, "auto", "nvdi.prg")):
        os.environ.update(machines.erz_env())
    failed = 0
    for spec in specs:
        for case in cases:
            if spec.startswith("STE") and case not in STE_CASES:
                # (the STE's edition plays no MP3: a DSP's work, and the
                # library's songs come as MP3)
                print("%-4s %s on %s: not tried (MP3 needs a Falcon's DSP)" % ("--", case, spec))
                continue
            ok, desc, note = run(work, case, spec)
            print("%-4s %s on %s: %s" % ("ok" if ok else "FAIL", case, desc, note))
            sys.stdout.flush()
            failed += not ok
    print("all passed" if not failed else "%d failed" % failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
