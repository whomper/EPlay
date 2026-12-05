/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dspsn.c - the SN76489 on the Falcon's DSP (dspsn.h). The chip: three
 * tones, each a period of 10 bits (its square wave turns over every period
 * counts of clock / 16), and a noise (its register shifted at clock / 512,
 * / 1024, / 2048, or half tone 2's rate), each with a volume of 4 bits, 2 dB
 * a step, 15 silent; its writes turned into sn.a56's commands by
 * src/sncmd.c.
 */
#include "tos.h"
#include "dsplock.h"
#include "tickcode.h"
#include "snd.h"
#include "snddsp.h"
#include "dspsn.h"
#include "sncmd.h"
#include "sn_prog.h"

#pragma GCC diagnostic ignored "-Warray-bounds"	/* fixed hardware addresses */

#define HZ200 (*(volatile unsigned long *)0x4baL)
#define HISR (*(volatile unsigned char *)0xffffa202L)
#define HTX32 (*(volatile unsigned long *)0xffffa204L)
#define HRX32 (*(volatile unsigned long *)0xffffa204L)

#define Dsp_Lock()	dsp_lock()	/* (dsplock.h: EPlay's own note of it, for term.c) */
#define Dsp_Unlock()	dsp_unlock()
#define Ongibit(b) trap14_ww(30, (b))
#define Offgibit(b) trap14_ww(29, (b))

static int locked, failed, on, ext_on;
static long rate;
static SNCMD sn;
static volatile int att, mute, amp_due;
/* the DSP's spare time (STATUS, 12, every 50 polls, its answer read at a
   poll after: the SSI's words while its ring was full, /16 in bits 11-23,
   running on): the words, running on, for the Load window */
static int st_wait, st_due;
static long st_u;
static volatile long st_spare;
static unsigned long st_req;
static volatile unsigned long st_spare_at;

TICK_CODE("61dspsn_put")
static void put(void *u, long w)
{
	(void)u;
	if (failed)
		return;
	if (!(HISR & 2)) {
		unsigned long t0 = HZ200;
		while (!(HISR & 2))
			if (HZ200 - t0 > 200) {
				failed = 1;
				return;
			}
	}
	HTX32 = (unsigned long)w & 0xffffff;
}

TICK_CODE("62dspsn_write")
void dspsn_write(int b)
{
	if (on)
		sncmd_write(&sn, b);
}

static long boot(void)
{
	int i;
	for (i = 0; i < 512; i++)
		put(0, (long)dsp_sn_prog[i]);
	return 0;
}

static unsigned long s_clock;
static int s_fb, s_width;

static long setup(void)
{
	sncmd_init(&sn, s_clock, rate, s_fb, s_width, 0, 0, put, 0);
	return 0;
}

int dspsn_open(unsigned long clock, int fb, int width, const char **why)
{
	int ext;
	unsigned long t;
	failed = 0;
	st_wait = st_due = 0;
	st_u = st_spare = 0;
	st_spare_at = 0;
	if (!(get_cookie(0x5F534E44L) & 8) || SND_XB) {	/* (the XBIOS's sound alone: no matrix to the DSP) */	/* _SND bit 3: a DSP */
		*why = "needs the Falcon's DSP";
		return 0;
	}
	if (Dsp_Lock() == -1) {
		*why = "can't play: the DSP is in use by another program";
		return 0;
	}
	locked = 1;
	snd_take();
	/* reset: the sound chip's port A bit 4, 10 ms; then the bootstrap's
	   512 words */
	Ongibit(0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Offgibit(~0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Supexec(boot);
	/* on the matrix first: its clock starts the SSI, which sn.a56 waits
	   for before it reads the host port */
	rate = snd_rate_dsp(44100, &ext);
	snd_dsp_out(rate, ext);
	ext_on = ext;
	on = 1;
	s_clock = clock;
	s_fb = fb;
	s_width = width;
	Supexec(setup);
	if (failed) {
		dspsn_close();
		*why = "can't play: the DSP didn't answer";
		return 0;
	}
	return 1;
}

int dspsn_ext(void)
{
	return ext_on;
}

long dspsn_rate(void)
{
	return rate;
}

static long reamp(void)
{
	sn.att = att;
	sn.mute = mute;
	sncmd_reamp(&sn);
	return 0;
}

/* (the tick sends it: the host port's words from one place only) */
void dspsn_volume(int a, int m)
{
	att = a;
	mute = m;
	amp_due = 1;
}

TICK_CODE("63dspsn_poll")
void dspsn_poll(void)
{
	if (!on)
		return;
	if (amp_due) {
		amp_due = 0;
		reamp();
	}
	if (st_wait && (HISR & 1)) {
		unsigned long u = (HRX32 >> 11) & 0x1fff;
		st_spare += (long)((u - st_u) & 0x1fff) * 16;
		st_u = (long)u;
		st_spare_at = st_req;
		st_wait = 0;
	}
	if (!st_wait && ++st_due >= 50) {
		st_req = HZ200;
		put(0, 12);
		put(0, 0);
		st_wait = 1;
		st_due = 0;
	}
}

long dspsn_spare(unsigned long *at)
{
	long v;
	do {
		v = st_spare;
		*at = st_spare_at;
	} while (v != st_spare);
	return v;
}

void dspsn_close(void)
{
	if (on) {
		snd_dsp_off();
		on = 0;
	}
	if (locked) {
		Dsp_Unlock();
		locked = 0;
	}
}

void dspsn_term(void)
{
	on = 0;
}
