# EPlay - user guide

EPlay plays music on the Atari Falcon: MP3 on the Falcon's DSP (or through a SoundPool FDI, as
Cubase Audio does), and WAV and AIFF. It plays from a list of files, folders and playlists, one
after another, and the music goes on while you work in other dialogs and menus.

## Getting started

Both packages hold the same names; the FireBee's are built for its ColdFire.

| File | What it is |
|---|---|
| `eplay.prg` | the program: for the Falcon and the TT (and a 68060 or 68080 machine), or in the FireBee's package for the FireBee |
| `eplayst.prg` | the program for an STE or Mega STE (the standard package only) |
| `eplay.hyp`, `eplay.ref` | this guide, for EHypView or ST-Guide |
| `tls.ovl`, `cacert.pem` | the family's secure connections and the root certificates, for https stations, Jellyfin and podcasts |
| `tls060.ovl` | the secure connections built for a 68060 (a CT60 or CT63), used there instead of `tls.ovl` (the standard package only) |
| `midi.ovl` | MIDI files, loaded only when one plays |
| `synth.ovl`, `synth.dat` | EPlay's own General MIDI synth and its sounds (the Sonivox set) |
| `library.ovl` | the library window, loaded only when it opens |
| `mp3fpu.ovl`, `mp3int.ovl` | MP3 decoded by a 68060 or a 68080 where there's no DSP free, with an FPU or without (the standard package only: the FireBee's program decodes MP3 itself) |
| `fbprobe.prg` | for FireBee testers: says what the machine's sound can do, in `FBPROBE.TXT` (the FireBee's package only) |
| `notices.txt` | the licenses of the parts EPlay is made with |
| `icons/` | the desktop icons: `eplay.rsc` (`eplaynv.rsc` under NVDI with its own palette), or `eplay.icn` and `eplaymk.icn` for desktops that take them |

Each package's `eplay.prg` names the other package on the wrong machine.

- **Install:** copy `eplay.prg` into a folder of its own, such as `C:\EPLAY\`. It keeps its
  settings (`EPLAY.INF`), the list for the next start (`EPLAY.M3U`), its log (`EPLAY.LOG`, with Options > Write a log checked), the album art it has unpacked (`cache\`) and any
  `CRASH.LOG` beside itself. Copy `tls.ovl` and `CACERT.PEM` beside it too, for stations at
  https addresses (the FireBee's package has its own `tls.ovl`); on a CT60 or CT63, `tls060.ovl` as
  well.
- **This guide:** copy `eplay.hyp` and `eplay.ref` into `C:\GUIDES\`, or beside `eplay.prg`.
  **Help** in EPlay opens it in EHypView or ST-Guide.
- **Play something:** start EPlay and choose **File > Open...** (^O), or drop MP3, WAV or AIFF
  (or VGM, VGZ and MIDI) files, a folder or an `.M3U` playlist on EPlay's window or on `eplay.prg`. What you give goes
  into the list, and the first file plays. When EPlay quits it keeps the list, and the next start
  brings it back (see **The list is kept**, below).

**Needs:** a Falcon030 with TOS 4.0x or EmuTOS, or a TT, and a screen 640 pixels wide or more.
MP3 needs the Falcon's DSP; WAV and AIFF play on the Falcon's sound DMA, or on the TT's 8-bit DMA
sound (interpolated up to 50 kHz and dithered to 8 bits by the 68030). On a TT MP3 files show dim
in the list and are passed over. On an STE (or a Mega STE), start `eplayst.prg`, the 68000's
edition: WAV and AIFF (IMA ADPCM WAVs too) on its 8-bit DMA sound (a CD's 44.1 kHz at 50 kHz, the
nearest sample), its volume on the STE's own volume control; VGM files for the YM2149 on its own
chip; MIDI files out of its MIDI port. MP3 files and stations show light and are passed over (without a 68060 or 68080 board). While a CD-rate
file plays, the music takes about half of the 68000, so windows and menus answer slowly then
(EPlay is being made faster there); paused, they answer as usual. On a FireBee, install
EPlay's FireBee package (`eplay-x.y-firebee.zip`) and start its `eplay.prg`, the ColdFire's edition (a
first one, for testing): MP3, web radio, WAV, AIFF and VGM
through FireTOS's sound at 49.2 kHz, the ColdFire decoding and resampling them and making a VGM's
chips (a YM2149's music too: the FireBee has none); MIDI files on the synth or the MIDI port; the
library. A Falcon with a 68060 plays as any Falcon; where there's no DSP free (a Milan, a Vampire,
a CT60 whose DSP another program holds), a 68060 or a 68080 decodes MP3 and web radio itself, with
`mp3fpu.ovl` or `mp3int.ovl` (so far tested in emulation, not yet on a real 68060 or 68080). A Falcon with TT RAM (a DFB1 and the like) has room for very long
lists; a stock Falcon plays as well.

**What it plays:** MP3 (MPEG-1, 2 and 2.5 layer III, every bit rate, constant or variable); WAV
(PCM, 8 to 32 bits, mono or stereo); AIFF and AIFC (uncompressed). A file at a rate the Falcon's
clock hasn't, such as 44.1 kHz without an external clock, is resampled on the DSP and heard at its
own pitch.

## What EPlay does

- **Gapless.** One file follows the next without a break where their sound is the same (MP3s at
  the same rate, or WAVs or AIFFs of the same format), as an album's live or mixed tracks need:
  the next goes on in the same stream, and an MP3's encoder's own silence at the join (its delay
  and padding, from LAME's header) is left out on the DSP. Where the DSP has no time to spare for
  it (a 320 kbit/s file resampled, say), a few milliseconds of that silence may still be heard.
- **Steady sound.** The music is fed by an interrupt from a queue of seconds to minutes held in
  memory, so menus, dialogs, the file selector and other programs don't break it up. An
  accelerated Falcon (a DFB1 at 50 MHz) plays exactly as a stock one.
- **MP3 on the DSP.** The whole MP3 decoder runs on the Falcon's DSP56001, and the DSP plays what
  it decodes itself: the 68030 only hands it the file, a piece at a time, when the DSP asks.
- **Through the FDI.** With a SoundPool FDI on the DSP port, EPlay sets it to each file's rate
  (44.1 or 48 kHz, as Cubase Audio does) and the music goes out bit for bit. The Falcon's own
  output is silent meanwhile: its codec can't play on the FDI's clock.
- **At its own pitch.** A file at a rate the Falcon's clock hasn't, such as 44.1 kHz on a stock
  Falcon (49,170 Hz), is resampled on the DSP; a WAV or AIFF reaches the DSP through the sound
  DMA, so the 68030 has little to do. Only a file faster than 49,170 Hz (96 kHz) plays at the
  nearest rate the Falcon has, unless an FDI gives its rate.
- **Shares the DSP.** EPlay holds the DSP only while it plays through it, and gives it back on
  Pause and Stop: see [Settings](#settings).
- **VGM and VGZ.** Game music recorded as the sound chip's own writes: a file for the AY-3-8910
  or YM2149 (Atari ST, Amstrad CPC, MSX, ZX Spectrum music) plays on the Atari's own YM2149, the
  real chip, on the Falcon, the TT and the STE; a chip at another clock (the Spectrum's 1.77 MHz)
  is put at its pitch. The list shows the track, the game and the composer from its GD3 tag. A
  file with a loop plays it once more, its last 4 seconds fading out. A file for the SN76489
  (Master System, Game Gear, BBC Micro music) plays on the Falcon's DSP, through the Falcon's
  output or the FDI, the way an MP3 does (the DSP held only while it plays). A VGZ is unpacked
  first, into memory. A file for the YM2612 (Mega Drive and Genesis music: its six FM channels
  and its drums) plays on the Falcon's DSP at 24.6 kHz, or at half the FDI's rate through the
  FDI, with the Mega Drive's second chip, its SN76489, in the same program. A file for the YM3812
  (OPL2: AdLib and Sound Blaster music for the PC, MSX music: its nine FM channels, its four
  waveforms and its drums) plays on the Falcon's DSP the same way, and one for the YMF262 (OPL3:
  Sound Blaster Pro 2 and Sound Blaster 16 music: its eight waveforms, its four-operator voices
  and its stereo) too, at 16.4 kHz when it uses all 18 of its channels (24.6 kHz when nine). Where
  the DSP can't keep up with a file, it goes on at a lower rate from there, after a moment's
  break, and the bar shows the rate; the next file starts at the most again (so does a WAV or
  AIFF on the TT or the STE that the CPU can't keep up with, and an MP3 on the Falcon's DSP). While one plays, the
  keyboard's click and the bell are off. Music for another chip (an arcade board's) says so and isn't played
  yet.
- **MIDI files.** A `.MID`, `.MIDI`, `.KAR` or `.SMF` file (a Standard MIDI File, type 0, 1 or 2)
  plays on EPlay's own synth, or out of the computer's MIDI port to the synth or sound module you
  have connected there (**Settings, MIDI files**).
  - **The synth** plays the General MIDI instruments and drums from the Sonivox sound set in
    `synth.dat`, with `synth.ovl`, beside `eplay.prg` (both are in both packages). It runs on the Falcon's DSP, or
    on a 68060, a 68080 or the FireBee's ColdFire. On the DSP EPlay watches its first seconds: where
    the 68030 can't keep it fed (a stock Falcon, often), it goes on the slower way (the 68030's own
    synth where it is fast enough, else the MIDI port), the log saying why, and the next file goes there at once. When a song asks for more
    notes than the CPU can make in time, the oldest notes give way to the new ones; on the DSP, a passage too dense
    for the 68030 plays with fewer notes for a while (the oldest give way), and the rest of the song as written.
  - **The MIDI port** is on the ST, STE, Mega STE, TT, Falcon and FireBee; elsewhere EPlay says
    "This machine has no MIDI port." Each file starts with a General MIDI reset, and Stop, Pause
    and a file's end turn every note off on all 16 channels, so nothing of one song sounds on into
    the next; after a Pause or a move on the position bar, each channel is given the program and
    controllers the file has at that place. The volume is sent as the General MIDI master volume.
    EPlay sends nothing to the MIDI port while no MIDI file plays, so another program using the
    port is left alone.

  The list shows the file's first track's name. MIDI files need `midi.ovl` beside `eplay.prg` (it
  is in both packages).

## Windows and menus

EPlay has one window. **The bar** across its top shows what plays: the album art (unpacked on the
DSP, then kept in `cache\`), the title and artist from its tags, its bit rate and rate, and where
it plays: **FDI**, **DSP** or **DMA**.

- **Play/Pause**, the symbol in the middle (in the accent color), plays and pauses. The rings
  with "10" either side of it go 10 seconds back and forward in the file (as Left and Right do),
  and the arrows beyond them go to the previous and next file.
- **The position bar:** click or drag on it to go to that place in the file.
- **The volume** at the right: click or drag on it, or press + and -.
- **Tips:** rest the pointer on a control for a moment and a tip says what it does and its key
  (through BubbleGEM where it runs).
- **The info line** under the window's title says what EPlay is doing: "Playing", "Paused", the
  output's rate, or why a file can't play.

**The list** under the bar holds the files to play, with their title, artist, album and length (read
in the background, a file at a time). A click selects a row; a double click, or Return, plays it.
Shift+click adds a row to the selection or takes it out, Control+click adds the rows from the last
one clicked, and **Edit > Select all** (^A) selects them all; Del takes the selected rows out.
Press a row and drag it to move it in the list: a line between the rows shows where it goes, and
held above or below the rows shown, the list scrolls. The music goes on meanwhile.
A right click, or Insert, opens the row's menu (for all the selected rows, when the row is one of them). Make the window taller for more rows; its
fuller makes it as tall as the screen, and back. Where the AES can (MagiC, XaAES, N.AES), its
iconifier shows EPlay as its icon, with Playing or Paused under it, while the music goes on.
**The list is kept.** When EPlay quits, it keeps the list in `EPLAY.M3U` beside the program, with
the file it was on and where in that file. At the next start the list is back, that file's row
selected and shown, and nothing plays until you press **Play** (Space): the file then carries on
from where it was left (a station plays live, an episode from where it was heard). Files given at
the start (dropped on `eplay.prg`, or opened from the desktop) go at the list's end, and the first
of them plays from its start. To start the next time with an empty list, take every row out
before quitting (^A, then Del).

The first time, the window opens with six rows of the list, as the mini player's switch gives
it; `EPLAY.INF` keeps its place and height for the next start. The mini player keeps its own
place (it stays as small as it is).

- **File:** Open... (^O) opens **Add files**; Open URL... (Shift+^O) opens a web radio station;
  Find station... finds one by name, genre, country or language; Library... (Shift+^L) opens the
  library window (see [The library](#the-library)); Save playlist... (^S) writes the list as an `.M3U`, in the same file dialog as Open... (a name
  to save as, the folders and the playlists there; it asks before replacing a file, and the music
  goes on while it is open); Quit (^Q).
- **Edit:** Remove from the list (Del), the selected rows; Clear the list keeps only the file that
  plays; Select all (^A).
- **View:** Mini player: the window becomes the bar alone, and back. `EPLAY.INF` keeps it.
  Performance opens the **Performance window** (below).
- **Play:** Play/Pause (Space), Stop (Clr Home), Previous (Shift+Left), Next (Shift+Right);
  **Shuffle** plays the list in a random order, each file once a round, the list itself left as
  it is; **Repeat** goes round Off, All (the list again from its start) and One (the file again).
  `EPLAY.INF` keeps both.
- **Options:** Settings... (^,); Font..., the font of the list's rows, the library window's rows
  and gallery titles, and the bar's title and artist lines (the family's Font dialog: the system
  font and the fixed-width fonts NVDI or SpeedoGDOS has; menus, dialogs and everything else stay
  in the system font; `EPLAY.INF` keeps it); Direct connection or Through the Gateway, how a
  station is reached (see **Web radio**); Write a log, `EPLAY.LOG` kept beside EPlay (off until
  you check it; `EPLAY.INF` keeps the check).
- **Help:** EPlay help (Help), this guide; Keys..., EPlay's keys in a box.

A command that can't act now is grayed, and its key does nothing: Save playlist and Clear the list
with an empty list, Remove from the list with no row selected, Stop with nothing playing,
Previous and Next with nothing before or after.

**The Performance window** (View > Performance) shows how much the music takes of the machine, each second (each 5 seconds while another window is on top of it, a look at once when it comes back on top). The
first meter is the processor's share (68030, 68000 or ColdFire): the time the sound's own work
takes, feeding the sound and filling the queue, not what other programs or GEM take. On a Falcon
the second is the DSP's: the MP3 decoder, the resampler (a WAV or AIFF played at the Falcon's own
rate) or the internal synth (with its voices now, out of those it started with); "not in use" when
the DMA plays alone. Each meter lights a segment for every 4 %, green to 60 %, yellow to 84 %, red
beyond, with the figure beside it, and the most in the last 10 seconds (a segment held lit). Music
ready is how far ahead of the sound the music is: the queue for a file or a station, the internal
synth's notes worked out ahead, on a scale of 1, 2, 5, 10, 20 or 30 seconds or minutes that grows
to the most it has been in this play; none for a VGM on the YM2149 or MIDI to the MIDI port. On a mono or
four-color screen the colors are patterns. A click in the window makes it one line: the processor,
the DSP and the music ready side by side, without the scales; a click again brings the whole window
back. The window keeps its place and its form, and if it was open at the end it opens again at the
next start (`EPLAY.INF`).

**Add files** is EPlay's own file dialog. Choose the drive and the folder (or one of the last ten
from **Folders**), narrow the list by type and by a name mask (`*` and `?`), and sort it. Select
files and folders with a click, Shift-click or a drag; **All** selects every file. **Add** puts them
at the list's end: a folder with its subfolders, in the order of their names; a playlist's files in
its order. The first of them plays at once, and the list shows its row, as Open URL plays its
station. Return opens a folder when it is the only one selected, or nothing is. The music goes on
while the dialog is open.

**Dropped files** go into the list too: drag MP3, WAV and AIFF files, a folder or an `.M3U`
playlist onto EPlay's window from an AV desktop (Thing, Jinnee, Teradesk), or under MiNT and
MagiC.

**Playlists** are `.M3U` files, which other players read and write too. A line is a file, its path
whole (`C:\MUSIC\A.MP3`) or relative to the playlist's folder (`LIVE\A.MP3`, `..\B.MP3`). EPlay
saves each file's length and tags with it, and its path relative to the playlist's folder where it
is in it, so the playlist and its music can move together. A line can be a station's address
(`http://` or `https://`) too: it goes into the list as a station, named by the `#EXTINF` line
before it, and Save playlist keeps it. An address that is a whole file, not a live station (an MP3
at Bandcamp, as EWeb hands its tracks over), plays as a track: it keeps the playlist's name, shows
its length (the `#EXTINF` line's seconds), and the position bar, Left and Right, the 10-second
buttons and Pause go into it. A `#EXTIMG:` line with a picture's address, before or after its
`#EXTINF` line, shows that picture in the player.

## Web radio

**File > Open URL...** (Shift+^O) plays a station on the Falcon: type its address
(`http://radio.example.com:8000/live`, or a `.pls` or `.m3u` station list's), or choose one of the
last ten stations under it. The field keeps what was last typed in it. The station goes into the list, its name on its row, and plays. EPlay
gathers about three seconds of it first, so the network's pauses aren't heard, and connects again
by itself if the line drops, while what it gathered plays on. Esc or Undo stops a connection that
takes too long.

**File > Find station...** finds stations in radio-browser.info's directory: type words of a
station's name, choose a **Genre**, a **Country** or a **Language** (or leave them at Any), choose how
to **Sort** them (most votes, most listened, or by name), and press **Search** (or Return). Ten
stations show at a time, with their country, codec and bit rate; the arrows show the next ten. A
double click or **Play** plays the selected station; **Add** puts it in the list and leaves the
dialog open for more. On a Direct connection EPlay asks the directory itself and lists MP3
stations only; Through the Gateway the Gateway asks, and any station is listed (the Gateway
converts what isn't MP3). The last search is kept for the next time.

The bar shows the song playing (the station sends its titles) and the station's name under it;
**Live** and the time listened stand where a file's length would. Where the station names a picture
with its titles (some send each song's cover, some their logo), it takes the album art's place: on a
Direct connection EPlay fetches it and the 68030 unpacks it, which takes a few seconds (the DSP is
playing); through the Gateway it comes small and quickly. A station that names no picture shows
its logo when a Gateway's address is in **Settings** (on a Direct connection too): the Gateway looks
it up, and a station it knows none for keeps the disc. A picture seen before comes from `cache\`. **Pause** ends the connection,
and **Play** connects again and plays the station live from then. Station addresses in an `.M3U`
playlist play as its files do.

The **Options** menu chooses how a station is reached:

- **Direct connection** (the default): EPlay connects to the station itself. It plays MP3
  stations, at http and https addresses (https with `tls.ovl` and `CACERT.PEM` beside EPlay;
  the secure connection takes a few seconds more to start; its arithmetic is done on the DSP when
  no music holds it).
- **Through the Gateway:** the AERA Gateway fetches the station and passes it on as MP3, so
  stations that send AAC or Ogg, or HLS, play too. Give the Gateway's address and port
  in **Settings**. The Gateway's radio service comes with AERA-Gateway 1.33 (`aera-gateway install
  radio`); a station's picture through it with 1.34, and stations' logos with 1.36.
  Songs from your library (Jellyfin and the like) and their pictures always come straight from
  the library's server, as it is on your own network.

Web radio needs a network: STinG or MiNTnet with a network card. With STinG, set the **Delay** in
`STING.CPX` to 10 on a Falcon or TT; it polls the card that often. Web radio needs the Falcon's
DSP, or a 68060 or a 68080: on a TT or an STE without one, a station's row shows dim and is passed
over.

## The library

**File > Library...** (Shift+^L) opens the library window beside EPlay's. It browses a music
server's library (Jellyfin, chosen in **Settings, Library**) and podcasts, and plays them in
EPlay's own list. `library.ovl`, beside the program, holds it: EPlay loads it the first time the
window opens, so it costs nothing until then.

The tabs at its top are **Artists**, **Albums**, **Playlists**, **Songs** and **Podcasts**. Each row
shows a picture (the server's, fetched while the window is open) and two lines. Type in **Find**
and press Return to list only names with those words; Esc empties it, and Esc again goes back a
level. A double click or Return opens an artist, an album, a playlist or a podcast, listing
what is in it; on a song or an episode it plays it. **Play** at the bottom
plays the row selected: an album or a playlist replaces EPlay's list with its songs and plays
the first. **Open** and **Add** do as their names say for the row selected, and **Close**
closes the window.

**Gallery**, beside Find, shows the tab as pictures, 64 pixels square, each with its title
underneath; press it again for the list. Each tab keeps its own choice (`EPLAY.INF`), so Albums can
stay a gallery while Songs stays a list. In the gallery Up and Down move a line and Left and Right
a picture; a double click or Return opens or plays as in the list.

A library's song plays as a stream from the server. An MP3 on the server is sent as it is; any
other song the server makes MP3 at the bit rate chosen in **Settings**, so the DSP plays any file
the server holds. The position bar, Left and Right and the 10-second buttons go to a place in it,
as in a file. A saved playlist keeps the library's songs: they play
from the server named in **Settings**, which also holds the key the sign-in gave; the password is
never kept.

**Podcasts** needs no music server (with **Platform: None** the window opens on it). Type a
podcast's name in **Find** and press Return to search gpodder.net's directory, or type its feed's
address (`https://...`) to subscribe to it at once; a double click on a podcast found subscribes
to it. **Del** stops a podcast. The podcasts show how many new episodes each has (EPlay looks at
their feeds while the tab is shown); open one to list its episodes, each with its day, its
length and whether it is new, part played or played. **Played** marks the episode selected as
played. An episode is taken up where it was left the next time it plays, and the position bar
goes to a place in it where its server allows it. `PODCASTS.TXT` and `PODHEARD.TXT`, beside the
program, keep the podcasts and what was heard of them.

## Keyboard

| Key | What it does |
|---|---|
| Space | Play and pause |
| Left, Right | 10 seconds back and forward in the file |
| Shift+Left, Shift+Right | The previous and the next file |
| Clr Home | Stop |
| + and - | Louder and softer, a step of the volume bar (1.5 dB near the top, more lower down) |
| Up, Down | Select the row above or below |
| Shift+click | Add a row to the selection, or take it out |
| ^click | Add the rows up to the one clicked |
| Return, Enter | Play the selected row |
| ^A | Select every row |
| Del | Take the selected rows out of the list |
| Insert | The selected row's menu |
| ^O | Open: Add files |
| Shift+^O | Open URL: a web radio station |
| Shift+^L | The library window |
| ^S | Save playlist |
| ^, | Settings |
| ^Q, ^U | Quit |
| Help | This guide (without a help viewer: the keys) |
| Esc, Undo | Stop connecting to a station |

In the library window: Up, Down and Clr Home select a row; Return opens it or adds it, or searches
when **Find** has new words in it; Esc empties **Find**, else goes back a level; Del stops a
podcast.

While a station connects, Esc or Undo stops it. In a dialog, Esc and Undo cancel (in a text field, Esc empties it and Undo cancels), Return
chooses the default button. The same keys work in the
mini player, but for the list's (Up, Down, Return, Del, Insert): it shows no list.

## Settings

**Options > Settings...** (^,) has four pages, chosen in the list at its left (or Tab to the
list and Up or Down):

**Playing** chooses the **Output**, how EPlay plays the music:

- **Auto:** the FDI if its driver answers, else the DSP.
- **FDI:** a SoundPool FDI on the DSP port, set to each file's rate (44.1 or 48 kHz), as Cubase
  Audio does. Through the FDI the music is always whole. Grayed when its driver isn't loaded.
- **DSP:** the Falcon's own output, at 49,170 Hz without an external clock. An MP3 the DSP can't
  keep up with there goes on by itself at 32,780 Hz, up to about 15 kHz; the info line shows the
  rate.

**ReplayGain** (on the Playing page too) evens out the loudness of the files from the gain their tags give (ReplayGain's
values, or LAME's own): **Off**; **Track**, each file evened out on its own; **Album**, an album's
own quiet and loud songs kept; **Auto** (the start), the album's gain while the list plays in
order and the track's while it is shuffled. A file is made louder only as far as its peak lets it
go without clipping, and not at all when its tags give no peak; on an STE it is only made
quieter. A file with no ReplayGain values plays as it is.

**MIDI files** (on the Playing page too): **Synth**, EPlay's own (the start, where the machine
has it), or **MIDI port**. A choice the machine hasn't is grayed: the synth in the STE's edition,
the port on a machine without one.

**Library** chooses the music server: **Platform** (None, the start, or Jellyfin), its **Server**
address (`http://192.168.1.x:8096`), the **User** and the **Password**, then **Sign in**; the line
beside it says whether EPlay is signed in. Only the key the sign-in gives is kept, never the
password; changing the server or the user signs out. **Its MP3 for the Falcon** is the bit rate
the server makes a song that isn't an MP3 into: 128, 192 (the start) or 320 kbit/s. An MP3 is
sent as it is.

**Files: Use the system file selector** (off at the start): Open... and Save playlist... open the
system's own file selector (TOS's, or Selectric, FreeMiNT's, MagiC's) instead of EPlay's file
dialog. It gives one file at a time and shows every file in the folder, and the music pauses while
it is open.

**Gateway** is the same page as in the other AERA programs. **Direct connection: TLS on this
Atari** (68020 or better; in the STE's edition **Direct connection** alone; checked, the start) is
the Options menu's Direct connection, the two kept in step: EPlay reaches stations by
itself (with TLS for an https station on a 68020 or better; the STE's edition has no TLS, so it reaches http stations only, and plays them only with a 68060
or a 68080: see [Web radio](#web-radio)).
Unchecked, stations go **Through the Gateway**, whose **Address** and **Port** are under it: the AERA
Gateway's. The port is a number from 1 to 65535 (the Gateway's radio service: 8580); left empty it
is 8580.

A change of Output or of MIDI files takes effect at the next Play. `EPLAY.INF`, beside the program, keeps
the settings with the volume, the window's place, the mini player, Shuffle, Repeat, the font, Write a log,
the Add files dialog's folders, the way stations are reached, the last ten stations and the last
search, the library window's place and each tab's view, the Performance window, and the library's
server, user and the key its sign-in gave (never the password).

EPlay holds the DSP only while it plays through it, and gives it back on Pause and Stop. When
another program has it, an MP3 says so ("The DSP is in use by another program.") and a WAV plays
at the nearest rate instead.

## Troubleshooting

- **"The DSP is in use by another program."** Another program holds the Falcon's DSP: close it,
  or pause what it plays, and press Play again.
- **The music plays a little fast or slow.** A WAV or AIFF at a rate the Falcon hasn't is
  resampled on the DSP; when the DSP is in use by another program it plays at the nearest rate.
- **"The list is full: no memory for more files."** The list needs memory left over after NVDI
  and the accessories. EPlay always leaves 40 KB of ST RAM for the AES. A Falcon with TT RAM has
  room for thousands of files.
- **The FDI is grayed in Settings.** Its driver didn't answer: load the FDI's program at boot.
- **"The station doesn't answer."** Check the address, and that the network is up (STinG or
  MiNTnet). Through the Gateway: **"The Gateway doesn't answer: is it on?"**
- **"The station sends AAC: play it through the Gateway."** (or Ogg, or HLS) EPlay plays MP3
  stations directly; choose **Options > Through the Gateway** for these.
- **"A secure station needs TLS.OVL and CACERT.PEM beside EPlay."** The station's address is
  https (or it sends EPlay there): copy both from EPlay's release beside `eplay.prg`.
- **"This computer can't keep up: try the Gateway."** The station sends more than this computer
  can decode in time (an https station's encryption takes most of the work). Choose **Options >
  Through the Gateway**: the Gateway receives the station and passes it on as plain MP3, which
  takes far less of the computer.
- **"The station is sending too slowly."** The station or the network gives less than the music
  needs, so the sound breaks up. Try again later, or the station's lower bit rate if it has one.
- **"There's no network: EPlay needs STinG or MiNTnet."** Web radio needs a TCP/IP stack and a
  network card.
- **A station stops now and then.** The network fell behind for longer than the three seconds
  EPlay gathered. EPlay waits for the station, and the music goes on when it comes again; the
  info line says whether the station or the computer was behind. With STinG, check the Delay in
  `STING.CPX` (10 on a Falcon).
- **"The DSP stopped answering."** The DSP gave no sound for two seconds while EPlay was feeding
  it: EPlay starts it again where the music was, a short break; a second time within 20 seconds
  the music stops. Another program may have taken the DSP: close it and press Play.
- **"The DSP didn't answer."** The DSP didn't take EPlay's decoder, so the file doesn't play.
  Another program may hold or have left the DSP in use: close it, or start the computer again.
- **"Another program is using the sound."** or **"EPlay can't play: the sound is in use by
  another program."** Another program holds the sound system: stop or close it, then press Play.
- **"There isn't the ST RAM to play."** The sound plays from ST RAM, and too little is left:
  remove accessories or a RAM disk, or start EPlay before other programs.
- **"The FDI's driver is there, but no clock came from it."** The FDI's program is loaded but
  gave no 44.1 or 48 kHz clock: check its cable and its program's settings; `EPLAY.LOG`
  (Options > Write a log) says what EPlay found.
- **"The station isn't there (404)."** The address is wrong or the station has moved: find it
  again with **File > Find station...**.
- **"The station needs a secure connection: play it through the Gateway."** On an STE, which
  has no TLS, an https station plays only through the Gateway.
- **"The Gateway doesn't answer: is its radio service on?"** The Gateway is reached but its
  radio service isn't: `aera-gateway install radio` on the Gateway's computer.
- **"The Gateway has no station search: update it."** Find station through the Gateway needs a
  newer AERA Gateway; or choose **Options > Direct connection**.
- **"No station found."** Nothing in the directory matches: fewer words, or Any for the genre,
  country or language.
- **"The library needs LIBRARY.OVL beside EPlay."** Copy `library.ovl` from EPlay's release
  beside `eplay.prg`.
- **"Not signed in to the library: sign in in Settings, Library."** or **"This song is from a
  library: choose its platform in Settings, Library."** The library's songs play from the
  server named in **Settings, Library**: choose the platform, then **Sign in**.
- **`EPLAY.LOG`**, beside the program, once **Options > Write a log** is checked (off until then:
  EPlay writes nothing to the disk without it), says what EPlay found and did: the external clock and how it
  set the FDI, each file's format and length, how playing ended, how the DSP and the 68030 kept
  up, and how each connection to a station went (the secure connection's steps among them). Each
  run adds to it, as in the family's other programs, each line with its time. Please send it, and
  any `CRASH.LOG`, with a report.

## About

EPlay is by AERA | Erez Yaary, one of the AERA family of Atari programs (ECal, EContact, EMail,
EFTP, EHypView, ClaudeST, EWeb, EUpdate, EPDF and EPlay), which look and behave as one.

Its MP3 decoder runs on the Falcon's DSP56001, written for EPlay and tested bit for bit against a
model of its arithmetic, which is held to the MP3 standard's full accuracy. EPlay is free software
under the GNU General Public License, version 2 or later; `notices.txt` names the licenses of the
parts it is made with.

The source, the releases and the design: github.com/whomper/EPlay
