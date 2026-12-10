# The showcase pictures

`docs/showcase.png` and `docs/gallery.png`, the README's pictures, are taken by `make shots` (`tests/hatari/docs_shots.py
--showcase`) as the family's guidelines (1.5) ask: the reference configuration (a Falcon in 256
colours, TOS 4.04 and NVDI, 640 x 480), the whole screen kept as a palette PNG of its exact colours.

What is in `docs/showcase.png`, all made by the rig for the picture:

- **The album**, "Northbound" by "Lumen Drift": twelve tracks whose names, artist and album are made up.
  The sound is two sine tones a track (sox), encoded as MP3 at 128 kbit/s (LAME) with their tags; the
  lengths are an album's, chosen for the picture.
- **The cover**: a dusk sky, a sun cut by bands, a ridge and a lit grid, drawn in `show_cover()` with
  Pillow. Nobody's art.
- **The desktop**: TOS 4.04's own, in 256 colours.

`docs/gallery.png` is the library's window on the same configuration: File > Library... on a
Jellyfin server, its artists shown as a gallery of covers.

- **The server** is the rig's own stand-in (`tests/hatari/lib_test.py`'s), on the Atari's side of
  Hatari's network; no real server or account is in it.
- **The artists**: twelve made-up names, "Lumen Drift" of the album above among them.
- **The covers**: a gradient and rings, a sun over water, stripes or squares in each artist's own
  colours, drawn in `gallery_cover()` with Pillow, and scaled to the size EPlay asks for, as a
  Jellyfin server does. Nobody's art.

Nothing in either picture is anyone's own music, art or files.
