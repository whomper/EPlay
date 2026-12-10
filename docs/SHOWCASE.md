# The showcase picture

`docs/showcase.png`, the README's picture, is taken by `make shots` (`tests/hatari/docs_shots.py
--showcase`) as the family's guidelines (1.5) ask: the reference configuration (a Falcon in 256
colours, TOS 4.04 and NVDI, 640 x 480), the whole screen kept as a palette PNG of its exact colours.

What is in it, all made by the rig for the picture:

- **The album**, "Northbound" by "Lumen Drift": twelve tracks whose names, artist and album are made up.
  The sound is two sine tones a track (sox), encoded as MP3 at 128 kbit/s (LAME) with their tags; the
  lengths are an album's, chosen for the picture.
- **The cover**: a dusk sky, a sun cut by bands, a ridge and a lit grid, drawn in `show_cover()` with
  Pillow. Nobody's art.
- **The desktop**: TOS 4.04's own, in 256 colours.

Nothing in it is anyone's own music, art or files.
