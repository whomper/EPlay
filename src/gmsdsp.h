/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * gmsdsp.h - the internal synth on the Falcon's DSP (DESIGN.md, "The synth
 * on the DSP: through the DMA"). The 68030 runs gmsynth.c's control and
 * writes, for each block of GMSD_N synth samples (2 x GMSD_N frames of the
 * DMA's, 4 words a frame), each sounding voice's header and the 8-bit
 * points its pitch reaches in the block into the sound DMA's ring, which
 * plays them into the DSP's SSI receive; the DSP (dsp/gms.a56) renders the
 * block. Here: the block's words (gmsd_write, the 68030's) and the DSP's
 * arithmetic (gmsd_dsp, its C model: the .a56 is held to it bit for bit).
 *
 * A block, 16-bit words (the DMA's; the DSP takes each as its top 16 bits):
 *   0       GMSD_MAGIC: where a block starts (the DSP finds blocks by it,
 *           however many words on the DMA started)
 *   1       the voices in it (0 to GMSD_VOICES)
 *   then each voice's:
 *     0     its number (0 to GMSD_VOICES - 1)
 *     1     its place's fraction at the block's start (Q16, of its first point)
 *     2, 3  its step a sample (Q16: its whole part, its fraction), through
 *           the points sent (where every second one is sent, half the voice's)
 *     4, 5  its left and right gain at the block's end (Q15), ramped to from
 *           where the last block left it (0 where the voice wasn't in it)
 *     6     the points that follow (2 to GMSD_PTS)
 *     ...   the points, 8-bit signed, two a word (the first in the high byte)
 *   or, its number's bit 14 set (GMSD_CACHED), a voice in its loop whose
 *   loop the DSP holds (3 Dec 2026), GMSD_CHEAD words:
 *     0     its number | GMSD_CACHED
 *     1     its place's fraction (Q16)
 *     2, 3  its step a sample (Q16), less than its loop
 *     4, 5  its gains, as above
 *     6     its place in the loop (0 to the loop's points - 1)
 *     7     its load's tag (as the load gave it: else not rendered)
 *   or, its number's bit 13 set (GMSD_LOAD), a piece of a voice's loop
 *   for the DSP to keep (Y memory, GMSD_C1 to GMSD_C2 and GMSD_C3 to
 *   GMSD_C4), not a voice in the block, GMSD_LHEAD words:
 *     0     its voice's number | GMSD_LOAD
 *     1     the piece's first point in the loop (0: a new load)
 *     2     its points (2 to GMSD_PTS, even)
 *     3     the loop's points (L): it keeps L + 1, the first again last,
 *           rounded up to even (its size)
 *     4     where it goes in Y memory
 *     5     its tag
 *     ...   the points, two a word
 *   the DSP takes a voice's cached entries once all its load's pieces
 *   came (their points its size, its tag the same); a load whose place
 *   isn't wholly in the cache's memory never
 *   the rest of the block's GMSD_WORDS words not read
 */
#ifndef EPLAY_GMSDSP_H
#define EPLAY_GMSDSP_H

#include "gmsynth.h"

#define GMSD_N 64		/* synth samples a block */
#define GMSD_FRAMES (2 * GMSD_N)	/* the DMA's frames a block (the output twice the synth's rate) */
#define GMSD_WORDS (4 * GMSD_FRAMES)	/* its words: 2 stereo tracks (4 had the DSP's SSI take 8 words a
					   frame each way, too many interrupts for it: 27 Nov 2026) */
#define GMSD_VOICES 32
#define GMSD_HEAD 7
#define GMSD_PTS 128		/* a voice's points in a block at most (the DSP's internal memory): a
				   higher voice's sent every second one, its step halved */
#define GMSD_CHUNK 16		/* the samples a gain holds for (4 steps a block) */
#define GMSD_MAGIC 0xA55AU	/* a block's first word */
#define GMSD_CACHED 0x4000	/* (a voice entry's number: its loop the DSP's) */
#define GMSD_LOAD 0x2000	/* (a load's) */
#define GMSD_CHEAD 8
#define GMSD_LHEAD 6
#define GMSD_C1 0x0200		/* the cache: Y memory from GMSD_C1 to GMSD_C2, GMSD_C3 to GMSD_C4 */
#define GMSD_C2 0x2000
#define GMSD_C3 0x2800
#define GMSD_C4 0x4000
#define GMSD_CMAX 4094		/* a loop's points at most to be kept */
#define GMSD_CMIN 16		/* and at least (more than a step's whole part) */
#define GMSD_LOADW 72		/* a block's words of loads at most (a piece of GMSD_PTS points) */

/* the set's 16-bit points (gms_prepare's, halved) made 8-bit into pts8
   (g->points bytes), once */
void gmsd_points8(const GMSET *g, const unsigned char *pool, signed char *pts8);

/* the next block's words into w (GMSD_WORDS at most): the control at its
   start, each sounding voice's header and points, its place moved on;
   a voice whose points would pass the block's room is left out of it (its
   place moved on all the same). pool is the set's file as prepared,
   pts8 its points made 8-bit. Returns the words written */
int gmsd_write(GMSYN *s, const unsigned char *pool, const signed char *pts8, unsigned short *w);

/* the loops the DSP keeps, as the 68030 sent them (a voice's own place,
   its note's: its age then; zeroed as the DSP's PLAY starts) */
typedef struct {
	unsigned long age[GMSD_VOICES];	/* (the note the slot is for: 0 none) */
	unsigned short at[GMSD_VOICES], size[GMSD_VOICES], tag[GMSD_VOICES];
	long sent[GMSD_VOICES];		/* (its points sent so far) */
	unsigned short ntag;
	unsigned long loads, cached;	/* (the log's: pieces sent, cached entries written) */
} GMSD_CACHE;
/* gmsd_write with the loops kept (c): a voice whose loop the DSP holds,
   in it, a cached entry; loads of new notes' loops in the room left */
int gmsd_write_c(GMSYN *s, GMSD_CACHE *c, const unsigned char *pool, const signed char *pts8, unsigned short *w);

/* the DSP's state between blocks, and a block rendered: lr the block's
   GMSD_N synth samples, left and right, 24-bit (the DSP's words) */
typedef struct {
	long gl[GMSD_VOICES], gr[GMSD_VOICES];	/* each voice's gain now (Q23) */
	unsigned char seen[GMSD_VOICES];	/* (in the last block) */
	long sl_at[GMSD_VOICES], sl_len[GMSD_VOICES], sl_have[GMSD_VOICES], sl_tag[GMSD_VOICES];	/* (the loads') */
	long y[GMSD_C4];			/* the DSP's Y memory (the cache's) */
} GMSD_DSP;
void gmsd_dsp_reset(GMSD_DSP *d);
void gmsd_dsp(GMSD_DSP *d, const unsigned short *w, long *lr);

/* a block's samples (lr, gmsd_dsp's) to the output's GMSD_FRAMES frames,
   left and right, 24-bit as the DSP sends them (the DAC takes the top 16):
   frame 2j the mean of sample j - 1 (*prev, the last block's last pair,
   kept) and j, frame 2j + 1 sample j; each doubled, saturated */
void gmsd_up(long *prev, const long *lr, long *out);

#endif
