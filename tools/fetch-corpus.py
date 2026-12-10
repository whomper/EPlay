#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""fetch-corpus.py - EPlay's real-world cases (guidelines 1.7) into build/corpus

  python3 tools/fetch-corpus.py [DIR]        (make corpus; DIR build/corpus)

Fetches freely redistributable recordings from archive.org (Musopen's CC0
Chopin, a LibriVox story in the public domain), checks each one's SHA-1
against the list below, and makes from them the cases a user meets that no
archive offers as such: WAV and AIFF from a CD, a 48 kHz 24-bit WAV from a
studio, and the playlists. Nothing here is committed (build/ is ignored);
docs/CORPUS.md says what each case exercises. A file already there with the
right SHA-1 is kept, so a second run fetches nothing.
"""
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.parse
import urllib.request

TOP = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
CHOPIN = "https://archive.org/download/musopen-chopin/"
STORY = "https://archive.org/download/shortstorycollection065_1701_librivox/"

# name here, where it comes from, its SHA-1 there (archive.org's own)
FETCH = [
    ("fugue.mp3", CHOPIN + "Fugue in A minor B. 144.mp3", "05a1ceaae925c6ea37833d58643b91d173bdc4af"),
    ("ballade1.mp3", CHOPIN + "Ballade no. 1 - Op. 23.mp3", "333796deeba785f7a31125fc1312cd7017fa1b6b"),
    ("nocturne.mp3", CHOPIN + "Nocturne Op. 9 no. 2 in E flat major.mp3", "c23ff410ae9c6af39a958d6fb35abf95e3e9bb6e"),
    ("mazurka.mp3", CHOPIN + "Mazurka Op. 24 no. 2 in C major.mp3", "b975f3f94804c37e0fd4e85d5eeea2df8f28e9fc"),
    ("canon.mp3", CHOPIN + "Canon in F minor.mp3", "f209311ffbc45de5903999f270cd5248a23bfbe0"),
    ("story64.mp3", STORY + "shortstory065_battleofsempach_01_64kb.mp3", "a502c494730137aac188737563b29634e11cc772"),
]


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as fh:
        for b in iter(lambda: fh.read(1 << 16), b""):
            h.update(b)
    return h.hexdigest()


def fetch(d, name, url, want):
    path = os.path.join(d, name)
    if os.path.exists(path) and sha1(path) == want:
        return path
    parts = urllib.parse.urlsplit(url)
    url = urllib.parse.urlunsplit(parts._replace(path=urllib.parse.quote(parts.path)))
    tmp = path + ".part"
    req = urllib.request.Request(url, headers={"User-Agent": "eplay-corpus"})
    with urllib.request.urlopen(req, timeout=120) as r, open(tmp, "wb") as fh:
        shutil.copyfileobj(r, fh)
    got = sha1(tmp)
    if got != want:
        os.remove(tmp)
        sys.exit("fetch-corpus: %s: SHA-1 %s, not %s" % (url, got, want))
    os.replace(tmp, path)
    print("fetched %s" % name)
    return path


def run(*a):
    subprocess.run(a, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def made(d):
    """the cases made from the fetched ones (each only when missing)"""
    out = lambda n: os.path.join(d, n)	# noqa: E731
    if not os.path.exists(out("fugue.wav")):	# a CD's: 44.1 kHz, 16 bits, stereo
        run("lame", "--quiet", "--decode", out("fugue.mp3"), out("fugue48.tmp.wav"))
        run("sox", out("fugue48.tmp.wav"), "-b", "16", out("fugue.wav"), "rate", "-v", "44100")
        os.remove(out("fugue48.tmp.wav"))
    if not os.path.exists(out("fugue.aif")):	# the same as AIFF, a Mac's CD rip
        run("sox", out("fugue.wav"), out("fugue.aif"))
    if not os.path.exists(out("fugue24.wav")):	# a studio's: 48 kHz, 24 bits
        run("lame", "--quiet", "--decode", out("fugue.mp3"), out("fugue48.tmp.wav"))
        run("sox", out("fugue48.tmp.wav"), "-b", "24", out("fugue24.wav"))
        os.remove(out("fugue48.tmp.wav"))
    with open(out("chopin.m3u"), "w", newline="") as fh:	# an album's playlist, as a player writes it
        fh.write("#EXTM3U\r\n")
        for n, secs, t in (("nocturne.mp3", 276, "Nocturne Op. 9 no. 2"), ("mazurka.mp3", 132, "Mazurka Op. 24 no. 2"),
                           ("fugue.mp3", 160, "Fugue in A minor"), ("canon.mp3", 43, "Canon in F minor"),
                           ("ballade1.mp3", 613, "Ballade no. 1")):
            fh.write("#EXTINF:%d,Chopin - %s\r\n%s\r\n" % (secs, t, n))
    with open(out("mixed.pls"), "w", newline="") as fh:	# a PLS of music, a WAV and the story
        items = ["fugue.mp3", "fugue.wav", "fugue.aif", "story64.mp3"]
        fh.write("[playlist]\r\n")
        for i, n in enumerate(items, 1):
            fh.write("File%d=%s\r\n" % (i, n))
        fh.write("NumberOfEntries=%d\r\nVersion=2\r\n" % len(items))


def main():
    d = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(TOP, "build", "corpus"))
    os.makedirs(d, exist_ok=True)
    for name, url, want in FETCH:
        fetch(d, name, url, want)
    made(d)
    print("corpus: %s" % d)


if __name__ == "__main__":
    main()
