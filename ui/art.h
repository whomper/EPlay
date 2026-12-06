/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * art.h - the album art in the bar (design D, decided 3 Nov 2026: unpacked
 * on the DSP, kept in a cache in EPlay's folder): the file's own picture (its tags' APIC: JPEG or PNG), unpacked
 * on the DSP, kept in cache\ next to the program, made in steps, then drawn
 * by one copy from ST RAM.
 */
#ifndef EPLAY_ART_H
#define EPLAY_ART_H
#include "scrfmt.h"

#include "ui.h"

void art_init(short size);	/* at the start: its ST RAM; size: the art's side */
/* the CPU's turns of a counting loop in 50 ms, as art_init measured them
   (play.c: the synth on the DSP's voices on a slower 68030) */
long art_cpu_turns(void);
/* the file about to play: its picture made from now on, in art_step's.
   ART_FIRST: an MP3 whose picture the DSP unpacks first (its music waits
   for art_pending to end); ART_NOW: play it now (a WAV or AIFF, a picture
   from the cache, the same file's, or none) */
enum { ART_NOW, ART_FIRST };
int art_begin(const char *path);
int art_begin_cpu(const char *path);	/* the same, the 68030 unpacking it (gapless: the DSP plays) */
int art_pending(void);		/* work left */
int art_needs_dsp(void);	/* its work still wants the DSP (the music waits) */
const char *art_state(void);	/* (the log's) what the picture's job is doing */
/* one slice of the work (about 40 ms); turn() gives GEM its turn in a long
   piece (0: EPlay quits). 1: the art is ready now */
int art_step(int (*turn)(void));
int art_ready(void);
/* a station's picture (sart.c): from the cache by its address's hash, or
   from its bytes, unpacked by the 68030; art_clear: the disc again */
int art_station_cached(const char *name, unsigned long ukey);
int art_station(const char *name, unsigned long ukey, const unsigned char *d, long len);
void art_clear(void);
void art_draw(short x, short y, const GRECT *clip);	/* (ready only) */
/* the screen's pens for a picture's dither (made the first time), the
   album art's own: the library window's rows (libhost.c) */
void *art_palette(void);
/* the soft dither's sixteenths for this screen and machine (pic_pal_soft;
   0: the full dither), the covers' and the library's pictures' */
int art_soft(void);
/* a true colour screen's format (scrfmt.h), 0 with 8 planes or fewer;
   and a pixel's bits in the pictures' forms */
const SCRFMT *art_scrfmt(void);
int art_form_bits(void);

#endif
