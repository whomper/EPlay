# EPlay

<img src="docs/icon16.png" width="96" align="right" alt="EPlay icon: a loudspeaker sending out a play triangle">

An audio player for the Atari Falcon, TT and STE: MP3 decoded on the Falcon's DSP, WAV and AIFF,
VGM game music, MIDI files, web radio and a Jellyfin library, in a GEM window. Written in C and DSP56001 assembly.

![EPlay on a Falcon in 256 colours (Hatari): an album of five tracks in the list, the first playing, with its cover, title and artist in the bar](docs/player.png)

## Highlights

- **MP3 on the Falcon's DSP**, or bit for bit through a SoundPool FDI at the file's own rate; gapless albums and ReplayGain.
- **Steady sound:** fed by an interrupt from memory, so menus, dialogs and other programs don't break it up.
- **WAV and AIFF**, 8 to 32 bits, and IMA ADPCM WAVs, at their own pitch at any rate, on the Falcon, TT and STE.
- **VGM game music:** the YM2149 on the Atari's own chip; the Master System's, Mega Drive's, AdLib's and Sound Blaster's chips on the Falcon's DSP.
- **MIDI files** on EPlay's own General MIDI synth (the DSP of an accelerated Falcon, a 68060, a 68080 or the FireBee), or to the synth on the MIDI port.
- **Web radio:** Icecast and Shoutcast stations, http or https, with titles and pictures, and Find station by genre, country and language.
- **The library:** a Jellyfin server's artists, albums, playlists and songs, as a list or a gallery of their pictures, and podcasts with no server at all.
- **Music from EWeb:** Bandcamp albums and tracks sent from EWeb play as a playlist, with their covers and lengths.
- **Playlists:** files, folders and `.M3U`, reordered by dragging, with Shuffle and Repeat.
- **Fonts and a mini player:** the lists in any fixed-width font NVDI or SpeedoGDOS has, and the bar alone in a small window.
- **The Performance window:** how much of the processor and of the Falcon's DSP the music takes, as colour meters each second, and how far ahead the music is; a click makes it a single line.

![EPlay's Settings on a Falcon in 256 colours (Hatari): the Playing page, with the Output, ReplayGain and MIDI files as buttons](docs/settings.png)

## Getting started

Download the latest `eplay-x.y.zip` from **[Releases](../../releases/latest)**, or on a FireBee
`eplay-x.y-firebee.zip` (the same names, built for its ColdFire), and unpack it into a folder of
its own. What each file is: [the guide](docs/GUIDE.md#getting-started).

Start `eplay.prg` (on an STE, `eplayst.prg`), or drop music files, a folder or a playlist on it.
**File > Open...** adds more, **File > Open URL...** plays a station, **Help > Keys...** lists the
keys. The guide ([docs/GUIDE.md](docs/GUIDE.md)) has the rest.

**Needs:** a Falcon030 with TOS 4.0x or EmuTOS, a TT, an STE or Mega STE, a FireBee, or a 68060 or
68080 machine ([which plays what](docs/GUIDE.md#getting-started)); a screen 640 pixels wide. The
original ST has no DMA sound and isn't supported. Web radio and the library need a network card
and STinG or MiNTnet.

## How it reaches the servers

EPlay reaches stations, Jellyfin and podcasts by itself (https with `tls.ovl`). **Through the Gateway** (the Options menu),
[AERA-Gateway](https://github.com/whomper/AERA-Gateway) on a Raspberry Pi also plays stations that
send AAC, Ogg or HLS, sent on as MP3, and finds the stations' logos. It is optional.

## Building

```sh
sudo apt install gcc-m68k-linux-gnu a56 python3 sox lame
make && make st && make test
```

More in [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Source

C for the 68000, 68030 and ColdFire, and DSP56001 assembly for the decoders and the chips: the
layout is in [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Tests

`make test` and `make dsptest`, with the Hatari rigs in `tests/hatari/` (`play060.py` runs them on a
Falcon with a 68060): see [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Licence

EPlay is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation, either version 2 of the License, or (at your option)
any later version. It is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [COPYING](COPYING).

Copyright (C) 2026 AERA | Erez Yaary. What it includes under other licences is in `NOTICES.TXT`.

---

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
