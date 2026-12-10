# EPlay

<img src="docs/icon16.png" width="96" align="right" alt="EPlay icon: a loudspeaker sending out a play triangle">

Your Atari as today's music player: your MP3s, internet radio, your own music server and podcasts,
in a GEM window, on a Falcon (stock, or accelerated: a DFB1, a CT60 or CT63), a TT, an STE, the
FireBee or the V4SA. The music plays on steadily while you carry on working.

![EPlay on a Falcon in 256 colours (Hatari): an album of five tracks in the list, the first playing, with its cover, title and artist in the bar](docs/player.png)

## Highlights

- **Your MP3s on a Falcon.** The whole decoder runs on the Falcon's DSP, so the 68030 stays free; albums play gapless, at their own pitch and at an even volume (ReplayGain).
- **Internet radio from around the world.** Find a station by genre, country or language, or type its address; you see the song playing and its cover, http or https.
- **Your music library and podcasts.** Browse a Jellyfin server's artists, albums and playlists as a gallery of covers, and follow podcasts with no server at all: each episode picks up where you left it.
- **Bandcamp on your Atari.** An album or track sent from EWeb plays as a playlist, with its cover and lengths.
- **Sound that doesn't stutter.** The music plays from memory, so menus, the file selector and other programs don't break it up, on a stock Falcon as on an accelerated one.
- **Game music on the real chips.** ST, Amstrad CPC and Spectrum tunes on the Atari's own YM2149; Mega Drive, Master System, AdLib and Sound Blaster music made on the Falcon's DSP.
- **MIDI files with a synth built in.** General MIDI from EPlay's own synth on an accelerated Falcon, a CT60 or CT63, or the FireBee, or sent to the synth on your MIDI port.
- **Studio-clean through a SoundPool FDI.** Each file goes out bit for bit at its own 44.1 or 48 kHz, as Cubase Audio does.

![EPlay's Settings on a Falcon in 256 colours (Hatari): the Playing page, with the Output, ReplayGain and MIDI files as buttons](docs/settings.png)

## Getting started

Download the latest `eplay-x.y.zip` from **[Releases](../../releases/latest)**, or on a FireBee
`eplay-x.y-firebee.zip`, and unpack it into a folder of its own. Start `eplay.prg` (on an STE,
`eplayst.prg`), or drop music files, a folder or a playlist on it. **File > Open URL...** plays a
station, **File > Library...** opens your library and podcasts, and **Help** opens
[the guide](docs/GUIDE.md).

**Needs:** a Falcon030 (stock, or accelerated: a DFB1, a CT60 or CT63), a TT, an STE or Mega STE,
the FireBee or the V4SA, with a screen 640 pixels wide. MP3 and radio need the Falcon's DSP, a
68060 (a CT60 or CT63), the V4SA's 68080 or the FireBee; WAV and AIFF play on all of them ([which plays what](docs/GUIDE.md#getting-started)). Radio, the
library and podcasts need a network card with STinG or MiNTnet.

## How it reaches the servers

EPlay reaches stations, Jellyfin and podcasts by itself (https with `tls.ovl`). **Through the Gateway** (the Options menu),
[the AERA Gateway](https://github.com/whomper/AERA-Gateway) also plays stations that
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

EPlay is tested on a real Falcon and in daily use there, and on the family's emulated machines: the
STE, the TT, a 68060, the FireBee and MiNT, in Hatari, ARAnyM and qemu. `make test` and `make dsptest`
run on the build machine, the rigs in `tests/hatari/`: see [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Licence

EPlay is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation, either version 2 of the License, or (at your option)
any later version. It is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [COPYING](COPYING).

Copyright (C) 2026 AERA | Erez Yaary. What it includes under other licences is in `NOTICES.TXT`.

---

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · [EBackup](https://github.com/whomper/EBackup) · [EPlay](https://github.com/whomper/EPlay) · [EVideo](https://github.com/whomper/EVideo) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
