/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * gsdcpu.c - GSDCPU.PRG: the synth on the DSP's 68030 side timed, as
 * SYNTH.OVL builds it (68020-60): a second of blocks (384 of GMSD_N samples
 * at 24,585 Hz) written into a ring in ST RAM, with 16 voices of a dense
 * piece sounding (strings, choir, pad, piano, flute, organ, brass, violin,
 * high: C5 to C7), C:\SYNTH.DAT its set. The control alone (gms_block_ctl),
 * then the whole block (gmsd_write); the words written a block on average.
 * A measurement (DESIGN.md, "The synth on the DSP: dense passages"), not a
 * test: python3 gmscpu.py WORK 3 32 128 GSDCPU.PRG.
 */
#include <stdio.h>
#include <string.h>
#include "tos.h"
#include "gmsdsp.h"
#include "../gmsynth/gmsdref.c"

long nf_on = 1;

#define RATE 24585L
#define BLOCKS 384
#define RING 8
#ifndef RINGMODE
#define RINGMODE 0	/* (ST RAM, the DMA's; 3 for a measurement's TT RAM) */
#endif

/* (Hatari's profiler: breakpoints on these two, the blocks' loop between) */
void __attribute__((noinline)) prof_from(void)
{
	__asm__ volatile("");
}
void __attribute__((noinline)) prof_to(void)
{
	__asm__ volatile("");
}

static GMSET g;
static GMSYN s;

static void notes(void)
{
	static const unsigned char progs[8] = { 48, 52, 89, 0, 73, 19, 61, 40 };
	static const unsigned char pitch[16] = { 72, 76, 79, 84, 88, 91, 96, 79, 83, 86, 74, 77, 81, 93, 89, 95 };
	int k;
	gms_init(&s, &g, RATE, 16);
	for (k = 0; k < 8; k++) {
		unsigned char m[2];
		m[0] = (unsigned char)(0xc0 | k);
		m[1] = progs[k];
		gms_midi(&s, m, 2);
	}
	for (k = 0; k < 16; k++) {
		unsigned char m[3];
		m[0] = (unsigned char)(0x90 | (k & 7));
		m[1] = pitch[k];
		m[2] = 90;
		gms_midi(&s, m, 3);
	}
}

int main(void)
{
	char line[320];
	long fh, n, words = 0, t_ctl, t_all, diff = 0, t_c, words_c = 0;
	static GMSD_CACHE cache;
	int i;
	unsigned long t0;
	const char *why;
	unsigned char *set;
	signed char *pts8;
	unsigned short *ring;
	fh = Fopen("C:\\SYNTH.DAT", 0);
	if (fh < 0)
		return 1;
	set = (unsigned char *)Mxalloc(460000L, 3);
	if ((long)set <= 0)
		return 1;
	n = Fread((short)fh, 460000L - 16, set);
	Fclose((short)fh);
	if (n <= 0 || !gm_open(&g, set, n, &why)) {
		nf_debug("GSDCPU the set refused\n");
		return 1;
	}
	gms_prepare(&g, set);
	pts8 = (signed char *)Mxalloc(g.points + 16, 3);
	ring = (unsigned short *)Mxalloc((long)RING * GMSD_WORDS * 2, RINGMODE);	/* (the DMA's: ST RAM) */
	if ((long)pts8 <= 0 || (long)ring <= 0)
		return 1;
	gmsd_points8(&g, set, pts8);
	notes();
	t0 = tos_ms();
	for (i = 0; i < BLOCKS; i++) {
		gms_block_ctl(&s, GMSD_N);
		s.to_upd -= GMSD_N;
	}
	t_ctl = (long)(tos_ms() - t0);
	notes();
	snprintf(line, sizeof(line), "GSDPROF %08lx %08lx %08lx\n", (unsigned long)prof_from, (unsigned long)prof_to,
		 (unsigned long)main);
	nf_debug(line);
	prof_from();
	t0 = tos_ms();
	for (i = 0; i < BLOCKS; i++)
		words += gmsd_write(&s, set, pts8, ring + (long)(i % RING) * GMSD_WORDS);
	t_all = (long)(tos_ms() - t0);
	prof_to();
	/* (the copying on this CPU against 1.67's, word for word) */
	{
		static GMSYN y;
		static unsigned short by[GMSD_WORDS];
		int nx, ny;
		notes();
		y = s;
		for (i = 0; i < BLOCKS; i++) {
			unsigned short *bx = ring + (long)(i % RING) * GMSD_WORDS;
			nx = gmsd_write(&s, set, pts8, bx);
			ny = ref_write(&y, set, pts8, by);
			if (nx != ny || memcmp(bx, by, (size_t)nx * 2))
				diff++;
		}
	}
	/* (the loops kept on the DSP: their loads first, a quarter of a
	   second, then a second of blocks) */
	notes();
	memset(&cache, 0, sizeof(cache));
	for (i = 0; i < 96; i++)
		gmsd_write_c(&s, &cache, set, pts8, ring + (long)(i % RING) * GMSD_WORDS);
	t0 = tos_ms();
	for (i = 0; i < BLOCKS; i++)
		words_c += gmsd_write_c(&s, &cache, set, pts8, ring + (long)(i % RING) * GMSD_WORDS);
	t_c = (long)(tos_ms() - t0);
	snprintf(line, sizeof(line), "GSDCPU a second of blocks, 16 voices of a dense piece: the control %ld ms, the "
		 "blocks %ld ms; %ld words a block; %d voices sounding at the end; %ld of %d blocks unlike 1.67's; "
		 "the loops kept: the blocks %ld ms, %ld words a block, %lu cached entries\n",
		 t_ctl, t_all, words / BLOCKS, s.live, diff, BLOCKS, t_c, words_c / BLOCKS, cache.cached);
	nf_debug(line);
	return 0;
}
