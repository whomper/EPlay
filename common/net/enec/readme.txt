AERANEC.STX: a faster STinG driver for the EtherNEC and the NetUSBee
=====================================================================

What it is: a STinG port driver for the RTL8019AS on the cartridge port
(an EtherNEC, or a NetUSBee's network side), written in 68000 assembly,
for every ST, STE, TT and Falcon. It replaces ENEC.STX and behaves the
same to STinG: the same port, "EtherNet", the same settings in STinG's
Ports dialog, the same ARP. What it does faster:
  - it sends everything STinG has queued at each poll (ENEC.STX sends one
    datagram a poll), while the poll has had less than 10 ms;
  - on a TT or Falcon it takes frames off the card 200 times a second,
    between STinG's polls too, into a queue of 16 KB, so the card's ring
    (four full frames) doesn't overflow while STinG waits; on an ST each
    poll empties the ring straight into STinG's datagrams; reading four
    bytes an instruction;
  - small frames (acknowledgements, ARP) have a transmit buffer of their
    own on the card, so they are written while a big frame goes out;
  - on a 68030 the data cache is off only while the card is touched.

What aeranec-3 (driver 01.02) changes
  - The card's receive ring holds four full frames. At 300 KB/s and more
    it filled between two of STinG's polls (Delay 10: 10 ms apart), and
    the frames that didn't fit were lost; TCP from the other machine,
    with three segments or more in flight, slowed to a crawl. The driver
    now also takes frames off the card from the 200 Hz system timer, every
    5 ms, into a queue in memory, and STinG's poll hands them on. The
    timer's work runs with the keyboard's and MIDI's interrupts let
    through, and never calls STinG. On a TT or Falcon (a 68020 or better)
    only, where it takes 16 KB more memory: on an 8 MHz ST the extra copy
    cost more than it saved, so an ST works as with aeranec-2.
  - NETTEST 3 shows how many frames the timer took ("AERANEC's timer").

What aeranec-2 (driver 01.01) fixes
  - When more came in than the machine could take, the card's receive ring
    overflowed and aeranec-1 started the card again, throwing away every
    frame in the ring. It now recovers as National's datasheet says (stop,
    2 ms, loopback, start, the ring read, then out of loopback), keeping
    what the ring holds and sending again a frame the stop cut off. On a
    Falcon or TT one frame is taken before the card is let out of loopback,
    on an ST the whole ring.
  - Frames whose status also carried the multicast or deferral bit were
    taken for a lost ring and the ring was started again.
  - A frame dropped because STinG had no memory for it was counted as a
    length error; it is counted as a drop now.
  - On an ST the driver no longer reads the clock in every poll, and a poll
    with nothing to send returns at once: the time is the program's.

Install
  1. In the STING folder (usually C:\STING), rename ENEC.STX to ENEC.STY.
     STinG loads only files ending .STX, so it stays there, unused.
  2. Copy aeranec.stx into the STING folder.
  3. Reboot. The port is still called EtherNet: its address, mask and
     other settings in STinG's CPX stay as they were.
  If your STING folder has ENEC3.STX rather than ENEC.STX, rename that one
  to ENEC3.STY instead: only one driver may answer for the card.

STinG's settings with AERANEC
  Measured on an emulated 8 MHz ST and a stock Falcon with the card at
  full speed, each setting changed alone (only the Receive Window
  gained, so it is the whole change). The same on both machines:
    STinG CPX, Delay:                                10 (its least)
    STinG Protocols CPX, TCP, MSS:                   1460
    STinG Protocols CPX, TCP, Receive Window:        4380
    STinG Protocols CPX, TCP, Initial RTT and TTL:   leave as they are
  A Receive Window of 4380 brought a Falcon 213 KB/s in by TCP (191 with
  5840, 142 with 2920) and an ST 71 (69); 8760 and more had frames sent
  again. A Delay of 20 halves the echo and loses UDP on a Falcon. An MSS
  of 536 halves TCP both ways.
  Don't set the MSS to 512 or 1024: TCP.STX 01.35 adds the MSS to a
  16-bit congestion window, which then comes round to exactly 0 after
  some 60 acknowledgements on a link that loses nothing, and STinG stops
  for good (any driver; a link that loses a frame early hides it).
  1460 and 536 don't come round to 0.

Going back
  Delete AERANEC.STX (or rename it AERANEC.STY), rename ENEC.STY back to
  ENEC.STX, and reboot.

If it doesn't work
  If STinG says at boot that no EtherNEC or NetUSBee answers, the card
  wasn't found on the cartridge port. Send back what the screen says at
  boot, and whether ENEC.STX works on the same machine.

Licence: GPL-2.0-or-later. Copyright (C) 2026 AERA | Erez Yaary.
