#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""docs_shots.py - the screenshots in docs/ and the README, taken in Hatari
on the Falcon (256 colours, VGA): EPlay playing a small album of its own
(tones made here, with tags and a cover drawn here: nobody's real music
or art), its Settings, and the mini player.

  python3 tests/hatari/docs_shots.py WORK [--update]
  python3 tests/hatari/docs_shots.py WORK --showcase [--update]   (make shots)

WORK holds the runs; --update copies the pictures to docs/ (player.png,
settings.png, mini.png; settings2.png and settings3.png, its other pages, are
not copied). make in tests/hatari first (LAUNCH.PRG), and make.

--showcase takes the README's picture as the guidelines' 1.5 asks: the
reference configuration (Falcon-4:256, TOS 4.04, NVDI), the whole 640 x 480
screen kept as a palette PNG of its exact colours, the window filling most of
it, the pointer in the corner, an album of twelve tracks playing with its
cover; all made here (docs/SHOWCASE.md says what is in it). It goes to
docs/showcase.png with --update. With it, docs/gallery.png: the library's
artists as a gallery of covers, from lib_test.py's stand-in Jellyfin with
twelve made-up artists, each with a cover drawn here.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(TOP, "common", "tools"))
import machines  # noqa: E402
from natfeats import natfeats  # noqa: E402

SPEC = "Falcon:256"
ALBUM = "Signals"
ARTIST = "Test Card"
TRACKS = [("Carrier Wave", 440, 554), ("Night Shift", 392, 494), ("Long Wave", 330, 415),
          ("Harmonics", 523, 659), ("Last Light", 294, 370)]


def cover(path):
    """a 300 x 300 cover drawn here: bands of colour and three rings"""
    from PIL import Image, ImageDraw
    im = Image.new("RGB", (300, 300))
    d = ImageDraw.Draw(im)
    for y in range(300):
        t = y / 299
        d.line([(0, y), (299, y)], fill=(int(20 + 40 * t), int(30 + 90 * t), int(90 + 120 * t)))
    for r, c in ((120, (240, 170, 60)), (80, (230, 90, 70)), (40, (250, 230, 200))):
        d.ellipse([150 - r, 160 - r, 150 + r, 160 + r], outline=c, width=10)
    im.save(path, "JPEG", quality=85)


# the showcase's album: names made up for the picture
SHOW_ALBUM = "Northbound"
SHOW_ARTIST = "Lumen Drift"
SHOW_TRACKS = [("Aurora Line", 440, 554), ("Glass Harbour", 392, 494), ("Night Ferry", 330, 415),
               ("Polar Static", 523, 659), ("Copper Sky", 294, 370), ("Slow Orbit", 349, 440),
               ("Lantern Coast", 262, 330), ("Far Relay", 466, 587), ("First Light", 311, 392),
               ("Salt Wind", 370, 466), ("Tidal Clock", 415, 523), ("Quiet Signal", 277, 349)]
SHOW_SECS = [262, 225, 301, 198, 247, 334, 213, 276, 189, 241, 290, 207]	# (an album's lengths)


def show_cover(path):
    """a 300 x 300 cover drawn here for the showcase: a dusk sky, a sun cut
    by bands, a ridge and a lit grid below it"""
    from PIL import Image, ImageDraw
    im = Image.new("RGB", (300, 300))
    d = ImageDraw.Draw(im)
    for y in range(190):
        t = y / 189
        d.line([(0, y), (299, y)], fill=(int(30 + 200 * t), int(20 + 60 * t), int(90 - 20 * t)))
    for y in range(190, 300):
        d.line([(0, y), (299, y)], fill=(18, 10, 40))
    for r in range(70, 0, -1):			# the sun, warmer to its middle
        t = r / 70
        d.ellipse([150 - r, 170 - r, 150 + r, 170 + r], fill=(255, int(220 - 120 * t), int(90 - 60 * t)))
    for k, y in enumerate((140, 152, 163, 173, 182)):	# its bands
        d.rectangle([60, y, 240, y + 2 + k], fill=(int(30 + 200 * y / 189), int(20 + 60 * y / 189), 70))
    d.polygon([(0, 190), (40, 165), (85, 182), (130, 150), (175, 178), (220, 158), (265, 176), (299, 168),
               (299, 192), (0, 192)], fill=(40, 16, 60))
    for x in range(-300, 600, 30):		# the grid: lines to the horizon
        d.line([(150, 192), (x, 299)], fill=(240, 120, 200), width=1)
    y, gap = 196, 3
    while y < 300:
        d.line([(0, y), (299, y)], fill=(240, 120, 200), width=1)
        gap += 3
        y += gap
    im.save(path, "JPEG", quality=90)


def make_album(w, hd, showcase=False):
    jpg = os.path.join(w, "cover.jpg")
    (show_cover if showcase else cover)(jpg)
    names = []
    album, artist, tracks = (SHOW_ALBUM, SHOW_ARTIST, SHOW_TRACKS) if showcase else (ALBUM, ARTIST, TRACKS)
    for i, (title, f1, f2) in enumerate(tracks):
        wav = os.path.join(w, "t%d.wav" % i)
        secs = SHOW_SECS[i] if showcase else 40
        subprocess.run(["sox", "-n", "-r", "44100", "-c", "2", "-b", "16", wav, "synth", str(secs), "sine", str(f1),
                        "sine", str(f2), "remix", "1", "2", "gain", "-9"], check=True)
        name = "%02d.MP3" % (i + 1)
        subprocess.run(["lame", "--quiet", "-b", "128" if showcase else "192", "--tt", title, "--ta", artist, "--tl", album,
                        "--tn", str(i + 1), "--ti", jpg, wav, os.path.join(hd, name)], check=True)
        names.append("C:\\" + name)
    return " ".join(names)


def wait_line(log, pred, secs):
    end = time.time() + secs
    while time.time() < end:
        for line in open(log, errors="replace"):
            if pred(line):
                return line.strip()
        time.sleep(0.2)
    return None


def cmd(fifo, *a):
    for _ in range(300):
        if os.path.exists(fifo):
            break
        time.sleep(0.1)
    with open(fifo, "w") as fh:
        fh.write(" ".join(a) + "\n")
    time.sleep(0.05)


def shot(fifo, shots, n_before):
    cmd(fifo, "hatari-shortcut", "screenshot")
    for _ in range(50):
        names = sorted(os.listdir(shots))
        if len(names) > n_before:
            time.sleep(0.5)
            return os.path.join(shots, names[-1])
        time.sleep(0.1)
    raise RuntimeError("no screenshot")


def crop(path, out):
    """the picture without the desk around it: the desk is a green and
    white dither, so a pixel is the desk's when it is green, or white with
    a green one beside it; what is left in pieces of more than 2,000
    pixels (not the mouse pointer) gives the box, below the menu bar"""
    from PIL import Image
    im = Image.open(path).convert("RGB")
    w, h = im.size
    px = im.load()
    green, white = (0, 255, 0), (255, 255, 255)
    top = 20 * h // 480

    def desk(x, y):
        c = px[x, y]
        if c == green:
            return True
        return c == white and ((x > 0 and px[x - 1, y] == green) or (x + 1 < w and px[x + 1, y] == green))
    mask = [[y >= top and not desk(x, y) for x in range(w)] for y in range(h)]
    seen = [[False] * w for _ in range(h)]
    box = None
    for y0 in range(top, h):
        for x0 in range(w):
            if not mask[y0][x0] or seen[y0][x0]:
                continue
            stack, part = [(x0, y0)], []
            seen[y0][x0] = True
            while stack:
                x, y = stack.pop()
                part.append((x, y))
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < w and top <= ny < h and mask[ny][nx] and not seen[ny][nx]:
                        seen[ny][nx] = True
                        stack.append((nx, ny))
            if len(part) > 2000:
                xs = [p_[0] for p_ in part]
                ys = [p_[1] for p_ in part]
                b = (min(xs), min(ys), max(xs) + 1, max(ys) + 1)
                box = b if not box else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    im.crop(box).save(out)


def run(work, mini):
    w = os.path.join(work, "mini" if mini else "player")
    shutil.rmtree(w, ignore_errors=True)
    hd = os.path.join(w, "hd")
    os.makedirs(hd)
    shutil.copy(os.path.join(TOP, "binary", "eplay.prg"), hd)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), hd)
    with open(os.path.join(hd, "TAIL.TXT"), "w") as fh:
        fh.write(make_album(w, hd) + "\r\n")
    with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
        fh.write("VOLUME=12\r\n\r\n" + ("MINI=1\r\n\r\n" if mini else "") +
                 "GATE=192.168.1.20\r\n\r\nGATEPORT=8580\r\n\r\n" +
                 "WINDOW=87,89,472,251\r\n\r\n")	# (the pictures' size: a first start takes the desk's height)
    natfeats(hd)		# (EPlay's console lines: NATFEATS=1, the rigs' alone)
    m = machines.Machine(SPEC, hd)
    fifo, shots, log = os.path.join(w, "cmd.fifo"), os.path.join(w, "shots"), os.path.join(w, "hatari.log")
    os.makedirs(shots)
    args = ["hatari"] + m.args() + ["--sound", "48000", "--fast-boot", "yes", "--natfeats", "yes", "--cmd-fifo", fifo,
                                    "--screenshot-dir", shots, "--log-level", "warn", "--statusbar", "no",
                                    "--auto", "C:\\LAUNCH.PRG"]
    p = subprocess.Popen(args, env=m.env(), stdout=open(log, "w"), stderr=subprocess.STDOUT)
    out = {}
    try:
        if not wait_line(log, lambda l: l.startswith("EPLAY playing"), 120):
            raise RuntimeError("nothing played: see " + log)
        wait_line(log, lambda l: "album art" in l and "shown" in l, 60)
        time.sleep(8)
        if mini:
            out["mini.png"] = shot(fifo, shots, 0)
        else:
            out["player.png"] = shot(fifo, shots, 0)
            cmd(fifo, "hatari-event", "keydown", "0x1d")    # ^, : Settings
            cmd(fifo, "hatari-event", "keypress", "0x33")
            cmd(fifo, "hatari-event", "keyup", "0x1d")
            time.sleep(3)
            out["settings.png"] = shot(fifo, shots, 1)
            # its next pages (Library, Files): Down in the list of pages,
            # where the dialog opens on a page without a text field
            for k, name in enumerate(("settings2.png", "settings3.png")):
                cmd(fifo, "hatari-event", "keypress", "0x50")
                time.sleep(2)
                out[name] = shot(fifo, shots, 2 + k)
            cmd(fifo, "hatari-event", "keypress", "0x61")   # Undo: Cancel
            time.sleep(1)
    finally:
        p.kill()
        p.wait()
    return out


def palette_png(path, out):
    """the screen as a palette PNG of its exact colours (256 at most on
    this screen: none merged, as a quantizer could)"""
    from PIL import Image
    im = Image.open(path).convert("RGB")
    cols = im.getcolors(256)
    if cols is None:
        raise RuntimeError("%s: more than 256 colours" % path)
    index = {c: i for i, (_, c) in enumerate(cols)}
    pal = [v for _, c in cols for v in c]
    p = Image.new("P", im.size)
    p.putpalette(pal + [0] * (768 - len(pal)))
    p.putdata([index[im.getpixel((x, y))] for y in range(im.size[1]) for x in range(im.size[0])])
    if p.size != (640, 480):
        raise RuntimeError("%s: %dx%d, not 640 x 480" % (path, p.size[0], p.size[1]))
    p.save(out, optimize=True)


# the gallery's artists: names made up for the picture, each with its cover's colours
GALLERY = [("Lumen Drift", (230, 120, 60), (40, 30, 90)), ("Harbour Lights", (60, 170, 220), (20, 40, 70)),
           ("The Quiet Orbit", (240, 200, 80), (90, 30, 60)), ("Copper Fields", (200, 110, 50), (30, 60, 40)),
           ("Night Ferry", (90, 90, 230), (10, 10, 40)), ("Salt & Static", (230, 230, 220), (70, 70, 80)),
           ("Polar Line", (150, 220, 240), (30, 60, 110)), ("Glass Coast", (90, 210, 170), (20, 50, 60)),
           ("Far Relay", (240, 90, 120), (40, 20, 50)), ("Slow Signal", (170, 120, 230), (30, 20, 60)),
           ("Lantern Bay", (250, 170, 60), (60, 30, 20)), ("Tidal Clock", (80, 200, 120), (20, 40, 30))]


def gallery_cover(k, fg, bg, px=300):
    """artist k's cover, drawn here at 300 x 300: a gradient and a few shapes
    of its own, seeded by k; sent at px x px and quality 85, as a Jellyfin
    server scales a picture to the maxWidth and quality EPlay asks for"""
    from PIL import Image, ImageDraw
    import io
    import random
    rnd = random.Random(100 + k)
    im = Image.new("RGB", (300, 300))
    d = ImageDraw.Draw(im)
    for y in range(300):
        t = y / 299
        d.line([(0, y), (299, y)], fill=tuple(int(bg[i] + (fg[i] - bg[i]) * t * 0.6) for i in range(3)))
    style = k % 4
    if style == 0:		# rings
        for r in range(130, 10, -24):
            d.ellipse([150 - r, 150 - r, 150 + r, 150 + r], outline=fg, width=8)
    elif style == 1:	# a sun over water
        d.ellipse([90, 60, 210, 180], fill=fg)
        for y in range(190, 300, 12):
            d.line([(0, y), (299, y)], fill=bg, width=5)
    elif style == 2:	# stripes
        for x in range(-300, 300, 36):
            d.polygon([(x, 300), (x + 18, 300), (x + 318, 0), (x + 300, 0)], fill=fg)
    else:			# squares
        for _ in range(9):
            a, b, z = rnd.randrange(0, 220), rnd.randrange(0, 220), rnd.randrange(40, 110)
            d.rectangle([a, b, a + z, b + z], outline=fg, width=6)
    if px < 300:
        im = im.resize((px, px), Image.LANCZOS)
    out = io.BytesIO()
    im.save(out, "JPEG", quality=85)
    return out.getvalue()


def gallery(work):
    """docs/gallery.png: the library's artists as a gallery of covers, on the
    reference configuration, the library's window filling most of the screen"""
    import socket
    import lib_test
    covers = {"ac%030d" % k if k else lib_test.ARTIST: (k, fg, bg)
              for k, (_, fg, bg) in enumerate(GALLERY)}

    class Stand(lib_test.Jellyfin):
        """lib_test's stand-in with the made-up artists and a cover each"""
        def answer(self, path, head):
            if path.startswith("/Artists/AlbumArtists") and ('Token="%s"' % lib_test.KEY) in head:
                items = [self.item("MusicArtist", lib_test.ARTIST if k == 0 else "ac%030d" % k, name)
                         for k, (name, _, _) in enumerate(GALLERY)]
                return 200, "application/json", json.dumps({"Items": items, "TotalRecordCount": len(items),
                                                            "StartIndex": 0}).encode()
            return super().answer(path, head)

        def serve(self, c):
            head = c.recv(4096, socket.MSG_PEEK).decode(errors="replace")
            m = re.search(r"/Items/([0-9a-f]+)/Images/Primary", head.split("\r\n")[0])
            if m and m.group(1) in covers:
                while b"\r\n\r\n" not in c.recv(4096):
                    pass
                self.log.append(head.split("\r\n")[0])
                px = re.search(r"maxWidth=(\d+)", head.split("\r\n")[0])
                body = gallery_cover(*covers[m.group(1)], px=int(px.group(1)) if px else 300)
                c.sendall(b"HTTP/1.0 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n"
                          b"Connection: close\r\n\r\n" % len(body) + body)
                c.close()
                return
            super().serve(c)

    w = os.path.join(work, "gallery")
    shutil.rmtree(w, ignore_errors=True)
    hd = os.path.join(w, "hd")
    os.makedirs(hd)
    shutil.copy(os.path.join(TOP, "binary", "eplay.prg"), hd)
    shutil.copy(os.path.join(TOP, "binary", "library.ovl"), hd)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), hd)
    jf = Stand(b"")
    jf.pictures = True
    jf.jpeg = b"x"		# (pictures on; each answered by serve above)
    jf.start()
    with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
        fh.write("LIBRARY=1\r\nLIBSERVER=http://127.0.0.1:%d\r\nLIBUSER=listener\r\nLIBUID=%s\r\nLIBKEY=%s\r\n"
                 "LIBDEVICE=atari-rig\r\nLIBKBPS=192\r\nWINDOW=120,80,400,300\r\nLIBVIEW=1\r\n"
                 "LIBWINDOW=%s,0\r\n\r\n" % (jf.port, lib_test.UID, lib_test.KEY,
                                              os.environ.get("GALLERY_WINDOW", "8,40,624,372")))
    with open(os.path.join(hd, "TAIL.TXT"), "w") as fh:
        fh.write("\r\n")
    natfeats(hd)
    m = machines.Machine(machines.ERZ_MACHINE, hd)
    print(m.describe())
    net = m.network(40000)
    disp = ":%d" % (60 + (os.getpid() + 7) % 30)
    x = machines.xvfb(disp)
    env = m.env(dict(os.environ, DISPLAY=disp, SDL_VIDEODRIVER="x11"))
    fifo, shots, log = os.path.join(w, "cmd.fifo"), os.path.join(w, "shots"), os.path.join(w, "hatari.log")
    os.makedirs(shots)
    args = ["hatari"] + m.args() + net + ["--sound", "48000", "--fast-boot", "yes", "--natfeats", "yes",
                                          "--cmd-fifo", fifo, "--screenshot-dir", shots, "--log-level", "warn",
                                          "--statusbar", "no", "--zoom", "1", "--auto", "C:\\LAUNCH.PRG"]
    p = subprocess.Popen(args, env=env, stdout=open(log, "w"), stderr=subprocess.STDOUT)

    def xdo(*a):
        return subprocess.run(["xdotool", *a], env=env, capture_output=True, text=True).stdout
    try:
        if not wait_line(log, lambda l: l.startswith("EPLAY window"), 180):
            raise RuntimeError("EPlay's window never came: see " + log)
        time.sleep(4)
        win = ""
        for _ in range(50):
            win = (xdo("search", "--name", "Hatari") or xdo("search", "--class", "hatari")).split()
            if win:
                break
            time.sleep(0.2)
        if not win:
            raise RuntimeError("no Hatari window on " + disp)
        xdo("windowfocus", win[0])		# File > Library... by its keys, as lib_test's gallery
        xdo("keydown", "shift")
        xdo("keydown", "ctrl")
        time.sleep(0.3)
        xdo("key", "--delay", "120", "l")
        time.sleep(0.3)
        xdo("keyup", "ctrl")
        xdo("keyup", "shift")
        for _ in range(240):	# (the tiles' pictures, one a turn)
            if len([r for r in jf.log if "/Images/Primary" in r]) >= len(GALLERY):
                break
            time.sleep(0.5)
        g = dict(l.split("=") for l in xdo("getwindowgeometry", "--shell", win[0]).split())
        for f in (0.5, 0.7, 0.85, 0.95, 1.0, 1.0):	# (Hatari follows the pointer in steps)
            xdo("mousemove", str(int(g["X"]) + int((int(g["WIDTH"]) - 2) * f)),
                str(int(g["Y"]) + int((int(g["HEIGHT"]) - 2) * f)))
            time.sleep(0.4)
        time.sleep(8)
        raw = shot(fifo, shots, 0)
    finally:
        p.kill()
        p.wait()
        machines.xvfb_stop(x)
        jf.stop()
    out = os.path.join(work, "gallery.png")
    palette_png(raw, out)
    return out


def showcase(work):
    """the README's picture (guidelines 1.5): the reference configuration,
    an album playing with its cover, the window filling most of the screen"""
    w = os.path.join(work, "showcase")
    shutil.rmtree(w, ignore_errors=True)
    hd = os.path.join(w, "hd")
    os.makedirs(hd)
    shutil.copy(os.path.join(TOP, "binary", "eplay.prg"), hd)
    shutil.copy(os.path.join(HERE, "build", "LAUNCH.PRG"), hd)
    with open(os.path.join(hd, "TAIL.TXT"), "w") as fh:
        fh.write(make_album(w, hd, True) + "\r\n")
    with open(os.path.join(hd, "eplay.inf"), "w", newline="") as fh:
        fh.write("VOLUME=12\r\n\r\nWINDOW=%s\r\n\r\n" % os.environ.get("SHOWCASE_WINDOW", "83,48,474,396"))
    natfeats(hd)
    env0 = machines.nvdi_here() and machines.erz_env() or dict(os.environ)
    if not env0.get("AERA_WITH_NVDI"):
        sys.exit("docs_shots.py --showcase: the reference configuration needs NVDI (and TOS 4.04) here")
    os.environ.update(env0)
    m = machines.Machine(machines.ERZ_MACHINE, hd)
    print(m.describe())
    disp = ":%d" % (60 + os.getpid() % 30)
    x = machines.xvfb(disp)
    env = m.env(dict(os.environ, DISPLAY=disp, SDL_VIDEODRIVER="x11"))
    fifo, shots, log = os.path.join(w, "cmd.fifo"), os.path.join(w, "shots"), os.path.join(w, "hatari.log")
    os.makedirs(shots)
    args = ["hatari"] + m.args() + ["--sound", "48000", "--fast-boot", "yes", "--natfeats", "yes", "--cmd-fifo", fifo,
                                    "--screenshot-dir", shots, "--log-level", "warn", "--statusbar", "no",
                                    "--zoom", "1", "--auto", "C:\\LAUNCH.PRG"]
    p = subprocess.Popen(args, env=env, stdout=open(log, "w"), stderr=subprocess.STDOUT)

    def xdo(*a):
        return subprocess.run(["xdotool", *a], env=env, capture_output=True, text=True).stdout
    try:
        if not wait_line(log, lambda l: l.startswith("EPLAY playing"), 180):
            raise RuntimeError("nothing played: see " + log)
        wait_line(log, lambda l: "album art" in l and "shown" in l, 60)
        win = ""
        for _ in range(50):
            win = (xdo("search", "--name", "Hatari") or xdo("search", "--class", "hatari")).split()
            if win:
                break
            time.sleep(0.2)
        if win:		# the pointer to the screen's bottom right, off the window
            g = dict(l.split("=") for l in xdo("getwindowgeometry", "--shell", win[0]).split())
            xdo("mousemove", str(int(g["X"]) + int(g["WIDTH"]) - 2), str(int(g["Y"]) + int(g["HEIGHT"]) - 2))
        time.sleep(25)	# (every row's tags read, the cover drawn)
        raw = shot(fifo, shots, 0)
    finally:
        p.kill()
        p.wait()
        machines.xvfb_stop(x)
    out = os.path.join(work, "showcase.png")
    palette_png(raw, out)
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    work = os.path.abspath(sys.argv[1])
    if "--showcase" in sys.argv:
        for name, take in (("showcase.png", showcase), ("gallery.png", gallery)):
            if "--only" in sys.argv and name not in sys.argv:
                continue
            out = take(work)
            print("%s: %s" % (name, out))
            if "--update" in sys.argv:
                shutil.copy(out, os.path.join(TOP, "docs", name))
        return
    got = {}
    got.update(run(work, False))
    got.update(run(work, True))
    for name, path in got.items():
        dst = os.path.join(work, name)
        crop(path, dst)
        print("%s: %s" % (name, dst))
        if "--update" in sys.argv and name in ("player.png", "settings.png", "mini.png"):
            shutil.copy(dst, os.path.join(TOP, "docs", name))


if __name__ == "__main__":
    main()
