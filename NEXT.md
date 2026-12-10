# NEXT: where the 1.75 candidate stands (10 Dec 2026)

Work stopped here on 10 Dec 2026, to be picked up again. Delete this file in the release commit;
it does not go to `main`.

## The candidate

next-175 at the commit before this file (19da741b2): 588cf7093 (1.75's work) plus

- 1ae21bf09, the DSP's 2 s test: signed, and not while it waits for a station. It fixes "The DSP
  stopped answering" during play (the race in the test), and a station dry for over 2 s taken for a
  stall. The dry mark is GEM's, not the tick's: a mark in the tick cost the start of a real WAV
  10 ms on Falcon-4 (645 against 635).
- bea27cdcb and 19da741b2, the README's showcase picture and gallery (approved; they ride 1.75).

`make` has no warnings; `make test` passes. stream_test's pause, slow, stall, startfail, rough
and live all pass on Falcon-4:16. The pads are made against 1.74's map (`tools/mkpad.py`, then
`tools/padcheck.py`): every section is at its place mod 256, except crash.o's .text.add (+168).

## The gate (on 19da741b2)

Done: r01_play ok. The earlier candidate (0f46f3e9c, the tick mark) passed r01_play to r01_stream;
its only failure was r01_stream's gcm, the known limit (as on 1.74).

Still to run, in this order:

- r01_lib r01_save r01_midi r01_menu r01_font r01_settings r01_gsdtest (`EPLAY_RIG_INF=GSDTEST=1`,
  play_test midsyn) r01_gsdlead (GSDTEST=2) r01_load r01_scroll r01_dense (play_test middense
  Falcon:256) r01_inf r01_stream. All on Falcon-4:256 with `AERA_WITH_NVDI=1`.
- On Falcon-4:16: play, lib, save, midi, menu, settings, load, scroll, pcm and stream, plus one
  boot with NatFeats off.
- On STE:mono: play, lib, save, menu (wav aiff24 mid), settings, load and scroll.
- On TT:ttmed: play, save, menu (wav aiff24 mid), settings, load and scroll.
- Row 5, ARAnyM MiNT + XaAES (`common/tests/aranym/run.py`, at depths 32, 16 and 24: start, About
  box, quit cleanly), and mint_share.py.
- The triggered rows:
  - stream_test https on CT63:256 (with `EPLAY_RIG_INF=LOG=1`);
  - play_test (wav mp3 mini list), load_test and lib_test on Falcon:65536 with NVDI;
  - play060.py, and play060.py with `EPLAY_RIG_INF="MP3CPU=1;VGMCPU=1"` (vgm vgz vgmsn vgmopn vgmmd
    vgmopl mp3);
  - cpu_test.py (the FireBee stand-in);
  - `make fbtest`.
- Not run: TT:ttlow (EPlay needs a screen 640 wide); dirread (unchanged).

## The speed pairs (against 1.74)

How they are run: 1.74's programs under the current rig, two passes, with the corpus rows.

- Falcon-4:16: mp3 wav list mini add url cmp3 cmp3h cwav cwavh clist.
- STE:mono: wav list mini add url cwav cwavh.

Done:

- **Falcon pass 1.** The sum is 14,042 against 14,046 ms.
  - The start of a real WAV is 640 against 635, three times in three repeats: one tick.
  - Repeats of list, mini and add (candidate / 1.74 / pre-fix 588cf7093). Two of four were done
    before the stop; the rows are Next: the whole picture, Delete, Mini player: the whole window,
    and Add: the three:
    - repeat 1: 180 70 110 200 / 180 70 110 190 / 165 70 105 205;
    - repeat 2: 195 60 110 205 / 200 65 110 190 / 180 70 110 195.
  - Next is noise (1.74 had 200 in repeat 2).
  - **Add is to check**: 205, 200 and 205 against 185, 190 and 190, about +15 ms. It was seen
    before (the old "mini/Add +20-25 ms bisect": per commit the same, split chance on the STE).
    It needs more pairs; if it holds beyond a tick, find it or put it to the owner through the
    hub.
- **The earlier candidate's pairs (0f46f3e9c).** Falcon sums 14,016/14,074 against 14,037/14,053.
  STE 22,519 against 22,414, and in the second pass one of the candidate's list rows was missed.
  STE list repeats (3 pairs): the rig's drag case fails the same on both. Earlier STE Add and
  wav repeats were within a tick.

Still to run: Falcon pass 2, both STE passes, and the list/mini/add repeats (several pairs) on the
candidate.

## Then

1. The candidate report to the hub. It gives:
   - the gate;
   - the pairs, naming the corpus cases timed;
   - the pads;
   - the rig's Add, drag and double-click misses, the same on both sides;
   - the DSP stall's runs by name (gate175a vbrhead; 1.71's w_hn121 and w_da3; 1.72; 1.73's kk_6,
     ks_3 and w_hn118; the slow runs in the 1.74 and 1.75 gates and the rerun; the logging build's
     catch, s_last 20145, hz 20144), with the cause found and fixed;
   - the backlog: only AES-GCM on a stock Falcon (waits on the owner's hardware).
2. On the hub's go:
   1. Remove this file.
   2. `make`, `make test`.
   3. Fast-forward main to next-175, run `tools/bump.py`, commit "Release 1.75", push.
   4. Run the Release workflow with the notes below.
   5. Send the link to the owner (one line) and to the hub.

## 1.75's release notes (draft)

New
- TLS.OVL 1.25. While a secure station's data keeps coming, EPlay takes its next turn without the AES's timer wait, so a stream costs a stock Falcon less.
- File > Open URL keeps its last stations with the code EVideo uses, so the two programs keep them the same way. Nothing changes on screen.
- Resampling (a WAV or AIFF at a rate the sound chip lacks, the chips of a VGM made by the processor, MP3 on a 68060) now uses the family's shared code. The sound is the same, byte for byte, and it costs a little less on a 68060.

Fixes
- "The DSP stopped answering" could come while the DSP was playing normally: a timing slip in EPlay's own 2-second check read a just-decoded frame as one from long ago. EPlay then started the DSP again, a short gap in the sound; a second time within 20 seconds stopped the music. The check is now right.
- A station that stops sending for more than 2 seconds was also taken for a DSP that stopped, and ended the play. EPlay now waits for the station and plays on when its music comes again.
- On an STE, the alert that says this EPlay is for the Falcon and the TT lost the "d" of "and" in TOS 1.62's 30 characters a line. It now fits.
- When a station answers, EPlay gives the desktop a turn between the answer's head and its music, so the mouse and menus don't stall while it starts.

Known
- An https station that uses AES-GCM can't keep up on a stock 16 MHz Falcon: decrypting it takes most of the 68030. EPlay says the computer can't keep up; play it through the Gateway (Options > Through the Gateway).
