# The real-world cases

EPlay's rigs and speed runs play what users open, not only the small files made for each test
(the family's guidelines, 1.7). `make corpus` (`tools/fetch-corpus.py`) fetches these into
`build/corpus/`, checks each one's SHA-1, and makes the rest from them; nothing here is committed.
The small made-up files stay for the unit tests and the fault cases.

## Fetched

| File | What it is | What it exercises | Where it comes from |
|---|---|---|---|
| `fugue.mp3` | Chopin, Fugue in A minor, 2:40, 3.2 MB | the typical music file: VBR with a Xing header, 48 kHz joint stereo (resampled to a stock Falcon's 49,170 Hz; the FDI's 48 kHz as it is) | Musopen, *The Complete Chopin Collection*, archive.org `musopen-chopin`, CC0 |
| `ballade1.mp3` | Chopin, Ballade no. 1, 10:13, 12.4 MB | the heavy case: a long VBR file at 48 kHz, its length from the Xing frame, seeking across it | the same |
| `nocturne.mp3` | Chopin, Nocturne Op. 9 no. 2, 4:36 | an album's track | the same |
| `mazurka.mp3` | Chopin, Mazurka Op. 24 no. 2, 2:12 | an album's track at 44.1 kHz between 48 kHz ones (the rate changing in a list, gapless across it) | the same |
| `canon.mp3` | Chopin, Canon in F minor, 0:43 | a short track | the same |
| `story64.mp3` | *The Battle of Sempach*, LibriVox, 17:50, 8.6 MB | a podcast's episode: MPEG-2, 22.05 kHz mono at 64 kbit/s, a 56 KB cover in its ID3v2 tag, resume at a place | LibriVox, *Short Story Collection Vol. 065*, archive.org `shortstorycollection065_1701_librivox`, public domain |

## Made from them

| File | What it is | What it exercises |
|---|---|---|
| `fugue.wav` | the Fugue as a CD gives it: 44.1 kHz, 16 bits, stereo, 28 MB | the typical WAV: a big file read as it plays, resampled on the DSP on a stock Falcon |
| `fugue.aif` | the same as AIFF | AIFF's big-endian samples, its chunks |
| `fugue24.wav` | the Fugue at 48 kHz and 24 bits, 46 MB | the heavy WAV: a studio's file, 24 bits to 16, the most read from the disk a second |
| `chopin.m3u` | the five Chopin pieces as an album's `#EXTM3U` playlist | a playlist with its lengths and titles, a list of mixed rates |
| `mixed.pls` | MP3, WAV, AIFF and the story in a PLS | a list of every kind, one after another |

## Where the rigs use them

The speed rig (`tests/hatari/speed.py`) times them from 1.75 on, as kinds of their own beside its
made-up files: `cmp3` (the Fugue, the typical MP3) and `cmp3h` (the Ballade, the heavy one),
`cwav` (the CD's WAV) and `cwavh` (the 48 kHz 24-bit WAV), and `clist` (`chopin.m3u`, an album's
playlist), each with the session's start, dialogs, Pause, the position bar and the 10 s buttons.
`make corpus` first, or `EPLAY_CORPUS` naming a folder that holds them; an STE plays the WAVs alone.
The paired runs against the last release name the cases they timed.
