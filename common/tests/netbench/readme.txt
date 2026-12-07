NETTEST 4: the network measured through STinG and its driver
============================================================

What it tells: how fast the Atari moves data to and from the Pi through
STinG and whichever driver STinG has loaded for the card. It runs the
same measurements as NETTEST 2, but through STinG: ping, UDP both ways,
echo, and TCP both ways. Run it once with ENEC.STX and once with
AERANEC.STX to compare the two drivers on your machine.

What NETTEST 4 adds to NETTEST 3
  - After each part, what the driver counted in that part alone: frames in
    and out, the card's overruns, frames dropped, AERANEC's timer's frames;
    with AERANEC 01.03 (aeranec-4) also the card's own counts (bad CRC,
    misaligned, missed, the collisions when sending) and its ring's size;
    with AERANEC 01.04 (aeranec-5) the card's duplex at the start, as the
    driver set it and as the card had it ("the card in half duplex
    (CONFIG3 $00, was $40)").
  - TCP from the Pi runs five times, not twice, each with its longest
    wait, the driver's counts in it, and what the Pi's Linux saw: how
    many segments it sent again, and its longest wait (netbench 4).
  - NETTEST 2 (nettest.tos) now also says how much memory the card's chip
    has ("the chip's memory: pages ...").

The zip also holds NETTEST 2 (nettest.tos). It measures the card without
STinG, and its figures are the ceiling any driver could reach.

On the Pi
  Copy netbench.py to the Pi (or download nettest.zip there with curl
  and unzip it) and run it in a terminal:
      python3 netbench.py
  It needs nothing installed and no root. It listens on port 8799, UDP
  and TCP, until you press Ctrl+C, and prints what it sees. NETTEST 4
  needs this netbench.py (version 4). NETTEST 2 and 3 work with it too.

On the Atari: NETTEST 4, through STinG
  1. Boot with STinG as usual, with the driver you want to measure in the
     STING folder:
       - ENEC.STX: the driver you had;
       - AERANEC.STX: rename ENEC.STX to ENEC.STY, copy aeranec.stx in
         (from the latest aeranec release), and reboot.
     Keep STinG's settings (MSS, receive window, Delay) the same for both
     runs, so that only the driver differs.
  2. Copy nettest4.ttp into a folder of its own and run it from the
     desktop. Type the Pi's address (such as 192.168.1.10) when the
     desktop asks for parameters, or press Return and type it when
     NETTEST4 asks. It is kept in NETTEST.INF beside the program.
  3. It takes about two minutes. Press a key at the end.
  4. NETTEST.LOG is left beside the program. Rename it (ENEC.LOG,
     AERANEC.LOG) before the next run, which writes a new NETTEST.LOG.
  NETTEST 4 changes none of STinG's settings. Its first lines name the
  driver STinG has (its version and author), and STinG's MSS, receive
  window and Delay.
  The settings that measured best with AERANEC, on an ST and a Falcon
  alike (aeranec-2's readme has the figures): STinG CPX, Delay 10; STinG
  Protocols CPX, TCP, MSS 1460 and Receive Window 4380. Never an MSS of
  512 or 1024: TCP.STX 01.35's congestion window then comes round to 0
  and STinG stops for good.

On the Atari: NETTEST 2, without STinG
  Boot without STinG (hold Control while booting, or move STING.PRG out
  of AUTO). Run nettest.tos and type this Atari's address and the Pi's.

Send back
  The two NETTEST.LOG files, one for each driver.
