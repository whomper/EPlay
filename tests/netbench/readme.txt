NETTEST 1: the NetUSBee measured without STinG
==============================================

What it tells: how fast the NetUSBee (or an EtherNEC) itself can move data
between the Atari and the Pi, with a small network stack of its own in
place of STinG. STinG's own figure (about 75 KB/s with EFTP) can then be
set against the card's ceiling.

On the Pi
  Copy netbench.py to the Pi and run it in a terminal:
      python3 netbench.py
  It needs nothing installed and no root. It listens on UDP port 8799 until
  you press Ctrl+C, and prints what it sees.

On the Atari
  1. Boot without STinG: hold Control while booting, or move STING.PRG out
     of AUTO. (NETTEST refuses to run while STinG is loaded: both would
     drive the card.)
  2. Copy nettest.tos anywhere and run it from the desktop.
  3. Type this Atari's address and the Pi's address (Return keeps the one
     shown). They are kept in NETTEST.INF beside the program.
  It takes about a minute: the card alone, 50 pings, the Atari sending, the
  Pi sending at rates from 50 to 1200 KB/s, and echo. Press a key at the
  end.

Send back
  NETTEST.LOG, which it leaves beside the program.
