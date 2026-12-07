NETTEST 3: the network measured through STinG and its driver
============================================================

What it tells: how fast the Atari moves data to and from the Pi through
STinG and whichever driver STinG has loaded for the card. It runs the
same measurements as NETTEST 2, but through STinG: ping, UDP both ways,
echo, and TCP both ways. Run it once with ENEC.STX and once with
AERANEC.STX to compare the two drivers on your machine.

The zip also holds NETTEST 2 (nettest.tos). It measures the card without
STinG, and its figures are the ceiling any driver could reach.

On the Pi
  Copy netbench.py to the Pi (or download nettest.zip there with curl
  and unzip it) and run it in a terminal:
      python3 netbench.py
  It needs nothing installed and no root. It listens on port 8799, UDP
  and TCP, until you press Ctrl+C, and prints what it sees. NETTEST 3
  needs this netbench.py (version 3). NETTEST 2 works with it too.

On the Atari: NETTEST 3, through STinG
  1. Boot with STinG as usual, with the driver you want to measure in the
     STING folder:
       - ENEC.STX: the driver you had;
       - AERANEC.STX: rename ENEC.STX to ENEC.STY, copy aeranec.stx in
         (from the aeranec-2 release), and reboot.
     Keep STinG's settings (MSS, receive window, Delay) the same for both
     runs, so that only the driver differs.
  2. Copy nettest3.ttp into a folder of its own and run it from the
     desktop. Type the Pi's address (such as 192.168.1.10) when the
     desktop asks for parameters, or press Return and type it when
     NETTEST3 asks. It is kept in NETTEST.INF beside the program.
  3. It takes about two minutes. Press a key at the end.
  4. NETTEST.LOG is left beside the program. Rename it (ENEC.LOG,
     AERANEC.LOG) before the next run, which writes a new NETTEST.LOG.
  NETTEST 3 changes none of STinG's settings. Its first lines name the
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
