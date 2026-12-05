/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dspgms.c - the internal synth on the Falcon's DSP (dspgms.h): the
 * program's 512 bootstrap words, then its stream's part (LOADP to
 * P:$7000), its output on the matrix, PLAY; STOP and its three counts.
 * The host port's words each waited for (its flags), a second at most.
 */
#include "tos.h"
#include "dsplock.h"
#include "snd.h"
#include "snddsp.h"
#include "dspgms.h"
#include "gms_prog.h"
#include "elog.h"

#pragma GCC diagnostic ignored "-Warray-bounds"	/* fixed hardware addresses */

#define HZ200 (*(volatile unsigned long *)0x4baL)
#define HISR (*(volatile unsigned char *)0xffffa202L)
#define HTX32 (*(volatile unsigned long *)0xffffa204L)	/* 0, then the word's 3 bytes */
#define HRXH (*(volatile unsigned char *)0xffffa205L)	/* the word's bytes: the low last (it frees the port) */
#define HRXM (*(volatile unsigned char *)0xffffa206L)
#define HRXL (*(volatile unsigned char *)0xffffa207L)

#define Ongibit(b) trap14_ww(30, (b))
#define Offgibit(b) trap14_ww(29, (b))

static int gms_locked, gms_failed, gms_playing;

static void put(unsigned long w)
{
	unsigned long t0;
	if (gms_failed)
		return;
	t0 = HZ200;
	while (!(HISR & 2))
		if (HZ200 - t0 > 200) {
			gms_failed = 1;
			return;
		}
	HTX32 = w & 0xffffff;
}

static long get(void)
{
	unsigned long t0, w;
	if (gms_failed)
		return -1;
	t0 = HZ200;
	while (!(HISR & 1))
		if (HZ200 - t0 > 200) {
			gms_failed = 1;
			return -1;
		}
	w = (unsigned long)HRXH << 16;
	w |= (unsigned long)HRXM << 8;
	w |= HRXL;
	return (long)w;
}

static long boot(void)
{
	int i;
	for (i = 0; i < 512; i++)
		put(dsp_gms_prog[i]);
	put(6);			/* LOADP: the stream's part */
	put(DSP_GMS_PROG_EXT_AT);
	put(DSP_GMS_PROG_EXT_N);
	for (i = 0; i < DSP_GMS_PROG_EXT_N; i++)
		put(dsp_gms_prog_ext[i]);
	return 0;
}

static long play(void)
{
	put(8);
	return 0;
}

static long blocks_, late_, skipped_, rxat_, roe_, tue_, first_[12];

static long stop(void)
{
	put(9);			/* (any word: STOP) */
	do
		blocks_ = get();	/* (after the words of PLAY's still in the port) */
	while (blocks_ >= 0 && (blocks_ & 0xc00000L));
	late_ = get();
	skipped_ = get();
	rxat_ = get();
	roe_ = get();
	tue_ = get();
	{
		int i;
		for (i = 0; i < 12; i++)
			first_[i] = get();
	}
	return 0;
}

/* what the DSP sent last while it plays (the tick's, in supervisor
   mode): never waited for. Its step (gms.a56's PLAY: 1 the SSI set going,
   2 waiting for a block, 3 rendering), its late count and the words it
   passed over finding blocks, and when it last sent one (200 Hz) */
static volatile long late_now, skip_now;
/* the transmit's words while blocks were made (render, out, seg): the
   DSP's busy time by its SSI's clock, a word a slot, 4 slots a frame;
   21 bits that run on (-1: not said yet) */
static volatile long busy_now = -1;
/* the words passed over before the first block, as its first count of
   them said (-1: not said yet): on a real Falcon the matrix gives the
   SSI zeros from PLAY until the DMA plays, some 50,000 words (2 Dec 2026);
   none of them the input out of step */
static volatile long skip_lead;
static volatile int step_now;
/* while it waits for its first block: the receive's place in its ring,
   how often that moved, and the SSI's status, as its words last said */
static volatile int ring_now, ssi_now;
static volatile long ring_moves;
static volatile unsigned long heard_at;

void dspgms_poll(void)
{
	unsigned long w;
	if (!gms_playing || gms_failed || !(HISR & 1))
		return;
	w = (unsigned long)HRXH << 16;
	w |= (unsigned long)HRXM << 8;
	w |= HRXL;
	heard_at = HZ200;
	if (w & 0x800000L) {
		step_now = 3;
		if (w & 0x400000L) {
			skip_now = (long)(w & 0x3fffffL);
			if (skip_lead < 0)
				skip_lead = skip_now;
		} else if (w & 0x200000L)
			busy_now = (long)(w & 0x1fffffL);	/* (21 bits, running on) */
		else
			late_now = (long)(w & 0x1fffffL);
	} else if (w & 0x400000L) {
		step_now = (int)(w & 3);
		if (step_now == 2) {
			int r = (int)((w >> 2) & 0x7ff);
			if (r != ring_now)
				ring_moves++;
			ring_now = r;
			ssi_now = (int)((w >> 13) & 0xff);
		}
	}
}

/* the DSP's busy words so far (21 bits, running on; -1 none yet): its share
   is their growth over the frames played in that time, 4 words a frame */
long dspgms_busy(void)
{
	return busy_now;
}

long dspgms_late(void)
{
	return late_now;
}

long dspgms_skipped(void)
{
	return skip_now;
}

long dspgms_skipped_lead(void)
{
	return skip_lead < 0 ? 0 : skip_lead;
}

long dspgms_skipped_since(void)
{
	return skip_lead < 0 ? 0 : skip_now - skip_lead;
}

int dspgms_step(void)
{
	return step_now;
}

void dspgms_waiting(int *ring, long *moves, int *ssisr)
{
	*ring = ring_now;
	*moves = ring_moves;
	*ssisr = ssi_now;
}

long dspgms_quiet_ms(void)
{
	return gms_playing ? (long)((tos_hz200() - heard_at) * 5) : 0;
}

int dspgms_open(const char **why)
{
	unsigned long t;
	gms_failed = gms_playing = 0;
	late_now = skip_now = 0;
	skip_lead = -1;
	busy_now = -1;
	step_now = 0;
	ring_now = ssi_now = 0;
	ring_moves = 0;
	if (!(get_cookie(0x5F534E44L) & 8) || SND_XB) {	/* _SND bit 3: a DSP; the XBIOS's sound alone: no matrix */
		*why = "needs the Falcon's DSP";
		return 0;
	}
	if (dsp_lock() == -1) {
		*why = "the DSP is in use by another program";
		return 0;
	}
	gms_locked = 1;
	/* reset: the sound chip's port A bit 4, 10 ms; then the bootstrap */
	Ongibit(0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Offgibit(~0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Supexec(boot);
	if (gms_failed) {
		dspgms_close(0, 0, 0);
		*why = "the DSP didn't answer";
		return 0;
	}
	return 1;
}

void dspgms_out(long rate, int ext)
{
	snd_dsp_out(rate, ext);
}

int dspgms_noplay;

void dspgms_play(void)
{
	if (!dspgms_noplay)
		Supexec(play);
	heard_at = tos_hz200();
	gms_playing = !gms_failed;
}

void dspgms_close(long *blocks, long *late, long *skipped)
{
	int playing_was = gms_playing && !gms_failed;
	blocks_ = late_ = skipped_ = rxat_ = -1;
	if (playing_was)
		Supexec(stop);
	gms_playing = 0;
	if (blocks)
		*blocks = blocks_;
	if (late)
		*late = late_;
	if (skipped)
		*skipped = skipped_;
	if (playing_was)
		elog("the DSP's stream: its receive at $%04lX, %ld words lost (overruns), %ld transmit underruns; the first "
		     "block as it came: %04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX",
		     rxat_ & 0xffff, roe_, tue_, (first_[0] >> 8) & 0xffff,
		     (first_[1] >> 8) & 0xffff, (first_[2] >> 8) & 0xffff, (first_[3] >> 8) & 0xffff,
		     (first_[4] >> 8) & 0xffff, (first_[5] >> 8) & 0xffff, (first_[6] >> 8) & 0xffff,
		     (first_[7] >> 8) & 0xffff, (first_[8] >> 8) & 0xffff, (first_[9] >> 8) & 0xffff,
		     (first_[10] >> 8) & 0xffff, (first_[11] >> 8) & 0xffff);
	if (gms_locked) {
		snd_dsp_off();
		dsp_unlock();
		gms_locked = 0;
	}
}

void dspgms_term(void)
{
	if (gms_locked) {
		dsp_unlock();
		gms_locked = 0;
	}
}
