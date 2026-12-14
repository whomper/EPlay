# EPlay: the design

EPlay plays MP3, WAV and AIFF files. It is a GEM program (no desk accessory) in the AERA family,
and follows the family's guidelines (AERA-Atari, `standards/ATARI-APP-GUIDELINES.md`).

Decided 31 Oct 2026:
- the name **EPlay**: `EPLAY.PRG`, `EPLAY.INF`, `EPLAY.HYP`, Desk menu entry `"  EPlay"`;
- **a program only**, no accessory (the AERA Orchestrator's advice: under plain TOS an accessory runs only while
  the program in front calls the AES, so any program holding the machine longer than the buffer
  would break the sound);
- **MP3 on the Falcon only** (its DSP decodes it); **WAV and AIFF on the Falcon, TT and STE**;
- **the DSP rule** (below) for the family;
- The owner's Falcon plays through a **SoundPool FDI** (S/PDIF, with its own 44.1 and 48 kHz clocks on the DSP
  port), set up at boot by its FDI program.

## Why other players break up, and what EPlay does instead

Players written for a stock Falcon break up on an accelerated one (the owner's DFB1: a 68030 at 50 MHz,
128 MB TT RAM) for reasons that have nothing to do with speed. EPlay avoids each one by design:

| Cause | EPlay |
|---|---|
| Words written to the DSP's host port without waiting for it, which a 16 MHz 68030 could never outrun and a 50 MHz one can | every word waits for the host port's flag (`HISR` TXDE / RXDF), as common's `dspec.c` does |
| Sound buffers in TT RAM, which the sound DMA can't read | the buffers the hardware plays are taken from ST RAM (`Mxalloc` mode 0) and checked; everything else is in TT RAM |
| The sound fed from the main loop, which stalls when GEM, a disk driver or another program holds the machine | the sound is fed by interrupts (the DMA's end-of-frame interrupt, or the DSP's own clocked output), from a buffer of seconds held in memory; GEM only refills that buffer |
| Small reads from the disk | the file is read in big pieces (32 KB, guidelines 6.5) well ahead of the music |
| The DSP left no headroom | MP3 decoding is measured on a stock Falcon's DSP before it is promised, with headroom kept for resampling |

## The sound path

### Falcon: WAV and AIFF (no DSP)

```
disk --32 KB reads--> file buffer (TT RAM) --convert, in GEM steps--> ring (ST RAM) --DMA--> matrix --> DAC / FDI
```

- The ring is about 2 s of 16-bit stereo (at 49170 Hz: 384 KB), taken once at start from ST RAM.
- The DMA plays the ring in a loop (`Setbuffer`, `Buffoper` with repeat).
- **As built in 0.1:** GEM's steps only read the file, in 32 KB pieces, into a queue in TT RAM
  where there is some (a third of the largest free block, 8 MB at most: on the reference Falcon minutes
  of music, on a stock Falcon about 7 s of CD sound). A tick from the MFP's Timer A
  (`atari/feed.c`, 250 a second for WAV and AIFF) converts from the queue into the ring, up to
  1024 frames a tick. So nothing the music needs waits for GEM: a menu held down, the file
  selector, a dialog or another program stop only the reading, and the queue lasts. The tick
  reads where the DMA is from its counter (`$FF8909`), two reads that agree, since a read as it
  moves on can be torn (Hatari counted a whole ring twice).
- Conversion: 8-bit to 16-bit, mono to stereo, AIFF is big-endian as the 68030 is, WAV is
  little-endian (bytes swapped), 24-bit is cut to 16 with dither. Done in the 68030's steps.
- The WAV and AIFF path needs the DSP only for a rate the clock hasn't (phase 2, below): then it
  goes through the DSP, resampled, if the DSP is free; else the DMA plays it at the nearest rate,
  as before.

### Falcon: MP3 (on the DSP)

```
disk --32 KB reads--> MP3 data (TT RAM) --host interrupt, as the DSP asks--> DSP: decode --> SSI --> matrix --> DAC / FDI
```

- The DSP decodes the whole frame: the bitstream and its Huffman codes, dequantising, stereo, the
  transform and the synthesis filter, as common's `jpeg.a56` decodes a JPEG's Huffman codes on the
  DSP. The 68030 does no decoding, so a stock Falcon plays as a DFB1 does.
- The decoded samples leave the DSP through its SSI port, clocked by the codec's clock, and the
  matrix takes them to the DAC, or to the FDI (`Devconnect`): no sound buffer in RAM, no DMA, the
  bus left alone. The DSP holds its own output queue (a frame or two) in its memory.
- The 68030 feeds the compressed bytes from memory by the DSP's host interrupt: at 320 kbit/s
  that is 40 KB/s, about 14,000 host-port words a second.
- Pause and stop unlock the DSP (the DSP rule).
- **As built in phase 2 (STREAM, command 12):** the DSP plays its own output. The ring is one
  frame in Y (`PCM` at `Y:$3000`, 2304 words, left and right in turn): two halves of a granule.
  The SSI's transmit is a fast interrupt (`movep y:(r7)+,x:TX`, `r7` modulo 2304, the SSI's
  alone). Before a granule's synthesis the decoder waits until the SSI is out of that half;
  a granule finished with the SSI already back in its half counts as late. The next frame's
  packet comes while it waits: from the moment the last granule's bits are read (PKT free), the
  DSP sets HF2, and the tick sends words whenever the host port has room, never waiting for it.
  After each frame the DSP sends a status word: granules late, and its time to spare (its
  waits' turns until 3 Dec 2026; since, the SSI's words played while it waited). EPLAY.LOG gives them, so a real Falcon says how the DSP keeps up.
  The SSI is put in step with the frame (TFS) before its interrupt is on, so left is left. No
  `rep` longer than a few µs is left in the decoder (they became `do` loops): the SSI's
  interrupt can't wait through one.
- **The feed, after the load, is the DSP's host interrupt** (level 6, vector 255 as IVR names it;
  `atari/hostirq.S`): the DSP writes a wake word ($800000) when it wants a packet, its status
  word after a frame, and while a packet goes the host port's room asks again (TREQ). The
  68030 waits a few µs for room while the DSP listens, else it leaves it to that interrupt;
  it makes the next packet only once the one going is in. No tick a thousand times a second:
  the tick took 20% of a stock Falcon's 68030 (7% making frames, 4% sending, 9% being a
  tick at all), the interrupt 15%. A handler leaves no word of the DSP's unread, else its
  request stays and comes again at once (Hatari hung so at a file's end, before this).
- **Hatari's DSP keeps the 68030's pace:** with the 68030 at 32 MHz (`Falcon`) the DSP had
  12,500 waits a frame to spare, at 16 MHz (`Falcon-4`) 3,720, on the same file. A real DSP
  runs at 32 MHz whatever the 68030 does, so `Falcon-4` is the measure of the DSP, and the
  32 MHz machine's DSP looks twice as fast as it is (0.1's "Hatari decodes faster").
- **As built in 0.1 (the team's choice, for one sound path):** the samples come back to the 68030
  through the host port (`PLAY`, command 11: each sample's top 16 bits) and go into the same ring
  as WAV's. The queue holds the MP3's bytes as they are; the tick (1000 a second here) makes a
  frame's packet (`mp3frame.c`) while the DSP decodes the one before, sends it as soon as the
  DSP's frame is read, and the DSP's program goes in a piece at a time from GEM's steps (21,500
  words). The cost: 98,000 host-port reads a second at 49.2 kHz, the 68030's largest share on a
  stock Falcon. The SSI path above takes it away (phase 2's proposal).

### The clocks: 44.1 kHz through the FDI, else resampled

The Falcon's own clock gives 49170, 32780 and 24585 Hz (and lower). Music is 44.1 or 48 kHz.
- **With an external clock on the DSP port (the FDI):** the matrix runs from it (`Devconnect`
  with the external clock, `Soundcmd` prescale): 44.1 or 48 kHz exactly, bit for bit to the S/PDIF
  output. EPlay finds the clock by starting the DMA on it with silence and timing it against the
  200 Hz timer: no clock, no movement. It leaves the FDI's own settings (made by its program at
  boot) as they are, and puts the matrix back as it found it when it quits.
- **Without one:** EPlay resamples to the Falcon's clock at or above the rate (49170 Hz for
  44.1 kHz). An MP3 on the DSP (phase 2, "Resampling on the DSP"); a WAV or AIFF on the DSP
  too where the host port carries it (mono to 25 kHz), else, for now, at the nearest rate
  ("WAV and AIFF through the DSP", below). Settings can name the output explicitly
  (`OUTPUT=auto|codec|external`).

### TT and STE: WAV and AIFF in 8 bits

Their DMA sound is 8-bit stereo at 50066, 25033, 12517 Hz (and 6258 on the STE).
- 44.1 kHz plays at 50066 Hz by a step through the source (nearest sample: no multiply), the
  high byte of each 16-bit sample, in a 68000 loop in assembly. 22.05 kHz plays at 25033 Hz.
- A separate 68000 build, `EPLAYST.PRG`, with the family's 68000 rules (`-fdisable-tree-bswap`,
  `-fno-store-merging`, `oddaccess.py`); `EPLAY.PRG` (68030) runs on the Falcon and TT, and
  `cpucheck.c` stops it on a 68000 with an alert that names `EPLAYST.PRG`.
- What the machine can play comes from the `_SND` cookie, not the CPU (a TT has a 68030 too):
  bit 3 the DSP (MP3), bit 2 the Falcon's 16-bit DMA and matrix; bit 1 8-bit DMA alone (TT, STE).
  Without the DSP, MP3 files show greyed in the playlist: "MP3 needs a Falcon's DSP."
- To decide when this is built (the guidelines' Speed): what 44.1 kHz stereo costs an 8 MHz STE
  from its disk, and so which rates it plays from a file and which from memory.
- **3 Nov 2026:** WAV and AIFF of 16 and 24 bits at 44.1 and 48 kHz should play well on the
  TT and the STE. Phase 6 as planned, after phases 3 to 5. The TT (68030, 32 MHz) converts to
  50,066 Hz with interpolation and a dither to 8 bits; the STE more simply (the nearest sample at
  50,066, or 25,033 Hz). **The plain ST is left out:** it has no DMA sound, and samples on its YM
  chip would be about 4 bits at 10 to 16 kHz, taking nearly all of the 68000.
- **7 Nov 2026 (phase 6's decisions):** MP3 files on a TT or STE are shown greyed in the
  list with "MP3 needs a Falcon's DSP"; ST low (320 x 200), too narrow for the 56-column window,
  gets a message and EPlay stops; the plain ST stays out.

**Phase 6a, the TT, as built (atari/snd.c):** `snd_init` takes the 8-bit DMA where `_SND` has bit 1
and not the matrix (bits 2 and 4): no Locksnd, no FDI, its registers at \$FF8900 set in supervisor
mode (\$FF8901 play and repeat, \$FF8903-07 the frame's start, \$FF890F-13 its end, \$FF8921 the
mode), kept and put back. The ring is half a second of 2-byte frames (left, right; 50 KB at 50,066
Hz) in ST RAM (Mxalloc, or Malloc where GEMDOS has no Mxalloc). play.c writes 16-bit frames at the
file's rate as on the Falcon, into a staging buffer that `snd_ptr` hands out; `snd_wrote` takes
them to the DMA's rate, the lowest of 50,066, 25,033 and 12,517 Hz at or above the file's (a TT's
DMA has no 6,258): on a 68020 or better interpolated (a 16.16 step, the frame before carried over)
and cut to 8 bits with the error carried to the next sample (first-order noise shaping); on a
68000 the nearest sample. `snd_played` and `snd_written` give the file's frames, so play.c's time
and end are as they were. The volume is the samples' own (play.c's gain, as through the FDI). The
window says "DMA 8 bits 50.0 kHz (from 44.1 kHz)"; Settings has Auto alone (no FDI, no DSP).
MP3s are marked in the list as they are added (by their names, before their tags are read), drawn
dim, and passed over by Next, Previous and a file's end; files given or added with none playable
say "MP3 needs a Falcon's DSP." ST low is common's `screen_check` (the family's message, then
quit). `play_test` on Hatari's TT: the 20 cases, the MP3 ones refused in those words, the list and
the playlist playing A and C with B.MP3 passed over, the mini player with a WAV.

**Phase 6b, the STE, as built:** `EPLAYST.PRG`, the same sources for the 68000 (`make st`, in
build/st; `-fdisable-tree-bswap -fno-store-merging`, then `oddaccess.py`), the 68030's EPLAY.PRG
saying on a 68000 "This EPlay is for the Falcon and the TT. On an STE: EPLAYST.PRG." libgcc here is
68020 code, and common's tos.c gives the 68000 its 32-bit multiply and divide but nothing for 64
bits, so the 8-bit DMA's sums are 32-bit (the step 16.16 by its whole and its rest; the DMA's frames
as the file's by a ratio of 12 fraction bits on a ring's count at most; `snd_written` the file's
frames counted): EPLAYST.PRG met an illegal instruction in `__udivdi3` the first time. Only the
MP3's and the Falcon's paths, which never run on an STE, still divide in 64 bits. The 68000 takes
the file's bytes straight to the ring (`snd_put8_raw`): for 8 bits out a sample's top byte is all
there is, so no 16-bit pass and no staging; the nearest frame, a 16-bit fraction a frame out whose
carry steps the file on, in an assembly loop of two byte moves (about 78 cycles a frame: the C's
150 had the tick at 78 % of the 68000 for a 24.5 kHz WAV, and 44.1 kHz fell behind, 10 s taking 23).
Signed samples at or below the DMA's rate go that way; 8-bit WAV and files above 50 kHz take the C
loop. The volume is the LMC1992's master volume through the Microwire (\$FF8922, \$FF8924), EPlay's
1.5 dB steps as its 2 dB, 0 dB again at the end; the TT keeps play.c's gain on the samples. On
Hatari's STE (EmuTOS, mono and medium) the 20 cases pass, a CD's 44.1 kHz at 50,066 Hz with no gap
and no underrun, the tick some 72 % of the 68000 (24.5 kHz: 55 %). A row EPlay can't play is drawn
light (VDI effect 2) where there's no grey pen, as in mono and four colours, where the dim pen had
been the ground. The machine is common's `STE` (`machines.py`: TOS 1.62 where the owner has it, else
EmuTOS), sent to the AERA Orchestrator as patch 5.

**Not released yet (7 Nov 2026):** the window is far over the ST's times on Hatari's STE (mono):
the About box 480 ms paused against 150, a button drawn pressed 105 against 50; and playing a CD's
44.1 kHz at 50,066 Hz leaves GEM so little that About took 1,025 ms (515 at 25,033 Hz). EPLAYST.PRG
is built (`make st`) and its sound passes, but it stays out of the release's files until the
window's drawing meets the ST's times. 50,066 Hz was chosen for a CD's 44.1 kHz on an STE (7 Nov
2026), and the window to be made faster for it.

**The STE's loop, then (0.34):** the sample loop has no test but the fraction's carry, and 16-bit
stereo takes both channels' top bytes with one `movep.w`, two frames a pass: from 101 cycles a frame
to 56, then about 49 (Hatari's CPU profiler, the tick at a CD's rate from 72 % of the 68000 to some
55 %). Of the rest, TOS's ROM takes 41 % (GEMDOS copying the file in, 176 KB/s), the loop 36 %, and
the tick's other work 18 %. speed.py now clicks by the window's place (EPlay prints it: "EPLAY
window x y w h"), so its rows work on an STE's screens. On Hatari's STE (mono) the rows paused are
within the ST's times (About 120 against 150, a button pressed 25 against 50); playing a CD's rate
they are about twice them (About 330, Settings 355): the window's next work.

**In the release from 0.35 (8 Nov 2026: "Yes, include it in"):** EPLAYST.PRG goes into the
release's files before its window meets the ST's times, the over-time stated in the notes (on
Hatari's STE, mono, a CD's rate playing: About 305 ms and Settings 330 against 150; paused, within
them). The window's work goes on.

**Placement, not work (0.34, Falcon-4):** the start with 8 files given went 830 to 845-850 ms
(limit 2,000), every run, with the common update (835 before it). Nothing in it runs more: each
drawn part is the same to 0.1 ms. art.c's fixed loop (`spin`, a 200 Hz count) gives the clue: 1,460
turns in 0.33, 1,370 before the update, 1,183 after, the same code where only its place moved, as
the 68030's 256-byte caches meet TOS's trap code. Another: crt0.S leaves the stack's top 2 bytes
off a longword (`_BasePage` 4 bytes, `_is_acc` 2, then the stack), so every long the stack takes
is two bus cycles; aligned to 4 (tried here, not committed: common's) it gave 1,197 turns and
840 ms, sent to the AERA Orchestrator.

## The DSP rule (the AERA Orchestrator writes it into the guidelines)

- A program holds the DSP only while it uses it: EPlay locks it (`Dsp_Lock`) while an MP3 plays,
  or a WAV or AIFF it resamples, and unlocks it on pause and stop.
- Nobody waits for the DSP or asks another program to let go of it: `Dsp_Lock` refused means the
  68030's code (TLS, EWeb's pictures).
- EPlay says when it can't have the DSP ("The DSP is in use by another program.") and doesn't try
  again by itself. The other way round, a TLS or JPEG job holds the DSP for a second or more:
  Play pressed then gets that alert, and Play again later works.

## The program

- **One window**, with the info line as the status: the track, its time, its rate and where it
  plays ("44.1 kHz  •  FDI"). The transport in the window's top row: previous, play/pause, stop,
  next, and the position as a bar that can be clicked or dragged. Under it, the playlist, with
  common's `panebar.c` beside it. Its rows follow the guidelines' 5.8 (1 Nov 2026): mouse
  down draws the row selected at once (only the old and new rows, within 50 ms); a release over
  the same row starts the action, so a double click plays the track on its second release;
  let go elsewhere, nothing more; moved while held, a drag. Shift and Control change the
  selection on the press only. The speed rig times press-to-row apart from release-to-action.
  The window's own buttons (phase 1's Open, Play and Stop; later the transport) follow 5.8 too
  (the AERA Orchestrator, guidelines 914368f): drawn pressed on the press, their action on the release over
  them, nothing if let go elsewhere, as GEM's dialog buttons. The music is fed while one is held
  (a loop of EPlay's own until common's `click.c` is on main).
- **The small player** (View > Small player, saved in the INF): the window shrinks to the
  transport row and the title. Under MiNT, XaAES or MagiC it plays beside everything else. Iconified
  (`iconify.c`) it shows the icon and the time played.
- **Files**: File > Open… (^O) adds files, a folder or a playlist (`.M3U`); VA_START from the
  desktop (double-click a `.MP3`, `.WAV`, `.AIF`), and files dragged onto the window
  (`AP_DRAGDROP`). File > Save playlist… (^S).
- **Menus**: Desk · File · Edit · View · Play · Options · Help. Play: Play/Pause (Space),
  Stop, Next, Previous, Repeat, Shuffle. The family's shortcuts as the guidelines have them.
- **Settings** (^,): Output (Auto, FDI, DSP, 68030; phase 2). Volume is the player's, in its window, not a setting (2 Nov 2026).
- **About**: line 2 is what plays ("Playing 3 of 12  •  44.1 kHz  •  FDI"); line 3 the memory.
- **BGEM.NG**: "Next: title" as a track starts, where the user has it.
- **Help**: `docs/GUIDE.md` into `EPLAY.HYP`.

## Testing

- **Host**: the file parsers (WAV, AIFF, ID3, MP3 frame headers) and the converters, by
  `make test`.
- **The MP3 decoder**, as common's DSP programs are tested:
  1. a C model of the DSP's arithmetic (24-bit words, 56-bit accumulators) on the host, checked
     against a reference decoder frame by frame within ISO 11172-4's limits for full accuracy;
  2. the `.a56` program run on Hatari's DSP core against the model, bit for bit, which also
     counts its instructions per frame.
- **Hatari rigs** (`common/tools/machines.py`): `Falcon`, `Falcon-4`, `TT`, and an STE, with the
  sound written to a WAV by Hatari and compared with the host's decode. The speed rig as every app
  has it.
- **The reference Falcon** is the referee: the DFB1, the BlueSCSI's SD card, the FDI.

## Measured: the DSP's budget for MP3 (31 Oct 2026)

(Measured with the first benchmark, since retired: `dsp/mp3.a56`'s own counts are below.) It ran the two heaviest parts of the decode on Hatari's
DSP56001 core, laid out in the Falcon's DSP memory as the decoder will be, and counts the cycles
(Hatari adds the cycles of the Falcon's external memory). 44.1 kHz stereo is 4 granule-channels
of 576 samples, 38.3 times a second; the DSP has 16 million instructions a second.

| Part, in its plain form (straight matrices) | Instructions a sample | Share of a 32 MHz DSP |
|---|---|---|
| synthesis filter, window taps in external Y | 72.7 | 40.1 % |
| synthesis filter, window taps in internal Y | 56.7 | 31.3 % |
| inverse transform, window, overlap | 30.4 | 16.7 % |

- The two together, as they would run: **48 %** of the DSP.
- The rest of the decode (bitstream and Huffman codes, dequantising, stereo, alias reduction, the
  output) is estimated, not yet measured, at 25 to 35 instructions a sample: **15 to 20 %**.
- So a plain decoder takes about **65 to 70 %** of a stock Falcon's DSP at 44.1 kHz stereo, at
  any bit rate (the bit rate changes only the Huffman part). Resampling to 49170 Hz, without an
  external clock, adds about 5 %.
- Headroom, if needed: a fast 32-point transform in the synthesis (about 10 instructions a sample
  in place of the matrix's 36), a fast 18-point transform, and no transform for subbands that are
  all zeros (most files above 16 kHz). Together they would bring the decode near 45 %.
- Memory: the decoder's data, about 16K words, fits the Falcon's 16K external X and 16K external
  Y with the program; its loops stay in internal P (512 words), since code in external P costs a
  cycle more an instruction.

## The decoder's model (31 Oct 2026)

The DSP's half of the decode is written first in C, in the DSP's arithmetic (`src/mp3/dspmath.h`:
24-bit words, 56-bit accumulators, the 56001's convergent rounding and limiting), as
`src/mp3/mp3dsp.c`; `dsp/mp3.a56` will do the same bit for bit. The 68030's half,
`src/mp3/mp3frame.c`, is the code the Atari runs: it reads the headers and side information, keeps
the bit reservoir, and sends each frame as a packet (its layout in `mp3frame.h`). The tables, 7,875
words, are made by `tools/mkmp3tab.py` from the standard's (`data/`).

- **Accuracy:** `make test` decodes 20 files made with sox and lame (tones, sweeps, pink noise,
  clicks, square waves at −0.1 dBFS; MPEG-1 at 44.1, 48 and 32 kHz, MPEG-2 at 22.05, 24 and 16,
  MPEG-2.5 at 11.025, 12 and 8; 16 to 320 kbit/s and VBR; mono, stereo and joint stereo) and
  compares every sample with minimp3. All are within ISO/IEC 11172-4's limits for full accuracy,
  at 0.07 to 0.18 of the RMS limit and 0.05 to 0.28 of the largest error allowed.
- **Headroom:** the dequantised lines and subband samples are held halved (`MP3_XS` 1). Each step
  of headroom doubles the error (3 gave 0.7 of the limit); with 1, nothing is limited inside the
  decoder even for full-scale square waves.
- **Covered:** mid/side stereo, short blocks, start and stop windows, big values with linbits.
  MPEG-2 and 2.5 (one granule a frame, their own scalefactor partitions, ISO/IEC 13818-3) since
  31 Oct 2026. **Not yet covered:** intensity stereo and mixed blocks (written, after minimp3's
  and FFmpeg's reading of the standard, but lame never makes them: ISO's compliance streams, or
  files from older encoders, are wanted). Where the two disagree (region 1's start in MPEG-2's
  mixed blocks), EPlay follows FFmpeg.

## Measured: the Huffman part on the DSP (31 Oct 2026)

The Huffman part (first written alone as `dsp/huff.a56`, now in `dsp/mp3.a56`) decodes a granule's big values and count1 quadruples on the DSP: the bits held at
the top of accumulator A and refilled 16 at a time by a multiply-accumulate (as common's
`jpeg.a56`), a 6-bit lookup at each table's root and up to 4 bits at each node below, the pair
table giving x and y. Its test then ran every granule of the 20 test files
through the model and then through `huff.a56` on Hatari's DSP core: all 13,000-odd granules give
the same 576 values, and it counts the cycles.

| File | Bit rate | Share of a 32 MHz DSP |
|---|---|---|
| 8 to 24 kHz (MPEG-2, 2.5) | 16 to 68 kbit/s | 1.6 to 6.4 % |
| 44.1 kHz | 128 kbit/s | 11 to 12 % |
| 44.1 and 48 kHz | 176 to 192 kbit/s | 16 to 18 % |
| 44.1 kHz | 320 kbit/s | 26 % |

The Huffman part grows with the bit rate (about 26 cycles a bit, mostly the two values' tests,
signs and calls), so with the plain synthesis filter (31 %) and transform (17 %), and an estimated
10 % for dequantising, stereo and alias reduction, a 320 kbit/s file would take about 85 % of a
stock Falcon's DSP: too close. The headroom planned above is now needed:
- the synthesis filter's 32-point transform done fast (about 31 % to 15 %);
- the 18-point transform done fast, and skipped for all-zero subbands (17 % to under 10 %);
- the Huffman part's common case in one step: an 8-bit lookup that takes a short code with its
  sign bits and gives x and y signed (about 2 to 3 times faster for small values), with the
  present code for long codes and linbits; and the calls inlined.

Together they were to bring 320 kbit/s to roughly 45 to 50 %. What they gave is below.

## The speed-ups (31 Oct 2026)

Each is checked bit for bit against the model on all 20 test files (`make dsptest`), and counted
on Hatari's DSP core.

- **The Huffman part, 26 % to 16 % at 320 kbit/s** (12 % to 8.8 % at 128). A pair table's root
  now looks at 8 bits: where they hold the whole code and its sign bits, one lookup gives x and y
  already signed (a 961-word signed pair table), and the pair is done in one step, inline in the
  region's loop. Long codes, linbits and codes whose signs don't fit go the old way. The main data
  now comes 23 bits to a word (each word positive, as the bit reader's multiply-accumulate needs),
  so a refill adds 23 bits, not 16. The rest of the time is spread thin (refills 12 %, the slower
  path for linbits about a third at 320 kbit/s).
- **The synthesis filter, written for real: 29.7 % at 44.1 kHz stereo (32.3 % at 48).** The
  32-point DCT is one butterfly and two 16 x 16 matrices (512 multiply-accumulates a slot, not
  1,024; the model changed with it, and its accuracy didn't: 0.07 to 0.18 of the limit). V is kept
  as the standard's 64-word rows in a 1,024-word ring a channel, the halves of odd slots swapped,
  so every window tap is 64 words back; outputs j and 32 - j share their window values, which sit
  in internal Y and are read once for both. The multiply-accumulates are 61 % of its time. (The
  bench's plain figure, 31 %, left out the real window's access pattern and V's writes; written
  for real, the plain form would be some 45 %.)
- **The transform: the fast algorithm was tried and dropped.** Szu-Wei Lee's 18-point DCT-IV (as
  libmad has it: 43 multiplies) ends in a chain of differences that adds up every rounding before
  it. With 24-bit words, quartering its inputs for headroom put the decoder over ISO's limit (1.37
  of it); halving them kept it under (0.82) but the sweep overflowed. On the DSP a matrix costs
  one instruction a multiply-accumulate, loads included, so the fast form would gain well under
  2x anyway. The transform stays a matrix, and skips subbands that are all zeros (exact): that
  comes with its kernel.

**Where 320 kbit/s at 44.1 kHz stands:** Huffman 16 %, synthesis 30 %, the transform about 17 %
(the bench's; its kernel comes next), dequantising, stereo and alias reduction about 10 %
(estimated): some 73 % of a stock Falcon's DSP, with the FDI's clock. Resampling to 49,170 Hz
without it adds about 5 %. 128 kbit/s: about 65 %. Further room, if the rest measures worse: a
second butterfly in the synthesis DCT (about 2 %), and the transform's zero subbands.

## The whole decoder on the DSP (31 Oct 2026)

`dsp/mp3.a56` is the whole DSP side: a packet in, a frame's samples out, bit for bit as the model
(`make dsptest`, `tests/dspmp3`: every sample of every frame of the 20 files compared, and the
cycles counted on Hatari's DSP core). It holds the scalefactors (MPEG-1 and 2), the Huffman part,
dequantising, mid/side and intensity stereo, reordering, alias reduction, the transform (long,
short, start, stop and mixed blocks; subbands that are all zeros skipped) and the synthesis
filter. The memory map is made by `tools/mkmp3tab.py` (`mp3map.inc` for the DSP, and the load list
the 68030 will use: 13,800 words of tables, 2,500 of program outside internal P). The hot loops are
in internal P; the rest runs from P:$7000.

Two changes to the model came with it, neither changing its accuracy: a long block's first 18
outputs are rounded once with the overlap they are added to (the DSP's `macr`), and the sign of a
dequantised line and the frequency inversion are put on before the one limit.

**Measured, a 32 MHz DSP (a stock Falcon's):**

| Files | Share of the DSP |
|---|---|
| MPEG-2 and 2.5, 8 to 24 kHz | 12 to 41 % |
| 44.1 kHz mono, 96 kbit/s | 41 % |
| 44.1 kHz stereo, 128 kbit/s | 64 to 76 % |
| 44.1 kHz stereo, 160 to 192 kbit/s, VBR | 70 to 83 % |
| 48 kHz stereo, 192 kbit/s | 87 % |
| 44.1 kHz stereo, 320 kbit/s | 92 % |
| full-scale square waves, every granule short blocks | 114 % |

Where the time goes at 320 kbit/s: the synthesis filter 29 %, the transform 17.5 %, dequantising
15.5 %, the Huffman part 14 %, alias reduction 4 %. About half (the filter, the transform, the
alias reduction) doesn't depend on the bit rate: 128 kbit/s is already 76 %.

### The DSP's last gains (option 1, 31 Oct 2026)

The choice was to take what the DSP alone can still give first, and measure again. Each step kept
every file bit for bit:
- internal P (512 words) holds only loops now: the synthesis filter's set-up runs from external
  P and calls its four loops; the transform's 32 subbands are one internal loop with the line,
  overlap and output pointers running on (no per-subband address work); alias reduction,
  mid/side, the window's two single outputs and the dequantiser's arithmetic moved in;
- the synthesis DCT has a second butterfly: 384 multiply-accumulates a slot, not 512 (the model
  changed with it; accuracy unchanged, 0.18 of the limit at most);
- the dequantiser's cache is at internal Y 0, so |v| is its address, and its loop lost three
  instructions.

| Files | Before | Now |
|---|---|---|
| 44.1 kHz stereo, 128 kbit/s | 64 to 76 % | 60 to 70 % |
| 44.1 kHz stereo, 160 to 192 kbit/s, VBR | 70 to 83 % | 66 to 77 % |
| 48 kHz stereo, 192 kbit/s | 87 % | 81 % |
| 44.1 kHz stereo, 320 kbit/s | 92 % | 86 % |
| MPEG-2 and 2.5 | 12 to 41 % | 11 to 38 % |
| full-scale square waves, all short blocks | 114 % | 111 % |

At 320 kbit/s: the synthesis filter 29 %, the transform 19 %, dequantising 17 %, the Huffman part
17 % (43 % of it from external P: count1 and the linbits' slow path), alias reduction 3 %. The
filter and the transform are at the floor of their form (their time is multiply-accumulates).
What is left, a few percent: count1 and the short blocks' transform in internal P (it is full),
and the frequency inversion moved into the filter's butterfly to make room.

**So: a stock Falcon plays 128 to 192 kbit/s with 20 to 35 % to spare, 320 kbit/s at 86 %, and
music with many short blocks at high bit rates only just or not.**

## Phase 1: the sound core in a minimal window (31 Oct 2026; releases 0.1 to 0.3)

The phases are named by what they bring (the AERA Orchestrator, 31 Oct 2026): 1 first sound; 2 every Falcon,
with output and volume settings; 3 the player window; 4 playlists and folders; 5 the small player,
keys and MiNT/MagiC; 6 the TT and STE; then 1.0. Release numbers count releases, not phases.

`EPLAY.PRG` plays a WAV, an AIFF or an MP3 given on its command line (the desktop's way) or from
File > Open…, in one small window (the file, its format, the output, the time; Open, Play, Stop).
Checked in Hatari (`tests/hatari/play_test.py`, `Falcon` and `Falcon-4`, EmuTOS): Hatari's sound
recorded and analysed: the tone the file holds at the pitch the output rate gives, both
channels, no gap, the length, silence after the end, and no underrun counted by the tick. Ten
cases: a WAV, an AIFF, a short and a long MP3 (320 kbit/s, ten seconds: the ring and the queue
round several times), and the file selector held open 5 s while an MP3 plays. All pass.

What the rig found and 0.1 fixes:
- a frame that ended across the ring's end left the DSP holding its last 104 samples ("The DSP
  stopped answering"), the second part read with the first part's count;
- the DMA's position, read a byte at a time, torn as it moved on (a ring counted twice: an AIFF
  stopped at 1.7 s of 3);
- Hatari's external clock runs at 50 kHz: only rates near 44.1 and 48 kHz are taken as a clock;
- `Super(0)` around the host port crashed on Stop on a stock Falcon (Line F at $480): the host port
  is now reached through `Supexec`;
- the clock measurement played the ring's old contents: it plays 64 KB cleared.

Hatari 2.4.1 (Ubuntu's) swaps left and right after a DMA stop, keeping the stereo parity of the
words played before (fixed in later Hatari: "1st frame is left"). The rig allows it there and says
so; the Falcon starts each frame on the left.

The speed rig (`tests/hatari/speed.py`, EmuTOS; the longest stretch, ms):

| Action | `Falcon-4` MP3 | `Falcon-4` WAV | `Falcon` MP3 | `Falcon` WAV | Time |
|---|---|---|---|---|---|
| started, playing | 420 | 390 | 330 | 325 | 2000 |
| 5 s playing | 30 | <20 | <20 | <20 | 50 |
| About box opened, playing | **265** | **175** | 125 | 110 | 150 |
| About box closed | 75 | 55 | 25 | 25 | 300 |
| Stop | 40 | 40 | 20 | 20 | 50 |
| About box opened, stopped | 130 | 130 | 90 | 90 | 150 |
| Play again (the DSP loaded) | 50 | 45 | 30 | 25 | 50 |

MP3 at 320 kbit/s and WAV at 44.1 kHz, both played at 49170 Hz (no external clock): the most a
stock Falcon is asked. Over: the About box on a stock Falcon while it plays, because the tick takes
the 68030's time (the host-port reads for MP3, the conversion and ST RAM for WAV). The plan: phase 2
takes the samples off the 68030 (MP3 out of the DSP's SSI port, WAV through the DSP, which also
resamples).

### 0.1 on the reference Falcon (31 Oct 2026), and what 0.2 changed

The owner's first try, an 8-minute MP3 with the FDI on:
1. **The length said 22:10.** It came from the first frame's bit rate, and a VBR file's first
   frame is LAME's header frame (Xing), at a low rate. Now the Xing, Info or VBRI frame gives the
   frames (`mp3_info_frames`, checked by `tests/mp3/test_info.c`), the length, and the average bit
   rate ("VBR 262 kbit/s"); the header frame isn't played. A WAV's length overflowed past 13
   minutes (frames × 1000): fixed.
2. **It played "almost double speed", and said "Falcon 49.1 kHz" with the FDI running.** The FDI's
   clock wasn't found. 0.1 measured the DMA at prescale 1 and took only 44.1 or 48 kHz from it,
   so it knew only a 22.5792 MHz clock. Now the clock's frequency is worked out from the measure,
   the prescale that makes 44.1 or 48 kHz of it is chosen (11.2896 MHz: 0; 22.5792: 1; 45.1584:
   3) and measured again to be sure. The FDI's driver is asked too (`Sndstatus($DD02)`, `$4711`,
   from `FDI_INIT.PRG` V 1.02). With the Falcon's own clock going to the FDI, whose S/PDIF runs on
   its own clock, the sound can't be right.
3. **"The DSP stopped answering" after 3 seconds.** Not seen in Hatari then (it has been since, and its
   cause found, a race in the 2 s test: "A DSP that stalls while it plays"), nor in the DSP's test on
   the same kinds of file (VBR with a header frame, CRC, a big ID3v2 tag with a picture, mono,
   MPEG-2). The log now says where it stopped: sending or reading, which word of how many, the
   host port's status, the frame.

`EPLAY.LOG` (next to the program) says what EPlay measured and did: the machine, the FDI's driver,
the clock as measured and as taken, each file's header, the output, how playing ended. It is
written when a file ends or is stopped, when the DSP fails, and at the end. Since 1.12 it is
common's conn.c log, as the family's (the AERA Orchestrator, 9 Nov 2026: "just like the other
applications"): each run added to the file, each line with its time, held in memory (16 KB,
`conn_log_hold`) between writes, a crash's report in it, and the connections' lines (once
EPLAYNET.LOG) in the same file. A size cap and a line at each start will come from common, for
every app.

Also: the DSP's program goes in from the tick (32 words a tick, 0.7 s), not from GEM's steps,
which the file selector held up on a stock Falcon (the rig's new timing showed it). It starts once
Play's redraw is done and GEM's next steps have reset the DSP (a pulse of 5 ms and a wait of 5),
so Play's stretch stays within its time (50 ms on `Falcon-4`; 75 when the load ran during the
draw). The test files
now include LAME's header frames (VBR and CBR) and CRC-protected frames, and the play rig a VBR
file (its length checked).

### 0.2 on the reference Falcon (1 Nov 2026), and what 0.3 changes

0.2 on the reference Falcon, an MP3 with the FDI on: still 49 kHz where it should be 44.1, so faster
than the file, and after a second severe crackles that bring the playing down.

1. **The FDI's clock still wasn't found.** One cause is certain, in 0.2's measure: it read the
   DMA's position only at the start and the end of 200 ms, over a ring of 16384 frames. A clock
   past 41.9 MHz (more than 82 kHz at prescale 1; 45.1584 MHz makes 88.2) goes round the ring in
   that time and was taken for a slow one, so the 45.1584 MHz case 0.2 said it knew could never be
   seen. Now the position is read all the while and the steps added up: any clock is measured.
   Whether the FDI's clock is that one, `EPLAY.LOG` will say.
2. **The crackles.** With the Falcon's own clock going to the FDI, whose S/PDIF runs on its own,
   the sound can't be right; and at 49,170 Hz the DSP has a ninth more to decode than at 44.1 kHz,
   near its budget on a real DSP (Hatari's runs faster). The log now tells the two apart: when the
   first gap came, and the least lead the decoder kept over the DMA after the first second
   (gaps with a good lead: the clocks; a lead running down to none: the DSP).

The log also has the DSP port's GPIO as EPlay found it (the FDI's program leaves it at direction 7,
data 2) and each prescale tried with its measure.

### 0.3 on the reference Falcon (1 Nov 2026), and what Cubase Audio does

0.3 on the reference Falcon, a long VBR MP3 at 44.1 kHz: the FDI's clock was found, and the DSP
fell behind and stopped answering after some 20 s of underruns.

1. **The clock is found now, and it is 48 kHz** (24.576 MHz, prescale 1), with the GPIO as the
   FDI's program leaves it (data 2). A 44.1 kHz file can't play on it bit for bit, so EPlay used
   the Falcon's own 49,170 Hz: faster than the file, and not the FDI's clock.
2. **The DSP fell behind and stopped.** About 86 frames (2 s, the ring) went before the DMA
   started; after that 116 frames in 20 s, about a sixth of what playing needs, and at last no
   answer for a second. Hatari plays a heavier file (pink noise, LAME -V0, 239 kbit/s) with a
   least lead of 575 ms, and its DSP counts the Falcon's zero-wait external memory and its
   penalties. Not the cause: a loop count of 0 (Hatari runs it 65,536 times, as the DSP does),
   the bus control register (the decoder clears it), the file's reading (seconds ahead). Not
   known yet: what on the real machine makes it six times slower.

**Cubase Audio 2.06** (a copy; packed with LArc's PFX lz5, unpacked to read it) knows the FDI
and plays from the DSP:

- **The FDI:** the same sign, `Sndstatus($DD02)` = `$4711`, then `Gpio(0, 7)` (all three lines out).
- **The rate:** `Gpio(2, 4)`, 50 ms, then `Gpio(2, 3)` for 48 kHz or `Gpio(2, 2)` for 44.1 (its
  rate table: index 0 44,100, 1 48,000), 50 ms. With the S/PDIF input as the clock: `Gpio(2, 0)`;
  in its 16-track modes 7 and 5. The owner's FDI measured 48 kHz at data 2, which Cubase calls 44.1: so
  EPlay must measure each, not trust the table.
- **The FDI's own chip** is set by a control word sent as bits (`$1100` a one, `$1000` a zero) in
  a DMA buffer played to `EXTOUT` at prescale 8 with GPIO 4, then GPIO 5 or 7: two words, one for
  the FDI's input as the clock and one for its own.
- **The clock checked:** the rate counted over 200 ms, twice, the two to agree and be 44.1 or 48 kHz
  ("No (or instable) External Sample Clock!").
- **The sound from the DSP:** `Devconnect(DSPXMIT, DAC | EXTOUT, CLKEXT, prescale, NO_SHAKE)`, the
  other sources on the external clock too, `Dsptristate(1, 1)`. The DSP's SSI plays straight into
  the matrix on the FDI's clock: no buffer in ST RAM, nothing through the host port, no 68030 in
  the way. That is phase 2's plan for MP3; Cubase does it for 8 tracks at 44.1/48 kHz in 16 or 24
  bits, and 16 tracks compressed on the DSP.

### 0.4 on the reference Falcon (1 Nov 2026; the DFB1X off: a stock Falcon)

"Better in the sense of speed, and it did not stop. However there are many crackles." The log:

```
the FDI to 44100 Hz: 2: 48050 Hz; 3: 47775 Hz
output: 49170 Hz, the Falcon's clock
the DSP stopped answering streaming word 4863 of 0 ..., frame 4864; 113911 ms played
the sound: 4863 frames decoded, 3697 granules late; the DSP's waits a frame: least 0, mean 1022;
  the tick 25% of the 68030 (frames made 15%, sent 7%)
```

1. **The FDI stayed at 48 kHz** on 2 and on 3, so the DSP played on the Falcon's 49,170 Hz into
   an S/PDIF at 48 kHz: crackles. The owner's set-up: a sound card's optical output into the FDI's
   S/PDIF input at 44.1 kHz, and Cubase plays 44.1 kHz right. Cubase's other setting, 0, takes
   the input's clock ("S/PDIF controls the clock"): 0.5 tries it too, measured as the others.
   Cubase's routine that programs a chip by a DMA bit pattern is for its own interface (the
   C.A.C.), not the FDI: with the FDI's driver answering, Cubase only sets the lines.
2. **The DSP fell behind:** 38 % of the granules late (played again: crackles), with about 1 ms
   to spare a frame on average, where Hatari has 4 for a heavier file (pink noise, 239 kbit/s).
   At 49,170 Hz a 320 kbit/s frame needs 96 % of the DSP by Hatari's count; the owner's music (VBR,
   266 kbit/s) at it, on a real DSP, is past it. Next: the decoder made faster, and the output
   at 44.1 or 48 kHz (the choice for a FDI at 48 kHz: resampled to 48 kHz on the DSP).
3. **The stream stopped twice**, at frames 4,864 and 224 of the same file: timing, not the
   data, and never in Hatari. 0.5's log says what both sides were doing then (the host port's
   flags, the handler's, the packet going).

### 0.5 on the reference Falcon (1 Nov 2026)

The window said "External clock 44.1 kHz": the FDI on its input's clock (0) is at the file's
rate. Then some 24 bombs as it began to play: a spurious interrupt (one asked for that no one
answered at its acknowledge). New in 0.5 was the FDI's 0; the FDI's own program reads one of
its lines on the MFP's GPIP bit 3, so the FDI may drive an MFP line there. 0.6 answers vector 24
itself while playing (counted, let go; given back at stop), logs how many, and logs the MFP's
interrupt set-up and inputs before and after the FDI is set.

0.6 also keeps left and right in step each frame (the DSP's salign: its interrupt held until a
slot begins, TFS says which, r7 a word on if needed): the start's alignment alone met Hatari
with them swapped now and then. The play rig no longer excuses a swap for MP3 (the SSI's, not
Hatari's DMA).

### 0.6 on the reference Falcon (1 Nov 2026)

```
the FDI to 44100 Hz: 2: 47925 Hz; 3: 48000 Hz; 0: 44125 Hz
output: 44100 Hz, the external clock
the DSP stopped answering streaming ... frame 403; 10422 ms played
the sound: 400 frames decoded, 0 granules late; the DSP's waits a frame: least 0, mean 1085
the stream then: ISR $06 (HF2 0, RXDF 0, TXDE 1), ICR $00, wanted 3, busy 0; a packet going 1, word 1 of 297
spurious interrupts while playing: 111
```

- **The FDI on its input's clock is at 44.1 kHz** (0), and at 44.1 kHz the DSP kept up: no
  granule late. The first run hung after 15 s with a click looping (the DSP playing its ring on,
  the 68030 stuck); the second stopped after 10 s.
- **Spurious interrupts only with the FDI on 0** (none in 0.4's 113 s on 2 and 3), and the host
  port's requests found off with a packet half sent: the DSP's host interrupt (level 6, its
  vector from IVR) doesn't hold up there. Cubase Audio doesn't use it (no vector of its own at
  $3FC nor $60). 0.7 feeds the stream from the tick again, polling the host port, at 500 a
  second (the packet is asked for in the frame's middle, so 2 ms is lost in the DSP's waits):
  in Hatari the DSP has more to spare so (mean 4,945 waits a frame, against 3,720 by the
  interrupt), and the 68030 gives 16 %. The spurious interrupts are still counted and let go,
  and the log will say whether they come without the DSP's interrupt.

### 0.7 on the reference Falcon (1 Nov 2026): "It played very well"

```
the FDI to 44100 Hz: 2: 48025 Hz; 3: 48025 Hz; 0: 44050 Hz
output: 44100 Hz, the external clock
stopped at 234527 ms; 0 underruns (8979 frames decoded, 15 granules late; the DSP's waits a
  frame: least 0, mean 1456; the tick 12% of the 68030 (frames made 3%, sent 4%))
```

Nearly four minutes at 44.1 kHz on the FDI's input clock, bit for bit, with no spurious
interrupt (the DSP's host interrupt left alone) and 15 granules late of some 18,000 (0.08 %).
The DSP had about 1.7 ms to spare a frame on average, and none in the heaviest: some 93 % of it
busy on this music (VBR, 265 kbit/s). So the faster decoder still matters, for heavier files
and for a Falcon without the FDI (49,170 Hz, and resampling).

### 0.7 again (1 Nov 2026), another track, and 0.8

"It stopped after 10 seconds with DSP not responding." The log: 730 frames decoded where the
68030 had sent 641 packets, 1,280 granules late, and then the DSP silent, HF2 off, the host
port empty: it had lost the packets' step (a word lost or misread on the way: the owner's DFB1X on
again, the 68030 at 50 MHz), taken data words for counts, decoded what came, and at last taken a
0 for the end. 0.8: a packet's count has bit 23 set, which no data word has (23 bits a word),
so the DSP passes stray words and takes up the stream at the next count, that frame dropped
("packets broken" in the log); the status word's counts run on (frames, broken packets, late
granules), so one read twice or missed takes nothing away. Tested in Hatari with a word
dropped on purpose: one packet broken, playing on to the end.

The owner also saw channel 3 of the SoundPool Analog 8 at full scale: the matrix's tracks as another
program left them (Cubase Audio leaves 4). The DSP sends two words a frame and decodes two
channels; 0.8 sets one stereo pair (Settracks, Setmontracks) when the DSP plays.

And the DSP's reset is the tick's now (port A bit 4 at level 7, 60 ms after Play's draw): in
GEM's steps the file selector, opened at once, held it and with it the load (the play rig's
fsel failed once in seven).

## Phase 2: three ways to play MP3, chosen in the settings (1 Nov 2026)

Phase 2 started after 0.3's log, and what it is was set: every way works, and the user picks the
one the machine has.

| Way | For | The decoding, and the sound |
|---|---|---|
| **68030** | a TT, a Falcon without its DSP free, any 68030 machine | the 68030 decodes; the sound DMA plays (the ring, as WAV) |
| **DSP** | every Falcon | the DSP decodes and plays from its SSI on the Falcon's clock; a rate the Falcon hasn't (44.1 kHz) resampled on the DSP |
| **FDI** | a Falcon with the FDI | Cubase's way: the FDI set to the file's rate (44.1 or 48 kHz, each measured), the DSP's SSI on its clock, bit for bit |

- **Settings:** Output: Auto (the default: the FDI where its driver answers, else the DSP on a
  Falcon, else the 68030), or one of the three; only what the machine has is offered. In
  EPLAY.INF. **As built (2 Nov 2026):** Options > Settings... (^,), one page: one sentence
  on what Output is ("Output: how EPlay plays the music."), then the four choices, Auto, FDI, DSP
  and 68030, as radio buttons with no notes. A choice the machine hasn't is greyed (the 68030
  until its decoder is in). A change takes effect at the next Play; what plays goes on as it is.
  An FDI chosen and its driver not loaded this time plays Auto and stays chosen. **Volume is not
  a setting** (decided): it is the player's, a control in its window (phase 3), so 0 dB until then.
  FDI puts the FDI at the file's rate as Auto does, else plays on its clock as it is,
  resampled; DSP leaves the FDI and its clock out (the Falcon's clock, resampled).
- **The 68030's quality follows the machine** (decided): the highest it keeps up with, full
  on a fast 68030 (a DFB1), half the rate or mono on a stock Falcon or a TT; the window says which
  ("68030, half rate"). The music doesn't break up. *Since 2 Nov 2026: Settings' Quality,
  Normal (to about 15 kHz) or High, the default, sets it, for the DSP on the Falcon's clock as
  well (below).* An ST or STE has no MP3.
- **The order:** the FDI way first (the reference Falcon, and it removes 0.3's two faults: the clock
  and the DSP's output through the host port), then the DSP way with resampling, then WAV and
  AIFF through the DSP, the settings, and the 68030's decoder last (a new part).
- **The 68030's decoder runs in slices from the timer's interrupt** (the AERA Orchestrator asked: slices or
  interrupt-driven, and why). Not in GEM's steps: GEM stops in a menu held down, the file
  selector and a dialog, and nothing the music needs may wait on the AES. Not a frame in one
  handler either: a stock 68030 needs 20 to 50 ms for one, all other interrupts held. So the
  tick, after its own work, lowers the interrupt mask below its level and decodes a granule at
  a time while the ring is short of a second's lead, guarded against coming in again; the tick
  itself, the VBL and the keyboard go on meanwhile, and GEM gets what the music leaves. The
  quality it decodes at is chosen once at the start from a granule timed then. The TT's WAV and
  AIFF (phase 6) come with the 68030 way where they share the code.

### The faster decoder (1 Nov 2026)

0.7 played the owner's music at about 93 % of the DSP, with a few granules late; the FDI at 48 kHz
and resampling need room too. Three changes, each bit for bit between the model and the DSP and
with the error against minimp3 where it was (0.19 of ISO's limit at most):
- **The long block's transform as two 9-point DCTs and a rotation.** The 18 lines go into sums
  and differences in pairs, a 9-point DCT of each (its outputs m and 8 - m share the sums of its
  even and its odd inputs), and the two DCTs' outputs 8 - r rotate into rows r and 18 + r. Every
  factor is a cosine, at most 1, and nothing is chained: unlike Lee's form (above), there is
  nothing for the roundings to add up in, and no input needs scaling. On a master made loud
  (hot.mp3, a new test file: clipped, 12 dB over) nothing on the way gets bigger than the rows
  the matrix made (0.60 and 0.84 of full scale). About 260 instructions a subband, not 420.
- **The short block's the same way**, with 3-point DCTs, and the window folded into the
  rotation's factors: each of a window's 12 contributions is a cd[m] + b sd[m]. Its core runs in
  internal P, its contributions in internal X; from external P every access to external memory
  cost a cycle more.
- **The overlap holds the frequency inversion.** An odd subband's windows have their odd samples
  negated, so its overlap carries the sign and no block type needs a path of its own. That and
  the subbands' loop (internal memory only, so as fast from external P) made the room in
  internal P. The reorder's two copies run there too, a word an instruction.

The DSP test reports the system stack's deepest too: 10 of 15.

| Files (Hatari's DSP, 32 MHz) | 0.8, average | Now | 0.8, the worst frame | Now |
|---|---|---|---|---|
| 44.1 kHz stereo, 128 kbit/s | 70.5 % | 66.3 % | 81.7 % | 72.3 % |
| 44.1 kHz stereo, VBR (-V 2, -V 0) | 74.5 to 81.5 % | 70.0 to 76.3 % | 87.1 to 87.6 % | 77.8 to 78.3 % |
| 44.1 kHz stereo, 320 kbit/s | 86.5 % | 81.5 % | 95.5 % | 85.6 % |
| 48 kHz stereo, 192 kbit/s | 81.0 % | 76.2 % | 100.7 % | 90.3 % |
| clicks (short blocks), 160 kbit/s and VBR | 52.7 to 65.8 % | 49.7 to 60.5 % | 106 to 115 % | 91.5 to 100 % |
| full-scale square waves, all short blocks | 111.3 % | 96.6 % | 124 % | 109 % |

The worst frames gained most: they are the short blocks', which make granules late. Next, if
needed: the synthesis filter's 16-point DCT-IV the same way (about 3 %), and its set-up for each
slot (4 %).

### Resampling on the DSP (1 Nov 2026)

A file at a rate the clock doesn't have was played at the clock's: on a stock Falcon a 44.1 kHz MP3
came out at 49,170 Hz, 11.5 % fast. Now the DSP resamples, between the synthesis filter and the
SSI:
- **Which clock** (`snd_rate_dsp`): the FDI put at the file's rate where it can be (no
  resampling, bit for bit as before); else the external clock as it is (the FDI's 44.1 or 48
  kHz) when the ratio is within x0.9 to x1.12; else the Falcon's lowest clock at or above the
  rate. Every MP3 rate has one within x1.115 (44.1 to 49,170, 48 to 49,170 x1.024, 22.05 to
  24,585...). The window says it: "Falcon  49.2 kHz (from 44.1 kHz)".
- **The filter:** 8 taps of a windowed sinc, 32 phases, each phase summing to exactly 1; the band
  to 0.9 of the input's Nyquist going up, of the output's going down (48 to 44.1). Measured
  beforehand on tones of 1 to 18 kHz: spurious tones below 16 kHz at -40 dB or less for 10 to
  16 kHz tones, -50 dB at 5 kHz, -62 dB at 1 kHz, the top end 0.6 to 0.8 dB down at 10 to 14 kHz.
  More taps gained nothing; the phases' steps set it, and more phases want memory there isn't.
- **The position** steps through the input, si + sf / 2^24 input samples an output (the 68030
  works it out, as the model's `mp3rs_set` does: drift under a sample in three minutes). On the
  DSP it is one accumulator, the sample in A1 and the fraction in A0, the step added as a 48-bit
  word; the phase is the fraction's top 5 bits, from one multiply.
- **Both channels at once:** the synthesis runs a slot of each channel in turn (both transformed
  first, in place over their lines), into temps in internal X, and the resampler takes a slot of
  both: one position for the two. The output ring is then 2,576 words, two granules' outputs at
  x1.115, and a granule waits while the SSI is in the 1,290 words its outputs go to (the halves'
  rule, for outputs that don't come in halves); it is late if the SSI got into them before it
  was done. A mute frame resamples silence: as many outputs, its last inputs silence too.
- **Tested** as the decoder is: the model (`mp3rs`) against minimp3's samples through the same
  taps in double precision, within ISO's limits on every file (0.17 of the rms limit at most);
  the DSP against the model bit for bit, every file to the Falcon's clock and 48 kHz to 44.1
  (`make dsptest`, through the frame command: RSSET, command 13).
- **The cost:** 36 cycles an output pair, 9 to 11 % of the DSP (mix320.mp3 82.9 to 94.0 % at
  49,170 Hz; mix48.mp3 77.8 to 87.8 % at 44.1 kHz). 320 kbit/s on a stock Falcon without the FDI
  is near the top; the synthesis filter's 16-point DCT and its slots' set-up are what is left to
  win back. The FDI at the file's rate costs 1.4 % more than before (the slots' copy).

### WAV and AIFF through the DSP (1 Nov 2026)

A WAV at 44.1 kHz on a stock Falcon is played by the DMA at 49,170 Hz, 11.5 % fast. The DSP can
now take PCM and resample it as it does an MP3's samples:
- **At the file's rate** (the Falcon's own clock has it, or the FDI put at it, as for an MP3): the
  DMA, as before; bit for bit, no DSP.
- **Else, through the DSP, resampled, where the host port can carry it:** the DSP free and the
  samples 25,000 a second at most (mono to 25 kHz). The tick makes packets of 576 frames from the
  queue (`next_pcm_packet`: converted to 16 bits as for the DMA, the last filled with silence),
  each sample a word in offset binary, (s + 32768) << 7, since the stream's framing keeps bit 23
  for its counts. PSTREAM (14) is STREAM with these packets (PK_PCM), which go over the
  transform's overlap (1,264 words) since PCM doesn't use it. The DSP takes a packet into its
  lines' buffers, lets the next one come, and runs the granule's slots as for an MP3, copying
  where the synthesis filter would give: the resampler, the ring, its waits and its late count
  are the same code.
- **Else** (more samples, the DSP in use, or none): the DMA at the nearest rate, as before; the
  log says why.

**Why the limit:** each sample is a host-port word, 3 to 4 µs of a stock Falcon's 68030 on its
bus (a status read and a long write, whatever the 68030's own speed: a DFB1's goes through the
same bus). Measured on Falcon-4: CD stereo through the DSP took 46 % of the 68030 (the About box
330 ms to open, its time 150); 22.05 kHz stereo 29 %; 22.05 kHz mono 18 %, about what an MP3
takes (15 %). On Hatari's DSP the PCM path is 7 % of it as it is, 18 % resampled (`make dsptest`,
SIMPCM: the model's samples sent back as PCM, bit for bit both ways).

**For CD's rate, a proposal (not built):** the matrix can take the DMA's playback into the DSP's
SSI receive (DMAPLAY to DSPRECV), which costs the 68030 nothing more than the DMA path does now.
The link runs on the Falcon's clock, 49,170 frames a second, so the 68030 would fill the ring a
step through the file at a time (as the TT's path will: some frames twice), and the DSP, knowing
the same steps, would drop the doubles and resample what is left. It wants the DSP's receive
interrupt, an address register of its own, and a real Falcon to check the crossbar's timing.

### 0.9 on the reference Falcon (2 Nov 2026)

Three logs:
- **Through the FDI at 44.1 kHz**, AUTOMATA.MP3 played 255 s clean: no granule late, no packet
  broken, the tick 13 % of the 68030. UNCRTNTY.MP3 then stopped at 152 s, while the owner moved the
  mouse, with AERA's accessories running. By then 45 granules had been late and 22 packets broken,
  and the DSP had all of its last packet but sent no frame after it. A DSP that waits for its
  SSI looks like that: one whose clock or matrix changed under it. A word lost or doubled on the
  host port gives the broken packets. Nothing in EPlay writes the host port but the tick, so
  the log now says what it needs to find out (below).
- **Without the FDI's driver and clock**, the DSP resamples to 49,170 Hz: 829 of 2,958
  granules late, heard as crackles. That is the DSP's budget: mix320.mp3 takes 94 % of it at
  that rate in the test, and the owner's music more. A late granule costs more than its own time:
  with a ring of two granules, a DSP that is late finds the SSI in the half it writes, waits for
  it to pass (13 ms), and a granule plays twice. Hatari's DSP doesn't show it (it runs faster
  than its cycles), so the cycle counts are the measure. Where the cycles go (mix320.mp3 at
  49,170 Hz): the resampler 12 %; the synthesis filter's DCT 11 % and its window 10 %;
  dequantising about 15 %; Huffman about 15 %. Next: the DCT in Lee's form (#14), about 8 %.
- **The Analog 8's channel 3** played white noise at full volume while the music played on
  channels 1 and 2, and so did the Falcon's own analog out. Setting one stereo pair (0.8) hadn't
  changed it. The DAC was joined to the DSP on the FDI's clock, which it doesn't run on. On the
  external clock the DSP now goes to the FDI alone, as in Cubase Audio, and the Falcon's own
  output is silent. On the Falcon's clock (no FDI) it goes to the DAC as before.

What the log says now, after each file:
- the tick's longest gap while the sound runs (what held the 68030's interrupts off), and where;
- the first granule late and the first packet broken, as a time in the file;
- the rate the DSP's frames came at, which is the clock it played on;
- whether another program changed the matrix while EPlay played, when, and to what;
- a file stopped by opening another says how it played, as Stop does.
(The tick's clock, Timer C's count and HZ200, could read 5 ms early while Timer C's interrupt
waited: the first longest gap, on Hatari, came out as 22,366 ms. The pending bit is now read too.)

### 0.10 on the reference Falcon (2 Nov 2026)

0.10 played at 48 kHz, resampled, with 279 of 930 granules late. The FDI's own clock lines give
48 kHz at both 2 and 3 on the reference Falcon (so since 0.4). 44.1 kHz comes only from 0, the clock
of what comes into its S/PDIF input. There 0.9 measured 44,100 Hz and 0.10 39,300 Hz: 44.1 kHz
with its first 25 ms missing, a receiver that locked later than the 200 ms it is given. 0.11
measures again at 0, up to three times 100 ms apart, while it isn't at rate, and the log gives
each measure. Five more tries on 0.10 all came out at 48 kHz, so the signal at the FDI's input
may not be there; the owner is checking it.

The Falcon's own output was silent with 0.10, as it should be, but the Analog 8's channel 3
still plays noise at full volume. The DAC wasn't it. What is left: the DSP's two 16-bit words
may not fill the FDI's frame, so its data line floats in a slot the FDI takes for channel 3. At
the stream's start the DSP now counts the port's frame for the log: its slots between two
frame syncs (8 asked, DC 7, the sync starting the count again), and its polls in 256 slots,
which give the slots' length whatever the frame sync does. Two slots a frame at 44.1 kHz are
about 360 of the DSP's clocks each; eight, 90. On Hatari the count of slots reads 1 or 2,
since its frame sync isn't the Falcon's, and the polls a steady 19,063.

### 0.11 on the reference Falcon (2 Nov 2026), and 0.12

Every clock 0.11 measured was 3 to 4 % fast, before the DSP had started. The FDI's 48 kHz read
49,679 and 49,901 Hz; its input's 44.1 kHz read 45,392 to 45,837 Hz, past the 2.5 % allowed; at
the start, 49,387 Hz. So EPlay found no clock at 44.1 kHz and played on the Falcon's 49,170 Hz,
resampled. The same log has the queue at 1.9 MB (8 MB before) and the tick at 31 % of the 68030
(12 to 14 %): another set-up. Most likely the 200 Hz clock lost steps to interrupts held off for
more than its 5 ms. A measure is now timed by the MFP's Timer A, free while nothing plays, counting
12,288 a second, 256 a round. Interrupts held off for up to 20 ms lose nothing. If another
program is using Timer A, the 200 Hz clock times it as before, and the log says which. The
Falcon's own 49,170 Hz as a reference was tried first: on Hatari the external clock then read
0 Hz until EPlay started again.

Playing went wrong in 0.11 as well: 704 of 864 granules late, 112 packets broken, and frames
coming 1.8 times as fast as the file's rate. Its new frame count ran the SSI with 8 slots a frame
asked (DC 7), then changed its control registers while the port was the SSI's. The DSP56001's
manual changes them only in the SSI's reset state. 0.12 takes the count out: the DSP program is
0.10's again. The count gave its answer first: **8 slots a frame** (2,152 polls in 256 slots, the
length of eight), so EPlay's two words leave six undriven, and channel 3 is the first of them.


### 0.12 on the reference Falcon (2 Nov 2026; the DFB1X off)

"Sound all good." Four files through the FDI, each opened while the one before played: the
clocks timed by Timer A (the FDI's 48 kHz at 47,961 and 47,992 Hz, its input's 44.1 kHz at
44,089), each file at 44.1 kHz on the external clock, no granule late, no packet broken; the
file's samples at 44,097 to 44,144 Hz; the tick's longest gap 2.3 ms. On the stock 68030 the
tick is 33 to 36 % of it (the frames made 10 to 15 %, sent 7 to 9 %), three times the DFB1's.

The first queue was 1.94 MB, the others 1.28: the VDI's block of ST RAM (512 bytes, for its
bitmaps), taken at the first draw that wanted it, came while the first file played, just past
its queue, and split the free ST RAM in two. It is taken at the start now. The log also gives the
largest free ST and TT RAM at the start (TT RAM: the DFB1's).


### The DSP's budget without the FDI (2 Nov 2026)

**The fast DCT, dropped.** The synthesis DCT's odd half (a 16-point DCT-IV) was done the fast way
in the model: pairs' sums and differences, two 8-point DCT-IIIs, a rotation. 88 multiplies for
256, and within ISO's limits as before (0.19 of the rms limit at most). On the DSP, though, the
matrix it would replace runs as `rep` multiply-accumulates, one instruction cycle each, about 640
clocks a slot. The fast form's sums, DCTs and rotation came to about 530: some 1 % of the DSP,
not worth a bit-exact decoder's risk. Reverted.

**Leaner instead, bit for bit:**
- **The slot's set-up** (3.3 % of the DSP to 1.8): its rows' places in the V ring are the slot's
  start, plus 32 in an odd slot, plus a constant, modulo 64 (or 1,024 into the next slot). So
  r4 holds that start, and `lua` with m4 makes each place, where adds and masks did each one.
- **The resampler's loop:** both channels' taps pointers made at once (r4 and r6; the input's
  base in r2), and a DO loop of the DSP's for the outputs, with no test and jump an output.
  Their number: from a position at -4 or more (every slot's: the last ended at 28 to 28 + S,
  less 32) it is c or c + 1, c S < 32 <= (c + 1) S (RSSET works c out once). One comparison a
  slot chooses, and the stream's first slot (at 0) is counted one by one.

| Files (Hatari's DSP, 32 MHz) | Before | Now |
|---|---|---|
| mix320.mp3, resampled to 49,170 Hz | 94.2 % | 92.1 % |
| square.mp3, resampled to 49,170 Hz (the worst) | 109.3 % | 107.2 % |
| mix48.mp3, resampled to 44.1 kHz | 87.9 % | 85.9 % |

The butterflies' first loop (2.2 %) reads both its inputs from external X while it runs from
external P, a cycle more each; in internal P there's no room for it.


### File names in lowercase (2 Nov 2026; the guidelines' 6.6)

On MiNT an ext2 drive tells `EPLAY.INF` from `eplay.inf`, and a tester found the family's programs
missing their own files there. Every name EPlay gives a file is lowercase now: `eplay.inf` (and
`eplay.in$` while it is saved), `eplay.log`; and in the release `eplay.prg`, `notices.txt`,
`icons/eplay.rsc`, `eplaynv.rsc`, `eplay.icn`, `eplaymk.icn`, in `eplay-x.y.zip`. Texts the user
reads (the README, the log's lines, the status line) still write the names in capitals, as Atari
users do. A file the user chooses or drops is opened by its name as it came. An earlier install on
an ext2 drive is not looked for under its old names: its folder is deleted and the new release put
in fresh (the release's notes say so once).


### Quality: Normal and High (2 Nov 2026), chosen by itself (4 Nov 2026)

*Since 4 Nov 2026: no longer a setting.* An MP3 on the DSP and the Falcon's own clock
plays at High; where the DSP falls behind (3 granules late, past the file's first 8 frames:
`settings_qlate`), it goes on at Normal from where it is, as a seek does (a moment's break), until
another file opens. The log says so ("the DSP behind at 49,170 Hz ..."), and the bar and the
info line show 32.8 kHz. Settings has Output alone; an INF's `QUALITY=` is read no more.
`QLATE=` (read, never written) is the play rig's: its `auto` case sets 0, as Hatari's DSP now
keeps up at High with every file the rig can make (square waves and pink noise at 48 kHz, 320
kbit/s, all short blocks: 2,080 waits to spare a frame at least). What follows is the setting as
it was.

The choice for the crackles without the FDI: a Quality setting, **High** (the default) or
**Normal**, "Normal is 15 kHz", for both the 68030's output and the DSP on the Falcon's own
clock. Through the FDI the music is always whole. In Settings, under Output, the same way: one
sentence ("Quality: Normal plays up to 15 kHz, for a slower machine."), then Normal and High.
`QUALITY=` in eplay.inf.

**Normal on the DSP:** a file above 32,780 Hz plays at the Falcon's 32,780 Hz, and the decoder
leaves out the subbands above about 15 kHz (22 of 32 at 44.1 kHz, to 15.2 kHz; 20 at 48, to
15.0: `MP3_SBLIM`), as it leaves out those that are all zeros: no transform, their overlap out
once. So nothing is left above 32,780 Hz's Nyquist (16.39 kHz) to fold back. The resampler goes
down with its band at all of that Nyquist. Its taps are made for the step (44.1 and 48 kHz to
32,780 Hz: `t_rsdn441`, `t_rsdn48`). The 68030 loads them over RSDN before the stream (LOADY),
and RSSET takes the subbands' limit. With 8 taps, 0.9 of the Nyquist would have been 5 dB down at
14 kHz, and an 18 kHz tone, had the subbands been there, only 13 dB down, folded to 14.8 kHz.
The band as built is 3 dB down at 14 kHz.

| Files (Hatari's DSP, 32 MHz) | High, 49,170 Hz | Normal, 32,780 Hz |
|---|---|---|
| mix320.mp3 (320 kbit/s) | 92.1 % | 86.4 % |
| xingvbr.mp3 (VBR -V 0) | — | 81.0 % |
| mix48.mp3 (48 kHz, 192 kbit/s) | 85.9 % (to 44.1) | 81.7 % |
| square.mp3 (all short blocks) | 107.2 % | 99.5 % |

Tested as before: the model's resampler against the double-precision one at 32,780 Hz (0.15 of
ISO's rms limit at most), the DSP against the model bit for bit (`make dsptest`, SIMRS=3), and the
play rig's `normal` case (eplay.inf with QUALITY=NORMAL: 32,780 Hz, its tones whole). The
68030's output follows the setting when its decoder is in.


### The 68030's decoder: what a 68030 can do (3 Nov 2026)

Before writing it, its heaviest part measured: the synthesis filter's window, 16
multiply-adds for each output sample (`tests/bench68`: MULS.W of 16-bit samples by 16-bit
factors, the samples strided as the filter reads them, in Hatari). 44.1 kHz stereo is 2,756
slots of 32 a second:

| Machine | Slots a second | 44.1 kHz stereo's window alone |
|---|---|---|
| Falcon-4 (stock, 68030 at 16 MHz) | 909 | 303 % of the 68030 |
| Falcon in Hatari (32 MHz, its most) | 1,833 | 150 % |
| the owner's DFB1 (50 MHz), scaled from 32 | about 2,860 | about 96 % |

The rest of a decoder (Huffman, dequantising, the transform, the DCT) about doubles it. So no
68030 plays MP3 at High, nor at Normal's 15 kHz (two thirds of the rate). Half the rate (16
subbands, about 11 kHz) halves the window: about 50 % of a DFB1 for it, 150 % of a stock
Falcon. Mono halves it again. Put to the owner as a decision (the capability is the owner's): every
Falcon has the DSP, which EPlay holds only while it plays.

**Dropped (3 Nov 2026).** Settings' Output is Auto, FDI or DSP; an eplay.inf that says
OUTPUT=68030 reads as Auto, and the next save writes what is chosen. Without the DSP free an MP3
says so, as before; WAV and AIFF play on the sound DMA as ever.

### The Analog 8's channel 3: why the DSP can't fill the frame (3 Nov 2026)

The DSP port's frame is 128 bits, eight 16-bit slots (0.11's count; the Falcon's matrix frames
four stereo tracks). EPlay's SSI sends two words a frame (network mode, DC 1) and leaves its
data line undriven in slots 2 to 7, which the FDI takes for channels 3 to 8. Driving them
means DC 7 and a word in every slot: eight transmit interrupts a frame, 352,800 a second at
44.1 kHz. The fast interrupt is one fixed instruction, `movep y:(r7)+,x:TX`, so it can only
read the ring in a straight line:
- **Zeros in the ring** (eight words a frame, six of them zero) would make the FDI's ring 9,216
  words, four times 2,304. External Y is full (PCM at $3000, then the resampler's taps and the
  packet).
- **A long interrupt** that picks the slot's word (the ring's or a zero) costs some 20 clocks a
  slot, about 22 % of the DSP: more than Quality High on the FDI has to spare (square.mp3
  needs about 95 % on its own).
- **A small frame buffer** read in a circle by the fast interrupt needs its two words refreshed
  once a frame, and the 56001 has nothing that comes once a frame (no frame sync interrupt, no
  timer on the frame's clock).
- **TSR** (the SSI's time slot register) skips a slot by leaving the line undriven, as now.

So it is the matrix's or the FDI's to settle. The test asked for: a 44.1 kHz WAV through the FDI
plays on the sound DMA (DMA to EXTOUT on the FDI's clock), not on the DSP. If channel 3 is
quiet then, the DMA drives all eight slots, and the DSP's sound can go the same way: the DSP's
SSI recorded by the DMA into a ring in ST RAM and played from it by the DMA (no DSP time, a
little more delay at Play and Pause). If it is noisy with the DMA too, it is the FDI's
set-up (its channels, from its boot program) or the matrix's tracks (`Settracks`).

**The answer (3 Nov 2026, 0.19):** with a WAV or an AIFF (the sound DMA, one stereo track,
`Settracks(0, 0)`), all eight of the Analog 8's channels are active. So the DMA drives every slot,
but it isn't yet known with what: the pair repeated in each of the four slot pairs, or one channel
in all of them. `lrtest.wav` (44.1 kHz, 16-bit stereo, made with Python's `wave`) tells them apart:
4 s of a 440 Hz tone on the left alone, 1 s of silence, 4 s of 1,760 Hz on the right alone, 1 s,
then both. Whatever it shows, the DMA can choose what each slot carries: with four tracks
(`Settracks(3, 3)`, eight words a frame), tracks 2 to 4 are zeros written once at open, and the
tick writes only the first pair (the ring four times as large in ST RAM: 1.6 MB for two seconds at
49,170 Hz, or 0.8 MB for one). The DSP's sound can go the same way (above), which would end the
noise on channel 3 with Output DSP as well. Whether channels 3 to 8 carry the music or stay silent
is the owner's call.

**lrtest.wav's answer (3 Nov 2026):** channel 1 has the left, channel 2 the right, and
channels 3 to 8 all have the left again. A stereo player's channels past 2 are silent, so the
sound DMA now plays four tracks (`Settracks(3, 0)`, the DAC on the first, `Setmontracks(0)`):
16 bytes a frame, the music in the first four, the other twelve zeros written once when the
ring is taken (`Mxalloc` mode 0, as before). The tick writes a frame's two words and steps on
16 bytes (`pcm_convert_to`, its step 8 words; `tests/pcm` checks that the other six words are
left as they were). The ring is half a second long now, 393 KB at 49,170 Hz, the ST RAM one track's two seconds took
(a second, 786 KB, cost a stock Falcon under NVDI the room a menu needs, and 125 ms more at the
start to clear): the queue in TT RAM holds the file ahead, the ring only the tick's lead. The
DSP's own sound (MP3, and a WAV it resamples) still leaves slots 2 to 7 undriven.

**Parked (5 Nov 2026: "if it is too much, let's not focus on Analog 8 issues").** With
Output DSP, the Analog 8's channel 3 is still noise (0.25). The way out found: the DSP's SSI to the
DAC and to the DMA's record channel, the tick copying each recorded frame into the four-track play
ring, the DMA playing that to the port, the music in the first track and zeros in the other three
(some 200 KB/s copied by the 68030, the port about 80 ms behind the DAC). A WAV or AIFF resampled
on the DSP can't go that way: the play DMA feeds the DSP's receive (XSTREAM). It changes how
every MP3 plays and only the reference Falcon can judge it, so it waits until it is asked for again.

### A 24-bit AIFF on the reference Falcon (3 Nov 2026), and 0.18

The owner's 24-bit stereo AIFF at 44.1 kHz crackled through the FDI and with Output DSP alike (both
play it on the sound DMA: stereo at 44.1 kHz is past what the DSP resamples): 330 underruns in 6 s,
the first at 0.86 s, the ring's lead down to nothing, the tick's longest gap 4.2 ms. The tick made
each sample through `sample()`, a call and a switch each, where 16 bits have loops of their own.
On Hatari's stock Falcon a 24-bit stereo AIFF at 49,170 Hz took the tick 67 % of the 68030 that
way, its ring's lead down to 650 ms; 24 bits stereo now have a loop of their own, rounded as
`sample()` rounds them (the same samples as sox's: `tests/pcm`): 29 %, the lead 2 s. The play
rig has the case (`aiff24`, ten seconds). The log now says how the disk kept up as well: the KB
read, the time the reads took and the rate that makes, against what the music takes (24-bit
stereo at 44.1 kHz 258 KB/s), and the queue's least lead.

A station's log says how the network kept up (7 Dec 2026: a station's queue ran dry on a slow
network, and the stop's line said only "0 ms of reads", the reads too short for the 200 Hz clock):
every 20 s a line with the KB come in that time and since the start against what the music takes
(in per cent, over the clock's time, not the reads'), the queue's lead and its least, its dry
stretches, the underruns and the DSP's late granules; a line as the queue runs dry (a lead under
200 ms) and one as it holds a second again; the stop's line the whole play's figures. Each has its
NatFeats line (`EPLAY net`). The stream rig's `slow` case sends at 70 % of the music's rate and
checks them.

### Phase 2's report (3 Nov 2026)

**Set out to do:** MP3 three ways, chosen in the settings: through the FDI at the file's rate,
on the DSP on the Falcon's clock (resampled), on the 68030; WAV and AIFF through the DSP; the
settings in eplay.inf.

**Done** (0.4 to 0.17; 0.11 withdrawn, 0.12 its rollback):
- The FDI's way, as Cubase's: the FDI put at the file's rate, each clock measured (0.4 to 0.8;
  timed by Timer A since 0.12). Clean on the reference Falcon with the DFB1X off (0.12).
- The DSP's way: the faster decoder, resampling on the DSP, WAV and AIFF through it (0.9); the
  DAC out on the FDI's clock (0.10); 2 % more room (0.15).
- The log of a stream's troubles (0.10), the free ST RAM kept whole (0.13).
- Settings: Output (0.14), Quality (0.17); file names in lowercase (0.16).

**Left:**
- The 68030's decoder: no 68030 keeps up at High or Normal (above). Dropped (3 Nov 2026).
- The Analog 8's channel 3 (above): a test with a 44.1 kHz WAV, on the owner's Falcon.
- Output DSP's crackle in the right channel (0.15's log): whether 0.14 had it, and whether it
  comes at the same places each time.

**Next, proposed: phase 3, the player window** (The program, above): the transport in the window's
top row (play/pause, stop, the position bar, clicked or dragged to seek), the volume in the
window, the info line as the status, Play/Pause (Space) and Stop in a Play menu, and the About
box's line 2. The playlist and Next/Previous come with phase 4.

## Phase 3: the player window (3 Nov 2026)

Phase 3 started ("a very nice and beautiful player UI similar to modern players"), chose
design D of four (the canvas "EPlay player designs": A Now Playing, B Hi-fi deck, C Studio
meters, D Compact bar and list), with album art, and with B's small kbps and kHz labels.

**The window, as chosen:** the window's own parts (name, closer, mover, iconifier, fuller,
sizer, the info line as the status: "Playing 2 of 6 · 44.1 kHz · FDI"). Its work area:
- **The bar** across the top, 68 pixels high, dark (`#1d2230` in 256 colours; black in 16
  colours and mono, its text white):
  - at the left, the **album art**, 56 × 56: the file's own picture (ID3v2's APIC, a JPEG or PNG,
    through common's `pic.c` at that size, dithered to the screen's pens), else EPlay's;
  - the **title** and **artist** (ID3 tags, else the file's name), and under them the small
    labels **320 KBPS** and **44.1 KHZ** (the file's; a VBR file's average);
  - in the middle, **Shuffle, Previous, Play/Pause** (a round button), **Next, Repeat**, and
    under them the **position bar** with the time played and the length, clicked or dragged to
    go to a place;
  - at the right, the **output** label (FDI, DSP or DMA) and the **volume**: a speaker and a
    bar.
- **The list** under it, with its columns (#, Title, Artist, Album, Time), the playing row in
  the bar's colours, and the AES's own slider column at the right (5.1).
- **The small player** (phase 5) is the bar alone, the album art 40 × 40.

Every button in the bar works as 5.8 has it (drawn pressed on the press, its action on the
release over it). In mono and 16 colours every state shows without colour (5.2): Play/Pause by
its symbol, Shuffle and Repeat with a bar under them when on, the position and the volume by
their bars' lengths.

**The order** (each a release):
1. The tags: ID3v2 (2.2 to 2.4) and ID3v1, with host tests; WAV's and AIFF's names where they have
   them.
2. The bar: the new window, laid out and drawn (only what changes: the times, the position,
   Play/Pause), Play/Pause and Stop, the position bar going to a place (MP3: by the Xing or VBRI
   table, else by the bit rate; WAV, AIFF: by the sample), the labels, the output.
3. Pause: the sound stopped where it is and the DSP given back (the DSP rule), Play going on
   from there. (Built: below.)
4. The album art.
5. The volume (the Falcon's own output by its attenuation; the FDI's on the DSP, so that 0 dB
   stays bit for bit).
6. The list, with the one file opened; the playlist, Shuffle, Repeat, Previous and Next are
   phase 4's.

**Part 2 as built** (`ui/bar.c`): every shape is the VDI's filled rectangles and lines (a triangle
or the round button is its rows), so nothing needs a bitmap in ST RAM. Pens 16 to 22 hold the
bar's colours in 256 colours and more, put back at the end; 16 colours take the nearest of pens 0
to 15 with the bar black. The times and the position are drawn each second off the screen
(common's offdraw) and shown in one step. Until Pause (part 3) the round button plays and stops,
as Space does; Shuffle, Previous, Next and Repeat are drawn dim. The volume shows 0 dB, as it
plays, until part 5. A press on the position bar shows the time under the pointer while it is
held; on the release `play_seek` opens the file again there: a WAV or AIFF at the sample frame,
an MP3 by its Xing frame's table (VBR; `mp3_info_toc`, checked in `tests/mp3/test_info.c` to
2/256 and a frame) or by its bytes, at the first frame that a second frame header follows. The
DSP starts it as after any seek: its first frames muted until the bit reservoir is there.
The release only shows the place; the going there is the next turn's (5.8): together they were 55
ms on a stock Falcon, apart the seek's turn is 35 (it reads 4 KB at the place to find a frame,
not 64, and the file's tags aren't read again).

**Part 3, Pause, as built:** the round button and Space are Play/Pause; Stop is in the Play menu
and goes back to the start. Pause stops the sound and gives the DSP back (the DSP rule): the file
is closed and its place kept. An MP3's is the frame playing: the tick keeps where each of the last
32 frames it sent began in the file, and the DSP's count of frames decoded says which plays, so
a VBR file is taken up exactly, not by its Xing table's per cents; a WAV's or AIFF's is the sample
frame. Play opens it again there. The position bar while paused or stopped moves the place and
opens nothing. The speed rig pauses and goes on: the same millisecond, the file opened once.

**Part 4, the album art, as built (`ui/art.c`):** the picture's bytes read in 32 KB steps,
unpacked at the art's size by common's `pic.c` (TJpgDec a row at a time, PNG whole), each row
dithered as it comes, then built a pen at a time into a small form in ST RAM taken at the start;
from then on one copy a redraw. GEM has a whole turn from inside the decoder every 40 ms. But a
stock Falcon's 68030 unpacks a 500 x 500 cover of 48 KB in 6.8 s, and TJpgDec takes its input
512 bytes at a time (it can't take less: with 128 its headers don't fit), each 70 to 100 ms there
and up to 70 on Hatari's 32 MHz Falcon: over the 40 ms GEM may be kept waiting. So the 68030
unpacks the art only where a 50 ms measure at the start finds it three or four times a stock
Falcon (5,800 turns of its loop; a stock Falcon 1,342, Hatari's 32 MHz one 3,312, a DFB1 about
5,200): a 68060's Falcon. Elsewhere EPlay's picture stays, and the log says so. The DSP's way, for
every Falcon, is put to the owner: the art unpacked on the DSP (common's `dspjpeg`) before an MP3's
own program goes in, or while a WAV or AIFF plays on the DMA.

**The album art on the DSP, and its cache (3 Nov 2026):** "decode on the DSP. Store a cache
version on file in EPlay cache folder." So an MP3's art is unpacked on the DSP before its own
program goes in (its music starts that much later, the first time); a WAV's or AIFF's while it
plays on the DMA. The art made is kept in `cache\` next to the program, as the guidelines' 6.5
has many small items: one pack (`art.pak`, a record a picture) and its index (`art.idx`), keyed
by the picture's length and its first 4 KB, so every track of an album with the same cover finds
it. A picture found there is shown at once, without the DSP.

**As built (art.c):** the picture's bytes read in 32 KB pieces, then unpacked on the DSP by common's
`pic.c` (TJpgDec with `dspjpeg`, at 1/4: `k = 2`, averaged down to the art's side), GEM given its
turn at the decoder's next poll after 20 ms of work (with 40 the turns came 60 to 70 ms apart:
the AERA Orchestrator's polls every 8 MCUs and between the set-up's steps come every 15 to 25 ms). On
Falcon-4 a 500 x 500 cover of 48 KB: read by 95 ms, unpacked in 0.9 s, its turns 35 ms at most,
shown after 2.0 s; from the cache the next time at once.

### The window narrower, the volume, the list, the small player (3 Nov 2026)

After 0.19 the window was found too wide (76 columns, 608 of a VGA screen's 640 pixels) and was asked
for thinner, for files added in bulk (playlists later), the small player, and the volume
working. Of two drawings on a 640 x 480 screen (48 columns in two rows; 56 in one) the choice was **56
columns, one row** (448 pixels):
- the album art 56 x 56; under the title and artist the KBPS and KHZ labels;
- in the middle Previous, Play/Pause and Next, the position bar under them with the times beside it;
- at the right the output (FDI, DSP, DMA) over the speaker and the volume;
- **Shuffle and Repeat** go to the Play menu (greyed until the playlist, phase 4);
- the list's columns #, Title (20), Artist (11), Album (12), Time.

**The volume** is "like the progress bar, click and drag", and + and - too:
- 17 places, from 0 (silent) to 16 (full, 0 dB), steps of 1.5 dB; it changes as the pointer
  moves; + and - go two steps (3 dB). Kept in EPLAY.INF as `VOLUME=`, saved at the end when it
  changed (not at each step).
- **On the Falcon's own output:** the codec's attenuation (its steps are 1.5 dB, 0 to 22.5);
  silent by the DAC's adder off.
- **On the FDI it is digital, in the same steps.** An MP3's `global_gain` is lowered in each
  granule's side information as the packet is made (one step of it is 2^(1/4), 1.505 dB). This
  costs the DSP nothing, and the DSP's arithmetic stays bit for bit; silent is `global_gain` 0.
  WAV and AIFF are scaled as the tick writes them (Q15).
- **At 0 dB nothing is touched.**
- **A change never clicks** (the family's rule for a control on the sound):
  - MP3 on the FDI: the new global_gain comes in from the next packet (a frame, 26 ms at
    44.1 kHz). A frame's granules go through the transform's overlap-add with the last
    granule's half (576 samples), and through the synthesis filter's 512 samples of memory, so
    the change glides over about 13 ms by the decoder's own arithmetic. There is no edge in the
    middle of a frame: the step is at a granule's edge, inside that overlap.
  - WAV and AIFF on the FDI: the gain glides to the new value over 256 frames (5.8 ms at
    44.1 kHz), a step each frame (`pcm_gain`; `tests/pcm/test_gain`: no jump between two
    frames over 1/128 of full scale, the new volume exact after the glide, 0 dB bit for bit).
  - The Falcon's own output: the codec's attenuation changes at once by its own steps (1.5 dB
    each). A click far along the bar is one step of several dB at once; it can be made to go a
    step at a time from the tick if it is heard.

**Files added in bulk:** files dragged onto the window are added to the list (AP_DRAGDROP under
MiNT and MagiC, VA_DRAGACCWIND from an AV desktop: common's `dd.c`). The menu's Add item takes
several files at once where the file selector can give them (Selectric's protocol), and one at a
time with any other.

**The list, as built (0.21, `ui/list.c`, `src/probe.c`):**
- Up to 1,000 files, in TT RAM where there is some. Each is shown by its name, then by its tags
  and length once they are read: one file a turn in the background (one open, a few short reads;
  `probe.c` takes the length from a WAV's or AIFF's header, or an MP3's Xing, Info or VBRI frame,
  else its bit rate; `tests/probe`).
- Files come from the command line (the desktop's drop on EPLAY.PRG, several at once), VA_START
  (the first plays at once), a drop on the window (added; played if nothing plays), and File >
  Open... (^O, the family's Open): the file chosen, or with none chosen every MP3, WAV and AIFF in
  the folder, in name order. A folder given or dropped adds its files the same way. Several
  files picked at once in the file selector wait for the answer on which selector is used
  (TOS's can't; Selectric's protocol can).
- At a file's end the next plays. A double click or Return plays a row; Up and Down select;
  Delete removes (the one playing stopped first); a right click or Insert opens the row's menu
  (3.3: Play, Remove from the list, Clear the list), whose commands are in the Edit menu too.
  Previous and Next go through the list. The window has a sizer and the list a slider.
- Another file's start is a job (5.x: 50 ms between event calls): the press is answered by its
  two rows; the next turn opens the file; then the info line, the bar's left (art, text), its
  right (output, volume) and Play/Pause with the times, a part a turn; a turn that draws reads no
  file. A row taken out draws the rows under it two a turn. On Falcon-4: a double click 40 ms,
  Next 45, Return 50, Delete 30.

**The small player** is the bar alone, the album art 40 x 40 (as above).

**The mini player, as built (0.22):** View > Mini player (a check mark when on) makes the window
the bar alone: the art, the title and artist with their labels, Previous, Play/Pause and Next with
the position, the output and the volume; no list, no info line, no sizer. Its top left corner
stays where the window's was. EPLAY.INF keeps it (`MINI=1`), so EPlay starts as it was left. The
list goes on underneath (the next file plays at a file's end). The art is still 56 x 56, the
bar's: 40 x 40 needs the cover made again at that side (the cache's 64 x 64 records allow it),
and comes if the mini player is wanted smaller. On Falcon-4: Pause and Play 25 ms, the switch
to the whole window 140, back 80 (within 300).

The order: the 56 columns and the volume (0.20); the list with the files added (0.21); the small
player (0.22).

### Add files: several files at once (4 Nov 2026)

TOS 4.04's file selector gives one file. Of three ways (EPlay's own dialog, Selectric's
protocol, both) EPlay's own was chosen, and how it looks was set over four drawings: a dialog box with
the platform's look (3D where the AES has it), Selectric's width (about 40 columns), the drive in
one pop-up button, and a selection with no check boxes.
- **The tree** is the AES's own objects, built at run time (`ui/addfiles.c`, since 7 Nov 2026
  common's `ui/filepick.c` with EPlay's `FP_SPEC`) and given the 3D
  flags by common's `dlg_3d`; it opens in a window under MiNT and MagiC (`dlg_open`). The list in
  its white well is drawn by EPlay, as the Font dialog's lists are (`dlg_more`, `dlg_cut`).
- **From Selectric:** the drive pop-up at the folder line's start; Folders, the last ten added
  from (EPLAY.INF's `FOLDER1=` to `FOLDER10=`, and `ADDDIR=` the folder it opens at); the type
  (Music files, MP3, WAV, AIFF, All files) and the sort (name, date: the newest first, size: the
  biggest first, type), folders always first; a name mask (`*` and `?`) that narrows the list as
  it is typed; each file's size and date; the selected files' count and bytes; any number of
  entries, as memory holds.
- **The selection** as the desktop's: a click selects the file alone, Shift-click adds or takes
  out one, a drag selects the rows it passes; Up and Down move, Shift with them extends; ^A, All
  and None; a double click opens a folder, or adds the file at once. What a mask hides is no
  longer selected. Add puts the files at the list's end in the order shown, and plays the first
  if nothing plays. The music goes on while it is open (its queue fed every 20 ms).
- **Speed on Falcon-4:** opened 135 ms (the tree 125 by the AES, the list in a turn of its own);
  a folder opened 45; a click 25; Shift-click 30; Add 130. A click draws only the rows whose
  selection changed (the whole list was 50).
- `src/dirlist.c` holds the folder's entries, the sorts, the types, the mask and the selection,
  tested on the host (`tests/dirlist`). Both are common's since 7 Nov 2026 (AERA-Atari 74daba8, the
  family's file dialog: the AERA Orchestrator, 5 Nov), the types given by the app as a table; the move changed
  no pixel (common's `tests/filepick` `--old`, on the owner's TOS 1.04 and 4.04 and under NVDI).

### Drawing whole (4 Nov 2026; the guidelines' Speed, 4fd0a96)

"Drawing on screen should be the fastest possible": a picture is drawn from start to end with no
event call between, and "a rule never costs speed". Four were drawn a piece a turn: another file's
start (the info line, then the bar's left, its right, Play/Pause with the times), the info line
after Play from a pause, a removed row's rows (two a turn), and the Add files list (the turn after
the tree, and after a folder's path). They are drawn whole now: another file's start the turn
after its open (in the open's own turn the two added up: the uncached cover's start turn 105 ms,
Next 100), the resume in its click's turn, the rows in one redraw clipped to them, the dialog's list with the tree
on TOS (in a window, the AES's redraw draws both, as before). "EPLAY picture <name> <ms>" on the
rigs' console is each picture's time from when it is due to its last piece.

| Picture (Falcon-4:16) | In pieces | Whole |
|---|---|---|
| another file's start | 90 to 230 ms | 85 to 175 |
| the info line after Play | 20 to 45 | 15 to 45 |
| the rows after Delete | 60 | 45 |
| Add files opened | 150 to 155 | 150 |
| a folder opened in it | 65 | 65 |

Whole, a picture is one stretch: the speed table's rows that hold one are over its 50 ms (a row
played 75, Next 75, Return 85, Delete 70, Play after a pause 55; Add files opened 155 to 160 of
150, a folder 70), reported to the AERA Orchestrator as the rule asks, not sliced. The uncached cover's start
turns: 20 ms.

### The 24-bit tick on a stock Falcon (4 Nov 2026: the DFB1X off)

"This app should appeal to Falcon users": a 24-bit AIFF at 44.1 kHz on a stock Falcon (no TT RAM:
code, queue and ring in ST RAM) took 57 % of its 68030 in the tick, and the disk 246 KB/s of the
295 it needed: 185 underruns. The 24-bit stereo loop is the 68030's own now (a frame of 6 bytes
starts on an even byte: the even half of a sample a word read; rounded as the C, its top kept):
the tick on Hatari's Falcon-4 29 % before, 18 % after. `tests/hatari/pcm_test.py` holds the
loops (16-bit WAV, 24-bit AIFF and WAV) against the C, bit for bit, on Hatari's 68030: the play
rig can't hear the DMA's cases on Hatari 2.4.

### WAV and AIFF at any rate on the DSP: XSTREAM (4 Nov 2026)

"Resample on the DSP" for a WAV or AIFF the Falcon's clock hasn't the rate of (0.22 played CD's
stereo on the DMA at 49,170 Hz: 11 % fast, two semitones high). Through the host port, a word a
sample, CD's stereo took 70 % of a stock Falcon's 68030 (50 % the words, 17 % making them), the
About box 520 ms, twelve of the WAV session's twenty timings over. So the sound DMA carries the
samples instead:

- **The ring** (`snd_open_feed`) is one track to the DSP's receive (`Devconnect(DMAPLAY,
  DSPRECV)`), at the DSP's output rate, the clock the DSP's SSI sends on. The SSI's frame size
  (CRA's DC) is the transmit's and the receive's both, two words, so a frame can't carry a flag
  of its own: the tick spreads the file's frames over the ring's (`pcm_spread`, its loop in
  asm), a frame with a sample where the step (the file's rate in, the DSP's out) has one, both
  words' lowest bit set; zeros where it hasn't. A sample's lowest bit is the cost: about 90 dB of
  range, more than the Falcon's codec gives. A file at the DSP's output rate or above (96 kHz)
  can't be carried a sample a frame: it plays at the nearest rate, as before.
- **The DSP** (XSTREAM, 15) is PSTREAM with the SSI's receive on (CRB $F800): a long interrupt
  (P:$0C, P:$0E; `rd` moved to the end of internal P for them) puts each word into a ring of 2,048
  over the Huffman tables (a PCM stream doesn't use them, and each Play loads them again), r6
  kept and m6 back to linear (the PCM path's always is). `getrx` makes the 576 frames' packets
  the host would have sent and hands them to the PCM path as they were: the resampler, its taps
  and the ring the SSI plays are PSTREAM's. A pair with one zero is a word out of step (the DMA
  started a word on): its first dropped, counted as a packet broken. The end word still comes
  from the host: two packets of silence that has samples, zeros, then the count 0 once the DMA
  has played them.
- **The four-track ring** the DAC plays has its three silent tracks cleared again after a feed
  (the bytes a feed wrote: its frames were four bytes).

| Falcon-4:16 (Hatari) | The tick | |
|---|---|---|
| aiff44: 24-bit stereo, 44.1 kHz, Output DSP | 24 % | 1000 and 1500 Hz, 10.06 s, no gap |
| wav22: 16-bit mono, 22.05 kHz | 12 % | 1000 Hz, 3.02 s, no gap |

(The C spread took 40 % with the 24-bit conversion; the asm 34 %; the tick at 250 a second, as
the DMA's, not the MP3's 500: 24 %.) `pcm_test` holds the spread's asm against the C, the source
running out among its 48 runs. A first build stalled after its first packet: the ring's count,
`and` on B1 alone, kept B2's sign when the interrupt's place had wrapped past getrx's.

### The FDI: bit for bit, never Normal (5 Nov 2026)

"On FDI it can not drop to normal and stay true to exact bits." Quality by itself stays off on the
FDI's clock, and the FDI is set for each file as it opens, to the file's rate: a 48 kHz file on the
FDI's own 48 kHz, a 44.1 kHz file on 44.1 kHz, back and forth from one file to the next (`snd_fdi_set`
for every open; the rate kept only while it is the one measured). On the owner's FDI 44.1 kHz comes only
from its S/PDIF input (its lines at 0; Cubase Audio 2.06 the same, read 5 Nov 2026); while that input
has no 44.1 kHz clock a 44.1 kHz file is resampled to 48 kHz, and the DSP's time is what decides
whether it keeps up (the faster decoder, next).

### A stock Falcon's DSP at 49,170 Hz (7 Nov 2026)

Decided 7 Nov 2026: most users have no FDI, so a stock Falcon's DSP must play MP3, made as fast as it
can be. The owner's DFB1 speeds up the 68030 only: its DSP is a stock Falcon's, so the reference
Falcon's DSP mode is the case. On it a 320 kbit/s file at 49,170 Hz left the
DSP some 940 waits a frame (Hatari's DSP: about 6,900 on the same kind of file), and a few granules
came late, each a click, then Normal by itself.

Where the time goes (tests/dspmp3, mix320.mp3 resampled to 49,170 Hz: 92.1 % of Hatari's DSP):
the synthesis window 12 %, the resampler 10 %, dequantising about 16 %, the bits and Huffman codes
about 19 %, the synthesis DCT 11 %, the transform (9-point DCTs, windows) about 13 %. Without the
resampling (the FDI at 44.1 kHz) the same file takes 82 %.

**Not done, measured:**
- *The Huffman codes on the 68030* (tests/huff68: the model's values from the main data's bytes,
  checked against the model on all 17,389 granules of the test files): a stock 68030 decodes 63
  granules a second of mix320.mp3 where playing needs 153, 243 % of it (mix128.mp3: 114 %). As
  with the window (3 Nov), the stock 68030 can't take a part of the decode.
- *Fewer resampler taps:* going up from 44.1 kHz the images of anything below about 19.5 kHz land
  above the output's Nyquist (24.6 kHz) and fold back to where they are heard (a 10 kHz tone's to
  15 kHz): the 8 taps' stopband is what keeps them out.
- *The synthesis DCT on zero subbands:* it runs on the butterflies' sums and differences, where
  zero subbands save nothing.

**Done, bit for bit with the model (make dsptest), the same cycles:**
- *The output ring 3352 words*, where it was 2576: all of Y above \$3000 but the packet. 2576 held
  the granule playing and the one decoded, so a heavy granule had nothing to borrow from the light
  ones before it; now the decoder may run 1.6 granules ahead. The resampler's taps, up or down, are
  one slot at Y:\$100 (external memory with the data ROMs off: OMR's DE, which EPlay never sets),
  loaded by the 68030 before every stream resampled; its last inputs went to \$2722.
- *A packet's words taken by the host receive's interrupt* (P:\$20, `hri`, 7 words), while the DSP
  decodes. They were taken only in its waits, a word each 1.2 us and only while the 68030's tick
  pushed: at 49,170 Hz a stock Falcon's DSP has almost no waits, and a 68030 held by GEM (the album
  art drawn) sent its words late, so the next frame waited for its packet. A word now costs some
  14 cycles, about 1 % of the DSP for a 320 kbit/s packet. `slout` (only where nothing is
  resampled) went to external P for the room: 0.6 % more there (square.mp3 97.9 %, from 97.3).
  HF2 (a packet wanted) goes off with a packet's first word, in the interrupt: the routine that
  took the last word cleared it before, and with the interrupt taking it the 68030 saw HF2 still
  on and sent the next packet over the end of this one (play_test's first MP3: the DSP stopped).
  Hatari 2.4.1 (the rigs', and the AERA Orchestrator's) raises no host receive interrupt for a word the host
  writes into an empty port (its dsp_core.c sets HRDF there without the interrupt; later Hatari,
  and a DSP56001, raise it while HRDF and HRIE are both set). So `pkpoll`, in the waits, also
  takes a word the interrupt left, with the interrupts held off a moment: on a real Falcon the
  interrupt takes nearly all of them while the DSP decodes, and under 2.4.1 the waits take them
  as they did. stream.c passes on both cores.

`tests/dspmp3/stream.c` (in `make dsptest`) runs STREAM as EPlay plays: the SSI clocked at the
output's rate, the packets sent on HF2, the status words read; it fails when the DSP stops, a
packet breaks, or frames are missing. Two knobs stand for a real Falcon: SIMLOAD=P, the DSP P %
slower than Hatari's, and SIMLAT=N, the 68030 ready with each word N cycles after the last.
mix320.mp3 resampled to 49,170 Hz, 150 frames (300 granules), granules late:

| SIMLOAD, SIMLAT | 0.26 | the ring | the ring and the interrupt |
|---|---|---|---|
| 100, 500 | 95 | 58 | 0 |
| 105, 0 | 114 | 77 | 49 |
| 105, 500 | 98 | 74 | 49 |
| 110, 0 | 121 | 78 | 83 |
| 110, 500 | 147 | 85 | 83 |

(At SIMLAT 1500, some 47 us a word, a packet takes longer than its frame and nothing keeps up.)
Better, not yet enough where the DSP is 5 % or more slower than Hatari's, as the owner's seems to be:
the decoder itself has to get faster still, or the file plays at Normal.

**0.29 on the reference Falcon (7 Nov 2026), Output DSP:** two files of about 264 kbit/s (MPEG-1, 44.1 kHz,
VBR), with seeks: 0 underruns, 0 late granules, 0 broken packets, the DSP's waits 844 a frame on
average, the disk 35 s ahead at most and 9 s at least. The owner heard crackles. They fit the output, not
the decoder: in Output DSP the DSP's output goes to the DAC and the DSP port together on the
Falcon's own clock (49,170 Hz), and the FDI on the port plays at its own (48,011 Hz measured): 2.4 %
more samples than it plays, a slip a click. What goes to the FDI in Output DSP is put to the owner (the
DAC alone, or the FDI's clock as Auto). Output DSP never touches the FDI's clock, so that log
holds no "the FDI to 44100 Hz" line; the FDI at 44.1 kHz needs a log with Output FDI.

The owner's next run (7 Nov): no crackles; Output DSP plays on the Falcon's own output and on the FDI,
FDI on the FDI alone; and the FDI "does not adhere to the file's sample rate and stays constant at
48 kHz. This should be handled." Every log since 0.4 read 48 kHz at Cubase's 2 and 3 (its 8-track
values for 44.1 and 48), and 44.1 kHz only at 0, from what came into the FDI's input. Cubase
Audio's FDI routine (\$2A08 in the copy read) sets only these lines (its control word sent as
samples, \$5190, is for another interface: with the FDI's driver answering it is jumped over), with
5 and 7 for the same rates in its 16-track modes. **0.30** tries 2, 5, 3 and 7 for 44.1 (3, 7, 2, 5
for 48), each measured, the first at rate kept, then 0, and logs every reading: the log will say
which line, if any, moves this FDI's own clock.

0.30 on the reference Falcon, Output FDI, a 44.1 kHz MP3: "the FDI to 44100 Hz: 2: 48017 Hz (48036 at 200
ms, 47997 at 500); 5: 39284 Hz (39272, 39283); 3: 48036 Hz; 7: 48011 Hz; 0: 39292 Hz (by the 200 Hz
clock 39280)". So the lines choose the clock's source and nothing else: with their middle bit set
(2, 3, 7) the FDI's own, 48 kHz; with it clear (0, 5) what comes into its S/PDIF input, here
about 39.3 kHz, a receiver with nothing to lock to (0.6 and 0.7 read 44.1 kHz at 0 with the owner's
sound card feeding it; 0.25 and 0.26 read 38.6). EPlay played on at 48 kHz, resampled, with 0
underruns. The input is a sound card's optical output at 44.1 kHz; unplugged and
plugged in again, "and now it is in 44.1". So the FDI's receiver had lost its lock on a signal
there (the 38.6 to 39.3 kHz since 0.25: its oscillator free), and EPlay's 0 plays the file at
44.1 kHz bit for bit once it has it. Put to the owner: a word in the window when the input has no
signal to follow (the FDI's own 48 kHz then, resampled).

**What is left to gain, measured (7 Nov 2026, mix320.mp3 resampled, 92.1 %)**, each about 1 %, so
waiting for 0.28 on the reference Falcon to say how much more is needed before taking them on:
- *The synthesis window* (`swpair`, 12.4 %) is at its floor: one MAC an instruction, both
  accumulators.
- *Dequantising* (15.2 % with its paths): 87 % of the lines are not zero, and a cached value takes
  some 13 instructions with four branches (zero, the range, kept, the sign). A table by the signed
  value would take two of the branches out (about 2.5 %), but its 31 words have no room in internal
  Y (CQ at \$00, the window's pairs from \$10 to \$FF). Working out values (`dqval`, about 850 calls
  a frame, most of them a band's first use) is some 2 %; filling a band's 15 at its start would
  cost as much as the test it saves. A loop without the range test where the region's table has
  no linbits would save about 1 %.
- *The resampler* (`rsl`, 10.4 %): left and right read the same taps twice. One chain over
  interleaved samples, with both accumulators, would save about 1 %, but the position kept in A
  would have to go elsewhere.

### A dialog held open while it plays (the AERA Orchestrator, 4 Nov 2026; 0.24)

A modal dialog (Settings, About) waits in common's `dlg_evnt`, not in EPlay's loop, so 0.23 read
nothing from the disk while one was open: the queue (about 4.4 s of CD's stereo) ran dry after
that (the speed rig's WAV session: 451 underruns on 0.22, 207 on 0.23). Common's `dlg_idle`
(AERA-Atari) wakes such a wait every 20 ms and calls the app's work; EPlay sets it to
`feed_only` (the queue refilled, no drawing) each turn while the music plays, and clears it when
it doesn't. The Add files dialog has its own timer and idle, as before.

| Falcon-4:16 (Hatari), CD WAV at 44.1 kHz, Settings held 6 s | sound | the queue's least lead |
|---|---|---|
| without `dlg_idle` | 15.60 s for 14 s: the DSP waited 1.5 s for samples | 92 ms |
| with it | 14.04 s, no gap | 4,098 ms |

(Fed by the DMA, a dry queue isn't an underrun: the ring has frames without samples, and the DSP
waits for them; the time is lost instead. `play_test`'s `settings` case checks the length.)

## Phase 4: playlists and folders (4 Nov 2026)

Chosen: Repeat Off, All and One, one item in the Play menu that goes round; Shuffle a
random order with the list left as it is, each file once a round; playlists in through Add files
(and a drop), out through **File > Save playlist…** (Control+S) and the file selector; a folder
added with its subfolders.

- **The order** (`src/order.c`, `tests/m3u/test_order.c`): which row plays next. In order, the
  next row; shuffled, a row not yet played this round, at random (a 1,024-row played mask, the
  round over when every row has played); Previous goes back through what played (a history of
  1,024), not the list's row above. Repeat All starts the list (or a new round) again at its
  end; One plays the file again; Off stops there. The list keeps it in step as rows come and go
  (a row taken out leaves the history and the mask; rows added aren't played yet). Previous and
  Next on the bar are lit as the order has one.
- **Playlists** (`src/m3u.c`, `tests/m3u/test_m3u.c`): M3U, each line a path whole or relative
  to the playlist's folder (`..` too, `/` or `\`), `#` lines notes, URLs passed over, CR/LF, LF
  and a UTF-8 BOM taken. Read 16 KB at a time, a line cut by a piece's end carried into the next
  (a playlist EPlay saves for 1,000 files is about 80 KB), the music fed between pieces. Saved
  with `#EXTM3U`, each file's `#EXTINF` (its length and tags when they're read) and its path,
  relative where it is in the playlist's folder; written 4 KB at a time, an existing file
  replaced only after an alert.
- **Folders**: Add files selects folders as it does files (Return opens one only when it is
  alone, or nothing is selected); a folder's music is walked eight folders deep at most, the
  queue fed every 16 entries, then put in path order with a shell sort of the new rows (a tree's
  walk isn't sorted, and an insertion sort of 1,000 is seconds on a 68000).

`play_test`'s m3u, tree, repeat, shuffle and save cases; manym3u, manytree and many hold 1,000
files (46 KB of list; on Falcon-4 the largest ST RAM block 2,297 KB before, 1,444 KB after,
the queue's ring and the list both taken).

## The order of the work

1. **Is MP3 possible on a stock Falcon's DSP?** Yes, with room (above): the two heaviest parts
   measured on Hatari's DSP core, the rest estimated. The C model of the whole decoder is done
   (above), MPEG-2 and 2.5 with it, and the whole DSP decoder, `dsp/mp3.a56`, bit for bit and
   counted (above), with the DSP's last gains: 320 kbit/s at 86 % on a stock Falcon. To decide: the 68030 taking the Huffman part and dequantising where it is fast (the DFB1), a
   lighter decode of the top subbands when a stock Falcon falls behind, or both.
2. **The sound core on the Falcon**: the ST RAM ring, the interrupts, the matrix and the external
   clock found and timed; WAV and AIFF playing. Done in phase 1 (above), with MP3 through the DSP
   and a minimal window, for the reference Falcon.
3. **The GEM program** around it: window, playlist, small player, files from the desktop.
4. **MP3 on the DSP**, whole, tested as above.
5. **TT and STE**, 8-bit WAV and AIFF.
6. 1.0: phase 6 closed as EPlay 1.0 (8 Nov 2026).
7. **Phase 7, streaming** (below).
8. **Phase 8, the player's features** (below).
9. **Phase 9, VGM and VGZ** (below), after 1.14 (9 Nov 2026).
10. **Planned, not yet a phase** (5 Dec 2026, after a look at mxPlay's plugins, whose one lead over
    EPlay is music made in trackers and on the ST's own chip):
    - **MOD and XM**, mixed on the Falcon's DSP, as MP3 is decoded there: a stock Falcon's
      68030 can't mix many channels at 49 kHz besides GEM. The 68030 runs the tracker (the
      patterns, each tick's notes, envelopes and effects); the DSP mixes. The DSP can't read the
      68030's memory, the host port is too slow for the points (the synth's measurements above),
      and a song's samples seldom fit in its 32K words, so the points go the synth's way (through
      the DMA, 27 Nov 2026): the 68030 writes each voice's header and the stretch of points its
      pitch reaches into the ring, the DSP steps, interpolates, pans and mixes them, out through
      the matrix. Its mixer and the play path are the synth's; new: the MOD and XM readers, the
      tracker's effects, 16-bit samples, and more voices (32 cost some 40 % of a stock Falcon's
      68030 in the copying alone: RINGCPY's figures above);
    - **SNDH**, the ST's chip music: its 68000 replay code run on the YM2149, without the
      timers and vectors it takes for itself while GEM runs (mxPlay's own plugin is unsteady
      for that reason).
    Accelerated machines (5 Dec 2026: EPlay's present architecture, as MP3's and VGM's): MOD and
    XM on the Falcon's DSP through the DMA wherever there is one, a CT60 Falcon too; mixed by the
    processor, in 16 bits, only where there is none (a 68060 without a Falcon, a 68080, the
    FireBee); one mixer in C, the DSP's checked against it bit for bit, as the decoder's. (A CT60
    mixing on its 68060 would put a quarter of the words over the Falcon's bus, the points
    copied for the DSP being 8 words a frame to the output's 2, with 16-bit points and more
    voices: to be looked at if the DSP's way runs short of voices there.) SNDH (the owner, 5 Dec
    2026): the machines
    with a YM2149 (ST, STE, TT, Falcon; the 68060 with care for MOVEP, which it traps, and for
    replay code that writes itself), the FireBee later (no YM2149: the chip is there already as
    `aycpu.c`, VGM's YM2149 made on the processor; but ColdFire can't run the 68000 replay code:
    an interpreter that hands its YM writes to aycpu.c); the 68080's sound looked at first.
    Each is put to the owner as a phase, with its scope, before the work starts.

## Phase 6 closed: EPlay 1.0 (8 Nov 2026)

Phase 6 (0.33 to 1.0) set out to play WAV and AIFF on the TT and the STE. Done: the TT in 0.33
(interpolated to 50,066 Hz and dithered to 8 bits), EPLAYST.PRG for the STE in 0.35 (the nearest
sample, the LMC1992's volume), and 1.0 with the STE's tick lighter. Left: an STE's window while a
CD-rate file plays is still over the ST's times (About 285 ms and Settings 295 against 150 on
Hatari's STE, mono; paused, within them). The next step is known: the tick less often on an
STE (its fixed cost is some 13 % of the 68000 at 250 a second), then the once-a-second times
drawn more cheaply. It goes on as speed work beside phase 7.

## Phase 7: streaming (8 Nov 2026)

Web radio and audio streams from a URL, on the Falcon (MP3 on its DSP), on Ataris with Ethernet:
- the stream as a source of the queue in place of the file (Icecast and Shoutcast: HTTP with a
  continuous MP3), seconds held in memory so that the network's pauses don't break the music;
  reconnecting when the connection drops; no position bar or length for a stream;
- the station's titles from the stream's ICY metadata in the bar;
- an Open URL entry, and station lists in `.m3u` and `.pls`;
- **how it connects, as the other AERA programs do** (decided): a direct connection, or through the
  AERA gateway, chosen in the menu. Through the gateway, HTTPS and the stations the Falcon can't
  take (AAC, HLS) can be given to it as plain MP3;
- the STE is left out (no MP3 there, and its 68000 already busy with the sound).

**How it is built, in order:**
- **7a, the parsing (done, 8 Nov 2026):** `src/stream.c`, host-tested and fuzzed, no allocation,
  every length from the network checked. A stream's URL (http/https, host, port, path; a login,
  IPv6, spaces and other schemes refused); the answer's head ("ICY 200 OK" or "HTTP/1.x", lines
  up to 1 KB, icy-metaint 1 to 65535, icy-name, icy-br, Content-Type, Location for a redirect);
  the ICY metadata taken out of the audio in place, the StreamTitle kept (tested at every cut of
  the bytes); `.PLS` station lists. `tests/stream`, and `tests/fuzz/fuzz_stream.c` (`make fuzz`,
  libFuzzer: 1.3 million runs in 3 minutes, no fault); `make test` replays `tests/fuzz/found`
  and the seeds.
- **7b, the stream as the queue's source (done, 8 Nov 2026):** `ui/netsrc.c` on common's `conn`
  (`util`, `futil`, `conn`, `net_tos`, `sting`; `tls_none` until https takes TLS.OVL) and a
  `plat_tos.c` of EPlay's own (ECal's). HTTP/1.0 with "Icy-MetaData: 1"; the head read into a
  buffer of its own by `shead_parse`; up to five redirects; a station list (`.pls`, `.m3u`, or
  its Content-Type) gives its first station; AAC, Ogg and HLS are refused in words that name the
  Gateway. play.c opens a URL in place of a file: the first 8 KB for the probe (two MP3 frames
  running), those bytes first into the queue, then what has come, read without waiting in GEM's
  steps (`fill`: no whole pieces for a station); no tags, length or seeking. The DSP decodes it as
  a file. When the connection ends, play_step connects again every 2 s, five times, while the
  queue plays on from memory; the new connection's audio follows in the queue (the tick finds its
  first frame by itself: one frame may be lost at the join). A station fills about 3 s of the
queue before it plays (the bee showing, Esc to stop), so the network's pauses don't reach the
music: without it, Hatari's serial link under load starved the DSP. A station never goes to
Normal by itself: its frames late are the network's, not the DSP's, and it can't be opened again
where it was. The station's titles go to the log
  and to the rigs ("EPLAY title"). Connecting shows the bee, and Esc or Undo stops it (common's
  `busy.c`, the guidelines' 7.1). The list takes a URL as a row (no tags read; dim where there's
  no DSP). `tests/hatari/stream_test.py`: a station of its own on 127.0.0.1 (Icecast's answer, an
  MP3 tone at its pace, a title every 4 s) through common's fakesting: `live` (the tone, no gap,
  three titles), `drop` (the station closes after 6 s: connected again, no gap), `pls` (a 302 to a
  `.pls`, its first station), `aac` (refused). All pass on Hatari's stock Falcon. EPLAY.PRG
  376 KB (+20 KB).
- **7c, through the Gateway:** a service on the Gateway that fetches the station (HTTPS, AAC,
  HLS) and gives EPlay plain MP3, written here and handed to the Gateway's session (7.3); its
  port and any package on it (ffmpeg, to convert AAC) are the owner's to decide.
- **7d, the window:** Open URL, the menu's Direct connection or Gateway, the bar for a stream,
  as decided.
- **7e, https on a Direct connection (8 Nov 2026):** common's `atari/tls_ovl.c` and `src/ovl.c`
  in place of `tls_none` (whose ST-edition message EPLAY.PRG gave for an https station). `TLS.OVL` and `CACERT.PEM` beside the program (the release
  carries both); `ROOTS.DAT`, `SEED.DAT` and `SIGS.DAT` beside it too. The handshake is the
  68030's: EPlay never hands TLS.OVL the DSP (`tls_ovl_dsp`), which is the music's. Without
  TLS.OVL: "A secure station needs TLS.OVL and CACERT.PEM beside EPlay." `stream_test https`: a
  302 from http to https, a root certificate of the rig's own and a name server of its own for
  `radio.test`: TLS 1.2, ECDHE-RSA with ChaCha20, the tone with no gap.

**7d, the window, as built (8 Nov 2026):** File > Open URL... on **⇧^O**, not ^U: ^U is the
family's Close (3.2: a key never gets another meaning; related commands take ⇧^), put to the owner with
the release. `ui/urldlg.c`: the address in common's long field (255 characters, 50 shown: 5.4),
"http://" put in front of an address without it; the last stations as lines under it, a click opening one
at once; the dialog as tall as the stations it has. Each station opened goes to the top of the ten
(`URL1=` to `URL10=` in EPLAY.INF, which grew to 8 KB for them); its row shows the station's name
once it answered. The Options menu ticks Direct connection or Through the Gateway (`FALCON=`, 1
for Direct, as the family's INF); Settings has "Through the Gateway: address, port" (`GATE=`,
`GATEPORT=`), the address a long field. Through the Gateway, EPlay asks `GET
/stream?url=<the station's URL, %-encoded>` of the Gateway's address and port and plays what comes
as a station's (7c: the service); with no address or port given: "Give the Gateway's address and
port in Settings."; a Gateway that doesn't connect: "The Gateway doesn't answer: is it on?" (7.3's
words). The bar for a station: its song on top (its name until the first title), its name under
it; the time listened and "Live"; the position bar's track bare, and a press on it does nothing.
Pause ends the connection (play_pause as for a file), Play connects again with the bee and Esc.
Settings now has a field, so Esc empties it and Undo cancels (3.2): play_test's settings case and
the speed rig's "Settings closed" row press Undo. stream_test's `url` case: ⇧^O with nothing given,
the address typed (xdotool, as common's speed rig), Return: it plays (no gap), the row and bar show
the station, EPLAY.INF keeps it as URL1.

**The Gateway's radio service (8 Nov 2026):** port **8580** (the row 8180, 8280, 8380, 8480
goes on); **ffmpeg on the Gateway** now, so that AAC, Ogg and HLS stations play through it
(converted to MP3 there; HTTPS MP3 passed on as it is); **AAC on the Falcon's DSP later**, in
phase 8 (plain AAC likely fits beside the MP3 decoder's size; HE-AAC, most AAC radio, to be
measured first; Ogg unlikely to fit the DSP's memory).

**Decided (8 Nov 2026):**
- **Opening:** File > Open URL... (Control+U): one field for the address, and the last ten
  stations to choose from, as Add files' Folders has them; the station goes into the list and
  plays. Station URLs in `.m3u` and `.pls` playlists play too.
- **The connection:** the Options menu has "Direct connection" and "Through the Gateway", one
  ticked; the Gateway's address and port in Settings. Direct by default (most stations are plain
  HTTP; https on a Direct connection takes TLS.OVL).
- **Pause** on a live station ends the connection; Play connects again and plays it live from
  then. Nothing piles up in memory.
- **The bar** for a station: the song now playing on the top line (the stream's titles), the
  station's name on the second; "Live" and the time since it started in place of the length; the
  position bar greyed.

**The buttons (8 Nov 2026):** from five drawn at the bar's pixels (A as it was, B bare
symbols, C keys, D a strip, E bare in the accent), **E**: Play/Pause without its disc, the triangle
or two bars 14 pixels high at VGA in the accent pen (cyan; black on mono), white while pressed;
Previous and Next as they were; the click areas unchanged.

**A station's picture (8 Nov 2026: "if it is direct connection that the Atari does all,
else the gateway"):** some stations name a picture with each title (ICY `StreamUrl`: Radio
Paradise each song's cover, SomaFM its logo; laut.fm, KEXP, LBC and most send none). `stream.c`
keeps it (an http(s) address only); `ui/sart.c` fetches it from the main loop, never inside
play_step, its waits feeding the station's queue and its titles (`play_feed`) and redrawing the
window: on a Direct connection the picture itself (http or https, three redirects, 512 KB), the
68030 unpacking it (`art_station`: the DSP plays the station) from its blocks' averages alone
(common's `jpegdc`, no IDCT) when it is 8 times the art's side or more, else TJpgDec fed 128 bytes
at a time, the scaler polling every row; through the Gateway, radiogate 1.1's `GET /art?url=`
(fetched with a station's checks, ffmpeg's middle square at 64 x 64, the last 64 kept). Kept in
art.c's cache under the address's hash, so a cover seen again comes from the disk. Rigs: stream_test
`cover` (a 500 x 500 JPEG with a photo's grain, 89 KB: fetched 17 s through fakesting's serial
line, which the station's 16 KB/s shares; 18.2 s unpacked on Falcon-4, the longest between polls
80 ms; a real Radio Paradise cover of 24 KB 11.3 s, 65 ms) and `gwcover` (376 bytes in 1.1 s,
unpacked in 0.8 s, shown 3.2 s after it was named). **Logos (8 Nov 2026: "If there is a gateway around, let it bring icons but silently without
the user configuring anything"):** with a Gateway's address in Settings, whatever the connection,
8 s into a station that has named no picture EPlay asks radiogate 1.2's `GET
/logo?station=&name=`; nothing is said, a station it knows none for keeps the disc, the logo is
cached under the station's address and comes back after a cover goes. The family has no way to
find a Gateway by itself (each program is given its address), so "around" is one given in
Settings. radiogate asks radio-browser.info (its mirrors in turn: one often refuses a connection)
by the station's address, then its exact name, then its name's first words, the last taken only
from an entry whose stream is on the station's own domain (no other station's logo); of eight
stations tried it found six (Deutschlandfunk, SomaFM, Radio Paradise, FluxFM, Antenne Bayern;
KEXP's an SVG ffmpeg doesn't read); none for laut.fm's or LBC. A station without one is asked
again a day on. Rig: stream_test `logo` (a stand-in directory: 248 bytes in 1.1 s, shown).

### Phase 7's report (8 Nov 2026)

**What it set out to do:** web radio and streams from a URL on the Falcon: the stream as the
queue's source, held in memory against the network's pauses, connecting again by itself; the
station's titles; Open URL and station lists; a Direct connection or the AERA Gateway, as the
family does.

**What was done, with the releases:**
- [1.1](https://github.com/whomper/EPlay/releases/tag/v1.1): stations over plain HTTP, ICY titles,
  `.pls` and `.m3u`, redirects, reconnecting; File > Open URL (⇧^O) with the last ten stations;
  Options: Direct connection or Through the Gateway.
- [1.2](https://github.com/whomper/EPlay/releases/tag/v1.2): https on a Direct connection
  (TLS.OVL). [1.3](https://github.com/whomper/EPlay/releases/tag/v1.3): each connection's steps in
  the logs (EPLAYNET.LOG); Open URL keeps what was typed.
  [1.4](https://github.com/whomper/EPlay/releases/tag/v1.4): the handshake on the DSP while it is
  free, so laut.fm and servers like it (a few seconds to ask) play; confirmed on the reference Falcon.
- [1.5](https://github.com/whomper/EPlay/releases/tag/v1.5): Left and Right in the address field
  (common's field.c). [1.6](https://github.com/whomper/EPlay/releases/tag/v1.6): chunked answers
  and long header lines (a survey of 21 real stations: 15 play, BBC's is HLS only).
- [1.7](https://github.com/whomper/EPlay/releases/tag/v1.7): Play/Pause as design E; a station's
  own picture (StreamUrl) in the art square, Direct by the Atari, else the Gateway.
  [1.8](https://github.com/whomper/EPlay/releases/tag/v1.8): radiogate hardened.
  [1.9](https://github.com/whomper/EPlay/releases/tag/v1.9): stations' logos through a Gateway
  given in Settings, silently.
- The Gateway's radio service (radiogate, port 8580, ffmpeg), written here and released by the
  Gateway's session: AERA-Gateway 1.33 (AAC, Ogg, HLS and https stations as MP3), 1.34 (pictures),
  1.36 (logos).
- Tests: `stream_test.py` 13 cases in Hatari (live, drop, pls, chunked, cover, gwcover, logo, aac,
  gateway, https, nginx, url, urledit), `test_radiogate.py` 10, the stream parser host-tested and
  fuzzed.

**What is left:** the Gateway's own discovery (finding a Gateway without its address given) is a
family question for the AERA Orchestrator; AAC on the Falcon's DSP is phase 8's (item 5); an STE plays no
stations (no MP3 there), as planned.

**The next phase, as a proposal:** phase 8 as listed, in this order: gapless playback,
ReplayGain, search and sort in the list, lyrics, then the formats (AAC on the DSP first, for web
radio on a Direct connection), and the family's links. Beside it, the STE's speed work (the window
while a CD-rate file plays) goes on.

## Phase 8: the player's features (8 Nov 2026)

From the list put to the owner:
1. gapless playback (the encoder's delay and padding from LAME's header);
2. ReplayGain (track and album gain from the tags);
3. search and sort in the list (by text; by artist, album, track);
4. lyrics from the tags (USLT, and timed lyrics);
5. more formats: tracker modules (MOD) on the DSP, FLAC (to be measured on the 68030), OGG
   and AAC (DSP projects; AAC first, for web radio on a Direct connection: 8 Nov 2026);
6. working with the family: a "now playing" message to the other AERA programs, remote control
   from a phone through the gateway, scrobbling (Last.fm) through the gateway.

### 8a, gapless (9 Nov 2026)

**Step 1, 1.10: the next file follows on.** Before, a file's end tore everything down (feed, host
port, the DMA or SSI, the DSP unlocked) and the next opened from nothing: the DSP's program sent
again (2/3 s), the stream begun again. Now, as a file's last bytes go into the queue
(`play_wants_next`, 32 KB or more still to play), main.c chooses the next row as at an end
(Shuffle, Repeat: once) and `play_chain` opens it there when its sound is the same: an MP3 at the
same rate (its ID3v2 and Xing frame passed, an ID3v1 left out), or a WAV or AIFF of the same
format. Its bytes follow on in the queue (`chain_q`); the tick begins the parser again there and
notes the DSP frame of its first packet; when that is heard (the DSP's frames, or the DMA's
samples, past it) it is what plays: name, tags, length, the time from 0, the list's row, its album
art unpacked by the 68030 (the DSP plays). Otherwise it opens at the end, as before. Not for a
station or XSTREAM. play_test `gapless` (two WAVs of one tone: 6.005 s, not a 5 ms block
without sound; Falcon-4, TT, STE).

**Step 2, 1.11: the join's silence left out on the DSP.** LAME's tag (`mp3_info_lame`, after the
Xing fields; test_info: lame's files of 6 s give 264,600 samples exactly) gives the encoder's
delay and padding: a decoder's output has the delay plus 529 before the sound and the padding less
529 after it. At a join, `P + D` samples are left out from the old file's last frame (`P - 529`
before its end) or the new file's first. `PK_DROP` carries it (flags bits 12-22 the count, word 1's
bits 11-21 where). On the DSP:

- streaming at the file's own rate now goes into the resampler's ring with a copy (`ringout`),
  not the 1152-word halves, so a granule may give fewer outputs; late granules counted on the ring
  for every stream. Bit for bit the same (stream.c's comparison, below);
- `ringout` leaves the drop's samples out; `rsslot` moves the resampler's position past it;
- the drop is decoding without output, which spends the SSI's lead (the ring holds about 1,000
  samples ahead at most): `dskip` makes neither the synthesis filter nor outputs for a slot 16 or
  more slots before the drop's end (17 resampled), the first kept sample needing only the
  filter's window; `dropchk` keeps 512 words of lead, and without it the rest of the drop is
  played (its silence) rather than the ring's old samples again.

tests/dspmp3/stream.c now compares what the SSI sends, word for word, with the model's decoding
of the same packets (`mp3_drop_set`, `mp3_copy_run`, the resampler's drop): 65 streams in `make
dsptest`. A 2,047-sample drop on a 192 kbit/s file resampled at the stock DSP's full load runs out
of lead and is partly played. play_test `gaplessmp3` (two LAME halves of one tone, resampled to
49,170 Hz on Falcon-4): 6.005 s of sound, not a 5 ms block without it.


## Phase 9: VGM and VGZ (9 Nov 2026)

A VGM file is a game machine's sound chips' register writes, timed in samples of 44,100 Hz; a VGZ
is one gzipped (common's `inflate.c`). What the chip is decides the way, as proposed and approved:

1. **YM2149 / AY-3-8910** (the ST's, Amstrad CPC, MSX, Spectrum): the writes go to the Atari's own
   YM2149, the real chip, on the Falcon, TT and STE; an AY's clock other than 2 MHz is put right
   by its periods. Barely any CPU.
2. **SN76489** (Master System, Game Gear, BBC Micro): on the Falcon's DSP, a small program.
3. The bar shows the game and the track from GD3; a file with a loop plays it (once, then a fade,
   as players do; to be put to the owner with the step).
4. Then a measurement: **YM2612** (Mega Drive) on the DSP. Six FM voices at 44.1 kHz is near the
   DSP's whole time; the rate it reaches is reported, for the owner to decide.

OPL, YM2151 and the arcade chips are not part of it.

**Steps 1 and 2 done (9 Nov 2026).** `src/vgm.c` reads the file (header, GD3, the commands; the
loop once more and a 4 s fade; a seek runs the commands silently and writes every register as it
is there), `src/vgmfile.c` reads it whole or unpacks a VGZ (gzip's header passed over, then
`inflate.c`); host tests in `tests/vgm` (a file made there, its writes at their samples, the AY's
periods turned from 1.7734 MHz to 2 MHz, the loop, the fade, a seek; every length cut and 20,000
random changes under AddressSanitizer; the VGZ by gzip). The tick (`feed.h`, 997 Hz) runs 44.2 of
the file's samples a tick (`ui/vgmplay.c`). The AY's writes go to the YM2149 (`atari/ym.c`):
register 7's port bits kept, 14 and 15 never written, each write with the interrupts off; the key
click and the bell off while it plays; on the Falcon the PSG through the codec (ADC input to the
PSG, added to the DAC: `snd_adder_adc` keeps it there when the volume changes). The TT has no
mixer after its YM2149: its volume takes the chip's own volumes, 3 dB a step. The SN76489's go to
`dsp/sn.a56` (`atari/dspsn.c`): a program of the bootstrap's 512 words; the 68030 turns each
write into a tone's step (Q23 of a sample) and amplitude, the DSP keeps the phases, the noise's
register and a ring of 256 words ahead of the SSI (96 words' lead), polling the host port between
samples; volume changes go through the tick, the host port's only writer. `tests/dspsn` runs it
on Hatari's DSP core (999 Hz for 998.8, the level, the noise, silence). play_test's `vgm`, `vgz`
(Falcon-4, TT, STE: 1002 Hz for 1000, 3.04 s) and `vgmsn` (Falcon-4: 998 Hz, 3.00 s).

**Step 3, the YM2612 measured (10 Nov 2026).** `tests/dspfm` (a measurement, not a player): a
YM2612-like sample (24 operators in algorithm 0's chain, each its phase, its sine at phase plus the
modulation, its envelope a step, its level) takes 1,248 cycles on Hatari's DSP core written
plainly, 52 an operator: with a tenth kept for the SSI and the host port, about 23,000 samples a
second on a stock Falcon's DSP (the chip's own rate 53,267). Parallel moves might halve it; the
chip's whole work (feedback, detune, key scaling, the LFO, the envelope's states, the DAC channel
of its drums) adds to it. So: 24,585 Hz likely, 32,780 Hz perhaps, 49,170 Hz no.

**For discussion (10 Nov 2026: "let's go back to this soon").** Which chips next, by how
much of the VGM archive they open: the YM2612 (the Mega Drive, the largest share, at a lower rate:
above), the YM2151 (arcade, X68000: heavier still), the OPN family (PC-88/98), OPL2/OPL3 (DOS:
likely feasible), the NES and the Game Boy (cheap, as the SN76489 was). Nothing starts before it is
chosen.

## Phase 10: the YM2612, then OPL2 and OPL3 (10 Nov 2026)

Chosen: "Add OPL2 support after the YM2612 and then OPL3", with MP3 on the 68060 in the
YM2612's release. The YM2612 plays on the DSP at the Falcon's 24,585 Hz, the same way the MP3
decoder was made: a model first, then the program held to it bit for bit.

1. **The chip, accurately (done).** `src/opn.c`, a C model of the YM2612: its log-sine and
   exponent tables, the envelope's rates, detune, key scaling, the eight algorithms, the LFO,
   channel 3's mode, the DAC. `tests/ym2612` holds it against Nuked-OPN2 (LGPL-2.1+, a test's
   reference only: fetched by `fetch-ref.sh`, never committed or shipped; allowed, 10 Nov
   2026) on nine test files: pitch exact, level within 0.1 dB.
2. **The DSP's arithmetic (done).** The 68030's half, `src/opnd.c`, turns the registers into
   what the DSP works with. It sends what changed as the DSP's commands (`opnd_send`): each
   operator's step (2^21 a turn), total level, envelope increments for an update of 8 samples,
   sustain level; each channel's algorithm, feedback, gains, tremolo, vibrato; the keys; the LFO;
   the DAC. `src/opnfast.c` is the DSP's arithmetic in C, word for word. It is a sine of 1,024
   times a gain of 2^(-A/64), each modulation added to the phase as the chip does, the carriers
   summed and limited. Against the reference at 24,585 Hz all nine files are within the limits:
   level 0.5 dB, the loudness curve 1.8 dB, timbre 1.3 dB.
3. **The program (done).** `dsp/opn.a56`. Each sample, each channel's handler (its algorithm's,
   the silent one's, or the DAC's) runs from internal P; the update every 16 samples (envelopes,
   gains, the LFO) runs from external P. `tests/dspopn` (in `make dsptest`) plays the test
   files through it and the model with the same commands: the same, bit for bit.
4. **The 68030's side (done).** `src/opnd.c` in integers (EPlay has no floating point); the
   tables made on the build machine (`tools/mkopntab.c`); `atari/dspopn.c` loads the program
   and, from the tick, runs the file and sends what changed in a burst (the host's flag 0 up:
   no sample made between its commands). The DAC's samples (the Mega Drive's drums, written at
   44.1 kHz) go as DACS, a tick's at a time, into a queue the DSP plays at its rate. At the
   FDI's 44.1 or 48 kHz the chip is made at half the rate, each sample written twice.
5. **The Mega Drive's SN76489 (done).** In the same program (one DSP program at a time):
   sn.a56's arithmetic, its commands from 20 (`src/sncmd.c`, shared with `atari/dspsn.c`),
   each channel at most 0.1 of full scale, about 8 dB under an FM channel at its loudest (to
   check on real hardware). The worst case (six channels in the heaviest algorithm, feedback
   7, tremolo and vibrato on every operator, the SN76489's tones and noise sounding) takes
   1,133 cycles a sample, 87% of a stock Falcon's DSP at 24,585 Hz (1,301). The Hatari rig's
   cases vgmopn (a YM2612 sine) and vgmmd (a Mega Drive file's SN76489) pass on ERZ.
6. **MP3 on the 68060** (below), then the release.
7. **Then OPL2 (the YM3812), then OPL3 (the YMF262)**, the same way. **Order (12 Nov
   2026):** step 7 now, on the Falcon's DSP; the YM2612 and SN76489 on a 68060 with no DSP (6c)
   later, with the XBIOS output and the FireBee edition, once FBPROBE 2's answer is in.

### Step 7: OPL2 (the YM3812), then OPL3 (the YMF262), on the DSP (12 Nov 2026)

The YM2612's way: a model, the DSP's arithmetic, the program held to it bit for bit.

1. **Test files and the reference.** `tests/opl/mkvgm.py` writes VGMs for the YM3812 (command
   0x5A; the header's clock at 0x50): a sine, FM, the envelopes, the four waveforms, tremolo and
   vibrato, the rhythm mode, a chord of nine channels. The reference is Nuked-OPL3 (LGPL-2.1+,
   Nuke.YKT; the OPL3 runs OPL2 files as an OPL2 does), fetched for the host tests by
   `fetch-ref.sh` as Nuked-OPN2 is: never committed or shipped.
2. **The DSP's arithmetic** (`src/oplfast.c`, with the 68030's half `src/opld.c`): nine
   channels of two operators, a sine of 1,024 times a gain of 2^(-A/64), the four waveforms,
   the envelope's rates, key scaling, feedback, tremolo and vibrato, the rhythm mode's five
   instruments (the noise from its LFSR); held to the reference: pitch exact, level within
   0.5 dB.
3. **The program** (`dsp/opl.a56`) held to it bit for bit on Hatari's DSP core
   (`tests/dspopl`), and its worst case's cycles a sample against the Falcon's 1,301 at 24,585 Hz.
4. **The 68030's side:** `src/vgm.c` reads the YM3812 (and the YMF262's two ports, 0x5E/0x5F,
   for OPL3), `atari/dspopl.c` loads the program and sends the changes from the tick, as
   `dspopn.c` does; the bar's badge and the info line as the YM2612's.
5. **OPL3** after OPL2's release: 18 channels, four-operator pairs, stereo; measured first
   (36 operators against the YM2612's 24: 24,585 Hz may not hold).

**Done (OPL2, 12 Nov 2026):**

- **The model** (`src/opld.c`, `src/oplfast.c`) written from the chip's documented behaviour, its
  timings measured against Nuked-OPL3 as a black box (`tests/opl/compare.py`): the envelope
  clocked each of the chip's samples (clock / 72), a rate R's pattern stepped each 2^(12 - R) of
  them up to R 12, then each one at twice and four times the increments, R 15's decay 4 and its
  attack at once; the attack's step the attenuation's eighth, its rounding taken as the
  attenuation plus 4.5 steps times the factor; the key scaling's rate offset the key code (a
  quarter of it without KSR), its level 6 dB an octave at most from a table of 16 by the
  F-number's top bits (halved and quartered); SL 15 as 31; the drums' phases (the hi-hat, the
  snare, the cymbal) from the hi-hat's phase bits 2, 3, 7 and 8, the cymbal's 3 and 5, and a
  23-bit noise, as the die shows (the cymbal at the index $80 or $280: 3 dB under a full
  square); the drums twice as loud as a channel. The eight test files within the limits at
  49,716 and 24,585 Hz: pitch exact, level within 0.4 dB, the loudness curve within 0.6 dB,
  the timbre within 2.8 dB.
- **The program** (`dsp/opl.a56`) bit for bit with the model on all eight files and the worst
  cases. Each operator: its waveform's table by a base in Y (four of 1,024), the index masked
  ($3FF) rather than the YM2612's eight copies. The worst case, the rhythm mode with six
  channels in FM at feedback 7, every operator loud with tremolo and vibrato: 1,106 cycles a
  sample, 85 % of a stock Falcon's DSP at 24,585 Hz (nine channels in FM: 929).
- **The player:** `src/vgm.c` reads 0x5A and the clock at 0x50 (a seek writes the registers
  again, the keys and the drums last); `atari/dspopl.c` as `dspopn.c` (the tick 500 times a
  second); the info line "VGM YM3812", the badge DSP or FDI. A file with a YM3812 and a YM2612
  plays the YM2612 (one DSP program at a time); one with a YM3812 and an SN76489 the YM3812,
  the SN76489 left out ("its part alone"). The play rig's `vgmopl` (a 1 kHz sine) passes on
  Falcon-4 with TOS 4.04 and NVDI and on the 68060 machine; the rhythm test file plays with the
  DSP's ring full throughout (its least lead 1,531 words of 1,536), the tick 197 us of its 2 ms.
- **Its level is the reference's:** one channel at full level is -18 dB of full scale, as a
  real OPL2 is against its DAC's range; music with several channels is louder.

**Done (OPL3, 14 Nov 2026):**

- **The model** takes the YMF262 as Nuked-OPL3 has it: the second bank's nine channels (0x100 to
  0x1FF; VGM's 0x5E and 0x5F, the clock at 0x5C, 14,318,180 Hz: its rate clock / 288, as an
  OPL2's clock / 72), NEW (0x105) with eight waveforms (4 to 7: the sine at twice its rate in the
  first half, its absolute value, a square, the logarithmic saw 2^(-p/32)), the outputs to the
  left and the right (C0's bits 4 and 5; both with NEW clear), the four-operator pairs (0x104:
  channels 0 and 3, 1 and 4, 2 and 5, and the second bank's), the rhythm mode the first bank's.
  The nine OPL3 test files (`O3PAN`, `O3BANK`, `O3WAVE`, `O3FOUR0` to `3`, `O3CHORD`, `O3COMPAT`)
  within the limits against the reference at 49,716, 24,585 and 16,390 Hz; the OPL2 files' output
  bit for bit as before. (A chain of three modulations at deep levels can't be compared at all:
  Nuked against itself with one operator 0.75 dB lower differs 4 to 21 dB in timbre; the pairs'
  test patches are moderate.)
- **The program**, bit for bit with the model on all 17 files and the 11 worst cases. Each
  channel's handler reads the next one's from its table and jumps to it (no loop over the
  channels); a pair is two linked handlers (the first's B to the second's C, by algorithm:
  `fmlink`, `outlink`, `fmin`, `addin`); the loops run over the channels in use (9 or 18:
  NCH); the handlers are chosen again only after an operator went off; the noise is branch-free.
  Its worst cases, cycles a sample, at 16,390 Hz (1,952 on a stock Falcon): 18 channels in FM
  1,626 (83 %), 18 to both outputs 1,698 (87 %), the rhythm mode with the second bank's nine in
  FM 1,751 (**89.7 %**, the worst), six pairs with six channels 1,602 to 1,626; the OPL2's worst
  1,106 down to 1,013 (78 % at 24,585 Hz).
- **The rate, by the file (13 and 14 Nov 2026):** 24,585 Hz where the file never keys its
  second bank (nine channels), else 16,390 Hz ("16,390 Hz, go on with the 68030 side"). The
  Falcon's clock has no 14,049 Hz (its prescale 6 can't be set): below 16,390 come 12,292 and
  9,834. A stock Falcon looks through a MB of commands in 1.4 s, so only a file's first 64 KB are
  (65 ms at most); a file that keys its second bank later is opened again there with 18 channels
  (`opld`'s `late2`, `vp_lower`: a moment's break). A big VGZ playing as it unpacks is looked
  through in what is there. On the FDI's 44.1 or 48 kHz the 18 channels are made at a third of
  it, 14,700 or 16,000 Hz (PLAY 3: each sample three times, the first two a third and two thirds
  of the way); nine at half, as the OPL2.
- **What it costs the start (the AERA Orchestrator, 14 Nov 2026: a start within a tick of 1.35's).** The OPL3
  added 9 KB of program, and the speed rig's starts came 10 ms later. So the program carries less
  of the DSP's tables: the eight waveforms (32 KB as words) are made as they are sent from the
  sine's first quarter (256 words) and 32 factors of 2^(-k/32) in 40 bits (`src/oplexp.h`), the
  gain table's 832 words that aren't 0 are sent and then 0s. `tools/mkopltab.c` checks each of
  the 8,192 waveform words against `oplfast.c`'s and stops the build if one differs. The Falcon's
  program is 12.8 KB smaller than 1.35's. The STE's edition no longer carries the DSP's programs at
  all (`atari/dspstub.c`, as the FireBee's): 178 KB less. The STE's nearest-sample loop that steps a
  whole frame (below) is the STE's alone, so the Falcon's tick code sits where 1.35's did.
  The start's paths are pinned after the ticks' too (`tools/pinobj.py`, the Falcon's and the TT's
  build: the list's tags and lengths, common's inflate, the VGM chips' DSP loaders), as the AERA Orchestrator
  asked. **What was left, accepted (14 Nov 2026, "Release EPlay"):** a few rows 10 to 30
  ms slower than 1.35's in both runs, from where the code sits against the 68030's 256-byte caches
  rather than from work (others came faster by as much): on Falcon-4:16 the mini player's start
  (535 to 565 ms), the VGZ's start (2,400 to 2,430), the About box with a VGM playing (200 to 220);
  under NVDI the About box with an MP3 playing (270 to 280), the mini player's window (140 to 150),
  Settings closed with a VGM playing (75 to 90). The STE's: none.
- **The player:** the info line "VGM  YMF262  14.31 MHz", the bar's rate. The play rig's
  `vgmopl3` (a sine on the second bank's first channel, to both outputs: 16,390 Hz, its least lead
  1,534 words) and `vgmopl3late` (the key past the first 64 KB: 24,585 Hz, then 16,390 with 18)
  pass on Falcon-4 with TOS 4.04 and NVDI.

### A rate lowered where EPlay can't keep up (14 Nov 2026)

"EPlay should detect when it can not keep up and automatically reduce audio resolution to match.
This should be only for a given track, once another track is played or an audio station EPlay
starts with the maximum designed for that type."

- **MP3 on the DSP** did it already (Quality by itself, 4 Nov 2026): 49,170 Hz, and where the DSP
  falls behind 32,780 Hz with the subbands above about 15 kHz left out, from where it is, until
  another file.
- **A VGM on the DSP** (the YM2612 and its SN76489, the YM3812, the YMF262): the tick asks the
  DSP's ring's least lead every 100 ms (STATUS within the tick's burst; its answer read at a later
  tick, never waited for). Past the play's first second, on the Falcon's clock, a lead under 256
  words (of 1,536: about 5 ms) is the DSP behind: `vp_lower` says so and play.c opens the file
  again where it is (as a seek: about a quarter of a second's break on Falcon-4, the DSP's
  program loaded again) at the next lower rate: 24,585, 19,668, 16,390, 12,292 Hz (the YM2612,
  the OPL2), or 16,390, 12,292, 9,834 (the OPL3's 18 channels). The log says why and from where;
  the bar shows the rate. Another track (`vp_new_track`, where an MP3's Normal is cleared) starts
  at the most. On the FDI's clock the DSP has the time (at most 87.5 %: 18 channels at 16,000 Hz)
  and the FDI isn't left. `VGMLOW=` in eplay.inf (the rigs', never written) sets the lead; the
  play rig's `vgmlow` (`VGMLOW=2048`: any lead) steps an OPL2 sine down to 12,292 Hz, a step a
  second.
- **Not lowered:**
  - **A station's MP3.** Its granules late may be the network's, and a lower rate there means
    connecting again (seconds of silence, the live stream from then). A station starts at High,
    as every track.
  - **The 68030's own tick for a VGM** (the commands, Mega Drive drums): a lower rate doesn't
    lighten it; there the music slows rather than GEM stopping, as since 1.20.
  - **A WAV or AIFF on the Falcon.** Its DMA plays the file's own samples, and the DSP's
    resampler keeps up with every file.
- **A WAV or AIFF on the TT's or STE's 8-bit DMA:** the STE's 50,066 Hz for a CD's 44.1 kHz
  takes some 72 % of its 68000. Where the DMA comes past what was written (an underrun) a second
  into the play, the CPU (or the disk) is behind, and the file goes on at the next lower rate from
  there: 50,066, 25,033, 12,517 Hz (`snd_dma8_max`, cleared for another track), half the work a
  frame each. The STE's nearest-sample loop in assembly now also steps a whole frame and its
  fraction (44.1 and 48 kHz at 25,033 Hz), two adds more a frame; at 12,517 the C loop. `DMA8LOW=`
  (the rigs', never written: the underruns, 0 at once) sets it. The play rig's `wavlow` on Hatari's
  STE (`DMA8LOW=0`): 50,066 to 25,033 to 12,517 Hz, the 1,000 and 1,500 Hz tones whole at each
  (99 and 98 % of their power at 25,033 Hz), a break of about 0.3 s at each change.

### The 68030's tick with drums (1.19, 1.20: the reference Falcon, 11 Nov 2026)

EPlay 1.18 played a Mega Drive VGM whose drums are 44 DAC samples a millisecond
at 40 % of its speed on the reference Falcon, crackling, and crashed. What was found, on Hatari's
stock Falcon with the file:

- **The crash (1.19):** the tick ran on the stack the interrupt came in on, the AES's in a
  `wind_get`, and the YM2612's took some 700 bytes: it overran it. `feed.S` now switches to a
  4 KB stack of its own.
- **The speed (1.20):** at level 5 TOS's own level-6 handlers break into the tick, for up to
  60 ms, and the ticks that came meanwhile were lost (two of three). The tick now makes them up
  (`vgmplay.c`), a tick's samples at a time, eight at most, and only while it has taken under
  600 us, so that a 68030 short of time slows the music rather than stopping GEM. Level 6 for
  the tick was tried: the music kept time, but the keyboard's and mouse's bytes were lost on a
  stock Falcon.
- **Cheaper:** the drums' commands run in `vgm_run` in registers into the tick's DAC buffer
  (`VGMDAC`) with no call; the DAC's resampling one 16-bit multiply a sample, its words sent in
  one loop (`putn`); `opnd_send` passes over a tick with nothing changed; HF0 goes up at the
  tick's first word, not before the file's run. The words sent are the same, bit for bit (the
  whole file's).
- **What is left:** on a stock Falcon (16 MHz, code in ST RAM) this file's tick is still some
  1,070 us a millisecond: the music slows to two thirds and GEM's longest stretch is some 10 s
  (the speed rig's `vgm` kind, a file given in `EPLAY_SPEED_VGM`). The owner's 50 MHz DFB1 with TT
  RAM has three to four times the room. Drum-heavy Mega Drive music on a stock Falcon needs
  another design: the owner's decision (to be put).
- `EPLAY.LOG` gives each play's tick: how many came, were left out, not made up, past its
  period, its mean and longest time.
- **The drums on the DSP (1.21; 11 Nov 2026: "Move the drums to the DSP").** The 68030
  sends the tick's DAC writes as events, each its place in the tick and its byte (`OPNC_DACE`,
  some 9 a millisecond in that file); `opn.a56` reads them into a table, counts the
  tick's output samples (a 24-step division) and makes each from the last byte at or before its
  place (the chip's DAC holds its byte: no longer linear between them), in a hardware loop. The
  68030 no longer fills a byte per file sample nor resamples. The DSP's busiest 31 ms in the
  file: 1,083 cycles a sample (1.20: 1,058), its mean 880 (856): some 90 % of a real DSP at
  the peak. The operators' steps in 32-bit multiplies (`stepk`, Q16; within 1e-5 of the
  64-bit form). The YM2612's tick 500 times a second, its fixed part halved.
- **1.22 (1.21 on the reference Falcon, 11 Nov 2026; decided: faster file reading for stock Falcons).**
  Three of the plays had a tick of 1,001 ms: the 68030's second-long wait for the DSP to take a
  word, after which nothing more is sent. Not seen on Hatari; the likeliest cause, DACE's drum
  loop jumping out of a hardware DO loop and back to its last instruction, is gone (a compare
  loop, as 1.20's). `EPLAY.LOG` now says when the DSP stops taking words, with the last burst's
  first words. The 68030's words a 2 ms tick in that file: 46 to 22 (`OPNC_STEP`, an
  operator's step alone, where a frequency write sent all four operators' 10 words; drum writes of
  the byte already held left out, half of them; a tick's words sent together). The file's reading:
  a seek runs the drums without a call each and starts from a copy of the run the tick keeps every
  few seconds of the file (64, some 45 KB); the unpacked file is kept for its next open (Play after
  Pause, a seek) and for the list's tags. Stock Falcon (speed rig, `vgm`): a seek 14,250 to 270
  ms, Play after Pause 5,290 to 295 ms, the start's stretch 6,365 to 2,350 ms (the VGZ unpacked in
  one turn: left to do). The tick some 1,100 us of its 2 ms.
- **1.23 (11 Nov 2026: a noise as EPlay opened, no badge for a YM2612 file, a 7 MB VGZ
  slow to open and opened twice, a seek into a 13-minute file that seemed to freeze; and the
  title's scroll).**
  - The noise: the external clock's measure at the start ran the DMA's sound on it with the
    codec's output on; the adder and the attenuation now silence it for the measure (`put_regs`
    puts them back).
  - The badge: `vp_via()`, the DSP's output on the FDI's clock or the Falcon's.
  - A VGZ unpacks through common's `inflate_piece` with its 68000 loop (`inflate_fast.S`,
    `INFLATE_ASM`), its file read 64 KB at a time: twice as fast. One past 256 KB (packed) plays
    as it unpacks: its first 256 KB, then the rest in the turns (`vp_step`, 10 ms a turn, 45 ms
    when it is close to where it plays), the run waiting where it isn't there yet
    (`VGMRUN.avail`, `starved`) and a seek unpacking further as it goes (`more`). The list reads
    only such a file's header (its length); its GD3, at the end, once it has unpacked (the row
    read again). Hatari's 32 MHz Falcon, a 10.5 MB test file: 53 s before it played, now 0.7 s.
    Since 1.46 (the AERA Orchestrator, 17 Nov 2026: the family's rule, EContact's "no slice runs in the turn a
    message came in") a turn with a message, a key or a click, or one that has already taken
    30 ms (`play_busy_turn`), unpacks nothing unless the music is within 64 KB of what is
    unpacked (a quiet turn's slice grows to 45 ms within 256 KB, as before); a dialog held open
    unpacks in its idle (`feed_only`) as before. The log gives the least the music was behind
    the unpacked end ("KB behind it at the least").
  - A seek runs the YM2149's, the YM2612's and the SN76489's writes and the waits inline
    (`seek_run`): every place checked the same as before.
  - The title and the artist scroll a character every 250 ms when wider than their place, 2 s at
    each end (`bar_scroll_step`, `BP_TITLE`: the two lines alone).
- **1.24 (11 Nov 2026, with 1.22: a YM2612 file played nothing, then "can't play: the DSP
  didn't answer", then played; once it stopped while playing).** `dspopn.c`'s `put` raised HF0
  at a burst's first word, and the bootstrap's 512 words went through `put` from 1.19: the
  56001's boot ROM ends the load when the host sets HF0, so the DSP ran a part of `opn.a56`
  (the log's "stopped taking the 68030's words after 154" was within the 512), or met a missing
  part later. Hatari stops its bootstrap on HF0 too, but its reset keeps the DSP's program
  memory, which hid it. The bootstrap now goes with HF0 down; `dspopn_close` puts HF0 down for
  the next program's bootstrap. Also: Find station's double click (its own test of
  `dlg_do`'s 0x8000 on a `short` threw every double away).
- **1.25 (11 Nov 2026: a 17 MB VGZ for the YM2149, sampled sound at 22,500 register
  writes a second, played badly).** `ay_burst()` runs the YM2149's writes and the waits inline
  in the tick, as `drums()` does: on Hatari's 32 MHz Falcon the tick 724 → 252 µs of its
  1,000, none left out, the unpacking keeping ahead. Each write still goes at its tick, not at
  its own moment (within 1 ms). **Decided (12 Nov 2026): B, a second, faster timer,
  only for the files that need it and not on slow machines.** A file whose YM2149 writes come
  closer than 1 ms apart (sampled sound) has them played each at its own moment by a second MFP
  timer, from a queue the 1 ms tick fills; other files stay on the tick as now. The ST edition
  (`EPLAYST.PRG`, the 68000 at 8 MHz) keeps the tick alone (A). After phase 10's step 7. **Accepted figures (12 Nov 2026, "Ok", through the AERA Orchestrator).** The speed rig's vgm
  kind with a 20 s cut (1.5 MB) of that file, fresh `make prof`/`profst` builds each side
  (before 13fb729, after fd9de69); neither machine keeps up with such a file in either, every
  row over its time. The rows that grew: Falcon-4:16 started 2575 → 2705, Pause let go 135 →
  155, Play let go 210 → 275, playing 210 → 280, the position bar pressed 170 → 240 and let go
  285 → 530, playing from there 60 → 180, the volume let go 55 → 75; STE:mono (EPLAYST, the
  68000's row: the plain ST is left out) started 8160 → 9395, playing from there 2675 → 9380,
  the volume pressed < 20 → 1415. The rest fell (Falcon-4: About 550 → 275, Settings 545 →
  340; STE: most rows 1.5 to 3 times). Why: before, most ticks were left out and not made up
  (the music slowed, so did less); the cheaper tick plays more of the music, and GEM gets less
  of the 68000 or 68030. No further work on those rows.
- **Stock Falcon, 1.21:** the file at some 90 % of its speed (1.20: 67 %), the tick 65 % of
  the 68030; GEM's longest stretches while it plays are still seconds (the speed rig's `vgm`
  kind). Left: the file's parsing (`vgm_run`, `commands`) and the tick's fixed part, from ST
  RAM through a 256-byte cache.

## A FireBee edition (10 Nov 2026)

Asked for: one "just like the EWeb plan". The AERA Orchestrator's order (AERA-Atari's standards/PARKED.md):
after the family rework and EWeb 1.0, EWeb first (it builds common's ColdFire layer: crt0, crash,
inflate_fast, mont030, sting, nf, the FPU), then EPDF, then EPlay; nothing of the build before.
What EPlay needs beyond common's layer:

- **No DSP56001.** MP3 decoded on the ColdFire (264 MHz) from EPlay's C model of its DSP
  decoder (`src/mp3/mp3dsp.c`, ISO full accuracy); its 64-bit arithmetic on the C path (the V4e
  has no 64-bit `mulu.l`/`divu.l`), checked against the model's bit-exact tests under QEMU's
  cfv4e once the layer exists. The SN76489 likewise on the ColdFire.
- **The sound.** The FireBee's codec is a Cirrus Logic CS4299 (AC'97: the owner found it, 10 Nov
  2026), not the Falcon's DMA sound, and no YM2149 is implied. Whether FireTOS gives Falcon XBIOS
  sound calls over it (a ring to feed, its rates), an MFP Timer A, or a PSG at $FF8800 decides a
  small port or a new audio driver (and a software AY for VGM). `FBPROBE.PRG` (1.16,
  `tools/fbprobe`) asks the machine, for its tester.
- **What the probe found (FBPROBE 1, the tester's FireBee, 10 Nov 2026):**
  - FireTOS says `_CPU` 60, `_FPU` 0, `_MCH` and `_VDO` a Falcon's ($00030000), and gives `_CF_`
    ($01032400): `_CF_` is the only sign of a ColdFire. Every check by `_CPU` must test `_CF_`
    first; above all the 68060 MP3 overlays, which would otherwise take a FireBee for an
    LC060 and load `MP3INT.OVL`'s 68060 code. (`div64_cpu60`'s C path is right for both.)
  - `_SND` $27: the PSG, 8-bit DMA, the codec and the extended sound XBIOS (bit 5), no DSP
    (bit 3), no matrix (bit 4); a `GSXB` cookie (0). The DMA sound's registers read $FF00, the
    matrix's and the codec's $FFFF, the DSP's port a bus error: no Falcon sound hardware at its
    addresses. So EPlay 1.18 takes a FireBee for an STE (bit 1 without bit 4) and plays
    silently into registers that aren't there.
    No "not supported yet" message meanwhile (10 Nov 2026: it will be supported soon).
  - The XBIOS sound calls answer: `Locksnd` 1, `Sndstatus` 0, the attenuations 32 and gains
    240, `Buffptr` 0; `Soundcmd(4, -1)` 439 is no ADDERIN a Falcon gives. The sound is the
    XBIOS's (GSXB's over the AC'97), not the registers': the edition feeds a ring through
    `Setbuffer`, `Buffoper` and `Buffptr`, a small port of `snd.c`'s Falcon path, if
    `Buffoper`'s loop and `Buffptr` move as a Falcon's do (unknown: the probe only asked).
  - The MFP answers (Timer A stopped, $00), so the tick can stay on Timer A. $FF8800 reads $00
    with no bus error; whether a YM2149 is behind it is unknown, so VGM's AY is taken as absent
    (a software AY) until a probe plays one.
  - Next, when the FireBee's turn comes: FBPROBE 2, which plays (a second of tone through
    `Setbuffer`/`Buffoper` at each `Devconnect` rate, `Buffptr` timed against the 200 Hz clock,
    and a PSG tone), for the tester to listen to and send back.
- **What FBPROBE 2 found (the tester's FireBee, through 13 Nov 2026):** the same cookies
  (`_CPU` 60, `_FPU` 0, `_CF_` $01032400, `_SND` $27, no DSP: its port a bus error; the DMA's
  registers $FF00, the matrix's $FFFF), FreeMiNT 1.19 with N.AES and NVDI; ST RAM 5.4 MB free,
  other RAM 345 MB.
  - **The XBIOS's sound plays.** At each of 49,170, 32,780, 24,585 and 12,292 Hz `Locksnd`,
    `Sndstatus(1)`, `Setmode` (16-bit stereo), `Devconnect`, `Setbuffer` and `Buffoper` (its
    loop) all answered 0, and `Buffptr` moved through the ring: 48,902, 32,450, 24,436 and
    12,168 Hz measured over 500 ms by the 200 Hz clock (0.5 to 1 % under, within what that
    clock can tell). So the edition's sound is a ring fed through the XBIOS, `snd.c`'s Falcon
    path with `Buffptr` in place of the DMA's registers.
  - **MFP Timer A works:** `Xbtimer(0, 3, 154)` gave 994 interrupts in a second (997 wanted).
    The tick stays on Timer A, set with `Xbtimer`.
  - Whether the four tones sounded clean is the tester's ear (asked).
- **EPlay's own assembly:** `feed.S` (the tick), `hostirq.S` (the DSP's: not built), `term.c`'s
  trap 13, `div64.c`'s 64-bit forms (the C path).
- **The plan (13 Nov 2026: the FireBee before OPL3), `EPLAYFB.PRG`, built with
  `-mcpu=5475` and `EPLAY_FB` in `build/fb`:**
  - **F1, the build and the sound.** common's ColdFire layer as it is (crt0, the crash catcher,
    nf, inflate, STinG, `ll64.c` for the 64-bit helpers: libgcc is 68020 code). EPlay's Falcon
    parts not built but answered: the DSP's modules (MP3, SN76489, YM2612, YM3812) say "needs the
    Falcon's DSP", the YM2149's is absent. `atari/sndfb.c` gives `snd.h`'s calls over the XBIOS
    (a 16-bit stereo ring in ST RAM through `Setbuffer`, `Buffoper` looping, `Buffptr` for where
    it plays; `Soundcmd`'s attenuation for the volume; the Falcon's rates, 49,170 to 12,292 Hz).
    The tick on Timer A through `Xbtimer`, its handler ColdFire code (`feedfb.S`; since 1.42 no
    interrupt: GEM's turns, below). WAV and AIFF
    resampled on the CPU to 49,170 Hz (the linear resampler the CPU's MP3 uses). The 68030's
    PCM loops in `pcm.c` give way to their C (bit for bit, `tests/pcm`). Released for the tester:
    the window, the list, WAV and AIFF.
  - **F2, MP3 on the ColdFire:** minimp3 built in (no overlay: one program), on the V4e's FPU,
    played as the 68060's CPU MP3 is (`play.c`'s cmp path).
  - **F3, VGM on the CPU:** the SN76489, the YM2612 and the YM3812 from their C models into the
    queue, played ahead; the AY in software.
  - Only the tester's FireBee can show it runs: no emulator runs FireTOS. Each step a release,
    the tester's `EPLAY.LOG` back.
  - **Done (13 Nov 2026), F1 and F2 together:** `make fb` builds `EPLAYFB.PRG` (in `all` and
    the release). `fbstub.c` answers for the DSP's modules, the YM2149 and the host port;
    `sndfb.c` and `feedfb.c` (and, until 1.42, `feedfb.S`) as above; `term.c`'s handler in ColdFire forms;
    `pcm.c`'s 68030 loops left for their C. A WAV or AIFF goes through `play.c`'s CPU path
    (`cmp_wav`: `pcm_convert` in place of a frame's decoding, then `cmp_put`'s resampler to
    49,170 Hz); an MP3 through `cmp3fb.c`, minimp3 built in for the V4e's FPU (the stack 64 KB
    in this edition). The info line says "FireBee 49.2 kHz (from 44.1 kHz)". MP3s aren't dim in
    its list; stations are (and `TLSFB.OVL`, not the 68030's `TLS.OVL`, is what it would load).
    `tests/fb`: its minimp3 under `qemu-m68k -cpu cfv4e` against the host's on seven files,
    within one step (some 109 dB under the music). What no test here can show, the tester's:
    that it starts, that `Buffoper`'s loop and `Buffptr` from the tick play steadily, the
    ColdFire's time for MP3 at 320 kbit/s, and the screen.
- **The tester's first report (1.31 to 1.34, 13 Nov 2026):** an MP3 played ("the sound is
  really nice") and the volume worked, but under FireTOS any other GUI action rebooted the
  FireBee, and under MiNT/MyAES it rebooted or froze soon after it started, the DMA looping its
  ring. The cause: `Buffptr`, an XBIOS call, from the tick, an interrupt; TOS isn't re-entrant,
  so a tick that came while GEM was inside a trap (the AES, the VDI) broke it, and MiNT's traps
  from an interrupt break at once. **1.35:** the tick calls no XBIOS: it counts the frames
  played by the 200 Hz clock (`_hz_200`) at 49,170 Hz, and GEM's turn (`snd_poll`, in
  `play_step`) asks `Buffptr` and corrects the count when it is more than 512 frames off. What
  the tick reaches holds no trap (its code read from the build), and no FPU instruction (its
  handler saves none).

## Write a log (14 Nov 2026; the guidelines' 6.5, AERA-Atari 84aeb6e)

"No log without its switch": EPLAY.LOG is written only with **Options > Write a log** ticked (last
in Options, after a line; until 3 Dec 2026 also on Settings' Files page, which the guidelines'
3.1 now keeps out of Settings), `LOG=` in EPLAY.INF, off until ticked. With it off nothing goes to the disk
(`elog_switch`: conn.c's file name empty, the lines held since the start dropped, a crash's report
CRASH.LOG's alone); each line still goes to the emulator's console for the rigs. The status line's
"see EPLAY.LOG" (the FDI's clock) says "tick Write a log" with it off. The play rig's `quit` (no
EPLAY.LOG) and `quitlog` (`LOG=1`: written, the quit's steps in it); the speed rig's MP3 session
reads the console's lines where there is no file. With it ticked, EPLAY.LOG is written as it goes, each
line at once (15 Nov 2026: "if the LOG is only written in the end, when the app crashes there will
be no log"; a FireBee tester's 1.36 crashed under MiNT and under FireTOS and left neither its lines nor
CRASH.LOG): common's conn.c from AERA-Atari c9a6896 (one open and one append a line; conn_log_hold holds
nothing), taken alone into EPlay's common. The play rig's `logasgo` (`LOG=1`: EPLAY.LOG on the disk while
it plays, its start in it; the sound as `wav`'s, no gap).

**Hangs on an odd MFP or a moved VBR (15 Nov 2026).** A Vampire V4SA's new Atari core hung its whole
machine starting EPlay. Two causes taken out: the external clock's measure (`m_loop`) waited on Timer A in
supervisor mode with no limit; each wait now has one from the 200 Hz clock (100 ms for the first 20, 300
for the 200), and a Timer A that reads stopped but doesn't count times it by the 200 Hz clock instead (the
log: "timed by the 200 Hz clock: Timer A didn't count"). And NatFeats' probe (the rigs' console, nf_debug)
ran an instruction illegal on real hardware with its handler at 0x10, though the vector table is at VBR
on a 68010 or later. Now NatFeats are looked for only where EPLAY.INF has `NATFEATS=1` (15 Nov
2026: "a .INF setting so that it can be added in our testing but have no bearing outside"): read at the
start's first step (`settings_read`, before EPlay's first line), not in Settings, never written by
EPlay; on a real machine nf_debug does nothing and no probe runs. Common's nf.S, tos.c and tos.h from
AERA-Atari e6c65c3 (nf.S finds VBR itself). The rigs write `NATFEATS=1` (tests/hatari/natfeats.py; the
speed rig's INF), and the test programs set `nf_on` themselves; without it EPlay says nothing on the
console (checked: `EPLAY_RIG_NONATFEATS=1`). The FireBee's quit says "the XBIOS's sound given back", and the start's speed line
"the CPU" (it said the 68030's on every machine).

**FreeMiNT, XaAES and NVDI with memory protection (15 Nov 2026).** A tester's Falcon with a CT60 and
a SuperVidel, under FreeMiNT, XaAES and NVDI, ran EPlay 1.36: the window at the desk's full height (W11,
the owner's); a MEMORY VIOLATION (type SUPER) on loading an MP3; and after that crash the sound and the DSP
stayed locked. Asked for: "fix the unlock and setup a FreeMiNT XaAES NVDI testing rig. We must test this
scenario as I assume most 68060 configs will use this setup."
- **The violation: NVDI reads the word before a raster.** A blit shifted by some pixels (vrt_cpyfm,
  vro_cpyfm) reads a long from the word before each line's first, and under MiNT's memory protection
  a block starts on a page whose page before is another process's, or the kernel's. The rig found it
  at once with a second program started before EPlay (LOCKCHK.PRG): "PROCESS EPLAY KILLED: MEMORY
  VIOLATION. Type: private, Addr: 00045FFE", its PC in NVDI's blit loop (move.l (a0),d6; ror.l;
  or.w to each plane), a0 at the bar's mask pool, which began at $46000, its first mask the disc.
  On the tester's machine the page before was the kernel's: type SUPER. Every ST RAM raster EPlay
  gives the VDI now comes from `st_raster` (draw.c): 16 bytes of EPlay's own before and after it (the
  bar's masks, the album art's form, the small st_ram block). With it the same run plays to the end.
  Common's offdraw.c and aboutbox.c take their ST RAM rasters the same way, without the guard: to
  the AERA Orchestrator, for common.
- **The locks given back at a crash.** term.c's handler (etv_term, set with Setexc, which MiNT calls at
  a memory violation, an illegal instruction and a kill, not at SIGKILL) stopped the DMA and put the
  matrix back, but called no XBIOS, so Locksnd's and Dsp_Lock's flags stayed set: the next start found
  the sound "in use by another program". Now snd_term gives the sound system back (Unlocksnd) where
  EPlay holds it, and the handler the DSP (Dsp_Unlock) where EPlay's own note says it holds it
  (`atari/dsplock.h`: TOS keeps one flag with no owner, so only EPlay's note can tell it is EPlay's; the
  DSP modules take it through it). Common's dspec.c (album art on the DSP) takes the lock for itself,
  inside one call; a crash in the middle of one would still leave it (to the AERA Orchestrator). The FireBee's
  edition gives its XBIOS sound back the same way.
- **The rig: common's tests/xaaes** (FreeMiNT 1.17 and XaAES on an IDE image, EmuTOS; the AERA Orchestrator's), with
  two additions sent to the AERA Orchestrator for common: `--machine ct60` and `--nvdi`. Hatari 2.4's 68060 has no
  MMU (movec to ITT0 is an illegal instruction), so FreeMiNT turns its protection off there; the CT60
  is played by a 68040 with its MMU, which MiNT protects with the same code as a 68060's
  (mprot040.c), the MMU turned on with page tables first as a CT60's TOS does (0MMU040.PRG: MiNT
  takes it only so, and with RAM under transparent translation says "Couldn't initialize memory
  protection"), _CPU set to 60 after MiNT (ZCPU060.PRG). memprot.py passes on it (a private
  program's interrupt killed under protection, a global one's counting). `--nvdi` puts the owner's NVDI
  in AUTO before MiNT and deletes the work drive after. The crash case: EPLAY.INF's CRASHAT=1500 (the
  rigs' key: an illegal instruction 1.5 s into playing) with LOCKCHK.PRG started beside it, asking for
  the sound system and the DSP: "sound -129 dsp -1" without the fix (as the tester found), "sound 1
  dsp 0" with it. MP3FPU.OVL can't be tried on the 68040 (its code is a 68060's: fintrz).
- **What the rig showed on the way** (a rig of EPlay's own, given up for common's): the album art's
  status ended play_test's recording early (now let through: the mp3art case, an MP3 with a 500 x 500
  JPEG and tags); under XaAES the first focus is the shell's unless xaaes.cnf names the program.

**1.37's speed against 1.36, accepted by (15 Nov 2026):** three rows slower in both runs. On
Falcon-4:16, Settings opened with a VGM playing (165 and 185 ms to 195 and 205): Settings builds all
its pages, this tick some 10 ms more, and a VGM's tick takes some 60 % of the 68030 (with an MP3 or
a WAV playing the row is level). Under NVDI, Play let go with a VGM playing (160 and 150 to 185 and
190): its cause still to find. On the STE, Delete (265 and 255 to 315 and 310): timing, not work;
the Delete's own steps take the same (280 ms to its drawing's end, the log on or off), the queue's
refill falling into its turn with the log off (275 with `LOG=1`; 1.37 without this commit 260).

## Phase 11: VGM on a 68060 without the Falcon's DSP (14 Nov 2026: "VGM on 68060 first")

Before the FireBee's VGM. Where a VGM's chip is the DSP's and the Falcon's DSP isn't there or free,
on a 68060 (not a ColdFire: `_CF_` first), the chips are made on the CPU, ahead, into play.c's
queue, which plays as a WAV of 16-bit stereo at the output's rate, as MP3 on the CPU does
(`fill_cmp`: `vp_render` in place of a frame's decoding). `src/vgmcpu.c` runs the file a block at
a time (32 output samples at most; a block's drums in the 96 of the file's samples VGMDAC holds)
and makes that block's samples. A file's AY is left out then (the chip plays as it is written, the
CPU's ahead of it). `VGMCPU=1` in eplay.inf (the rigs', never written) makes it on the CPU though
the DSP is there (Hatari's can't be taken away). The steps, each released when done:

1. **The SN76489 (done).** `src/sncpu.c`: sn.a56's arithmetic in C, in 32 bits, from sncmd.c's
   commands; `tests/dspsn` holds it to sn.a56 bit for bit (the same commands at the samples the
   DSP took them at: 94,207 samples of a tone, the noise, silence). 49,170 Hz on the Falcon.
2. **The YM2612 (done).** `src/opncpu.c`: the DSP's model (`opnfast.c`) with its commands, its
   envelopes, the DAC and the Mega Drive's SN76489 as they are, its 24 x 24-bit products (48 bits,
   which a 68060 makes from 16-bit pieces) from each word's top 16 bits, 16 x 16 into 32. Against
   Nuked-OPN2 at 24,585 Hz all nine files within the limits, as the DSP's model is (CHAIN's timbre
   1.4 dB, DETUNE's level -0.5 dB). opnd.c, the 68030's half, feeds it as it feeds the DSP
   (`opnd_tick`). On Hatari's 68060 at 32 MHz (`OPNCPU.PRG`), the worst case at 24,585 Hz takes
   715 to 780 ms a second (the DSP's model 9,930): some 38 % of a 66 MHz 68060, 25 % at 100. A
   Streets of Rage 3 track (kept outside the repo) played 28 s so with no underrun, the queue's
   least lead 1,053 ms. The tables are dspopn.c's (no copy); the STE's and the FireBee's editions
   carry none of it.
3. **The OPL2 and OPL3 (done).** `src/oplcpu.c`: the DSP's model (`oplfast.c`) in 32 bits as
   opncpu.c is the YM2612's, its products from each word's top 16 bits, the feedback a shift (opld
   makes its factor 2^(FB + 14)). It runs each channel a block at a time (to the next envelope
   update, 32 samples at most), its state in registers, then the next: the DSP's order is a sample
   at a time, every channel, and the arithmetic is the same either way (the four-operator pairs'
   link and the drums' noise kept a block's worth); the output is byte for byte the sample-at-a-
   time version's, and on Hatari's 68060 half its time. Against Nuked-OPL3 all seventeen files
   within the limits at 24,585 Hz and the OPL3's nine at 16,390, as the DSP's model is
   (`tests/opl`, its `cpu`). On Hatari's 68060 at 32 MHz (`OPLCPU.PRG`), the worst case (every
   channel keyed and loud, feedback 7, the tremolo and the vibrato): the OPL2's nine channels at
   24,585 Hz 580 ms a second, the OPL3's eighteen at 16,390 Hz 730 ms (24,585 Hz 1,080: too much),
   so its rates are the DSP's, by the file's start (OPL_LOOK): 24,585 Hz, 16,390 with the second
   bank. All eighteen are made (a channel not keyed costs nothing), so a file that keys its second
   bank later plays it, at the rate it started at. A file's SN76489 is left out with them, as on
   the DSP. The tables are dspopl.c's (`dspopl_tabs`); the chips' state (some 70 KB) is taken when
   a file first plays on the CPU, not carried in the program's BSS (1.37 carried some 27 KB of it in
   every edition).
4. **The XBIOS's sound** for a 68060 machine with no Atari DMA sound (a Milan's GSXB), and a
   software AY where there is no YM2149. The AY first (done): `src/aycpu.c`, the YM2149 at the
   Atari's 2 MHz (vgm.c turns an AY's periods to it): three square tones, the 17-bit noise, the
   envelope's 32 steps and 16 shapes, the mixer, 32 levels of 1.5 dB; a tone faster than the output
   shows is its average, and the DC is taken out as the Atari's capacitor does. It plays a file's AY
   where the machine has no YM2149 (`vp_has_ym`: _MCH 0 to 3 and no _CF_; not a Milan's), and with
   the other chips when they are made on the CPU (the file's AY was left out before). tests/vgm: a
   440.1 Hz tone (440.3 measured), the noise, silence; play060 with VGMCPU=1: the AY's tone heard
   right (vgm, vgz), vgmsn and vgmmd as before. **The XBIOS's sound (done):** EPLAY.PRG plays
   through the XBIOS's sound calls alone where the machine has no Atari sound hardware of its own
   (_MCH past the Falcon's 3, with _SND bit 5: a Milan's GSXB), as the FireBee's edition does:
   `atari/sndfb.c` built again as `sndxb.o` (its calls `sx_*`, snd.c giving each of its calls to
   them when `snd_xb` is set at the start), files resampled to 49,170 Hz by the CPU (play.c's
   path for the FireBee, now chosen at run time), a VGM's chips played at their own Falcon rate
   (Devconnect's prescale), Buffptr read in GEM's turn and the tick counting by the 200 Hz clock.
   No DSP is used then (its programs refuse; Settings' DSP greyed), MP3 decoded by a 68060 with
   MP3FPU.OVL, a station's MP3 not played yet, a file's AY made on the CPU (no YM2149). The tick's
   MFP Timer A is taken as on the Falcon (a Milan has the MFP). `SNDXBIOS=1` (the rigs') makes it so
   on a Falcon: play_test on Falcon-4:256 (wav, aiff, list, quit; MP3 refused, as on a 68030 with
   no DSP) and play060 (wav, aiff, mp3, vgmsn, vgmopn, vgmmd, vgmopl, vgmopl3) pass. Not run on a
   Milan: none here; a tester's report to come. **A FireBee running EPLAY.PRG** (15 Nov 2026:
   "put the FireBee fix in 1.40") takes the same way: its _SND $27 has no matrix, and EPLAY.PRG took it
   for a TT's 8-bit DMA, which isn't there (the tester's log). With _CF_ set it plays through the
   XBIOS's calls, its tick through Xbtimer (`atari/feedfb.c` built again as `feedxb.o`: no write to
   the MFP's vector or registers, as EPLAYFB.PRG's; since 1.42 no interrupt at all, below); WAV, AIFF and a file's AY play, MP3 and the DSP's
   chips are EPLAYFB.PRG's or refused. Common's machines.py from AERA-Atari b4d9cf7 (alone) gives the
   rigs a FireBee stand-in (a 68060 Falcon with FireTOS's cookies): play_test on FireBee:16 wav,
   aiff, vgm, quit play; mp3, vgmsn refused, list passes the MP3 over. **The FireBee's crash at a
   stop** (the tester, 15 Nov 2026, EPLAYFB.PRG 1.38 under FireTOS and MiNT: a black screen at
   every Pause, seek and track's end, playing and the volume fine): the tick's stop called Xbtimer
   to put the old vector back, and Xbtimer enables the interrupt it sets; at 1 kHz one is nearly
   always pending, taken at once through a vector FireTOS needn't have filled. Now Jdisint first,
   then Setexc, as mxPlay (Mikro's, GPL 2) stops: Buffoper(0), Jdisint. The stand-in can't show it
   (EmuTOS's vector is a handler); the tester's run will.
   **The XBIOS's sound alone, mxPlay's way (after 1.40; 15 Nov 2026: "agreed, do it after
   1.40").** mxPlay (Mikro's, GPL 2) plays on the FireBee with no interrupt at all: its MP3 plugin's
   Makefile has `TIMER_A = no`, Timer A only in its ARAnyM build (whose DMA pointer "sooner or later
   runs away"), and its notes call the Atari and ColdFire builds "100% system friendly, not a single
   HW access", warning of players that take the OS's vectors or timers. Its main loop polls Buffptr and
   refills whichever second of a two-second ring isn't playing. EPlay's XBIOS path (EPLAYFB.PRG, and
   EPLAY.PRG's `snd_xb`) now does the same: `feedfb.c` takes no timer, vector or MFP register (no
   `feedfb.S`, no Xbtimer, no Jdisint); `feed_on` keeps the tick, and each GEM turn (`play_step`: the
   window's, a dialog's, the file dialog's) asks Buffptr (`snd_poll`) and then runs the tick once by
   Supexec (`feed_poll`), calling the tick until the ring's room is filled (`play.c`'s tick puts 1,024
   frames a call, as on the Falcon: its code, pinned in the 68030's cache, left as 1.41 had it, a NVDI
   start 740 -> 750 ms the price of a branch in it) and counting the time by the 200 Hz clock alone
   (EPLAYFB.PRG's `fine_now`: no Timer C read; EPLAY.PRG on the XBIOS path reads Timer C's count
   for the log's timings, as 1.40 did, a read of a register a Milan and a FireBee have). The ring is two seconds (`sndfb.c`), a quarter
   of it kept behind where Buffptr says it plays (how far a FireBee's or a Milan's driver has read
   ahead of that isn't known), so that a turn held up a second and a half (a menu held down, the
   system's file selector) isn't heard; past that, the ring plays again, as mxPlay's does.
   **Hatari drops samples on this path (16 Nov 2026):** on the FireBee stand-in a few stretches of a
   third of a millisecond go missing while the CPU writes to ST RAM, in 1.41 too (Timer A). A test
   program that filled a two-second ring with a 1,000 Hz square once and then rewrote it with the
   same values every 100 ms got nine; written once and left alone, one. Its sound can't change, so the
   drops are the emulator's, not EPlay's (EPlay's own crossbar path, on the 68030 and the 68060
   Falcons, has none). The rig moves its measuring window off them on the stand-in and says how many
   there were; on a Falcon one still fails the case.
   **Pads, 1.42 (16 Nov 2026: "Approve your recommendations", the AERA Orchestrator's reading):** the XBIOS
   path's tick (`feedxb.o`, never run on a Falcon) lost 700 bytes with Xbtimer, and every function
   sorting after it moved: a Falcon's start 610 -> 630 ms, and under NVDI 675 -> 705 (a WAV), 560 ->
   575 (the mini player), 2,555 -> 2,580 (a Mega Drive VGM), in every pair against 1.41, no work added.
   `tools/mkpad.py` writes `atari/pad.S`: a pad after each section whose size changed (14, 2,012
   bytes), every one of the 68030 build's 1,416 code sections at 1.41's address mod 256. The Falcon's
   rows go; under NVDI two remain, accepted (PERF-REVISIT, AERA-Atari 544f68d): started with a
   WAV 675 -> 700, in the mini player 560 -> 580. The pads hold against 1.41's map until the next
   release that moves code: recheck at every change (`make PADS=no`, `tools/mkpad.py` against the
   same map, each section's shift 0 mod 256), as the other apps do. The STE's and the FireBee's
   builds have none (no cache; ColdFire). A VGM's AY is made on the CPU even where a YM2149 is there
   (`vp_has_ym`), so nothing writes the chip. The Falcon, the TT and the STE keep Timer A: there GEM
   can't feed the ring through a menu or the file selector, and their tick is the hardware's own.

**1.38's speed against 1.37, accepted by (15 Nov 2026):** the rows slower beyond a tick in both
runs, with phase 11's step 3, the log at once, Timer A's limits and NATFEATS. On Falcon-4:16: a Mega
Drive VGM's start (2,410 to 2,455 ms), the About box with it playing (210 and 215 to 220 and 230), its
3 s after a seek (20 and 25 to 40). Under NVDI: the VGM's start (2,570 to 2,610), the About box (460 to
475 and 470), Settings opened with it playing (275 to 300), Settings closed (65 and 55 to 75 and 65).
The VGM's own start is no slower (its file opened in 1,613 ms against 1,624): 45 ms of its first turn
that 1.37 spent in an AES idle call, which a row leaves out, now count. The STE's pairs on TOS 1.62 ran
after the release, for the record.

**1.39: TOS 1.x has no Mxalloc (15 Nov 2026).** On a real STE (TOS 1.62) EPlay 1.38 and before
couldn't add a file: GEMDOS answers Mxalloc with EINVFN (-32), which EPlay took for no memory ("the list
full at 0 files"). EmuTOS has Mxalloc, so the rigs never saw it until they ran on the owner's TOS images.
`atari/xalloc.h`'s x_alloc: Mxalloc, else Malloc (all RAM is ST RAM there; TT RAM alone, mode 1, has
none), at every one of EPlay's own calls. Two rows under NVDI against 1.38 were accepted: started with a
WAV playing 695 to 705 ms, with a Mega Drive VGM 2,610 to 2,640.

**1.40's speed against 1.39, accepted by (15 Nov 2026):** with TLSFB.OVL, phase 11's step 4
(the AY on the CPU, the XBIOS's sound alone) and the FireBee's fixes, two rows slower beyond a tick in
both runs, the start with eight files given: Falcon-4:16 635 to 660 ms, STE:mono 1,955 to 1,965. Under
NVDI none; a Mega Drive VGM's start on Falcon-4:16 faster (2,455 to 2,430). Built at each commit since
1.39, step 4b brings both. No work of its own runs there (the first file a WAV, played at once; the rest
constants on these machines): on the STE, whose 68000 has no cache, step 4b with either half of its UI
changes taken out is back at 1,950 to 1,955, so the start crosses a 5 ms step of the 200 Hz clock as
the code's size changes. One round of pads (the AERA Orchestrator's rule, AERA-Atari 098183d) put every pinned
function, the ticks' and the start's, at 1.39's place modulo 256: the row stayed at 660 and Volume +
went from under 20 to 25 ms, so the pads were left out.

**The STE's baseline on TOS 1.62 (1.39, the first rows on the owner's real STE TOS, two runs alike).** Many
over the guidelines' times (8 MHz, the 8-bit DMA, the nearest sample): the About box with a WAV playing
230, 235 ms (150); Settings opened 345 (150); Pause let go 90 (50); Play let go 150, 180 (50); the
position bar let go 180 (50); the 5 s while it plays 55 to 60 (50); a row selected 75 (50); a row played,
the whole picture 365, 370 (165); Next 405, 410 (185); Down 250, 235 (50); Return 355 (145); Delete 315
(300). Recorded, not worked on: the STE's speed as a phase of its own is the owner's to decide.

## 1.43: a crash at interrupt time, Output DSP's volume, the SSI's misses (16 Nov 2026)

- **A crash at interrupt time writes nothing.** A tester's Falcon with a CT60 under plain TOS 4.04
  crashed while loading an MP3, and each time the partition the MP3 came from was damaged.
  Common's crash catcher used to land a supervisor fault in the program's code wherever it came from,
  including an interrupt routine of EPlay's (the sound tick, the DSP's host port), and wrote CRASH.LOG
  and EPLAY.LOG through GEMDOS. With the main program inside an Fread at that moment, GEMDOS was
  entered again mid-call and wrote out its half-done FAT and directory buffers. Common's crash.c, from
  AERA-Atari cd4bc7a (the AERA Orchestrator's fix, taken alone), now lands such a fault only at user mode's
  interrupt level and from a Supexec of the program's own. At interrupt time the fault goes on to TOS:
  its bombs, no file written. term.c's handler still gives back the sound and the DSP, and says so
  on the emulator's console. The check (TOS 4.04, Falcon-4:16, an MP3 playing): `CRASHAT=1500` (the
  main code) is caught as before, with its alert and both logs. `CRASHAT=-1500` (new: an illegal
  instruction from a VBL routine of EPlay's) writes no CRASH.LOG, TOS ends the process, and
  LOCKCHK.PRG then gets the sound and the DSP ("sound 1 dsp 0"). The CT60's own crash is still to
  find, from the tester's CRASH.LOG and EPLAY.LOG.
- **Output DSP's volume reaches the FDI.** With Output DSP the matrix sends the sound to the DAC and
  to the DSP port (DAC | EXTOUT), and the codec's attenuation reaches only the DAC. Through the FDI,
  the owner heard the volume only at 0, where EPlay mutes. On the Falcon's 16-bit matrix (not the 8-bit
  DMA, not the XBIOS path) the volume is now applied to the samples, with the codec at 0 dB. The STE
  and the XBIOS path work as before.
- **The SSI's misses counted.** the owner hears quiet crackles with Output DSP (an MP3 or a station,
  resampled on the DSP to 49,170 Hz on the Falcon's clock). They are in 1.12 too, with the DFB1X's TT
  RAM off too, and never through the FDI or with a WAV or an AIFF resampled the same way. The logs show
  no granule late, but the DSP's least wait is 0 (an AIFF's is 2,112). The simulator plays such files
  bit for bit with a DSP up to 13 % slower. Hatari's DSP core, though, never raises the SSI's transmit
  underrun, the one fault that would click without a late granule. So `dsp/mp3.a56`'s `tue` (the
  SSI's transmit with exception) sets `V_SF` bit 5. After each frame it is counted in bits 6 and 7
  (running on), and the status word carries that count in its bits 7 and 8, beside its spare time
  in bits 0 to 6 (since 3 Dec 2026 the SSI's words played while it waited, in 32s, at most 4,064: a
  frame's whole spare time, for the Load window; before, its wait loops' turns in 64s, at most 8,128). `dspmp3.c` counts them, and EPLAY.LOG's line at a stop says
  "N with a slot missed". Three misses, like three granules late, put the rest of the file on Normal
  (32,780 Hz). `tests/dspmp3/stream.c`'s `SIMTUE=N` raises the exception on every Nth slot (in
  `make dsptest`): the sound stays bit for bit the model's, and the frames are counted. What the owner's
  log shows with 1.43 decides the next step: misses mean the DSP's slot loop needs more lead, and none
  means the crackles come from somewhere else on Output DSP's path.
- **1.43's speed against 1.42:** one row slower beyond a tick in both runs, accepted
  ("accept the row, release 1.43"): Falcon-4:16's start with a WAV, 610 to 635 ms, probably the data's
  placement (the pads hold the code at 1.41's places). Its cause is to find for the next release.

## A DSP that stalls while it plays (14 Nov 2026)

An https station through the Gateway on the FDI's 44.1 kHz stopped twice in 5 minutes, "The DSP
stopped answering": each time the DSP had kept up (no granule late, no packet broken), had taken all
its packets, then made no frame for 2 s and asked for none (HF2 0). Damaged frames don't do it
(`tests/dspmp3/stream.c`'s `SIMCORRUPT=SEED:N`: five files, twelve seeds, a byte in 100 and in
1,000 made random; mp3.a56 never stopped). A DSP waiting with nothing to do fits its output's clock
pausing (the FDI's 44.1 kHz comes from its S/PDIF input), not proven. Now a stall while it plays is
started again from where it was, once in 20 s (`play_seek`: a file at its place, a station
connected again; some 4 s for a station, its queue filled first), the FDI's clock measured again
first (its figures in the log; a clock gone, the Falcon's own); a second within 20 s stops it as
before. `STALLAT=ms` (the rigs') takes it as stalled there: the play rig's `stall`, stream_test's
`stall`.

**Seen in Hatari since (10 Dec 2026):** the same stall, with no FDI and on the Falcon's own clock: the
DSP had taken every packet and asked for none (host status $06, HF2 0), once in 1.75's gate (lib_test's
`vbrhead`, at frame 34) and in runs of 1.71, 1.72 and 1.73 (https, a whole file), and in stream_test's
`slow` on Falcon-4:16 in two runs of three.

**Its cause, found (10 Dec 2026): no stall at all.** GEM reads the 200 Hz clock (`tos_hz200`), then
`dspmp3_stream_stalled` takes the time since the last frame, `hz - s_last`. If the tick read a frame's
word between the two, after the clock had gone on one count, `s_last` was `hz + 1` and the unsigned
difference 4,294,967,295: "no frame for 2 s" while the DSP decoded as ever. Its state then is the one
the logs showed: a frame being made, its packet taken, nothing asked yet (HF2 0). A build that logged
the three numbers caught it in stream_test's `slow`: `s_last` 20145, `hz` 20144. Since 1.75 both
differences are signed. The restart it brought (14 Nov, above) stays, for a DSP that does stop; the
owner's two stalls in 5 minutes on the FDI fit this race too (a 200 Hz count and a frame's word
between GEM's two reads), so the FDI's clock pausing is not needed to explain them.

**A station's queue dry for over 2 s, taken for a stall (10 Dec 2026):** with nothing to send, no frame
comes, and the 2 s ran out with the DSP waiting for EPlay (host status $0E, HF2 1); the DSP's program
was loaded again, still nothing came, and a second "stall" within 20 s ended the play ("The DSP stopped
answering."), on 1.74 too. Since 1.75 GEM, at each stall check, marks the time when the station's queue
holds less than an MP3's largest frame (2 KB), and the 2 s count from the later of that and the last
frame. The mark is GEM's, not the tick's: the tick's code stays as it was, as a change in it cost a
real WAV's start 10 ms on Falcon-4 (the code moved within the tick's section). stream_test's
`pause` (the station silent for 6 s, 8 s in) fails 1.74's program and passes 1.75's.

Its Direct connection (https, TLS.OVL) to the same station: the handshake whole, the request sent,
the connection closed 30 ms later with no answer, twice; the same request from a computer gets the
station's 302. Common's TLS, the AERA Orchestrator's (14 Nov 2026).

## Next, to propose: a Jellyfin library (10 Nov 2026)

After the YM2612 (phase 10's first part), a design to put to the owner: EPlay browsing and playing a
Jellyfin server's music (its JSON API on the home network, its tracks sent as MP3 at a rate
EPlay asks, its cover art resized), with the browser's layout, a Settings page and the steps.
Design only; nothing before it is decided.

A tester's notes (relayed, 11 Nov 2026), for the design:

- **A track** comes whole with `GET /Audio/<item id>/stream?static=true` (the file as it is, no
  transcode) on the server's port (8096 by default, plain http on the home network), with the
  header `Authorization: MediaBrowser Token="<token>"`.
- **The token:** a server API key (Dashboard → API Keys) works for a quick test but can do
  anything; the player should use a dedicated Jellyfin user's access token, that user's access
  limited to the music library. The iPhone clients find the server (it advertises itself), ask
  for the user name and password, and keep the token the server gives back.
- **What the clients show:** Artists, then Albums, with the cover art; inside an album its
  tracks; playlists too, and single songs.
- EPlay keeps a token in EPLAY.INF only as a secret is kept there (never in a log or a test
  run's files kept).

## MP3 on the CPU (10 Nov 2026)

A user's note (relayed): 68060 machines (the Raven clone, others) and the FireBee decode MP3
on the CPU with little load (MxPlay's ColdFire module; AniPlayer on the MCF5474's EMAC). Decided:
"68060 support with the YM2612 and FireBee release". So:

- **Decided (10 Nov 2026): B as two overlays.** After the YM2612's release (1.17, which
  goes out first: 10 Nov 2026), two decoders, each an overlay beside the program (common's
  `ovl.c`, as `TLS.OVL`), loaded only when an MP3 is to play on a 68060 with no Falcon DSP
  (`_CPU`), the one the `_FPU` cookie says: `MP3FPU.OVL`, EPlay's decoder steps in floating
  point on the 68060's FPU, and `MP3INT.OVL`, in integers on its 32-bit multiply, for the
  68LC060 and 68EC060 (no FPU). Each built for the 68060 alone and held to minimp3 by the
  existing tests. `EPLAY.PRG` keeps its size; every other machine never reads them. A missing
  overlay is said ("MP3 on a 68060 needs MP3FPU.OVL beside EPlay").
- **With the YM2612's release:** where there is no Falcon DSP but a 68060, MP3 decodes on the CPU
  from EPlay's C model of its DSP decoder (`src/mp3/mp3dsp.c`), chosen at run time (the `_CPU`
  cookie, as `div64_cpu60`). Never on a 68030 or slower (3 Nov 2026). Measured first on
  Hatari's 68060; the Raven's DSP56303 is not the 56001 (another host port and sound wiring), so
  it is not used.
- **Measured (11 Nov 2026, `tests/hatari/mp3cpu.py`):** the C model of the DSP's decoder, built
  for the 68060, takes 15 times real time on Hatari's 68060 at 32 MHz (a 128 kbit/s 44.1 kHz
  stereo file; its 68030 at 32 MHz: 50 times). Scaled by the clock, a real 68060 at 66 MHz
  would still need some 7 times real time, at 100 MHz 5 (Hatari's 68060 isn't cycle-exact: a
  guide). The model works in the DSP's 56-bit accumulators, 64-bit products the 68060 makes
  from 16-bit pieces (it has no 64-bit `mulu.l`: libgcc's own stops it, exception 61). So the
  overlays can't be the model: `MP3FPU.OVL` a decoder in the FPU's floating point (as minimp3's
  float path), `MP3INT.OVL` one in 32-bit fixed point (products of 16 by 16 bits, or 32-bit
  `muls.l` kept to 32), each held to minimp3 by the existing tests' limits rather than to the
  DSP bit for bit; then measured again before anything else is built.
- **minimp3 on the 68060's FPU (12 Nov 2026, `MP3MINI.PRG`):** minimp3 (CC0, the tests'
  reference) built for the 68060 takes 103 % of Hatari's 68060 at 32 MHz on the same file:
  some 52 % of a 66 MHz 68060, 34 % at 100 MHz. So `MP3FPU.OVL` is minimp3 as it is, with
  EPlay's frame parser around it (gapless, ReplayGain, the resampler to the DMA's rates on the
  CPU). `MP3INT.OVL` (the 68LC060 and 68EC060, no FPU) needs a fixed-point decoder, and the
  68060 has no 32 x 32 → 64 multiply either: its third-party choice (licence first) is still
  open.
- **VGM on the 68060 too (12 Nov 2026: "make sure to have the VGM player also supported in
  68060").** Two cases:
  - **A 68060 Falcon (a CT60's), the DSP there:** as now: the YM2149 on the chip, the SN76489
    and the YM2612 on the DSP. `tests/hatari/play060.py` runs play_test's cases on Hatari's
    Falcon at CPU level 6 (EmuTOS: TOS 4.04 knows no 68060; the machine added at run time,
    "Falcon-060", until common's machines.py has one): vgm, vgz, vgmsn, vgmopn and vgmmd pass
    (12 Nov 2026). EPlay has no 64-bit `mulu.l`/`divu.l` of its own; the 8-bit DMA's `movep.w`
    (`snd_put8_raw`, the TT's and STE's path) would go through the 68060's software package,
    and a 68060 Falcon doesn't take that path.
  - **A 68060 without a Falcon DSP:** the SN76489 and the YM2612 made on the CPU, from the C
    models the DSP programs are held to (`src/sncmd.c`'s arithmetic, `src/opnfast.c`), into the
    DMA sound's ring, with the YM2149 on the chip where there is one. Measured on Hatari's
    68060 first, as the MP3 decoder was; the YM2612's model (`opnfast.c`) also keeps the DSP's
    48-bit products (`long long`), so it may need a 68060 form of its own as the MP3 decoder
    does (24-bit words, products of 16 by 16 bits). **Measured (12 Nov 2026, `OPNCPU.PRG`):**
    dspopn's worst case (six channels, every operator on, feedback 7, the LFO, the SN76489)
    takes 9.9 s for a second at 24,585 Hz on Hatari's 68060 at 32 MHz: some 4.8 times real time
    at 66 MHz, 3.2 at 100. So the 68060's YM2612 is a version of its own in 32-bit arithmetic,
    and the VGM played ahead into the queue (as MP3 on the CPU is), not commands to the DSP
    from the tick. Its machines (no Falcon DSP) have no Atari DMA sound either, so it comes
    with the XBIOS output, after FBPROBE 2's answer.
- **Where the sound goes (12 Nov 2026): the XBIOS sound path when there is no Atari DMA
  sound; a 68060 isn't taken to mean XBIOS.** The output is chosen by what the machine has,
  not by its CPU: the Falcon's, TT's or STE's DMA sound wherever its registers answer (a CT60
  Falcon, a Falcon whose DSP is taken); else the XBIOS sound calls (`Locksnd`, `Setbuffer`,
  `Buffoper`, `Buffptr`: GSXB on a Milan, FireTOS on the FireBee), checked to answer; else no
  sound, said. The decoder is chosen apart from it: the Falcon's DSP where it is there and
  free; else on a 68060 with its FPU `MP3FPU.OVL` (minimp3), decoded to PCM and played as a WAV
  is (the ring, the CPU's resampler to the output's rates). The FireBee's `_SND` claims the
  8-bit DMA (bit 1) that isn't there (FBPROBE 1), so the DMA's registers are probed, not taken
  from `_SND` alone.
- **With the FireBee's release:** the same decoder in the ColdFire edition, its synthesis filter
  and IMDCT on the EMAC later.

### 1.44: a 68060 or a 68080, with an FPU or none; stations too (16 and 17 Nov 2026)

Decided: "if there is a 68060 or 68080 without an FPU, EPlay should decode on the CPU, not ask for a
DSP"; "a 68060 and 68080 without an FPU must play mp3 with room to spare ... It can not take the
machine down"; "let's see the real numbers and then decide"; then, shown the figures below, "A, ship
it in 1.44".

- **Which machines (cmp3.c's `cmp3_kind`).** No ColdFire (`_CF_`); `_CPU` 60, or 40 where the CPU
  is a 68080: EmuTOS says 40 for one (its `bios/processor.S`) and tells it from a 68040 as
  `atari/cpu080.S` does, through Supexec: a PCR (`movec pcr,d1`, which a 68040 refuses) and
  `addiw.l` (a 68080's alone), the illegal instruction and line F vectors taken at the VBR while it
  runs. `_FPU`'s high word then picks `MP3FPU.OVL` (minimp3) or `MP3INT.OVL`. The log says which
  when an MP3 plays on the CPU. The list takes an MP3 wherever one of them can decode it: the XBIOS's sound alone, a TT's
  or an STE's DMA sound with a 68060 or 68080 (a Vampire's), a Falcon whose DSP is taken. Checked on
  Hatari's 68040 Falcon: the probe says no, the MP3 stays on the DSP (play060.py's `Falcon-040`).
  No emulator has a 68080: the V4SA tester's log is its check. **That log (1.40, 17 Nov 2026):**
  `_MCH` a Falcon's, `_CPU 80` (its TOS's, not EmuTOS's 40), `_SND $17` (the Falcon's DMA sound,
  no DSP): its MP3 file played on the CPU already ("MP3 on the CPU (minimp3 on the 68060's FPU):
  the DSP not there"); what said "MP3 needs a Falcon's DSP" was a station found by Find station,
  which 1.40 played on the DSP alone. 1.44 plays it on the CPU, and takes `_CPU 80` as a 68080.
- **MP3INT.OVL** (`mp3ovl/madhead.c`): libmad 0.15.1b (GPL-2.0 or later, `third_party/libmad`,
  NOTICES.TXT), its fixed point with `fixed.h`'s FPM_68060, added here: the 68060 has no 32 x 32 ->
  64 multiply (libgcc's own stops it), so `x*y >> s` from 16-bit pieces, each product in 32 bits.
  Built `-msoft-float`, the Makefile failing it on any FPU instruction. Its memory is the state the
  program gives (libmad's two mallocs answered by buffers there), its 6 KB of stack its own (as
  MP3FPU.OVL's), each frame copied with libmad's 8 bytes of guard so the file's last decodes.
  `tests/mp3/test_mp3int.c` (`make test`) feeds it as `fill_cmp` does and holds it to minimp3.
- **Measured on Hatari's 68060 at 32 MHz** (17 Nov 2026; not cycle-exact: a guide, scaled by the
  clock), a 128 kbit/s 44.1 kHz stereo file:

  | decoder | Hatari's 68060 at 32 MHz | ~66 MHz | ~100 MHz | accuracy against minimp3 |
  |---|---|---|---|---|
  | minimp3, the FPU (MP3FPU.OVL) | 92 % | 45 % | 30 % | full |
  | libmad, no FPU, full accuracy (the low products in) | 298 % | 145 % | 95 % | 0.03 of full's limit |
  | libmad, no FPU, OPT_SPEED (MP3INT.OVL) | 123 % | 60 % | 40 % | 1.3 to 1.7 of full's limit (5 on a full-scale square), 0.1 of limited's |
  | libmad, FPM_DEFAULT | 88 % | | | some 20 of full's limit |

  OPT_SPEED's split: the frames decoded 70 %, the synthesis 53 %. -O3, unrolling and scheduling
  gained nothing; half-rate synthesis 11 points. Its error is the size of 16-bit rounding. EPlay's
  own path (an LC060, a 32 kHz file) logged 71 %. The 68060's builds' samples are the host's, sum
  for sum (MP3MAD.PRG): FPM_68060 is plain C.
- **The real numbers:** EPLAY.LOG's line at a stop, for an MP3 on the CPU: "the 68060 decoding and
  resampling N% of the time (ms for ms of sound, the decoder)", each turn's time with its reads
  left out. The CPU is busy only in EPlay's GEM turns (`fill_cmp`'s time limit), so a CPU too slow
  is heard as gaps, not as a machine that stops. What the testers' figures say decides what comes
  next (68060 code for the hot loops, or not).
- **Stations on the CPU (task 83):** `fill_cmp` takes a station's bytes (the probe's first, then
  `ns_read`; nothing yet is a later turn's, never the end) and its 6 s before it plays are decoded
  and resampled once the output's rate is known (its step: before that the resampler can't move).
  3 s, the DSP's, until 6 Dec 2026: on a FireBee under MiNT a 320 kbit/s station broke up while a
  browser was busy beside it, the CPU shared; 6 s rides out such bursts (the owner's choice, 6 Dec
  2026). While the CPU makes the sound (an MP3, a VGM's chips, the synth), EPlay asks MiNT for a
  priority 10 higher (`Pnice`) and gives it back as it pauses or stops, as it does the DSP; without
  MiNT nothing is asked, and a process not the superuser's is refused (logged once). The stop's
  log adds EPlay's own CPU time from MiNT (`Prusage`) against the clock's, so a log tells EPlay's
  work from other programs' (`tests/hatari/mint_share.py`: FreeMiNT and XaAES on the CT60's
  stand-in, a VGM's chips on the CPU with `VGMCPU=1`).
  The FireBee's edition takes stations too. stream_test.py's live and drop pass on the 68060 with
  its FPU and without one (`EPLAY_RIG_INF=MP3CPU=1`).
- **What the rigs can't show on Hatari's 68060.** Gapless MP3 without an FPU (play060.py's
  gaplessmp3 on Falcon-060lc): libmad takes 91 % of Hatari's 68060 at 32 MHz (its fastest) on a
  44.1 kHz file, the queue's lead stays near 20 ms, and the next file can't be joined on in time:
  it follows after a gap. With the FPU (70 %) the case passes. A real 68060 runs at 66 MHz and up.
  And a station decoded on the CPU often records as the left silent and the left's tone on the
  right: Hatari 2.4 starts the DMA where its last stop left it (EPlay's clock measurement), one word
  on; a Falcon starts at the first. stream_test.py now counts it SKIPPED, as play_test.py does,
  where MP3CPU=1 and the tone is on the right.
- **No line at the start on MP3 on the CPU.** One cost a stock Falcon's start 30 ms (Falcon-4:16, a
  CD-quality WAV, 635 with it, 605 without, pads remade each time), and only where `_CPU` said 40 or
  more still 630: it is gone. The line when an MP3 plays on the CPU says which CPU and decoder.
- **1.44 checked against the testers' reports (17 Nov 2026: "test 1.44 in light of the
  latest bug reports").** The V4SA's: play060.py's `Falcon-v4`, a stand-in (Hatari's 68060 Falcon,
  no DSP, C:\AUTO\V4STAND.PRG writing `_CPU 80` and `_SND` without the DSP, from common's FBSTAND
  with three bytes changed): MP3 and gapless MP3 play on the "68080", and stream_test.py's live,
  drop and find (a station from Find station, the tester's case) play on it with no setting asked.
  The FireBee's beep: Hatari's XBIOS trace on the FireBee stand-in's list case, `Sndstatus(1)`
  twice with 1.43 (once a file), once with 1.44. The CT60's crash: `CRASHAT=1500` writes CRASH.LOG
  and gives the sound and the DSP back; `CRASHAT=-1500` (interrupt time) writes none and gives
  them back (TOS 4.04, Falcon-4:16, an MP3 playing).
- **The data pad (the AERA Orchestrator, AERA-Atari e472722).** `tools/mkpad.py` pads the constants, the data and the
  BSS as it pads the code, each section at its base's place mod 256, the 68030's data cache's; the
  code at 1.42's map's places (1.41's). With the data at 1.42's places too, 1.43's Falcon-4:16
  start with a WAV, 635, went back to 610, but with 1.44's code no layout of the constants, data
  and BSS (each at 1.42's or 1.43's, `--rodata`, `--data`, `--bss`) suited both Falcon-4:16 and
  the reference Falcon-4:256 with NVDI: 323 kept Falcon-4:16 clean (610) and cost NVDI's Mega Drive VGM
  start +100 ms; 332 kept NVDI within a tick of 1.43 and the WAV start at 1.43's 635. The AERA Orchestrator:
  the owner's configuration decides; 1.44 ships 332 (decided 17 Nov 2026). The 610
  waits for a layout that suits both.

## 1.46: the volume, the log kept open, a DSP that fails at a station's start (17 Nov 2026)

- **The volume, logarithmic, 24 steps** (17 Nov 2026: "it should be logarithmic and not
  linear. The lower volume is not low enough just before full off"; the choice "24 steps, fine at
  top"). `VOL_MAX` is 24. `play.c`'s `vol_att[]` (common's `sndvol.c` since 1.72) gives each step's attenuation in 1.5 dB units:
  1.5 dB a step to 18 dB, 3 dB to 39, 6 dB to 60, so step 1 is 60 dB down (it was 22.5 dB with 16
  linear steps). `src/attq15.h`'s `att_q15()` turns it into a Q15 gain: the old 16 values, then a
  halving each 4 steps. The Falcon's codec takes 22.5 dB at most; the rest goes on the samples where
  EPlay touches them (`over`). The STE's LMC1992 takes the whole range. The chips' music (VGM) takes
  it through `att_q15()` on the DSP and the CPU, and the Falcon's YM2149 past 15 through its own
  attenuation. EPLAY.INF writes `VOLUME=n/24`; an old `VOLUME=n` (0 to 16) is taken to the step with
  the nearest level. + and - move one step.
- **The log kept open** (common b51644b, the AERA Orchestrator's merge of EPlay's patch; decided: other AERA apps
  that behave the same change too). Opening and closing EPLAY.LOG for each
  line took some 143 ms on a DFB1's IDE disk; kept open, 1.4 ms. Common's conn.c now keeps the file
  open and closes it after 1 s without a line (`conn_log_idle()`, from gem.c's event calls, never in
  a TLS handshake), at once before a connection, at a " !! " line, at a flush, at the quit, and when
  the log is switched off or renamed. A crash or a freeze loses at most the last second.
- **A DSP that fails as a station starts** (a fault reported through the Gateway: the DSP
  taking no word of its program). A failure with `what == 3` and no frame sent yet takes the same
  once-in-20-s restart as a stall mid-play (`what == 4`): the DSP's program loaded again, the station
  connected again. Rig: `STALLAT=-1` (`dspmp3_start_fail_test()`), `stream_test.py startfail`.
- **A station's refill before drawing** (the AERA Orchestrator, 17 Nov 2026). `play_net_low()` is true while a
  station's DSP MP3 queue holds less than 2 s; main.c's turn then reads even where it drew, with
  20 ms at least. The owner's slow DFB1X session starved at 14.3 KB/s. `stream_test.py rough` (a 302, the
  head 1.5 s late, jitter, a 1.5 s stall at 8 s, a 40 s tone) passes on 1.41, 1.45 and 1.46: the
  stutter heard came from that session, not from a change between those releases.
- **Busy turns** (the AERA Orchestrator's rule): a turn with a message, a key or a click, or one that has used
  30 ms, sets `play_busy_turn`, and a big VGZ then unpacks only within 64 KB of the playhead. The
  least margin is logged.
- **Thing on the FireBee**: `av_init("EPLAY|EPLAYST|EPLAYFB")`, so Thing's `appl_find` finds
  EPLAYFB at the first drop. Common's av.c takes the program's own name too (a13e4d8).
- **Common synced to b51644b.**

## 1.47: 10 seconds back and forward, gapless on the XBIOS, Settings' quick click (17 Nov 2026)

- **10 seconds back and forward on the bar** (17 Nov 2026: "a small circle with an arrow to
  the back and to the front with the number 10 inside it … placed surrounding the play/pause
  button"; the icons redrawn after the owner's picture: a thin ring, open on the arrow's side, a clear
  arrowhead at its end, a bold "10"). `bar.h`'s `BH_BACK10` and `BH_FWD10` sit either side of Play,
  Previous and Next a button further out. The icons are hand-drawn tables in `bar.c` (`skip_big`,
  22x22, for `ch >= 16`; `skip_small`, 17x11, at low resolution), drawn through `mask_skip()`. A
  click and Left/Right both go through `main.c`'s `skip_by()`, which moves from a seek not yet done
  if there is one, so quick clicks add up. The buttons are dim where the file can't move: no file,
  no length, a station. The speed rig clicks both (`speed.py`'s "10 s forward/back (clicked)").
- **Gapless WAV and AIFF through the XBIOS's sound calls** (the FireBee, and a Milan or a V4SA with
  `SNDXBIOS=1`). There a WAV goes through the CPU path (`cmp_wav`), and the queue's `fmt` is always
  16-bit stereo, so `play_chain()` took every next file for another format. It now compares the
  next file with `wfmt`, the file's own (`CMP_WAV`). Gate row FireBee:16 gapless: 0 gaps.
- **Settings keeps a quick second click on an 8 MHz ST** (common's settings.c, dbfc8e2: the dialog
  waits for the button's release before it draws). Common synced to 86e37d2.
- **Rig fixes**: `play_test.py`'s firstrun checks the window against the machine's own height (400
  on an ST or STE), and the STE's `wavrgup` wants no rate raised, as the STE has none to raise to.

## 1.48: Settings in half the time, the 10 s signs smaller (18 Nov 2026)

- **Common synced to 2fa3aa7**: Settings opens in turns, the frame and its list first, then the
  page (Falcon-4:16 125 -> 60 ms, under NVDI 185 -> 90, an STE 345 -> 170); `dlg_find` asks the
  AES only for a press just outside a 3D button; a turn between a dialog's screen save and its
  drawing; describe() names NVDI on the TT too.
- **The 10 s buttons' sign smaller** (18 Nov 2026: "too big ... and also the 10 is not
  centered"): 18x13 on the VGA (was 22x22), 18x9 at low resolution, a 3x5 "10" centred, a gap after
  the arrowhead. The low resolution's 10 s buttons a pixel wider.
- **pad.S against 1.47's link map** (every section at 1.47's places mod 256): with the pads against
  1.42's the synced build's WAV start under NVDI was 700 -> 725 ms; against 1.47's, 700.
- Rows slower than 1.47 by 10 to 50 ms (start rows, the STE's list clicks) accepted,
  18 Nov 2026. A Mega Drive VGM's start, timed alone, is 1.47's to the tick in all 20 runs:
  the rows move with where code and buffers land, not with changed code.
- The FireBee:16 gapless case: the join is whole; 55 ms of quiet after the 6 s tone, before a blip
  at the stop, fails its count, on 1.47 too. To look at with the stop on the XBIOS.

## Next: a 68080 plays through the XBIOS by itself

- **A Vampire's 68080 takes the XBIOS's sound with no setting** (`snd.c`'s `snd_init`, through
  `cmp3_is080()`: `_CPU` 80, or EmuTOS's 40 with the 68080's probe). A V4SA says Falcon (`_MCH`
  $00030000, `_SND` $17) but its sound doesn't answer at the registers (the tester's log, 1.45); with
  `SNDXBIOS=1` it plays MP3 and WAV (the tester, 18 Nov 2026, some crackle, the alpha core to be
  told from EPlay's feed by EPLAY.LOG). play060.py's Falcon-v4 (mp3, wav, gapless, quit) passes
  with no setting; Falcon-060 keeps the Falcon's DMA.

## 1.49: no Line-A on a FireBee; a 68080 on the XBIOS by itself (19 Nov 2026)

- **No Line-A on a ColdFire** (the AERA Orchestrator, 19 Nov 2026: EWEBFB.PRG killed by FreeMiNT at its first
  scroll). On a ColdFire 0xa000 is the EMAC's macw: it swallows the next instruction's first word
  and leaves a0 garbage. 1.48's EPLAYFB.PRG ran it in badge_draw, box_run, off_begin, sys_form and
  text_font; EPLAY.PRG and EPLAYST.PRG run it on a FireBee too. Common c0fa029: none under
  `__mcoldfire__`, and none where the _CF_ cookie is set (read once). `tools/emaccheck.py`, run by
  the Makefile on build/fb/eplay.elf, fails the build on any EMAC instruction (1.48's fails it).
- **A 68080 plays through the XBIOS by itself** (the section above).
- Common c0fa029 also: About opens sooner (no copy of the screen under the box on TOS with NVDI)
  and closes later; the close was accepted (19 Nov 2026), and the other slower rows (Falcon-4:16
  window 585 -> 595, NVDI Volume pressed 10 -> 20, an STE's start with 8 files 1910 -> 1965) with
  1.49 ("Accept, release 1.49").
- Gate row 1's stream `stall` case fails now and then on its tone (78 %), on 1.48 too (1 in 3).

## 1.50: dragging a dialog leaves no copies behind (20 Nov 2026)

- **A dialog in a window lets the screen go while it moves** (common 72e4e66, the AERA Orchestrator; a V4SA
  tester's video, 19 Nov 2026: dragging Add files left copies of its right edge and scroll bar, the
  desktop under it not given back). dialog.c held wind_update(BEG_UPDATE) through WM_MOVED's
  wind_set, so an AES that gives the uncovered area back through its own process couldn't;
  fsel_exinput lets go too while a dialog window holds the screen (`gem_screen_held`), and
  win_paint_some puts the tree at the window's current place (WF_WORKXYWH) before each piece.
  Plain TOS unchanged; XaAES gave the area back either way.
- Gate g50: the https and settings cases failed with the disk full (a recording "not a WAVE
  file"); 3 of 3 each pass on 1.50 and 1.49 after it was freed. Slower rows accepted
  (20 Nov 2026, "Accept, release 1.50"): Falcon-4:16 Volume + 10 -> 25, NVDI Mega Drive VGM start
  2370 -> 2385, NVDI About opened 345 -> 370.

## 1.51: the window's first height, the mini player's own place (21 Nov 2026)

- **A tester, through the AERA Orchestrator (21 Nov 2026):** the list opened over the desk's whole
  height; they preferred the height the mini player's switch gives, and the place and size kept
  across runs. Decided (21 Nov 2026): the first start (no `WINDOW=` kept) opens at the bar's
  own height, six rows of the list, centred as the mini player's switch gives it, in place of
  D39's whole height; and the mini player keeps its own place, `MINIWINDOW=x,y` beside the full
  window's `WINDOW=x,y,w,h` (D43), each kept on the desk at the start and written at the quit
  only when it changed (6.1). Switching between them while EPlay runs keeps the corner where it
  was, as before; each player's place is remembered as it moves. The rigs: `firstrun` (six rows,
  centred), `miniplace` (a `MINIWINDOW=` past the desk opens at its corner; the quit writes the
  place, `WINDOW=` left as it was), `place` as before.
- **The first start still goes through `sized()`** (gate g51b, 21 Nov 2026). The first
  candidate opened the six rows without it; the window was the same on the screen, but the
  rigs' 68060 Falcon (`vgmopn`: a 4 ms slip in the YM2612's tone) and FireBee stand-in
  (`gapless`: 10 ms without sound 50 ms in) failed every time, and passed every time with a
  `WINDOW=` at the same place, which goes through `sized()`. The first start now does as a kept
  place does: whole rows, the list's sliders set. **That wasn't the cause (gate g51c, 22 Nov
  2026):** the trial that passed had a debug line in `open_window`, and without it the FireBee
  stand-in's `gapless` failed again, with a `WINDOW=` too. Where its fault lands follows where
  EPlay's code lies, not what the window does: once a run, Hatari's DMA on the XBIOS's sound puts
  in a stretch of 15.5 ms (746 frames of the recording). 1.50 has it too, every run: a stretch of
  the tone 1.58 s in, which no check saw, its sound 6.0155 s for the files' 6.000; 1.51's is
  silence 45 ms in, its sound outside it 6.000 s to the sample. Hatari's debugger saved the ring
  as the DMA played there (`savebin` from the rig's command FIFO): the sound EPlay wrote was all
  in place, written before the DMA started; the crossbar's trace showed one Buffoper(3) and
  then only Buffptr's register reads. So the sound is put in, not lost. `gapless` on the
  FireBee stand-in now passes such a stretch (at most 20 ms, its sound outside it 6.000 s within
  2 ms) and says so; a gap of EPlay's own on this path loses sound, the ring's place moved on
  past it, and counts an underrun, and either still fails the case. On a Falcon nothing is
  excused.
- **The Output DSP crackle stays open.** 8c5bb34c8 put left and right in step once at a
  stream's start, not before each frame; gate g51 then played them swapped in about a third of
  the DSP runs (Falcon-4:16, the reference configuration, true colour with NVDI), so the per-frame
  salign was putting a real slip right. Reverted (14069b173): `dsp/mp3.a56` is 1.50's.

## 1.54: Output DSP's right channel in time (22 Nov 2026)

- **What the reference Falcon showed on 1.53** (Output DSP, the Falcon's clock, 49,170 Hz):
  "Right side crackles, left side clean"; EPLAY.LOG: a slot missed in 2,026 frames of 2,646
  (1.50: 498 of 641), salign's steps 0. Through the FDI's clock: none missed.
- **Why the right alone.** The DSP port's frame is 128 bits, eight 16-bit slots; EPlay's SSI
  sends two words (DC 1) in slots 0 and 1. The transmit interrupt for the right's word comes as
  slot 0 begins and must write it before slot 1 begins: one slot, 81 clocks at 32 MHz (2.54 us)
  at 49,170 Hz. The left's word has seven slots. A word late by a slot is the right's every
  time, and the SSI sends the word before again (the DSP56001's underrun).
- **The model.** `tests/dspmp3/stream.c` spread its two slots over the whole frame, so a word
  up to half a frame late was in time. `SIMFRAME8=1` now gives the 128-bit frame and measures
  the interrupt's wait, from TDE to the word written:
  - 1.53: up to 78 of the 81 clocks (mix320 resampled, 40 frames: past three quarters 356
    times); with a DSP 10 % slower than Hatari's, a slot missed every frame, always the right's.
  - What held the interrupt: `rep`, which no interrupt breaks: `rep #15` of the synthesis
    window's `mac` (sw1, dh), `rep #16` (the cache cleared), `rep #20`; and salign, which held
    the interrupts for its whole decision, some 60 clocks.
- **The fix:**
  - each fixed `rep` of 8 or more is a `do` (interruptible; the two `rep #7` stay, internal P
    being full, and inside the slot);
  - salign holds the interrupts for its two status reads and r7 alone; its step, `move (r7)+`,
    is one instruction, which no interrupt splits;
  - the stream's start writes the ring's first word itself as its slot begins, not by the
    interrupt, which the host's could come before (a slot missed at the start, now and then).
  - The wait is 56 clocks at most now (31 % to spare), and no underrun in any dsptest case.
    The sound is bit for bit as before; the DSP's load +0.3 % (mix320 at 49,170 Hz 92.6 to
    92.9 %).
  - `make dsptest` holds it: the 128-bit frame's cases fail where the right's word comes later
    than three quarters of its slot (1.53 fails them).
- **dsptest's stream held to left and right** (`stream.c`): the model's left words must land
  in the frame sync's slots; the words within a frame and a half of an underrun aren't held to
  the model's (salign puts left and right back at the next frame); where a 64-word block of a
  tone is met at several places, the place where the most words are the model's is taken.
  Until 1.54 a stream swapped before the music passed.
- **The stall case's hook** (the rigs' `STALLAT=`): a flag GEM's check reads, once, not the
  last status word's time moved back, which the tick could set again first (the case failed 2
  runs in 6 on 1.53). The flag is `f_what` at -1, not a variable of its own: one more int, and
  the check that read it, moved the code and data by 256 bytes against 1.53's, and the
  Falcon-4:16 VGM start went from 2235 to 2290 ms with the same cycles run. EPLAY.PRG is laid
  out as 1.53's, every symbol at its address.
- **The Release workflow** waits up to a minute for the draft it made before checking its
  zips' order (1.53's run looked a second after and found none).

## 1.55: the FireBee's sample rate through the DSP's filter, on the EMAC (22 Nov 2026)

- **What it replaces:** until 1.53 the FireBee resampled to FireTOS's 49,170 Hz by a straight line
  between two samples (`cmp_put`), which lets through the images of the file's top octave.
  The plan of 22 Nov 2026 ("Firebee optimization ... sample rate") puts the DSP's own filter there
  (8 taps of a windowed sinc, 32 phases: `t_rsup`, the `t_rsdn*` going down).
- **A sample at a time** (`mp3rss_set`, `mp3rss_run` in `src/mp3/mp3dsp.c`):
  - the CPU paths give samples in pieces of any size (an MP3 frame's, less a gapless trim;
    a VGM's; a WAV's), so the filter keeps its last 8 inputs;
  - an output at position p takes inputs p - 3 to p + 4 and comes as soon as p + 4 is in;
  - nothing is held back but those 4, so a gapless file's end loses no block of samples, as
    `mp3rs_run`'s blocks of 32 would.
  - Its outputs are `mp3rs_run`'s, bit for bit: `tests/fb/fbrs.c` holds them to it on the
    host at nine pairs of rates (44.1, 48, 32, 22.05, 11.025 and 8 kHz to 49,170 Hz; 48 to
    44.1 kHz; 44.1 and 48 kHz to 32,780 Hz), in pieces of 1 to 4,093 samples.
- **On the EMAC:**
  - each input is packed once (`px`), the chosen taps once (`p_rs`);
  - an output's 8 products pile up in the accumulators;
  - the MACSR is em_probe's own, kept apart from the decoder's choice;
  - another process's EMAC use during a run is seen after it and counted (`em_rs_disturbed`),
    and the filter goes on in plain C from then on.
  - `make fbtest` runs `fbrs` under qemu's V4e, bit for bit with the host's.
  - `tools/emaccheck.py` allows `mp3rss_run`. It also no longer takes the low word of a jsr,
    jmp, pea or lea to an absolute address for an EMAC instruction: objdump loses step after
    `can()`'s jump table in `ui/main.c`, and one build of this work put `$ae02` there (`mac.l`).
- **The room a frame needs** (`fill_cmp_`, every CPU path) comes from the step now. It was
  1,152 x 49,170 / 22,050 samples. An 8 kHz MP3 (MPEG 2.5) has 6.15 outputs an input, so its
  frame could run past what was free.
- On the 68060 and the 68080 the straight line stays: their CPU paths are #100's.

## 1.53: salign without the wait; the stall case measured outside the stall (22 Nov 2026)

- **What the reference Falcon showed** (Output DSP, the Falcon's clock, a station resampled to 49,170
  Hz):
  - quiet clicks, mostly in the right channel (0.15's log on);
  - the SSI's misses in 498 frames of 641, none late (1.43's count);
  - through the FDI none.
  - Hatari never shows them: its SSI's flags change at once, and its core raises no underrun.
- **What salign did until 1.52, before each frame:**
  - held the DSP's interrupts;
  - waited for a slot to begin (TDE);
  - read TFS just then;
  - stepped r7 a word if TFS said left and right were out of step.
  - The moment a slot begins is the one where a real 56001's flags are least settled. A
    misread there steps r7 a word, which is a click in one channel, and the next frame's salign
    steps it back, another click.
  - The interrupts held through the wait are also the one place in a frame that keeps the SSI's
    transmit waiting.
- **salign from 1.53:** with the interrupts held for a few instructions only, it reads SSISR, r7,
  then SSISR again, wherever in its slot the SSI is.
  - If TDE or TFS changed between the two reads, a slot began in between, and nothing is done
    until the next frame.
  - Else the slot y:(r7) goes to is the next (TDE set) or the one after it, the slot the SSI is
    in (TDE clear). The left's slot (TFS) wants r7 even, the right's odd.
  - It still runs before each frame: run once (8c5bb34c8, reverted in 1.51), left and right
    came out swapped in about a third of gate g51's DSP runs.
- **Counted:** each step is counted (X:V_ALN). Every 8th frame the DSP sends the count in place
  of its status word, as `$840000` and 16 bits; the status counts run on, so nothing is lost.
  - EPLAY.LOG's stream line says "left and right put back in step N times", and
    `tests/dspmp3/stream.c` prints the same.
  - In `make dsptest` it is 0 in 68 runs and 1 in 23 (the start's one, in the runs whose first
    slot was missed). The sound is bit for bit the model's, as before.
  - On the Falcon, many steps would mean salign still misreads the slot; none, with the clicks
    still there, would mean they come from elsewhere on Output DSP's path.
- **The stall case** (`stream_test.py stall`) failed in about one run of three, 1.51 too. It
  was taken for left and right slipping at the restart. It was the rig:
  - the stall begins 4 s into the music (STALLAT=4000), and the tone was measured in a 100 ms
    window 4 s in, so the window caught the stall's first milliseconds or not (1.51's failing
    run: 78 % pure there; 100 % 2 s in, and 100 % after the restart);
  - it now measures 2 s in, then the music's return after the restart (`resumed()`, its first
    0.6 s of sound running; the recording 3 s longer to hold it), both with left and right
    named;
  - on the old recordings all six pass, as do this branch's three.
- **The Release workflow** makes the release a draft, checks its two zips' order in GitHub's
  own listing, and only then publishes it (EHypView's way; the AERA Orchestrator, 22 Nov 2026).
- **The FireBee's decoder: more of it on the EMAC** (22 Nov 2026: "Firebee optimization
  MP3 decoding"). Until 1.52 only the synthesis filter (the DCT32's matrices and the window)
  was there. From 1.53 these are too, each sum of a few products, made exactly as `d_mpy`'s
  (`em_pack`, `em_mac`, `em_sum`), their constants packed once with the synthesis filter's
  (`em_tables`: `p_alias`, `p_im9`, `p_rot`, `p_sh`):
  - the alias butterflies (with `-ca` packed for the difference);
  - the IMDCT's 9-point DCTs;
  - its rotation into the 18 rows;
  - a short window's 12 contributions.
  - The ColdFire has no 32×32→64 multiply, so each `d_mpy` in C is four `muls.w` and 64-bit
    shifts and adds. On the EMAC the four products of a sum pile up in the accumulators and are
    put together once.
  - The long window's single products stay in C, as does `dequant`'s (one product each, nothing
    to pile up).
  - `make fbtest` now runs the EMAC build of the decoder (`tests/fb`'s `fbinte`) under qemu's
    V4e on all seven files, bit for bit against the host. `tools/emaccheck.py` allows the new
    functions (`alias`, `dct9`, `rows36`, `imdct`).
  - The FireBee still times the three decoders at the first MP3 and plays the fastest that is
    right: no emulator times a V4e, so only a tester's EPLAY.LOG says what this gains.
- **The gate against 1.52** (g56, pairs spd63):
  - Every row passes but the stall case: on Falcon-4:256 with NVDI it failed 2 runs in 6, its
    hook lost to the tick (1.54 makes the hook a flag).
  - The STE's Next, the whole picture, reads 405 or 450 ms in either release: not counted.
  - One row slower beyond a tick, accepted (22 Nov 2026): a Mega Drive VGM's start, 2220 to 2235
    ms on Falcon-4:16 and 2345 to 2360 with NVDI, the same in every run. It comes from the salign
    commit alone, though nothing it changes runs then and every symbol keeps its place mod 256:
    the start's parts are within 1 ms, its 5 ms ticks after the 20 ms timer make that 15. Every
    other row is 1.52's or faster.

## 1.52: common ac70637; two packages, the FireBee's of its own (22 Nov 2026)

- **Common at ac70637** (TLS.OVL 1.18, ovl.c's ColdFire cache push, av.c's av_startprog,
  print.c), the pads remade against 1.47's map.
- **Two packages** (22 Nov 2026, through the AERA Orchestrator: "Shall we just create two packages, one
  for FireBee and the other for standard ST? ... EUpdate can then download the right package
  based on the running platform", and "Same names"; the guidelines 7.4, AERA-Atari cc13e75):
  - `eplay-x.y.zip`, the standard package: EPLAY.PRG (68030), EPLAYST.PRG (68000), MP3FPU.OVL,
    MP3INT.OVL, TLS.OVL.
  - `eplay-x.y-firebee.zip`: `binary/eplayfb.prg` as EPLAY.PRG (its MP3 is in the program, so
    no MP3*.OVL), common's TLSFB.OVL as TLS.OVL (common's tls_ovl.c loads tls.ovl on a
    ColdFire too, AERA-Atari 8c94c08), and FBPROBE.PRG for the FireBee's testers.
  - Both packages carry the guide, CACERT.PEM, NOTICES.TXT and the icons. A release publishes
    the two zips and nothing else (decided 22 Nov 2026: the two zips only, the FireBee's
    files under the standard names).
  - Installing either package replaces the files in place.
- **Each program names the other package on the wrong machine** (7.4's words, wrapped at 30
  columns for TOS 1.x's alert):
  - EPLAY.PRG (68030) on a FireBee: "EPLAY.PRG is for the Falcon and the TT. On the FireBee,
    install EPlay's FireBee package." EPLAYST.PRG says the same with "is for the STE". Both come
    from common's `cpu_cf_alert`, shown where the jar has `_CF_`.
  - The FireBee's EPLAY.PRG elsewhere: "EPLAY.PRG is for the FireBee. On a Falcon, a TT or an
    STE, install EPlay's standard package." (common's `cpucheck_cf.S`.)
  - EPLAY.PRG on an STE keeps its 68000 alert, which names EPLAYST.PRG, since both are in the
    standard package. 7.4's words for the standard package ("is for the ST, TT and Falcon")
    don't fit EPlay: EPLAY.PRG doesn't run on an ST.
- **What this changes in the tests:**
  - Until 1.51, EPLAY.PRG played on the FireBee stand-in, through the XBIOS's sound. That
    covered the `_CF_` paths of a 68000 build on FireTOS.
  - From 1.52 it shows the alert there, so gate row 7 (the stand-in) runs
    `tests/hatari/cpu_test.py`. Hatari's AES trace gives each alert word for word, against
    ui/main.c's text, and Return must end the program.
  - The XBIOS sound path is still played on the Falcon-060 rows without a DSP (`SNDXBIOS=1`, the
    V4 stand-in).
  - The FireBee's own code runs under qemu-m68k -cpu cfv4e (`make fbtest`) and on the tester's
    FireBee.
  - The 1.51 note on the stand-in's 15.5 ms DMA stretch stays as history: no EPlay plays there
    now.

## F3: VGM on the FireBee (21 Nov 2026, through the AERA Orchestrator)

- **EPLAYFB.PRG makes a VGM's chips on its ColdFire**, as a 68060 with no Falcon DSP does
  (phase 11): the SN76489, the YM2612, the YM3812 and YMF262, and the AY (the FireBee has no
  YM2149) from their 32-bit C models (`src/vgmcpu.c`), ahead, into play.c's queue and through
  FireTOS's sound. The FireBee's build now carries `sncpu`, `vgmcpu`, `opncpu`, `oplcpu` and
  `aycpu`; `dspstub.c` gives the YM2612's and the OPL's tables (build/opntab.h, opltab.h) in
  that edition; `vp_cpu_can` is 1 there. EPLAY.PRG on a FireBee is unchanged.
- **Tested on the ColdFire:** `make fbtest` (CI's Atari job too): `tests/fb/fbvgm.c` renders the
  rig's VGMs (one each for the AY, the SN76489, the YM2612, the Mega Drive's pair, the YM3812, the
  YMF262) under `qemu-m68k -cpu cfv4e`, bit for bit the host's. Its first link took libgcc's
  68020 `__muldi3` (mulu.l 32x32->64: an illegal instruction on the V4e); EPLAYFB.PRG links
  common's `ll64.c` for those, and so does the test now. The shared CPU path (play.c's queue,
  vp_render) is the gate's FireBee stand-in rows' (EPLAY.PRG with SNDXBIOS=1 on a 68060).
  What only the tester's FireBee can show: the ColdFire's time for each chip, in EPLAY.LOG's VGM
  lines.

## MP3 on the FireBee's EMAC (21 Nov 2026, through the AERA Orchestrator)

- **Two decoders in EPLAYFB.PRG, and the FireBee chooses.** minimp3 on the V4e's FPU as before,
  and EPlay's own decoder in integers (`src/mp3/mp3dsp.c`, the DSP's C model, ISO 11172-4 full
  accuracy), its synthesis filter's sums of products on the EMAC. At the first MP3, the first 12
  frames in hand are decoded three ways, timed by the 200 Hz clock: minimp3, the integer decoder
  in plain C, and with the EMAC. The EMAC's output must be the plain C's bit for bit (the
  self-test). The fastest that is right plays from then on, and EPLAY.LOG has one line with the
  three times, the MACSR used and the verdict. No emulator times a V4e (QEMU's EMAC is slow helper
  calls: it ran the EMAC's version slower than plain C), so the tester's log decides.
  `MP3FB=0|1|2` in EPLAY.INF (read, never written) names one, for listening to each.
- **Exact on the EMAC whatever its extension bits do.** Each 24-bit word is split into 12-bit
  halves (the high signed, the low 0 to 4095), packed as a register's two 16-bit halves; four
  `mac.w`, one per pairing of the halves, sum into the four accumulators. Every product is 24 bits
  at most and a sum of 16 of them 28, so each accumulator stays in its low 32 bits, which
  `movclr.l` reads exactly: no extension bits (QEMU lays out ACCEXT01 unlike the manual), no
  rounding, no saturation. The plain C path uses the same split with `muls.w` for every `d_mpy` on
  the ColdFire (GCC's 64-bit multiply there is `ll64.c`'s, four `mulu.w` and a call): under QEMU
  that alone halved the decoder's time (2.25 s to 1.13 s for mix320).
- **The EMAC's signed mode, probed.** MACSR's S/U bit: QEMU multiplies signed with it set, and the
  manual reads it the other way. `em_probe` multiplies -0x800 by 0x7ff each way at the start and
  keeps the setting that gives -0x3ff800; if neither does, the EMAC isn't used.
- **Its state across processes.** FreeMiNT on a ColdFire (sys/arch/context_cf.S, 1ec9b33) saves the
  integer and FPU registers at a switch of process, not MACSR, the accumulators or MASK. So each
  decoded frame saves them first and puts them back after (`em_begin`, `em_end`), leaving another
  program's EMAC state as it was between EPlay's frames. A switch in the middle of a frame can
  still let another EMAC user change the accumulators, and only FreeMiNT saving them would stop
  that; EPlay's frames hold them for a short time, and the self-test runs once at the start.
- **The EMAC check:** `tools/emaccheck.py` still fails the FireBee's build on any EMAC instruction
  (Line-A left in), except in `mp3dsp.c`'s own functions (`synth`, `frame_`, `em_probe`,
  `mp3dsp_frame`, and GCC's copies of them).
- **Tests (`make fbtest`, CI):** under `qemu-m68k -cpu cfv4e`, EPlay's integer decoder in plain C,
  then with the EMAC, bit for bit the host's on make test's seven MP3s (`fbint`); `cmp3fb.c` as
  EPLAYFB.PRG builds it, each of its three decoders against the host's minimp3 (`fbmpfb`): minimp3
  within a step, EPlay's within 2 (about 90 dB under the music), the EMAC's the integer's bit for
  bit.

## 1.56: the music fed, or paused, while something holds the program (23 Nov 2026)

- **Reported:** a FireBee tester, and the owner on TOS: an MP3 (a file or a station) went round a
  short loop while a row's pop-up menu was open, or while the list was saved as a playlist.
- **Why:** EPlay feeds the sound from its event loop's turns. While something else waits on the
  AES for the user, nothing new reaches the sound and the hardware plays what it last had again.
  Dialogs already feed it (common's `dlg_idle`, 0.24), as does the family's file dialog.
  - common's pop-up (`popup.c`) waits in its own loop, which didn't call `dlg_idle`. On a Falcon
    the DSP's lead covers it; on a CPU path (the FireBee, a 68060 or 68080) the queue runs dry.
    The fix is common's: each of its 20 ms turns calls `dlg_idle`, through AERA-Atari.
  - The system's file selector (Save as playlist; Add files with "Use the system file selector")
    holds the program until it closes, so nothing can feed it. Decided 23 Nov 2026: the music is
    paused before it opens and goes on after, as Pause and Play do (`sysfsel_begin`, `_end`).
- **The rigs** (`play_test.py`, `play060.py`): `popuphold` and `savehold` hold each one 6 s while
  HOLD.MP3 plays (128 kbit/s at 32 kHz, which the CPU's decoders keep up with in Hatari), with
  `holdnone` the same file held by nothing. On 1.55: the Falcon's Save stopped the music; on the
  68060 without a DSP, the pop-up 951 underruns and Save the loop. Now every case passes: no
  underrun, and Save paused and went on at the same millisecond. On the CPU path the pop-up is
  judged by EPlay's count, Hatari 2.4's DMA recording a silent track there (`holdnone`'s skip).

## 1.57: 256 colours, the system's palette left as it is (24 Nov 2026)

A tester on a Raven (68060, EmuTOS and MagiC) found that EPlay changed pens 16 to 22 while it ran:
a desktop picture in 256 colours that uses them came out wrong until EPlay quit. Decided 24 Nov
2026: in 256 colours EPlay leaves the palette alone. The bar's seven colours (`bar.c`'s `theme`)
are each the nearest of the screen's own 256 pens (pen_nearest's weights), the bar's text not the
bar's pen, the accent not the bar's or the text's, the track none of those. In true colour the pens are still set (there is no palette there for a picture to lose),
and put back at the end; in 16 colours and mono nothing changes. The album art never took pens of
its own: it is dithered to the screen's 256.

The rig's `palkeep` reads the Falcon's palette registers for pens 16 to 22 ($FF9840) through
Hatari's debugger as EPlay starts and again while it plays, and wants them the same: 1.56 fails
it (EPlay's own blue-greys in the second read), 1.57 passes, with NVDI's palette and TOS's.

The first candidate read all 256 pens and searched them at every start: 32 ms on a stock Falcon
(the 256 `vq_color` calls 16 ms, the seven searches 16), and the speed pairs against 1.56 showed it
on every start row of Falcon-4:256 with NVDI (650 -> 685 ms and the like). So the search's answers
on the standard palettes, TOS 4's (NVDI's the same: pens 255, 0, 253, 80, 254, 250, 254) and
EmuTOS's (29, 0, 21, 73, 26, 17, 26), are kept in `bar.c` with the colours those pens hold there.
At the start EPlay reads those six pens (`std_holds`, under a millisecond); while they hold those
colours it takes them. A picture or a palette of its own that changes any of them has all 256 read
into memory taken for the search alone and given back after (a 1.5 KB table kept in the program
made the starts slower, below) and searched, the
search now leaving a pen as soon as its sum passes the best (the same answers as before: 200,000
random palettes compared on the host). A picture that changes other pens but not those six leaves
the bar in its standard pens, which still hold their colours.

The same pairs showed Falcon-4:16's "started, 8 files given" at 680 against 655, and the STE's
at 1970 against 1960. Rounding the queue down to whole pieces, tried for it, made the queue 16 KB
smaller (393,216 bytes against 410,092 on a stock Falcon) and was the cause on both: without it
the two rows are 1.56's again (655, 1960). The queue is 1.56's size.

What is left against 1.56 (the gate's pairs): Falcon-4:256 with NVDI is a 5 ms tick slower in some
of its start's stretches (740 -> 755 with 8 files; the About box and the Mega Drive VGM's start
+15). Every symbol sits where 1.56's does mod 256, and 256 to 1024 bytes more BSS change nothing;
the same build drawing in 1.56's pen numbers (16 to 22, the palette left alone) reads 735, and
with only the text's pen moved off pen 0, 745. The drawing's timed parts are 1.56's to a tenth of
a millisecond: the bar's white is pen 0, the only white in NVDI's palette, so the look keeps it.
Falcon-4:16's Mega Drive VGM start read 2265 against 2200; 1.56 itself has read 2200 and 2280 in
different gates, and 1.57's earlier candidates 2250 and 2200.

## A menu held down, the rest (27 Nov 2026, folded into 1.61 at the owner's word)

- **An MP3 the CPU decodes** (a 68060 with the DSP in use or no DSP, the FireBee, a V4, a Milan):
  its queue holds the output's frames (4 bytes each at the output's rate), but play_wait_ms and
  q_lead_ms took it at the MP3's bitrate, so "12 s ahead" was some 1 s of a 128 kbit/s MP3 and a
  menu held down emptied it. Both now take the frames (cmp_mp3; the synth's and the chips' short
  leads as before: the tick makes theirs). On Hatari's 68060 (some 32 MHz) a 320 kbit/s MP3 takes
  74 % of the CPU and builds little lead by a menu 4 s in, so one underrun stays there, as before
  the change; a real CT60 decodes well ahead.
- **The XBIOS's sound** (FireBee, V4 on SNDXBIOS, Milan's GSXB) has no interrupt: GEM's turns fill
  its looping ring, which played its old two seconds round again from 1.5 s into a held menu.
  The ring is 12 s (sndfb.c RING_S, 2.4 MB of ST RAM); the volume is the codec's attenuation, so
  nothing waits on it. A file's end is taken only once the ring's lead too is under half a second,
  and the next file may follow on, gapless, while the ring holds the last one's end. menu_test.py
  wav on Falcon-v4 with SNDXBIOS=1: 0 underruns (1, and the old sound, with 2 s);
  play060.py wav, gapless, quit: pass.
- **The sound system after a Pause or Stop** the user makes goes back at the next turn
  (play_give_soon), so that another program's sound (EMail's bell, guidelines 5.13) isn't held off
  2 s; from one file to the next the 2 s as before.
- menu_test.py: MENU_INF= adds EPLAY.INF lines, the CPU's MP3 overlays are copied, Falcon-v4 known.

## An external clock without the FDI (27 Nov 2026)

A tester with a CT63 Falcon and Cubase Audio's clock (CAC: a 44.1 kHz clock on the DSP port, no
digital out) heard nothing with the external clock: snd_dsp_out sent the DSP's transmit to the
port alone (EXTOUT) on the external clock, as the FDI takes it, and left the DAC out (on the FDI's
clock it played white noise on the owner's Falcon, 0.9). With an external clock and no FDI's driver
(Sndstatus $DD02 doesn't answer $4711) the DAC is on the matrix too, on that clock, as Cubase Audio
plays with a CAC; with the FDI, the port alone as before. The DMA's own paths had the DAC already.
Hatari has no external clock: the tester's log is the check.

## The FireBee's "ALERT killed: Bus ERROR" (open, 24 Nov 2026)

A FireBee tester (MyAES 0.99 under FreeMiNT) saw EPlay's error alerts for a VGZ of chips it doesn't
play and for an https station die with "ALERT killed: Bus ERROR", EPlay going on. MyAES draws
form_alert in a system program of its own, `desk/alert.prg` (`app_system ALERT`), so that is the
process that dies. Both alerts are [3] with one button, within 5 lines of 30; the [2] "Replace it?"
shows there from the same `alert()`. Under MyAES 0.99's 68020 build in common's rig
(`run.py --aes myaes --machine ct60`) the file-open turn's [3] shows and nothing dies; that build
draws no stop icon at all, which is its way, not a fault. The ColdFire build's `alert.prg` is
another program (159 KB against 12 KB). Waiting on the tester: their MyAES build, and whether
another program's one-button [3] alert dies too (then it is MyAES's, and what the family does
meanwhile is the owner's choice through the AERA Orchestrator).

## MIDI files through the MIDI port (decided 25 Nov 2026)

A tester asked for MIDI files played out of the MIDI port to a synth or module. Decided 25 Nov 2026:
- **MIDI.OVL**, an overlay loaded only when a MIDI file plays, as MP3FPU.OVL and TLS.OVL are: 68000
  code in the standard package (so the STE edition loads it too), a ColdFire build in the FireBee's,
  under the standard name in both.
- **Every machine**: the ST, STE, TT, Falcon, 68060 and 68080 machines and the FireBee, all of which
  have the MIDI port.
- **A GM reset** (General MIDI System On) at each file's start, and All Notes Off with the
  controllers reset on all 16 channels at its start and at Stop and Pause, so nothing of one song
  sounds into the next.
- Made alongside #100 (the 68060 and 68080 work), whichever is ready first released first.

The port is shared, so MIDI.OVL keeps to the family's rules for it (the AERA Orchestrator, 25 Nov 2026; the
family has no MIDI code in common, so the overlay is EPlay's own, and its sending part moves to
common only if a second app needs MIDI):
- Bytes go out through the OS (`Midiws`, `Bconout(3, ...)`), or to the MIDI ACIA directly with its
  TDRE flag waited for, as the DSP's host port is: never timed by the CPU's speed.
- The ACIA's interrupt and `midivec` are left alone: the MIDI ACIA shares its interrupt with the
  keyboard's, so the keyboard and the mouse would go with them.
- Nothing is sent while no MIDI file plays, so another program or networking over the MIDI port
  under MiNT is never disturbed between files; the help says that a MIDI file plays out of the MIDI
  port.

How it is made (26 Nov 2026):
- **MIDI.OVL** (`midiovl/`, `src/smf.c`, `src/midiovl.h`): a Standard MIDI File (types 0, 1 and
  2; tempo maps from any track; SMPTE times, 29.97 too; running status; system exclusive messages,
  split at 255 bytes; F7 packets as they are) made into records of a time in ms, a length and the
  bytes, the channel messages of one ms together. The times are kept as whole ms and a 32-bit
  fraction, the ms a tick found once at each tempo change: a message's time is three 16 x 16
  products, a 68000's `mulu.w` (a divide a message took the STE 2,800 cycles). The tracks are
  merged a tick at a time: the earliest tick found once, then every track's events at it in the
  tracks' order. The 68000 build has its own multiply and divide (`midiovl/lib000.c`): the cross
  compiler's libgcc uses `bsr.l`, a 68020 instruction that took the STE to an address error; the
  Makefile refuses a 68020 instruction in it. The ColdFire build is the FireBee package's
  `midi.ovl`. 5.6 KB and 5.0 KB.
- **Made as it plays**: at the open, a quick pass for the length and the first track's name (each
  track read on its own, no merging and no bytes written), then the first 4 s of records; the
  rest in GEM's turns (`mp_step`, 4 s ahead of the music; the file dialog's and the dialogs' turns
  too), into one block taken for the most the records can be (3.5 times the file) and shrunk to
  them at the end. A 192 KB file of 48,008 messages (Hatari): Falcon-4:16 545 ms to the start,
  STE 2,745 ms (2,300 of them the length's pass); made whole, 5.3 and 14.7 s of the turns.
- **The tick** (`ui/midiplay.c`, Timer A 997 times a second; the GEM turns' on the FireBee and with
  the XBIOS's sound alone): the records due into a 512-byte ring, the ring to the ACIA a byte each
  time TDRE says the last has gone, for 350 us a tick at most (10 ms a turn on the FireBee).
- **The start**: the GM reset, 150 ms for the synth, the master volume, then the file's state before
  that place (its system exclusive messages; each channel's bank, program, controllers but the
  data entry and (N)RPN numbers, pitch bend: Play after Pause and a seek), then its records. Stop,
  Pause and the end: All Notes Off and Reset All Controllers on all 16 channels, from GEM's side with
  TDRE waited for (100 ms at most a byte, then given up).
- **The volume**: the GM master volume (F0 7F 7F 04 01), 1.5 dB a step.
- **Machines**: the ST, STE, Mega STE, TT and Falcon (`_MCH` 0 to 3) and the FireBee (`_CF_`, its
  ACIA at the same place); elsewhere "This machine has no MIDI port." Files: MID, MIDI, KAR, SMF,
  by the name (folders, Open's types) and by "MThd" (a file opened).
- **The log**: the file's type, tracks, messages and length; how long its start took; at the end
  the bytes sent and the latest a message went after its time.
- **Tests**: `tests/smf/run.py` (in `make test`): the stream against the test's own reading of the
  files (exact fractions), within 1 ms, the same in pieces and the quick length the stream's;
  damaged and random files under the sanitizers. `tests/hatari/midi_test.py`: Hatari's MIDI out
  (`--midi-out`) checked byte for byte: play to the end, Pause and Play (the notes off, the reset,
  the chase, the rest), and nothing on the port with a WAV playing; passed on STE:mono (TOS 1.62),
  Falcon-4:16 (TOS 4.04) and TT:mono (TOS 3.06).

The words (agreed 26 Nov 2026): the bar's info
"MIDI  type 1  2 tracks" and output "MIDI port"; the list's title from the first track's name;
"This machine has no MIDI port."; "MIDI files need MIDI.OVL beside EPlay."; the help's paragraph
(docs/GUIDE.md, "MIDI files"). It goes out with #100 in one release (fewer releases, 26 Nov 2026).

**A tester's FireBee report (27 Nov 2026):**
- Some files were silent or stopped early. src/smf.c ended a track at the standard's letter: the
  running status ended at a system or meta event (many files run on after one), and F1 to FE in a
  track stopped it. Now the running status is kept across them and F1 to FE are passed over, as
  lenient players do; data with no status at all still ends its track. tests/smf: rsmeta.mid and
  fbyte.mid.
- A drum track's name showed as the song's. The title is track 0's Sequence/Track Name only where
  track 0 is the song's: a type 0 or 2, or a type 1 whose track 0 has no notes. A text event no
  longer stands in for it (often a lyric or a marker); with no name the list shows the file's
  name. tests/smf: t0notes.mid, t0text.mid.
- Output through the port pauses while a window is moved, on the FireBee: there the bytes are sent
  from GEM's turns (no timer interrupt), which the AES holds while it moves a window. Left as it
  is: a timer interrupt on the FireBee is what the tester advised against for now (its FPGA).

## #100: the 68060 and 68080 (measured 26 Nov 2026)

On Hatari's 68060 at 32 MHz (a guide only: its 68060 isn't cycle-exact), a 44.1 kHz 128 kbit/s MP3:
- **With an FPU** (a CT60; the Vampire V4's 68080 too): MP3FPU.OVL (minimp3), 46% of the time.
- **Without one** (a 68LC060): MP3INT.OVL (libmad, FPM_68060's three 16-bit products a multiply),
  71%: III_imdct_l 15%, dct32 14.5%, synth_full 10%, III_aliasreduce 6%, III_decode 5%, fastsdct 4%
  of the whole run (TOS's idle 34%); EPlay's own resampling and copying 5%.
- `-O3 -funroll-loops` for libmad: 2,185 to 2,140 ms of 3,060 (2%) for 8 KB more: not taken.
- VGM made on the CPU: 12 to 20%.

Nothing simple is left. Two options were weighed (decided 26 Nov 2026):
- **Dropped:** libmad's transforms rewritten for the 68060 (some 15 to 25%, the accuracy to
  ISO 11172-4 to be shown again). It would help only a 68060 without an FPU: a 68LC060 in a
  Milan, or a CT60 while another program holds the DSP (a CT60/63 is a Falcon: its MP3 is the
  DSP's). Those are rare, and they already keep up at 71%.
- **Waiting for a tester with a Vampire V4:** a 68080 build with its 64-bit `muls.l` (the 68060
  traps on it). The V4 is the one machine with real use that decodes MP3 on the CPU (46% with
  MP3FPU.OVL now); Hatari has no 68080, so it can only be measured on a real V4.

The machines that decode MP3 on the CPU: the Milan 060 and the Vampire V4 (the standard
package), the FireBee (its own decoder, on its EMAC); a CT60/63 only while the DSP is held. None
but the FireBee has been tried on real hardware: the others are Hatari's stand-ins.

## The synth: MIDI files played by EPlay itself (decided 26 Nov 2026)

Decided 26 Nov 2026: EPlay gets a General MIDI synth of its own, so a MIDI file plays with no
module on the MIDI port; and it plays on a fast 68060 or 68080 as well as on the Falcon.
- **The sound set: Sonivox EAS's** (Android's own synth, `wt_200k_G`): 128 instruments and the drum
  kit, 377 key ranges, 185 envelopes, 150 samples, 212,177 sample points at 22,050 Hz. Apache
  License 2.0 (Sonic Network, 2004-2009), so it ships as **a separate data file** beside EPLAY.PRG,
  named in NOTICES.TXT, never built into the program (EPlay is GPL-2.0-or-later, and Apache 2.0
  combines with the GPL's version 3 only). The set was chosen over TimGM6mb (GPL-2, 6 MB), GeneralUser
  GS (30 MB) and FluidR3 (141 MB): it is the only free one that fits a stock Falcon's 4 MB.
- Looked at first (26 Nov 2026): Softjee's Expand and MidPlay (Falcon, late 1990s, commercial, no
  licence) both run their sound on the DSP: `Dsp_ExecProg` with a program of their own (Expand 426
  words of P, MidPlay 318), its SSI transmit interrupt sending the samples to the DAC; MidPlay's GM
  set is 7.1 MB of 8-bit 24,585 Hz samples. Neither's code nor sounds are used.

How it is made, in order (each step tested before the next):
1. **The data file** (done): tools/mkgmset.py makes third_party/sonivox/wt_22khz.c into the file
   (its layout in the tool's header), 227 KB with 8-bit samples or 439 KB with 16-bit; src/gmset.c
   reads it on the Atari side; tests/gmset checks every index and loop in it.
2. **The engine in C** (src/gmsynth.c), host-testable, the same code for every CPU: a voice per
   note (its key range found from the program and key), the sample read with its loop and pitch
   (linear interpolation, the step a 16.16 fixed-point fraction), EG1 on the gain, EG2 and the LFO
   on the pitch, pan, the channel's volume, expression and pitch bend; the oldest voice taken when
   all are busy. Rendered into the queue as a WAV's PCM is, at the output's rate. Its reference:
   Sonivox's own engine built on the host for the tests only (never shipped), the two compared on
   test files within a tolerance (its filter and reverb are left out at first).
3. **The 68060 and 68080 path**: the engine as an overlay (as MP3FPU.OVL), on the CPU, fed from the
   MIDI records MIDI.OVL already makes; measured on Hatari's 68060 (the 68080 on the V4 stand-in).
4. **The Falcon**: first measured, the engine on the 68030 at 16 MHz (how many voices keep up);
   then the DSP: its 32K words can't hold the 212,177 points, so the open question is how much of
   the work moves to the DSP (the mixing, with the points sent through the host port a block at a
   time, or the interpolation of a mix the 68030 makes) — measured before it is chosen, then its
   C model and the .a56 bit for bit, as the decoder's are.
5. **The words and the choice** (the owner's): the file's name, the output's name beside "MIDI port"
   and where the choice sits (Settings' Output, or a MIDI file's own), its help.

### Where the synth stands (26 Nov 2026, for 1.60)

- **Step 2, the engine, done:** `src/gmsynth.c` (tests/gmsynth: 110 of 111 pitched programs on A
  within 25 cents, the bend, the release, the drums, pan, volume, stealing, the cap, the GM reset,
  random messages under ASan and UBSan). Its reference is the set's own numbers (Sonivox's units:
  EG steps every 128 samples at 22,050 Hz, the pitch in cents, the gains as Sonivox's), not
  Sonivox's engine built on the host: its filter and reverb are left out, as step 2 said.
- **Step 3, on the CPU, done, as an overlay:** the engine is SYNTH.OVL (synthovl/, some 6.6 KB of
  68020-60 code; the ColdFire's in the FireBee's package), loaded only when a MIDI file plays on
  the synth. In the program it came first, and the gate's speed pairs found a WAV's start under
  NVDI 20 ms slower (730 ms against 1.59's 710; 705 with the synth's code taken out again): so
  out, as MP3FPU.OVL and MIDI.OVL are, and 710 again. Not in the STE's edition. midiplay.c feeds
  it MIDI.OVL's records at their samples in GEM's turns, into the queue as an MP3 on the CPU
  (play.c's `cmp_mid`). GEM's turns don't come while a menu of the menu bar is down (the AES
  holds them for as long as it is held), so the queue ran dry there and the DMA played its ring's
  old sound round and round (a fault reported 27 Nov 2026): since then, once the queue's lead is
  under 200 ms, the tick makes the next 256 samples itself (`tick_syn`; a VGM's chips on the CPU
  the same), from MIDI.OVL's records already made (GEM's turns make them ahead, a millisecond a
  piece, until all are), and only while GEM has left the synth as it plays (`cmp_tick_ok`, set at
  a turn's end, cleared at the next's start and at Pause, Stop and an open).
  tests/hatari/menu_test.py holds the View menu down 8 s while a MIDI file and a WAV play: no
  underrun. A file's own reads are GEM's too, and with the lead under 3 s fill read only half a
  piece a turn: where the turns are long that is less than a heavy file (a 24-bit AIFF) takes,
  though the disk is faster, so the queue drained as it played, a held menu emptied it, and the
  sound stuttered and never caught up (the same day's report). Now a short lead reads what the
  music took since the last turn and a quarter more (three pieces at most); a dry queue plays
  silence 50 ms ahead of the DMA, not the ring's old sound, once the ring itself is that short,
  and the music goes on only once a second of it is queued again; a file is read on to 12 s ahead
  (4 before). DISKKBS= (EPLAY.INF, the rigs') makes each read take a real disk's time, Hatari's
  being at once; menu_test.py's aiff24 case reads at such a pace. SYNTH.DAT is the set with 16-bit points (439 KB), read once;
  `gms_prepare` halves its points in place so that the interpolation is one 16 x 16 multiply.
  The CPU's time is watched: past 70 % of the sound's in a second of it, two voices fewer for new
  notes (`gms_cap`); under 40 %, one more.
- **Step 4, measured** (tests/hatari/gmscpu.py: a second at 24,585 Hz, 16 voices, an organ's held
  notes): Hatari's 68060 at 32 MHz 895 ms; a 68030 at 32 MHz with TT RAM 2,290 ms; at 16 MHz
  4,580 ms, some three voices in all. So a 68030 is timed at its first MIDI file on the synth
  (`gms_bench`, 8 voices for 167 ms of sound) and keeps the synth with four voices or more (a
  DFB1's 50 MHz: some five), else the MIDI port, the log saying why: Falcon-4:16 is timed at 1,
  Falcon:256 at 3.
- **The Falcon's DSP, not in 1.60.** Measured against it:
  - Points through the host port as a song needs them don't work: a host-port word is 3 to 4 us of
    a stock Falcon's 68030 whatever its clock (above), and 16 voices at 24,585 Hz need some
    400,000 points a second, 133,000 words packed three to a word, plus 49,000 back: 55 to 73 % of
    the 68030 before any of its own work.
  - So the samples must live in the DSP's 32K words, packed (8-bit, three to a word: some 84,000
    points with the program). The whole set is 212,177 points; a song needs those of its programs
    and drums (the kit 57,707, the strings 22,708, the piano 8,721, a bass 2,500), loaded as it
    goes, and the DSP plays them through its SSI as the VGM chips do, the 68030 sending each
    voice's start, pitch and gains (some 22,000 words a second for 16 voices: 7 to 9 %).
  - Its own design: the wave memory and what a song that doesn't fit does, 8-bit samples, the
    positions in packed words, its C model and the .a56 bit for bit. Days of work; its limits (the
    8-bit set on the Falcon, songs that don't fit) are the owner's to weigh: a proposal, after 1.60.
- **Step 5, the words** (chosen in EPlay's style, the owner's to change): Settings, Playing:
  "MIDI files:" with **Synth** and **MIDI port**; the info line's output "Synth"; the file
  `synth.dat` (SYNTH.DAT); the alerts "The internal synth needs SYNTH.DAT beside EPlay.",
  "SYNTH.DAT isn't this EPlay's: copy it from its release.", "There isn't the memory for the
  internal synth.", "The internal synth needs SYNTH.OVL beside EPlay.", "SYNTH.OVL isn't this
  EPlay's: copy it from its release."; the default the synth where the machine has it.

### The synth on the DSP: through the DMA (decided 27 Nov 2026)

Decided by the owner, 27 Nov 2026: this route, 8-bit samples first, 16-bit to be looked at once it
works. In place of the wave memory above (the set, or a song's part of
it, in the DSP's 32K words, and a fallback for the songs that don't fit): the samples brought to
the DSP by the sound DMA, as a multitrack recorder on the Falcon plays its tracks. EPlay has the
transport already: 0.23's XSTREAM, a WAV's DMA ring into the DSP's SSI receive to be resampled.

**The synth through it:**
- The DMA plays four stereo tracks a frame into the DSP: 8 words a frame, about 390,000 a second
  at 49,170 Hz, two 8-bit points a word, some 780,000 points a second. A voice takes 22,050 x its
  pitch ratio a second, whatever the output's rate: 16 voices about 440,000. The set stays in the
  68030's memory, whole.
- The 68030 runs gmsynth.c's control (the notes, the envelopes, the pitch) and, for each block of
  128 frames, writes into the ring each sounding voice's header (its pitch step, its gains) and the
  stretch of points its pitch reaches in the block, its loop unrolled where it wraps. The ring's
  other words are left as they are (the DSP reads a block's count, not all 8 words a frame).
- The DSP takes the 8 words a frame and renders a block once it has come, while the next comes:
  each voice's points stepped through at its pitch, interpolated, its gains ramped across the
  block, panned and mixed, at half the output's rate (the set is 22,050 Hz), made up to the
  output's rate as it plays. Two blocks behind the ring: some 5 ms.
- Its C model (the DSP's arithmetic, 24 bits) and the .a56 bit for bit on Hatari's DSP core, as
  the decoder's are; then the 68030's side and the play path.

**Measured first** (tests/hatari/ringcpy.c, RINGCPY.PRG: a second at 49,170 Hz, the copying alone,
a header of 4 words a voice, one stretch in eight in two pieces, the ring in ST RAM): Hatari's
Falcon-4:16 8 voices 170 ms, 16 voices 345 ms, 24 520, 32 690; at 32 MHz half that. The bench's
own random numbers (a multiply and a divide a voice a block) are some 60 ms of it: some 20-30 % of
a stock Falcon for 16 voices. The DSP's time, estimated: some 15 instructions a voice a synth
sample, 16 voices at 24,585 Hz some 37 %, the SSI's 8 words a frame some 10 %.

**As built (1.61):**
- The DMA plays two stereo tracks a frame into the SSI's receive (4 words a frame), not four:
  with four, Hatari lost words between the 68030's instructions. A block is 128 frames, 512 words:
  its first word GMSD_MAGIC ($A55A), the voices' count, then each voice's 7 header words and its
  8-bit points two a word; 20 voices at most, 16 used. The DSP finds each block by its first word,
  so a damaged or missing block is passed over, never played as noise.
- The DSP's receive ring holds four blocks, its transmit ring four segments of 128 frames; a
  segment once played is cleared, so that silence follows where no block came. The stream's code
  is in external P ($7000), loaded after the 512-word bootstrap (LOADP).
- The 68030's tick writes up to three blocks a turn, a quarter of a second and a block ahead; its
  records not made in time, an empty block (an underrun). GEM makes the records ahead.
- STOP answers the blocks rendered, those late, the words passed over finding blocks, the
  receive's overruns and the transmit's underruns: EPLAY.LOG shows them, so a real Falcon's log
  says whether a word was lost.
- Tests: tests/dspgms (the render bit for bit with its C model; the stream at 32, 24 and 16 MHz,
  0, 3 and 1021 words off); play_test.py midsyn and menu_test.py mid on Falcon:16.
- **Falcon-4 under Hatari 2.4 is no evidence for this path.** Hatari runs the DSP between the
  68030's instructions and its SSI receive replaces a word not yet read without an overrun
  (dsp_core.c). At 16 MHz a word comes every 81 of the 68030's cycles, and one instruction long
  enough takes two words' time: one is lost and its block broken. Measured: the DSP mostly waiting
  in its loop (Hatari's DSP profile: the render 1.6 %), 601 of 1,218 blocks rendered; the same
  machine with only its clock at 32 MHz renders all 1,218, none late. A real Falcon's SSI runs
  beside the 68030, so this doesn't apply there; the log's overrun count checks it.
- The 68030's share is the limit, not the DSP's. gmsd_write writes each word of the ring once (it
  read each back from ST RAM, a point at a time) and copies a block's points as words where they
  run on with no loop's or sample's end in them, the blocks the same bit for bit: a dense piece's
  tick 61 to 40 % of Hatari's Falcon at 32 MHz with TT RAM, 82 to 61 % at 16 MHz, where it still
  underruns from 9 s in with 8 voices. So the DSP's synth is for a faster 68030 (art_cpu_turns at
  least GSD_TURNS, 2,000: Hatari's 16 MHz Falcon 1,171, its 32 MHz 3,627); below that the port, as
  1.60 chose it for a 68030 too slow for the synth, and the log says why.
- GEM makes the records 12 s ahead on this path (AHEAD_DSP), as a WAV's reads.

**Later, where it pays:** a sustained note's loop kept in the DSP once sent (no more of it copied:
most GM programs hold on a loop); 16-bit points (one a word: half the voices the ring carries, the
copying twice).

## 1.60: a dense Mega Drive file on a stock Falcon; channel 3's special mode (26 Nov 2026)

A tester's game file (YM2612 alone, channel 3 in its special mode, its drums in it with feedback 6
and 7, some 650 writes a second, nearly every write between two short waits):
- **The 68030's tick** (Hatari, Falcon-4:16, 40 s): vgm.c's drums() now takes the YM2612's writes
  ($52, $53) and the long waits ($61-$63) inline as it took the DAC's and the short waits, with no
  return to vgm_run and no commands() for each write; opnd.c makes nothing for a frequency
  written again as it was (76 % of this file's $A0-$A2, 58 % of its $A8-$AA) and, in channel 3's
  special mode, an $A8-$AA or $A2 write's one operator alone. The writes passed on, and the DSP's
  sound, are the same bit for bit (every tests/ym2612 file, the tester's, a real game's with DAC
  drums). The tick: 614 to 395 us on average, 2,363 to 661 left out, 999 to 389 not made up, the
  longest 33.8 to 27.5 ms. What remains is TOS's level-6 handlers holding the tick up (its
  comment in vgmplay.c), not its own work; the gate's real VGZ, with Settings open, has 2,071 not
  made up at 1,229 us a tick and passes.
- **Channel 3** sounds unlike Nuked-OPN2 on that file (its loudness 10 ms at a time -21 to +13 dB
  of the reference's; the other five channels within 1 dB): the float model at the chip's own
  53,267 Hz is within -3.2 to +0.7 dB of it, at 24,585 Hz not. So it is the rate, not the
  registers: a drum made of feedback 6 or 7 is chaotic, and half the rate changes its feedback's
  loop. The register map ($A8-$AA to operators 3, 1, 2; the key-on bits; the $AC-$AE latch) was
  checked against Nuked's and is the same; the six possible maps tried, the present one the
  closest. Not changed: the feedback operator at the chip's rate would take the DSP past its
  worst case's 82 %.
## Spotify: built, then taken out (27-28 Nov 2026)

Spotify lines through the Gateway (go-librespot behind a "Spotify Streamer", EPlay's list, Expand,
the sign-in in Settings) were built and passed the rigs against a stand-in player; on the owner's
AERA Gateway with his Premium account Spotify refused the player every track's key ("aes key code 1"). The
upstream reports (go-librespot #279, closed as Spotify's side; librespot #1649) and a statement
attributed to Spotify say such players are being phased out: only accounts that played on one within
the last year keep working, new ones can't be enabled. The owner's decision (28 Nov 2026): Spotify
out of EPlay and the Gateway altogether. The work stays on the branch `links` for the record.

## The synth on the DSP: measured as it plays, not guessed (28 Nov 2026)

1.61 chose the synth on the DSP only where art_cpu_turns reached 2,000: a loop reading TOS's 200 Hz
count, which lives in ST RAM. On a real Falcon that loop measures the ST RAM bus more than the
68030, and Hatari doesn't slow ST RAM as a Falcon does: the owner's DFB1 (50 MHz) gave 519 where
Hatari's 16 MHz Falcon gives 1,171, and his MIDI files went to the port (reported 28 Nov 2026).
Now the synth on the DSP starts on any 68030 with the DSP when Settings says Synth, and its own
work decides: the tick writing its blocks (play_tick_share) and the turns making its records,
over its first 2 s, above 50 % of the 68030, or 3 underruns in its first 30 s, and it goes on from
that place the slower way (the 68030's synth where 1.60's timing keeps it, else the port), the log
saying so and EPLAY.INF keeping GSDSLOW=version, so the next file decides at once (a new version
measures again). In Hatari: Falcon:16 with TT RAM 12 % (kept), Falcon-4:16 23 % (kept; Hatari's
DSP then reports late blocks, its DSP run between the 68030's instructions, which a real Falcon's
isn't); EPLAY_RIG_INF=GSDBUSY=0 (the rigs' limit) moves it to the port 2 s in, play_test.py midsyn
checks that and GSDSLOW. A real stock Falcon with a dense piece is the open measurement.

The DSP's own pace counts too (the 1.62 gate, 28 Nov 2026). Kept on the 68030's share alone,
Falcon-4:16 played the gate's tone at 932 Hz for 1,052 with gaps: the DSP rendered 604 blocks of
1,219 and 280 were late (their segment already playing). Whatever slows the DSP, Hatari's coupling
or a real machine's, music played that way is wrong, so the DSP now sends its late count while it
plays, marked (bit 23) on the host port each time the 68030 has read the last; the tick reads it
when one is there (never waiting) and 8 late in the first 30 s is too slow, as the 68030's share
is: the port from that place, GSDSLOW kept. Falcon-4:16, with and without NVDI: 16 late by 0.2 s,
the port; Falcon:16 with TT RAM: none late, kept. STOP's counts are read after any marked word
still in the port.

The DSP itself is watched first (1.64; Erez's Falcon with 1.63, 29 Nov 2026). From the start of
a file the synth was silent: the DSP took PLAY and then sent nothing, so its late count stayed 0
and the judge kept it; from a place halfway it played a second, passing over tens of thousands of
words to find its blocks, and the 68030's share, busy with it, was taken for its speed: GSDSLOW
kept, every later file to the port. Hatari plays it cleanly. So PLAY now tells where it is: $400001
as its SSI is set going (its first frame then waited for), $400002 while no block has come, then
its late count ($800000 + n) and the words passed over ($c00000 + n) in turn. dspgms_poll keeps
the step, both counts and when it last heard. A word missing for 1 s, no block by 2 s in, or 2,048
words passed over in a second (four blocks) while music still comes is a fault, not speed (a start
passes over some 500, Hatari's whole 3 s piece 2,169 with the silence after it; Erez's 15,000 a
second): the log says which step it stopped at and
both counts, the file goes on through the port from its place for this play alone, and EPLAY.INF
keeps nothing; the next file tries the DSP again. GSDSLOW is kept only for the 68030's share or
the DSP's late blocks with the DSP sound. EPLAY_RIG_INF=GSDTEST=1 (the rigs') leaves PLAY unsent:
play_test.py midsyn checks the fault's line, the port from the place, and no GSDSLOW. Which step
Erez's DSP stops at is the open question; its log will tell.

## The library: Jellyfin first, any platform after (decided 28 Nov 2026)

Erez's decisions: EPlay's window stays as it is. The library is a window
of its own beside it (not modal), and drives EPlay: a double click on an
album or a playlist replaced EPlay's list and played it until 1.64, which
opens it, its songs listed, as an artist (Erez, 29 Nov 2026), Play
playing it; a single song is
added to the list. The library is one interface with a choice of platform
in Settings (Jellyfin first; others can be added). It lives in its own
overlay, LIBRARY.OVL, so a user who wants no library never loads it: a
Settings option turns it on, and File > Library... loads it the first time
it is chosen. Podcasts are a tab in the same window.

Since 1.72 the library is the family's, in AERA-Atari's common (moved for
EVideo, decided 6 Dec 2026): what is written below of `src/lib.h`,
`libjf.c`, `json.c`, `libwin.c`, `pod.c` and `rss.c` holds for
common's `src/medialib.h` (`ML_ITEM`, `ML_ACCOUNT`, the adapters
registered with `ml_register`), `libjf.c`, `json.c`, `pod.c`, `rss.c` and
`ui/libwin.c` with `ui/libpod.c` (the Podcasts tab as a source); and of
`ui/libhost.c`'s GEM side (the window, its redraws, the pictures, the
requests) for common's `ui/libgem.c`, over common's HTTP client
(`src/http.c`). LIBRARY.OVL holds the same parts as before, built from
common's sources with `libovl/head.c`'s table first (`src/libovl.h`, its
major 2: the adapters registered, the window's calls, the Podcasts
source); `ui/libhost.c` is now EPlay's `ML_GEMDEF`: its tabs, settings,
list, drawing and the overlay's loading. The tests are common's
(`common/tests/libwin`, `medialib`, `libgem`, `http`, `scrfmt`), built
and run by EPlay's `make test` against the sources EPlay builds.

Measured at the switch-over (6-7 Dec 2026, against 1.71 as released, at
the shipped layout, two passes each, the best of each row): every library
rig case passes on Falcon-4:256 with NVDI (`episode` failed once with a
Right taken three times while the speed run's two emulators shared the
machine, and passed in both runs again alone). On Falcon-4:16 every row
is within a tick of 1.71's but the start with 8 files given, 655 -> 675
ms: one background turn just after the start comes out at 20 ms (the
rig counts stretches of 20 ms and over) where 1.71's stayed under it. On
the STE (no cache) 10 s forward 205 -> 215, Down 255 -> 265, the mini
player's bar 235 -> 245 and the 8-file start 1690 -> 1705, with others
quicker (a WAV's start 1415 -> 1405, a double click's picture 390 ->
380). 1.71 itself with nothing but 17 KB of text and 6 KB of BSS
added (no code changed) comes out the same way on the STE (Down 265, 10
s forward 215, Position bar 205 -> 215, Pause 85 -> 100), and the
Falcon's rows that move change with any change to the layout (common's
two statics renamed: the 8-file start 670, Settings closed 40 -> 50): the
program's size and places, the 200 Hz clock's phase against them, not
the library's code, which runs in none of these rows.

Three more of EPlay's parts are common's since 1.72 (the hub, 6 Dec 2026),
for EVideo: the Performance window, the terminate handler and the volume.
`ui/perfwin.c` (was `ui/loadwin.c`) gives common's `ui/loadwin.c` EPlay's
rows (the processor, a Falcon's DSP with what runs on it, the music
ready), its figures once a second from `play_load`, the scale's steps
(`lw_scale_ms`) and EPLAY.INF's `LOADWINDOW=`; the drawing, the two views
and the click are common's, with the same "EPLAY load" lines for the rigs.
Common's `atari/term.c` is EPlay's handler made the family's (its XBRA id
now 'AETM'): the tick, then the program's `term_app`, then the sound;
EPlay's `atari/termapp.c` is that hook (the host port's interrupt, the DSP
given back where EPlay or an album art's decode holds it). The volume's
steps and gains are common's `atari/sndvol.c` (`snd_vol_att`,
`snd_gain_of`, and `snd_set_att` for the STE's LMC1992 and the XBIOS's
codec); EPlay keeps on top what is its own: ReplayGain, an MP3's
`global_gain` through the FDI, and the Falcon's codec at the volume while
no file is open.

Measured after those three moves (7 Dec 2026), the pads refitted to 1.71's map
(common's two loadwin.c statics renamed, AERA-Atari 6322e18b, so that each
section can be held), against 1.71 as released at the shipped layout, two
passes each: on Falcon-4:16 the start with 8 files 655 -> 680 ms and in
the mini player 545 -> 565; on the STE the 8-file start 1685 -> 1695, the
mini player's start 940 -> 950 and View > Mini player's bar 230 -> 245;
every other row within a tick, several quicker. Both builds again with the
rig's floor at 10 ms instead of 20 (PROF=10): on the Falcon and for the
STE's bar the same turns, within a tick (a background turn of 15 to 20 ms
either side of the floor; the hub cleared these rows); on the STE's two
starts every turn after the first event call the same, and AESSTART 715 ->
720 and 385 -> 395: the program 16 KB bigger (common's HTTP client with
its inflate, from the library's move; common's window engines) to load and
relocate. Those two went to the owner through the hub.

The parts:

- `src/lib.h`: the interface. A platform only makes requests (sign in,
  list artists, albums, playlists, songs, what is in one of them, with a
  find text and paging) and reads the answers into `LIB_ITEM`s; it gives a
  song's stream URL and an item's picture URL. The window, the network and
  EPlay's list are the library's own, the same for every platform.
- `src/libjf.c`: Jellyfin. Every call carries the `Authorization:
  MediaBrowser Client=..., Token=...` header Jellyfin's own clients send.
  The stream's URL carries the key as `ApiKey`, the form the server still
  takes with its old forms (`api_key`, `X-Emby-Token`) turned off. Songs
  come as MP3 at the bit rate in Settings (128, 192 or 320 kbit/s; 192 the
  default), so the DSP plays any file the server holds; a seek asks for the
  song from that point (`StartTimeTicks`). Lists ask for the few fields
  shown and no user data, so the answers stay small. Checked against the
  12.4 server's own API description; not yet against a running server.
- `src/json.c`: a JSON reader that walks an answer in place (no copy, no
  tree), passing over what it doesn't need, never past the end, 64 deep at
  most. It is Find station's reader made general; Find station keeps its
  own for now, as it is in the program and this one is in the overlay.
- No `printf` in the overlay: requests are built with `libtext.h`'s two
  calls.

The window (`src/libwin.c`, through `src/libovl.h`): LIBRARY.OVL holds
the window's own logic and the platforms; EPLAY.PRG keeps what is GEM's,
the network's and the list's, and hands them over through the LIBHOST
table (a request sent and its answer read, the window's title and slider,
filling, framing, text and a picture drawn, EPlay's list set or added to,
an alert, the busy bee). The program owns the GEM window: it opens it at
the size the overlay asks for, sets the clip for each rectangle of a
redraw and calls `draw`, passes clicks, keys and the slider on, and calls
`step` from bgwork. So the window is the same on every machine and is
tested on the PC. Its rows come from the server 48 at a time around those
shown, fetched in `step`, never inside a redraw; an album's or a
playlist's songs go to the list 50 at a time. A path too long for the
window loses its start, so the count and the place still show. The
overlay links no C library: `libovl/include` declares the few calls its
sources make, `libovl/str.c` has them, and `--gc-sections` leaves out what
common's `charset.c` holds that the library doesn't call (the link fails
if anything kept needs more). 24 KB for the 68000, 23 KB for the
ColdFire.

EPlay's side (`ui/libhost.c`): File > Library... (Shift+Control+L)
loads LIBRARY.OVL the first time and opens
the window at the desk's right; it stays loaded. A request is sent over
HTTP/1.0 (so never chunked, though a chunked answer is read) with
Connection: close, the answer read whole up to 256 KB. Nothing it sends is
logged, and the stream's address is logged without its query, so the key
never reaches EPLAY.LOG. A song in the list keeps the title, artist,
album and length it came with (`list_set_tags`), so it is never opened to
be read. As it plays, its address is made then (the overlay is loaded for
it if a saved playlist holds songs and the window was never opened); it
plays as a station does, but its end is the song's end, not a lost
connection (`play_net_song`), and its length shows on the bar (a saved
playlist's song takes it from its `#EXTINF` seconds). The position bar,
Left and Right and the 10 s buttons go into a song as into a file: its
address is asked again from that place (`StartTimeTicks`) and opened, the
time shown going on from it; Play after Pause asks for it from where it
paused, where a station connects again live (play.c's `net_reopen`, the
address cleared from memory after). A podcast's episode is gone into by its
bytes: the first answer's Content-Length over the feed's duration gives
its bytes a second, and the place is asked as `Range: bytes=N-` (netsrc.c's
`ns_range`), answered 206; a server that sends the whole (200) plays it
from its start, says so in the log, and the bar goes nowhere in it after
(Pause and Play then the whole again, its end still its end). Through the
Gateway no range is asked (its audio is made as it goes).

A podcast's new episodes are counted in the background while the
Podcasts tab shows the podcasts: each window open, one feed a turn
(libwin's `fresh_step`, the busy bee while it comes), read only as far as
its newest LW_CACHE episodes, those newer than the day it was last opened
counted ("3 new" under its name). One never opened has no count (all of
it is new when it is opened). EPlay's start does nothing of it: the
overlay isn't loaded until File > Library..., so the start is as it was.

An episode's place is kept as it is left: paused, stopped, another
played, taken out of the list or EPlay quit, the program hands
LIBRARY.OVL the time heard and its bytes a second (`heard`), kept in
PODHEARD.TXT (an episode by its audio's address, as EPlay's list has it);
played to its end, it is marked played. Played again from 5 s in or more,
its first request asks for its bytes from there at once (`heard_at`, with
the bytes a second kept): one connection, one fill of the queue, the time
shown from there; a server that sends the whole plays it from its start.
The first seek in Hatari: 7.7 s to play again, the 70 KB the station's
queue fills first over the emulator's slow network.

A row's picture (an item's Primary image, asked at the row's size) is
fetched in the background once the rows and the podcasts' counts are done,
one a turn, the one drawn last first (libhost.c's `lp_step`): unpacked
straight to its size by common's pic.c, then made once into the screen's
own form the album art's way (16-bit as it is; else dithered to the album
art's pens, `art_palette`, and blitted a pen at a time) and drawn with
`vro_cpyfm` inside the rectangle being drawn; its place is drawn again
when it comes. 64 are kept (the one drawn longest ago goes), freed when
the window closes. Until it comes, or when it can't be had, the frame.
Hatari: one asked, 512 red and 512 blue pixels of the stand-in's 32-pixel
square, on Falcon-4:256 with NVDI and on Falcon-4:16.

Settings, Library (between Playing and Files): Platform (None, the
default, or Jellyfin), Server, User, Password and Sign in, and the MP3's
bit rate for the Falcon (128, 192 or 320 kbit/s; 192 the default). Sign
in works on a copy of the account, taken on OK, so Cancel leaves the
account as it was; the password goes into the one request and is
cleared from memory after it. A key is kept only for the server and the
user it was given for: either changed and not signed in again, the key
is dropped. This Atari's name to the server (LIBDEVICE) is made once, at
the first sign-in.

Podcasts (Erez, 28 Nov 2026: File > Library... is never greyed, as its
Podcasts tab needs no platform; with Platform: None the window opens on
it, and the other tabs say to choose one. The tab is one list as the
others are, not the two panes first drawn): the podcasts subscribed to,
a podcast's episodes when it is opened, with Back. Find with an address
subscribes to it at once; Find with a name asks gpodder.net's open
directory (`/search.json`, no key) and a podcast found is subscribed to
by a double click or Open. Del unsubscribes. An episode is shown new
(newer than the newest seen when the podcast was last opened), part
played, played or neither, with its day and length; a double click or
Add puts it in EPlay's list as `podcast:<its audio's address>`, Play
plays it now, and Played (on this tab only) marks it played. A feed is
read a piece at a time (`src/rss.c`) only as far as its newest 48
episodes, MP3 alone (AAC and video left out). PODCASTS.TXT and
PODHEARD.TXT beside EPlay keep them (`src/pod.c`). Not yet: going on
from where an episode stopped (a request from a byte range), and
looking for new episodes when EPlay starts.

A song in EPlay's list is the line `jellyfin:<id>`. The server, the user
and the key come from Settings when it plays, so a saved playlist never
carries them; only the key the sign-in gave is kept (in EPLAY.INF), never
the password.

Tests (before 1.72; common's tests now hold them): `tests/lib/test_lib.c` (in `make test`): the requests, answers made
up in Jellyfin's shape, song lines, then every answer cut short at every
length and changed at random, under AddressSanitizer.
`tests/lib/test_libwin.c`: the window against a made-up host and server:
what it draws, the paging and the slider, the double click on each kind,
the buttons, Find, Back and Esc, the server's refusals, then 20,000
clicks, keys, scrolls and sizes at random over servers of every size.

## The round trip with EWeb on plain TOS (the hub, 7 Dec 2026; guidelines 4.6)

On a single-tasking AES EWeb can't hand EPlay a list while both run: Play there said only "start
EPlay first". EWeb now starts EPLAY.PRG itself (shel_write), with its eweb.m3u's path as the command
line (its entries TOS paths or http(s) addresses, which EPlay's lists already took), and ends. EPlay
plays the list as if it had been opened. After the list EWeb gives `--back=<its path>`: main.c keeps
it (an option, never a file: any `--` word is passed over) and, at Quit, on TOS's own AES (aes_count 1,
no MagX), starts that program with `--resume` by shel_write after the window, the menu bar and the
VDI are given back, as EMail does with EWeb (EMail 2.31). The AES runs it once EPlay has ended. Under
MiNT and MagiC nothing changes: there the two run side by side. The log says "quit: back to PATH
--resume" (or "not back to", where the program isn't there). play_test.py back: EWEB.M3U of two TOS
paths given with `--back=C:\FAKEWEB.PRG`, the rig's own stand-in for EWeb (tests/hatari/fakeweb.c,
which says its command line and ends): both play, and Control+Q starts the stand-in with `--resume`
(Falcon-4:256 with NVDI, the STE on TOS 1.62, the TT on TOS 3.06).

## Web tracks: a whole file at a web address (decided 29 Nov 2026)

Erez played Bandcamp through EWeb (an accessory, handing EPlay the address): the row's
"Artist - Title" became the server's host, the bar said "Live", and no picture showed. His
decisions: EWeb hands its tracks over as an M3U with titles (#EXTINF's seconds and "Artist -
Title", #EXTIMG with the cover's address, the track's address), by VA_START or on EPlay's command
line; it goes out with 1.64. EPlay's side: an answer with a Content-Length, no icy-metaint, no
icy-name and not chunked (ns_whole) is a track, not a station. Its length is #EXTINF's, else the
size over the bit rate; play_net_song makes it seekable with web_from, which asks the address again
from the place's byte (Range), as an episode's (byte_at; a 200 to a Range plays the whole, as
there). #EXTIMG is the family's own line (no other convention, the AERA Orchestrator, 29 Nov 2026): EWeb 1.32
writes it before #EXTINF, the AERA Orchestrator's example had it after; either order is the next address's, and
an M3U without it (EWeb 1.31's) reads as before. Its name stays the playlist's (play_tags from
"Artist - Title"), and a seek's reopen keeps
the name and tags (a library song's too, which the reopen had set to the host). m3u.c reads
#EXTIMG for the next entry; main.c keeps 32 such pictures by the address's hash and hands the one
playing to sart, as a station's. An answer without a length (a station, or a server or Gateway
that doesn't give one) plays as a station, as before. lib_test.py web: a local MP3 by an M3U as EWeb writes it: the name kept, its length on
the bar, the picture asked, Right and Space asking its bytes from those places.

A request's head (libhost's h_http and get_once, sart's fetch) is read until it is whole: until
1.64 a read that filled the 4 KB head buffer was taken for "no answer" before the head was parsed,
though the buffer held a whole head and the body's start. A real Jellyfin on Erez's LAN answered
so (29 Nov 2026: "The server didn't answer: no answer"); lib_test.py longhead pads the
stand-in's heads to 3.9 KB, sent with the body at once: 1.63 fails it, 1.64 passes.

## The library after 1.64: seeks a server passes over, the double click, the window's place (30 Nov 2026)

Three faults and wishes from Erez on 1.64, 30 Nov 2026:
- in a library song, the position bar, the 10-second buttons and Play after Pause started it
  again from its start;
- a double click in the library window did nothing;
- the window's place, its size and whether it was open should be kept.

**Seeks a server passes over.** A Jellyfin that streams a song's file as it is (not made anew)
passes over StartTimeTicks and sends the whole file; EPlay showed the time asked over the sound
from the start. play.c's net_reopen now compares the answer with the first one. A place asked
that comes back with the first answer's length (net_whole) is the whole file again: EPlay asks
again by the place's bytes (Range, at the file's bytes a second, as an episode's), and so for
the rest of that song (net_bytes). A 200 to that Range plays the whole, as for an episode. An
answer with no length (a stream made as it goes) is left as before. The station's "answered"
line in the log now gives the answer's length. lib_test.py whole: a stand-in that passes over
StartTimeTicks and takes Range.

**The double click.** EPlay asks the AES for one click (click.h), so under TOS a double click
came to the library window as two presses, each counted as one. libhost.c now times the second
press as the list does (press_double, press_track). Each press is still done on the press; a
second press is a row's alone. A double click, like Return, does the row's default, as its
button would (Erez, 30 Nov 2026):
- an artist, an album, a playlist or a podcast opens;
- a song or an episode plays, as Play does (until then a song was added).

lib_test.py dblclick double clicks the artist, its album and its first song: 1.63's build plays
nothing, the fix plays the song. test_libwin.c sends a double click as the host does: a press,
then the second.

**The window's place.** `LIBWINDOW=x,y,w,h,open` in EPLAY.INF is kept when the library window
is closed (open 0) and when EPlay quits (open 1), and written only when it changed (6.1). The
window opens there if that place is still on the desk, else at the desk's right as before. One
open at the end opens again as EPlay starts. lib_test.py keep: `LIBWINDOW=39,64,400,300,1`
opens the window there as EPlay starts, and Control+Q writes the same place back.

## IMA ADPCM WAVs (decided 30 Nov 2026)

Erez's sampler writes IMA ADPCM WAVs (format 0x11), and he chose to support them. Decoding happens as
the file is read, so everything after the read is a 16-bit WAV's: the queue, the tick's
conversion, the DSP's resampling, the STE's 8 bits, the FireBee's and the XBIOS's path.
- **pcm.c's probe** takes format 0x11 at 4 bits, mono or stereo. Its frames are fact's, else
  its blocks' (the last block short).
- **pcm_adpcm_block** decodes one block. Each sample is a look-up in two tables made once (for
  each step index and nibble: the signed difference, and the next index's row): no multiply,
  shift or test inside the loop beyond the clamp.
- **play.c's src_read** reads whole blocks and decodes them into a buffer kept between files.
  A seek starts at the block that holds the place and leaves out the frames before it.
- **Gapless playing** leaves ADPCM files out: such a file opens at the end of the one before.

tests/pcm decodes mono and stereo files made by sox, with short last blocks, and matches
sox's decoding bit for bit. play_test's cases:
- `adpcm`: 24.5 kHz stereo, as the DMA plays it;
- `adpcm44`: 44.1 kHz mono, resampled by the DSP;
- `adpcmlow`: 12.5 kHz mono, run on the STE alone.

**The STE's limit.** Its 68000 decodes some 19,000 samples a second beside its tick (38 to
41 KB/s of 16-bit stereo, the rig's `the disk:` line). Stereo at 24.5 kHz needs 49,000, so
there it falls behind and steps down to a lower rate, as any file the 68000 can't keep up
with does. A hand-written 68000 loop might double that; it is not done.


## The library's pictures beside a station; pictures in true colour (1 Dec 2026)

**A station stuttered as the library window's pictures came in** (reported 1 Dec 2026). 1.65's
`lp_step` did a row's picture in one go: the fetch with only `busy_idle` in its waits, then
`pic_decode` with no poll, then a pass over the whole picture for each of its pens (up to 256
passes of side x side pixels). A station's queue is only ever as far ahead as the network has
sent, about 3 s, and with a picture done every turn the station had one turn's reading between
them. Now:
- the fetch's waits, the unpacking (`pic_poll`, every row) and the pens' blits each top up a
  station's queue every 30 ms (`play_feed`), as sart.c's fetch does;
- the pixels are sorted by pen once, and a pen's mask is made from its own pixels;
- the 68030 unpacks them: `pic_dsp` is set to 0 for the library's pictures and put back, and
  art.c sets it to 0 after an album art, which before left it set for the next picture, the
  library's too, while the DSP played.

lib_test's `picplay`: the stand-in's `/live.mp3` sent at the music's own pace after a 3 s burst,
the library window opened on twelve artists with a colourful 400 x 400 JPEG each. On the reference
Falcon 1.65 had 1,050 gaps in 49 s of the recording; this change none.

**Pictures in the screen's colours at every depth** (Erez, 1 Dec 2026: pictures decoded in the
screen's colours, 16, 256 or true colour). With 16 or 256 colours the album art and the library's
pictures were already dithered to the palette as it is (`vq_color`, never pens of EPlay's own).
In true colour only the Falcon's 5-6-5 was right: a screen of 24 or 32 planes was dithered to 256
pens into a form sized for 16 planes, too small for the pens' blits. `src/scrfmt.c` now puts each
pixel in the screen's own format:
- from NVDI's `vq_scrninfo` where it answers (packed pixels, each colour's bit numbers, word 14's
  bit 7 for Intel's byte order): three tables of a channel's value to its bits in the pixel;
- else the machine's own: 16 planes 5-6-5, 15 x-5-5-5, 24 R G B, 32 x R G B;
- the Falcon's 5-6-5 (big-endian, no swap) is a copy of the picture's rows, as before.
The forms are sized by the pixel's bytes, drawn with the screen's planes. `tests/scrfmt` checks
the defaults and NVDI's layouts (5-6-5 both byte orders, 15 in 16, 24 and 32 bits in other
orders, an answer out of range) against each format worked out bit by bit. Hatari's screens stop
at 16 planes, so 24 and 32 are tested there alone; EPLAY.LOG names the format taken
("the screen: 32 planes, true colour, 4 bytes a pixel, as the VDI's").

## The library's gallery (decided 1 Dec 2026)

Erez asked for a gallery view for every tab of the library: larger pictures with a small title
under each; for albums, a grid of covers with each album's title below in a smaller font. His
choices of 1 Dec 2026:
- **A Gallery button in the top row, beside Find**, shown white on black while it is on. Each tab
  keeps its own choice (Albums a gallery, Songs a list, and so on), in EPLAY.INF's `LIBVIEW=`, a
  bit a tab: Artists 1, Albums 2, Playlists 4, Songs 8, Podcasts 16. A tab's choice holds at its
  deeper levels too (an artist's albums on the Artists tab).
- **64-pixel pictures**, the title under each in the system font's small size (6 x 6), cut to one
  line of the tile. A tile is 64 + 2 character cells wide and 64 + 16 pixels high.

How it is made (`src/libwin.c`): the rows' logic counts items, `per()` of them to a line (1 in the
list, the columns that fit in the gallery) and `lines()` lines shown, so the paging, the slider (in
lines), the picking, a click and the cache of rows around those shown work alike for both. Up and
Down move a line; Left and Right move a tile in the gallery and are EPlay's 10-second keys in the
list, as before; Return and a second click open as a row's do. The items shown never pass the 48
rows held (a big screen's gallery shows fewer lines). The window's default width is now 76
characters (it was 70): the button left the Find box two characters at 70. The host draws a
title's small size with `TX_SMALL` (`LT_SMALL` in the overlay's interface).

Tests: test_libwin's `t_gallery` (the button, the tiles' titles, a click and a second click,
Right, Down and Return, a page, the list again); lib_test's `gallery` (LIBVIEW=1 at the start,
twelve artists' pictures as tiles, red and blue on the screen, LIBVIEW kept after Control+Q).

## Fonts: Options > Font... (decided 1 Dec 2026)

Erez asked for fonts across EPlay as in the other AERA programs, which reverses the family's D7 of
9 Nov 2026 (EWeb and EPlay without Font...; the AERA Orchestrator told). His choice: the chosen
font covers the play list's rows, the library window's rows and gallery titles, and the bar's
title and artist lines. The bar's times, status line and badges, the list's heading, the
library's tabs and buttons, menus, dialogs and alerts stay in the system font (the guidelines'
5.3).

As the guidelines have it: `Font...` in Options after `Settings...`, no key; the family's dialog
(`common/ui/fontsel.c`, EPLAY.FNT beside the program: the system font and the fixed-width GDOS
fonts only); EPLAY.INF's `FONT=id,points` (1 the system font, no line while it is).

How it is made:
- **draw.c** keeps the content font (`cf_id`, `cf_pt`) and its cell (`cf_w`, `cf_h`).
  `cfont_select` sets it or the system font (at its own height) on the VDI only when that changes;
  `TX_CONTENT` draws in it (not common's fast system-font ways). Each part that draws in it sets
  the system font again when done (the bar's rows and title lines, the library window's draw), as
  the badges and common's dialogs take it as set; `font_sys_push` does too.
- **The bar**: its rows are the content font's line high (`row_h`), its top `2 x line + 2 x ch +
  4` (`4 ch + 4` with the system font, as before); the row number's column three of the wider
  cell. The columns keep their places; a row's text is cut to the characters of the content cell
  that each column holds.
- **The library**: `LIBHOST`'s `fcw`, `fch`, `fsys` (added at its end) and `LT_CONTENT`; a row two
  content lines high; a gallery title in the content font where one is chosen, else the small
  system font (its tile as high as the title needs).
- **The GDOS fonts** are loaded when first wanted: at the start only when FONT= names one (NVDI
  takes some seconds), else by the dialog as it first opens. A FONT= whose id isn't among them is
  the system font's. A new font closes and opens the window where it was, its height kept in whole
  rows of the new height (the mini player's switch, `window_again`), and lays the library out
  again (`libh_font_changed`).

Tests: test_libwin's `t_font` (a 10 x 24 cell: fewer, taller rows, their text and the gallery's
titles in it, the system font's again); `tests/hatari/font_test.py` (under NVDI, a WAV playing:
Options > Font..., the first GDOS family, OK; the log's font and cell, FONT= kept, a second start
takes it, no underrun while the dialog loaded the fonts, no CRASH.LOG). On the reference Falcon it
chose Courier 10 Pitch at 14 points, an 11 x 25 cell.

## The FireBee under load: the filter left when the ColdFire falls behind (1 Dec 2026)

The FireBee's tester found a station's sound breaking up while EWeb was open or a large archive was
unpacked: at 320 kbit/s always, at 128 kbit/s with the unpacking. 1.51 played them cleanly, and
1.63 sounds better. The log (1.63) showed the ColdFire decoding and resampling 143 % and 165 % of
the time on the 320 kbit/s station, 41 and 85 underruns; 55 to 84 % at 128 kbit/s, none. The one
change to the FireBee's path since 1.51 is the DSP's 8-tap filter on the EMAC in place of the
straight line between samples (1.55). The alert that the stop icon closed under MyAES is gone
with MyAES's new release, and not EPlay's.

- **The log's share** overflowed: `cmp_snd * 1000` passed 2^32 after some 90 s at 48 kHz (8839 %
  for a 10-minute play, about 47 % in truth). `cmp_snd_ms` counts by whole seconds first.
- **The filter's cost** is measured at the first MP3 with the decoders' (12 frames, 48 to
  49.17 kHz: "the 8-tap filter on as many samples ... ms"), and the stop line says when the filter
  was left and whether another program's use of the EMAC sent it to plain C.
- **Left when behind** (`cmp_watch`): over each 2 s of sound, the decoding and the filter's time
  against the sound's; over 90 %, with the queue under 2 s ahead, the straight line for the rest
  of that play (a few samples dropped at the switch, no click), said in the log. The next play
  starts with the filter again.

Hatari's FireBee stand-in plays no EPlay (the two packages), so this is tested by `make fbtest`
(the filter, bit for bit, under qemu) and by the tester's next log. If the filter's own time turns
out small beside the decoder's, the fallback will not be enough, and the log will say so.

## The library's songs through Jellyfin's universal audio (decided 2 Dec 2026)

A fault reported on 2 Dec 2026 with 1.65: a Jellyfin answered a library song with no length (it
converts the song to MP3 as it sends it), and a place asked (`StartTimeTicks`) came back from the
song's start. Jellyfin's code (master) says why: a progressive conversion's file is named by
`MD5($"{MediaPath}-{UserAgent}-{deviceId}-{playSessionId}")` (`StreamingHelpers.GetOutputFilePath`),
not by its start, and EPlay's `/Audio/<id>/stream.mp3` named one device and no play session, so a
seek found the conversion already running and was served it from its start. Jellyfin's DLNA
plugin had the same fault (its issue 253).

Erez's decision after the research: no fall-back that waits for the bytes before the place (40 s
for 167 s of a 192 kbit/s song at 100 KB/s; one was built and removed), and MP3 originals played
as they are. So a song is asked of `/Audio/<id>/universal` (`libjf.c`), which decides on the
server, in one request:
- **An MP3 original** (`Container=mp3`, `MaxStreamingBitrate=100000000`: no MP3 too fast; the DSP
  plays any MP3) is its file as it is, with its length and Range taken
  (`FileStreamResponseHelpers.GetStaticFileResult`: `PhysicalFileResult`, `EnableRangeProcessing`).
  StartTimeTicks is passed over for it, so a place is asked by its bytes, as 1.65's test of the
  answer's length does (the whole sent: asked again by Range, and by Range from then on). The
  Settings' kbit/s no longer applies to MP3s.
- **Anything else** is made MP3 at the Settings' kbit/s (`AudioBitRate`), each request a play
  session of its own (`MediaInfoHelper`: `Guid.NewGuid()`), from StartTimeTicks: its ffmpeg's
  `-ss` is in the input's options, before `-i` (`EncodingHelper.GetInputModifier`,
  `GetFastSeekCommandLineParameter`), so it starts at the place at once.

lib_test's stand-in answers as the universal endpoint does: an MP3 original (every case but
`seek`) the file with its length, StartTimeTicks passed over, Range taken; a converted song
(`seek`) no length, from StartTimeTicks.

A DSP that stalls now also says in the log what the picture's job was doing then (`art_state`):
a stall was reported as a song's picture was made. On this path the picture is unpacked by the
68030 (`on_dsp` 0) and the stall counted from the DSP's own status words, so the log is to show
it.

## Settings: the Gateway page, a row of air above the buttons (decided 2 Dec 2026)

The family's Settings standard changed (the guidelines' Settings, AERA-Atari 3e296d3; common
b13dbef): the page that was "Secure" is **Gateway** in every app, with the Direct connection tick
(the Options menu's, the two in step) and under it "Through the Gateway:" with Address and Port; an
app whose Gateway settings sat inside another page moves them there. EPlay's sat on Stations, the
page's only settings, so Stations goes and the pages are Playing, Library, Files, Gateway (agreed
by the AERA Orchestrator, 2 Dec 2026, as is the STE's tick below). The tick reads "Direct connection: TLS on this Atari"
and "(68020 or better)" under it, the family's words; the STE's edition, which has no TLS and plays
http stations directly, says "Direct connection" alone. The tick changes FALCON= as the menu does
and is shown in the menu at once.

common's settings.c now keeps the pages' area a row short of Cancel and OK and counts, after each
build, the objects of a page in that row or outside the area (`settings_crowded`, 0 is right).
Library, the fullest page, reaches row 8: the dialog is 20 rows (19 before). EPLAY.LOG says the
count at each opening.

Tested by `tests/hatari/settings_test.py`: EPLAY.INF's RIGSET=0 (the rigs' alone) opens Settings
on each page in turn, so each is seen opened fresh; on Library each other page is chosen in the
list (Library chosen again between), and each looks as it did opened fresh over the whole dialog,
0 pixels apart, on Falcon-4:256 (TOS 4.04) and on the STE (TOS 1.62); the count 0 at every
opening.

## 1.66's speed against 1.65, and the synth's damaged blocks (2 Dec 2026)

- **The synth on the DSP: a damaged block's counts as the model's.** gms.a56 read a block's voice
  count and a voice's points as signed words, the model (src/gmsdsp.c) unsigned. A block found where
  none was (the DMA's words out of step), its voice count $8000 or more, went past "more than 32
  voices: none" as negative, and the render went round some eight million voices: the DSP silent for
  seconds from the play's start, the stop unanswered. Both are held now as the model holds them;
  tests/dspgms renders seven damaged blocks, each within its time and bit for bit the model's. On a
  Falcon where the synth's input comes out of step, the DSP now keeps running and its log gives the
  first block as it came and the words passed over finding blocks: what is left to find there.
- **Accepted by the owner (2 Dec 2026):** the STE's start with 8 files given, 1,960 ms in 1.65,
  2,030 in 1.66 (over the guidelines' 2,000), every other row of the three configurations within a
  tick of 1.65's. It came with the fonts commit (09b603a: 2,050; a17e195 2,035), and follows sizes
  and not work: none of the fonts' code runs at that start on an STE (the system font chosen), that
  commit with prefs.c's changes alone taken back (code that runs only at the quit) reads 1,965, code
  or data padded by the same sizes 1,960, and 1.65's queue size alone given to 1.66 (946,488 bytes
  against 935,112: free memory / 3) 2,015. The stretch that grew is the list's files read, a file a
  turn (180 -> 240 ms, and a turn more).

## The synth on the DSP: the words before its first block (2 Dec 2026, after 1.66)

On a real Falcon the matrix gives the DSP's SSI words (zeros) from PLAY until the sound DMA plays:
some 50,000 at 49170 Hz, a quarter of a second. The DSP passes over them hunting its first block, and
its count of words passed over included them, so 1.66's judge ("more than 2048 a second: its input
out of step") sent the synth to the port a second in, though every block after came in step and in
time (none late). Hatari's crossbar gives the SSI nothing before the DMA plays, so the rigs never
had such a lead. dspgms.c keeps the count as the DSP's first report of it gave it (the words before
its first block, logged apart) and the judge takes only those after. EPLAY.INF's GSDTEST=2 (the
rigs') writes 32 empty blocks, no GMSD_MAGIC, before the first: play_test's midsyn with it checks
that the judge's count leaves those out (1.66's build fails it: its count 25461 with 17018 of them
before the first block). Hatari's DSP still falls behind with the synth itself (its blocks late),
so whether it is kept there is not the rig's question; a stream with a lead on the DSP is
tests/dspgms's (8192 leading words, every block found, bit for bit).

## A stream's bit rate: its frames', not its first frame's (2 Dec 2026, after 1.66)

A library song's MP3 (Jellyfin's universal audio, its file as it is) often starts with a Xing or Info
frame written at a low rate (a 256 kbit/s VBR file's at 64), or, VBR without one, with a quiet frame
at a low rate. EPlay took a stream's rate from its first frame and never read the header frame there
(a station has none), so the queue's lead was taken at four times what it held: the start's 3 s
buffered as 23 KB, under one second of the music; the turns stopped reading a stream at "4 s" ahead,
some 1 s; and the info line said 64 kbit/s. A slow network, or a long turn (a large cover decoded on
the 68030), could run that queue dry. Now:
- at the start, a stream whose first frame is a Xing, Info or VBRI frame (mp3_info_is) takes the
  next frame's rate;
- as it plays, net_rate takes the rate from the last 32 frames sent (where each was in the stream)
  once a second, and where that differs from the one taken by a quarter, takes it (a VBR file with
  no header frame, a station's change), the log and the info line ("VBR") with it.
lib_test's vbrhead and vbrnohead: a 256 kbit/s song whose first frame is a 64 kbit/s Xing frame, or a
silent frame of sound at 64; 1.66 buffers 23 KB and keeps 64 in both, this buffers 94 KB for the
first and finds 256 within a second for the second.

## 1.67's speed against 1.66 (2 Dec 2026)

The paired run (speed.py, two boots each, 1.67 against 1.66 at the shipped layout): Falcon-4:256
with NVDI 77 rows and Falcon-4:16 76 rows, none slower beyond a tick. The STE was slower at one
row: the start with a CD-quality WAV playing, 1,835 / 1,885 ms against 1,805 / 1,805. Bisected:
01d11a1 (the synth's lead) 1,805; 8ec9567 (a stream's bit rate as its frames come) 1,885. Nothing
of 8ec9567 runs at that start (net_rate returned at its first test, and an STE has no DSP), so it
was the layout. net_rate is now built for the DSP's editions alone (6e2e665), and the STE reads
1,805 / 1,805, its 53 rows within a tick of 1.66's (the 8 files' start 2,030 in both, as accepted
for 1.66). EPLAY.PRG and EPLAYFB.PRG are byte for byte the gated candidate's.

## Settings: no heading over a page, no log (3 Dec 2026; the guidelines' 3.1 and 6.4)

The family's Settings standard changed again (AERA-Atari 980d6ab, common 1483590): no heading and
no line over a page (the list's black bar names it), a page's settings from row 2; no explanations
in the dialog, only labels, ticks, fields, choices and their units, each explanation in the guide's
Settings chapter (EPlay's were there already); no Advanced page, and Write a log out of Settings,
in the Options menu alone (LOG= as before). EPlay's Files page keeps "Use the system file
selector"; Library's "Its MP3 for the Falcon:" is its radios' label and stays. The dialog is 18 rows
(20 before): Library, the fullest page, to its row 8 from row 2, and the row of air.

## The synth on the DSP: dense passages (3 Dec 2026, after 1.67)

A reported fault: on a 50 MHz 68030 the synth on the DSP played a piece for a minute, then a
dense passage (many notes held, high up) crackled and EPlay went on to the MIDI port. In 1.67 the
68030 writes each voice's points into every block (384 a second): the copying and each voice's
setup about 70 % of its work for the synth, the control (envelopes, pitch: v_update) about 23 %.
With 16 voices of a dense passage a block held 491 of its 512 words and some voices were left out
of it. The 68030 behind: underruns, the DSP's input out of step, a fault, the port. The work, in
four steps:

1. **A rig case made from scratch** (play_test's middense, not in the default set): a type 0 file
   play_test writes, eight channels of strings, choir, pad, piano, flute, organ, brass and violin
   from C5 to C7, a note every 125 ms held 3 s, and drums; 30 s on the synth on the DSP. It passes
   kept, with no underrun, no fault and the piece played to the end. tests/hatari/gsdcpu.c
   (GSDCPU.PRG) times the 68030's side as SYNTH.OVL builds it, 16 such voices, the control and
   the blocks apart, and checks its blocks against 1.67's word for word (tests/gmsynth/gmsdref.c).
2. **The copying in runs** (put_points): a voice's points copied between the loop's end and the
   sample's, no test a point; long words where every point goes. Its output is 1.67's word for
   word; the gain was small (the copying's cost is in each voice's setup and the cache's misses,
   not its loop). The divisions in step_of were already multiplies (the compiler's).
3. **Fewer voices, not the port** (gms_most; play.c's gsd_budget): each half second, the 68030's
   share over 45 %, an underrun, or a voice left out of a block for its room, and two voices fewer
   sound (four past 60 % or on an underrun), four at the fewest; the voices over the limit end at
   once, those let go first (the quietest), then the oldest notes, each its gain ramped to 0.
   Under 30 % for 4 s, one more, back to the 16 it started with. Not a fault, not "too slow": the
   2 s judge waits while the voices come down, and only at the floor do the share and the
   underruns judge it (a share the fewer voices bring under the limit is kept).
4. **A voice's loop kept on the DSP** (gmsd_write_c, GMSD_CACHED and GMSD_LOAD in gmsdsp.h): each
   new note whose loop is 16 to 4094 points gets its own slot in the DSP's Y memory ($0200-$1FFF,
   $2800-$3FFF: free in gms.a56), and its loop goes there once, 128 points a block, first in the
   block (72 words at most, so that a crowded block still loads). Once all of it is there, the
   voice in its loop is a header of 8 words; the DSP reads its points from the slot, its place
   wrapped by the loop's points, and no point is skipped for a high note (no 2^dec). A slot is a
   voice's own, not shared, and its load has a tag: a lost block silences that one note at most,
   never another's sound. The strings', choir's and pads' loops (11-16K points) are sent as before.

Measured (Hatari): GSDCPU on a 32 MHz 68030 from TT RAM, 16 dense voices, a second of blocks:
the blocks 560 ms, 491 words a block in 1.67's way; with the loops kept 500 ms, 363 words, 3778 of
6144 voice-blocks cached. middense on Falcon:256: 1.67's way the tick 48 % of the 68030 and some
voices left out; now kept, no underrun, played to the end, fewer voices 3 times and 10 at the
fewest, 46,709 voice-blocks from loops kept. The DSP (tests/dspgms, bit for bit against the model,
cached voices, loads, damaged entries and the stream): with EPlay's 16 voices the longest block
75.5 % of its time. Against the CPU's engine a high piece correlates 0.98 with the loops kept,
0.87 without. On Falcon-4:16 the case fails at its start before and after alike: Hatari's 4 MB
Falcon has the DSP behind (as noted for midsyn), not the 68030.

## 1.68's speed against 1.67 (3 Dec 2026)

The paired run (speed.py, two boots each, 1.68 against 1.67 at the shipped layout, the faster boot of
each row): Falcon-4:256 with NVDI 79 rows and Falcon-4:16 78 rows, none slower beyond a tick (the mini
player's start on Falcon-4:16 540 against 560 in both boots: the same two once-a-second timer gaps in
the whole session, 45 ms in all in both, the second before the screen came to rest in 1.68 and after
it in 1.67). The STE was slower at one row: the start with a CD-quality WAV playing, 1,830 / 1,875 /
1,830 ms against 1,805 / 1,805 / 1,805. Nothing that runs there changed: the STE's edition differs
from 1.67's in the Settings dialog and the file picker's loop alone, every function at that start the
same code at other places, and the whole WAV session's timer gaps summed a little less (6,985 / 7,005
ms against 7,020 / 7,040). Neither the queue in steps of 32 KB (1,830), the program padded to 1.67's
size, its queue 1.67's to the byte (1,835), nor play.c's functions padded back to 1.67's places
(1,840) gave 1,805 again. **Accepted by the owner (3 Dec 2026)**, as the STE's start was for 1.66.

## A WAV or AIFF on the FDI: the Falcon's own output silent (3 Dec 2026, after 1.68)

A WAV or AIFF at a rate the FDI was set to (44.1 or 48 kHz) was played by the sound DMA on the FDI's
clock to the DSP port and to the codec (`DAC | EXTOUT`): the port's sound was whole, the Falcon's
analogue output digital noise, the codec on a clock it can't play on. An MP3 there, and a WAV the DSP
resamples, had gone to the port alone since 0.9, when the codec on the FDI's clock played white noise
the same way. One rule now (`atari/sndroute.h`, `snd_to_dac`) for every way of playing: the codec
on the Falcon's clock, or on an external clock with no FDI's driver (a clock alone, as Cubase Audio
plays there); with the FDI's driver, the port alone. `make test` checks the rule (tests/snd/test_route)
and that every `Devconnect` on the external clock in atari/snd.c goes through it but the clock's
measure (its adder off) and the FDI's lines set as Cubase Audio sets them (tests/snd/route.py, which
fails on 1.68's snd.c). Hatari has no external clock, so no rig plays this path.

**1.69 was not enough** (the owner, 4 Dec 2026: the analogue output still gave noise in FDI mode). The
matrix keeps each destination's source until a `Devconnect` names that destination: sending the sound
to the port alone left the DAC on the source it had, the DMA from TOS's start or from a play on the
Falcon's clock, now running on the FDI's. Now `snd_route` (`atari/sndroute.h`) plays every way through
one place: where the codec can't take the sound, the DAC is given the ADC on the Falcon's own clock and
the codec's adder takes nothing (silent; the volume's mute and this kept apart, `adder_set`), then the
sound goes to the port; on the Falcon's clock the DAC takes it again and the adder is as the volume has
it. The sound given back (`snd_give`) and the YM2149 heard through the codec (`ym_begin`) end it.
`tests/snd/test_route` plays sequences against a model of the matrix (each destination's source, each
source's clock) and finds 1.69's way noisy: a WAV on the Falcon's clock then one on the FDI's, and the
FDI's clock alone from TOS's start.

## The Performance window (decided 3 Dec 2026 as the Load window, after 1.68)

Named the Performance window on 4 Dec 2026 (the owner: "Load" wasn't clear), View > Performance. A
click in it (let go over it) makes it one line, the owner's choice from four mockups: the processor's,
the DSP's and the music ready side by side, meters of 10 segments 6 pixels wide, the music ready's bar
40 wide, the figures beside them ("24%", "3.4s"), no scales, no second line, no footer; 462 x 24
pixels of work at the Falcon's 8 x 16 cell. A click again, the whole window, in the same place (moved
inside the desk if it no longer fits). `LOADWINDOW=x,y,open,line` keeps the form (1.69's three
numbers: the whole window). The full window's footer says "Click for one line." when nothing else
needs saying. The rigs' lines keep the old name ("EPLAY load ...").

View > Load opened a window of its own (the owner's choices, 3 Dec 2026: its own window, the music
ready kept in it, its place and whether it is open kept in `EPLAY.INF` as `LOADWINDOW=x,y,open`).
It shows, each second, the processor's share and, on a Falcon, the DSP's: 25 segments of 4 % each,
green to 60 %, yellow to 84 %, red beyond, unlit ones dark grey; the figure; the most in the last
10 s, a segment held lit. Then the music ready ahead, a cyan bar on a scale of 1, 2, 5, 10, 20, 30 s,
1, 2, 5, 10 min and on, the step at or over the most ahead seen in this play, and no more than the
queue holds (4 Dec 2026: on the queue's whole, a station's scale read some 500 s and its bar was a
sliver). One line a row, bold, but the DSP's, whose second line says what it does, in the dark grey pen
(black under 16 colours) as the footer is, not the VDI's light effect (the owner, 4 Dec 2026) (the owner, 4 Dec
2026: no "most" figure, no lines under the processor and the music ready, a smaller window). The
small figures of the scales put the VDI's text height back at once: the list's rows, the bar and
common's dialogs take it as set (4 Dec 2026, rows drawn in the small size; `load_test` checks the
height the window leaves, and a 32 kbit/s MP3's scale, the queue minutes long). Under
16 colours the colours are patterns (half, three quarters, solid; an unlit segment a dot). The look
is `play_load` once a second from GEM's turn; only the segments and figures that changed are drawn
again; shut, it costs nothing (the queue's fill is timed only while it is open: two reads of the
200 Hz clock a turn).

- **The processor:** the tick's share (its own clock, as the log's) and GEM's turns filling the queue
  or making the synth's records (the 200 Hz clock, unbiased over many turns). Not GEM's or other
  programs' time: the sound's own.
- **The DSP, an MP3 or a resampled WAV or AIFF** (`dsp/mp3.a56`): the time it waits, as the SSI's
  words played meanwhile. A wait for a packet, for the SSI's half or for the resampler's region
  notes the transmit pointer (r7) as it starts waiting (`V_IW`) and calls `idlex` as it ends, which
  adds its advance (modulo the ring) to `V_IDLE`; nothing is added in the wait's turns, which poll
  the host's port (`pkpoll`: Hatari raises no host interrupt for a word, and a slower turn there
  was a stream's start 10 to 20 ms later on Falcon-4). Only a wait that waits does either, as the
  turns' count before it: a gapless drop's join keeps b over a `getpkt` whose packet is in already
  (`make dsptest`'s SIMDROP cases broke when it didn't). XSTREAM's wait for its input comes back
  after every sample, so it counts each turn instead (`idlew`). The status word carries it in 32s; the host adds half a step a frame and divides by
  the words played (2 a frame at the output's rate). Counting the waits' turns, as before, was 2.3 µs
  a turn in the stream simulator's waits for the SSI and far less where it waits for the host's
  packets: Hatari's Falcon showed a 320 kbit/s MP3 at 13 % where the simulator, timing it, had 88 %.
  The stream simulator now prints the share (87 % for its 320 kbit/s file, 96 % resampled; at
  `SIMLOAD=75` 65 %: three quarters, as it should be) and fails when it isn't between 0 and the whole.
- **The DSP, the internal synth** (`dsp/gms.a56`): its third report, the transmit words gone by while
  it made its blocks (`$a00000`, 21 bits running on), over the words played (4 a frame).
- **The VGM chips on the DSP** (4 Dec 2026, after 1.69; `dsp/sn.a56`, `opn.a56`, `opl.a56`): the
  transmit's words gone by while the ring was full (the wait for room, as the MP3 decoder's): each
  sample's end notes r7 (one move), each pass of the wait adds r7's advance since and notes it again.
  STATUS carries it, /16, 13 bits running on, in bits 11-23, the least lead staying in bits 0-10
  (OPN and OPL's 15; SN's new 12, two words in, one back), asked by the tick every 100 ms as before
  (SN's from `dspsn_poll`), the request's 200 Hz time kept with the count; the window takes the words
  over two answers' times, 2 a sample at the SSI's rate. The processor's row for a VGM is its own
  tick's time (`vp_tick_us`: Timer A's microseconds), not play.c's. The count's two words first sat at
  OPN's X:$84-$85, which were PLX and PREVL (declared further down): left and right came apart in
  `tests/dspopn/play.c`, every placement of the count "timing" until the addresses were looked up;
  now $86-$87 (OPL $F0-$F1, SN $15-$16). `tests/dspopn/play.c` and `tests/dspsn/sim.c` ask STATUS as
  the 68030 does and fail when the spare time isn't between none and all: FB6.VGM busy 42 % at
  24,585 Hz, 36 % at 48 kHz, 26 % at 44.1 kHz; SN's tone 34 % at 49,230 Hz.
- **Music ready:** the queue for a file or a station (its most: the whole queue), the synth on the
  DSP's records made ahead (its most: 12 s); none for a VGM on the YM2149 or MIDI to the port.

`tests/hatari/load_test.py` opens it from `LOADWINDOW=`, plays a WAV, an MP3, a MIDI file and a VGM
on each chip the DSP plays (`vgm`, `vgmsn`, `vgmopl`: Falcon-4:256, the DSP 40, 35 and 40 %, the
68030 9 to 12 %), checks
each second's figures (its `EPLAY load` lines on the console), and that the place is kept after ^Q.
Falcon-4:256: the resampler 26 %, a 320 kbit/s MP3 51 %; the reference Falcon, the synth 11 % of the
DSP and 39 % of the 68030 (its voices cut to 10 of 16 there, as `GSD_SHED` does); the STE, a WAV 40 %
of the 68000.

The window's code and the INF key moved the code that draws EPlay's window on the 68030's caches:
the start in the mini player came out 20 ms slower on Falcon-4 (595 to 615 ms, three runs out of
three) and the first window 10 ms, the play side alone (play.c, the DSP's figures) not at all
(590). The 68030's pads (`atari/pad.S`) are made again, now against 1.68's map, the first round
since 1.63's: every section both hold at 1.68's place mod 256 (but a run of the data between two of
the window's new variables); the mini start 595 and 605 again.

## The sound layer in common (5 Dec 2026, after 1.70)

EVideo plays sound too, and the family copies nothing from another app, so EPlay's sound layer moved
to common (AERA-Atari's `common/atari`): `snd.c/.h`, `sndfb.c`, `sndxb.h`, `feed.c/.h`, `feed.S`,
`feedfb.c`, `feedxb.h`, `ym.c/.h`, `sndroute.h`, `xalloc.h`, and a new `sndcall.h` (the XBIOS's sound
calls and their numbers); the route tests with them (`common/tests/snd`). EPlay links the common copy
unchanged. Its names: `snd_*`, `feed_*` and `ym_*` as before; the XBIOS-only builds' `sx_*` and `fx_*`
now `snd_xb_*` and `feed_xb_*`; the build switches `SND_XB_ONLY` (the FireBee's, beside `EPLAY_FB`)
and `SND_68000` (the STE's, beside `EPLAY_ST`); the tick's functions `HOT_CODE` (common's
`src/hotcode.h`, the same sections as `src/tickcode.h`'s `TICK_CODE`).

What is EPlay's alone stayed: `atari/snddsp.c/.h`, the FDI (its driver's sign, `snd_fdi_init` after
`snd_init`; its rate set as Cubase Audio sets it; its lines put back through common's weak
`snd_exit_hook`), the DSP's SSI to the matrix (`snd_dsp_out`, through common's `snd_connect`, the
same route as the DMA's plays), the rings to the DSP's receive (`snd_open_feed`, `snd_open_gms`, on
common's `snd_open_to`), `snd_rate_dsp`, `snd_ext_only` and the MFP's note for the log; the 68080's
test (`snd_is_080`, common's weak one) from `ui/cmp3.c`. `snd_init` answers in no program's words
now, with `snd_fail` for why; `ui/main.c` gives EPlay's two alerts as before. The code is 1.70's,
moved: the same logic on every path, the FDI's driver looked for just after the clock's
measure rather than before it (the measure doesn't read it).

Common's copy also has what EVideo asked for, beside EPlay's rings: `snd_formats` and `snd_rate_list`,
`snd_open_raw` (a ring of the caller's size in the DMA's own form), `snd_pause` and `snd_resume` (the
sound given back and taken again, the ring turned, the count kept), `snd_quiet` (silence where the
program falls behind). EPlay calls none of them, and the linker leaves them out: EPLAY.PRG,
EPLAYST.PRG and EPLAYFB.PRG built from the common copy are the same bytes with or without them.
On the common copy (before the re-pad against 1.70): `make test`, `make fbtest`, play_test on
Falcon-4:256 with NVDI (52 ok, 11 skipped: Hatari's DMA), the STE (53 ok) and TT:ttmed (53 ok),
cpu_test (5 ok), and the XBIOS's sound alone on the 68060 Falcons with and without the DSP (12 ok).

## The list kept for the next start (decided 13 Dec 2026)

Erez: when EPlay closes it keeps the list, and the next start carries on from the last session.
His choices: the list comes back ready, nothing playing until Play; the file it was on carries on
where it was left; always, no setting; files given at the start go at the list's end and the
first of them plays.

- **At Quit** (`keep_list`, before the sound stops): the list as an M3U, `EPLAY.M3U` beside the
  program, written as Save playlist writes one (`list_write`: each file's length and tags, paths
  relative to EPlay's folder where they are in it, stations and the library's lines as they are),
  with one line of EPlay's own after `#EXTM3U`: `#EPLAY:row,ms`, the row it was on (the one
  playing or paused, else the one selected) and where in it (a station: 0). Other players read
  the file as a playlist and pass the line over. An empty list leaves none (the old one taken away).
  `EPLAY.INF`'s `KEPT=1` says one was written (`KEPT=0` none): the start opens `EPLAY.M3U` only
  then, as an Fopen of a file that isn't there cost the STE's start with a WAV 60 ms (1,410 ->
  1,470) and Falcon-4:16's 20 (630 -> 650), in every pair against 1.75. The key is the same from
  one quit to the next, so `EPLAY.INF` is still written only when something changed.
- **At the start** (`restore_list`, before the files given): the playlist read as Open reads one,
  the row selected and shown, its tags read in the background as ever. Its path and place are
  kept; the first `play_now` of that path opens it there (`play_open_at`, the place `play_seek`
  gives `play_open`), and any first play clears them, so a file played after starts from its start.
  Files given at the start clear them too (they play from their start).
- **Where the place applies:** a file on the disk (MP3 on the DSP, WAV, AIFF, VGM, MIDI: wherever
  the position bar goes). A station plays live; a podcast's episode keeps its own place
  (`PODHEARD.TXT`); a library's song and a web track start from their start.
- **Tests:** `tests/hatari/kept_test.py` (play_test's keptquit, kept and keptgiven): a 10 s WAV,
  and where there is a DSP an MP3, quit after 4 s; started again with no files (nothing plays
  until Space, then from where it was) and with the file given (played at once, from its start).
- **The pads** made again against 1.75's map (`tools/mkpad.py`): every section at its place
  there mod 256.

## A library's songs not through the Gateway (14 Dec 2026, after 1.75)

With Options > Through the Gateway chosen, 1.75 asked every network address of the Gateway's radio
service, a library's songs too. The Gateway takes no address on the home network (its 403, "that
station is on the home network"), and a library's server is there, so no Jellyfin song played, and
no album picture came on the bar. A tester's log showed it. An address on the library's own server
(Settings: Library, `ns_lib_server` in `ui/netsrc.c`) is now always asked directly, as the library's
pages always were: the song in `open_url` and `ns_open` (its Range kept), its picture in `sart.c`.
Stations and episodes still go through the Gateway when it is chosen. `lib_test.py gateway` is the
case: the play case with the Gateway chosen and a stand-in Gateway that refuses every address; the
songs play from the stand-in Jellyfin and the Gateway is asked nothing.
