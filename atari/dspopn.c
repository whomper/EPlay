/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dspopn.c - the YM2612 on the Falcon's DSP (dspopn.h). The DSP's words
 * from one place only, the tick, but for the start (before the tick runs).
 * A burst (a tick's changes) goes with the host's flag 0 set, so that the
 * DSP takes its commands one after another, no sample made between. The
 * Mega Drive's SN76489 plays in the same program: its writes turned into
 * sn.a56's commands by src/sncmd.c, numbered from OPNC_SN.
 */
#include "tos.h"
#include "dsplock.h"
#include "tickcode.h"
#include "attq15.h"
#include "snd.h"
#include "snddsp.h"
#include "opnd.h"
#include "dspopn.h"
#include "sncmd.h"
#include "opn_prog.h"
#include "opntab.h"
#include "elog.h"

#pragma GCC diagnostic ignored "-Warray-bounds"	/* fixed hardware addresses */

#define HZ200 (*(volatile unsigned long *)0x4baL)
#define HICR (*(volatile unsigned char *)0xffffa200L)
#define HISR (*(volatile unsigned char *)0xffffa202L)
#define HTX32 (*(volatile unsigned long *)0xffffa204L)
#define HRX32 (*(volatile unsigned long *)0xffffa204L)

#define Dsp_Lock()	dsp_lock()	/* (dsplock.h: EPlay's own note of it, for term.c) */
#define Dsp_Unlock()	dsp_unlock()
#define Ongibit(b) trap14_ww(30, (b))
#define Offgibit(b) trap14_ww(29, (b))


static OPND chip;
static SNCMD psg;		/* the Mega Drive's SN76489, in opn.a56 */
static unsigned long psg_clock;
static int psg_fb, psg_w, psg_on;
static volatile int psg_att = -1, psg_mute;
static int locked, failed, on, twice, ext_on;
static long rate, synth;
static volatile int gain_due = -1;	/* the volume's gain for the tick to send */
static void put(void *u, long w);
static int burst;
/* the last words sent (for the log, should the DSP stop taking them) */
static long last_w[8];
static unsigned long sent, f_sent;
static int f_hisr;		/* HF0 up: the tick's words coming */
/* how the DSP keeps up, asked by the tick every 50 (100 ms): its ring's
   least lead since PLAY, the answer read at a tick after (never waited
   for: the DSP gives it between its samples) */
static int st_wait, st_due;
static volatile long st_least;
/* and its spare time (the SSI's words while its ring was full, in bits 11-23
   of the answer, /16, running on): the words, running on, for the Load window */
static volatile long st_spare;
static long st_u;
static unsigned long st_req;
static volatile unsigned long st_spare_at;

/* the DAC's words: one wait on the host port's flag a word, in a loop */
TICK_CODE("64dspopn_putn")
static void putn(void *u, const long *w, int n)
{
	int k;
	if (failed)
		return;
	/* (the burst's first words, for the log should the DSP stop: a word
	   each costs a stock Falcon too much) */
	for (k = 0; k < 8; k++)
		last_w[k] = k < n ? w[k] : -1;
	if (!burst) {
		HICR |= 8;	/* (HF0: a burst coming) */
		burst = 1;
	}
	for (k = 0; k < n; k++) {
		if (!(HISR & 2)) {
			put(u, w[k]);	/* (the wait with its limit; counted there) */
			if (failed)
				return;
			continue;
		}
		HTX32 = (unsigned long)w[k] & 0xffffff;
		sent++;
	}
}

TICK_CODE("65dspopn_put")
static void put(void *u, long w)
{
	(void)u;
	if (failed)
		return;
	if (!burst) {
		HICR |= 8;	/* (HF0: a burst coming) */
		burst = 1;
	}
	if (!(HISR & 2)) {
		unsigned long t0 = HZ200;
		while (!(HISR & 2))
			if (HZ200 - t0 > 200) {
				failed = 1;
				f_sent = sent;
				f_hisr = HISR;
				return;
			}
	}
	HTX32 = (unsigned long)w & 0xffffff;
	sent++;
}

static void load(int cmd, unsigned addr, const unsigned long *w, long n)
{
	long i;
	put(0, cmd);
	put(0, (long)addr);
	put(0, n);
	for (i = 0; i < n; i++)
		put(0, (long)w[i]);
}

static long boot(void)
{
	int i;
	/* HF0 down through the load: the 56001's boot ROM ends the 512 words
	   early when the host sets HF0, and runs what it has. put raised it at
	   the first word (a burst's mark), so on a real DSP the load stopped
	   at a word that depended on timing: the DSP stuck at once ("stopped
	   taking the 68030's words after 154"), or a part of the program
	   missing, met later while playing (Erez's Falcon, 1.19-1.23; Hatari's
	   boot loads all 512 whatever HF0 is) */
	HICR &= ~8;
	burst = 1;		/* (so put doesn't raise it) */
	for (i = 0; i < 512; i++)
		put(0, (long)dsp_opn_prog[i]);
	/* its outer part, its tables, then all silent (RESET: the sine's
	   copies made) */
	load(6, DSP_OPN_PROG_EXT_AT, dsp_opn_prog_ext, DSP_OPN_PROG_EXT_N);
	load(1, OPN_X_GAIN, opn_gain, sizeof(opn_gain) / sizeof(opn_gain[0]));
	load(1, OPN_X_TRI, opn_tri, 128);
	load(1, OPN_X_PMW, opn_pmw, 128);
	load(4, OPN_Y_SIN, opn_sin, 1024);
	put(0, OPNC_RESET);
	burst = 0;
	return 0;
}

static long setup(void)
{
	opnd_send_drate(&chip, put, 0);
	opnd_send(&chip, put, 0);
	if (psg_clock) {
		/* (its amplitudes halved: 0.1 of full scale a channel, about 8 dB
		   under an FM channel at its loudest) */
		sncmd_init(&psg, psg_clock, synth, psg_fb, psg_w, OPNC_SN, 1, put, 0);
		psg_on = 1;
	}
	put(0, OPNC_PLAY);
	put(0, twice ? 2 : 1);
	return 0;
}

int dspopn_open(unsigned long clock, unsigned long sn_clock, int sn_fb, int sn_w, long want, const char **why)
{
	int ext;
	unsigned long t;
	failed = 0;
	sent = 0;
	st_wait = st_due = 0;
	st_least = -1;
	st_spare = st_u = 0;
	st_spare_at = 0;
	psg_on = 0;
	psg_clock = sn_clock;
	psg_fb = sn_fb;
	psg_w = sn_w;
	psg_att = -1;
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
	   512 words and the rest */
	Ongibit(0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Offgibit(~0x10);
	t = tos_ms();
	while (tos_ms() - t < 10)
		;
	Supexec(boot);
	/* 24,585 Hz on the Falcon's clock; the FDI's 44.1 or 48 kHz too fast
	   for six channels on a stock DSP: the chip made at half of it */
	rate = snd_rate_dsp(24585, &ext);
	twice = rate > 30000;
	if (want) {
		/* (lower than the most, the DSP having fallen behind: the
		   Falcon's clock, not the FDI's) */
		int use = snd_ext_use;
		snd_ext_use = 0;
		rate = snd_rate_dsp(want, &ext);
		snd_ext_use = use;
		twice = 0;
	}
	synth = twice ? rate / 2 : rate;
	opnd_init(&chip, clock ? clock : 7670453UL, synth);
	chip.putn = putn;
	gain_due = -1;
	/* on the matrix first: its clock starts the SSI, which PLAY waits for */
	snd_dsp_out(rate, ext);
	ext_on = ext;
	on = 1;
	Supexec(setup);
	if (failed) {
		dspopn_close();
		*why = "can't play: the DSP didn't answer";
		return 0;
	}
	return 1;
}

int dspopn_ext(void)
{
	return ext_on;
}

long dspopn_rate(void)
{
	return rate;
}

long dspopn_synth(void)
{
	return synth;
}

/* (phase 11: the CPU's YM2612 takes the same tables, not a copy of them) */
const unsigned long *dspopn_tab(int which)
{
	return which ? opn_gain : opn_sin;
}

VGMDAC *dspopn_dac(void)
{
	return on ? &chip.dq : 0;
}

TICK_CODE("66dspopn_write")
void dspopn_write(int port, int reg, int val)
{
	if (on)
		opnd_write(&chip, port, reg, val);
}

TICK_CODE("67dspopn_sn")
void dspopn_sn(int b)
{
	if (on && psg_on)
		sncmd_write(&psg, b);
}

int dspopn_psg(void)
{
	return psg_on;
}

TICK_CODE("68dspopn_tick")
int dspopn_tick(int (*run)(void *v, long n), long (*at)(void *v), void *v, long n)
{
	int live;
	if (!on)
		return run(v, n);
	if (gain_due >= 0) {
		opnd_gain(&chip, gain_due);
		gain_due = -1;
	}
	/* HF0 goes up at the tick's first word (put), not before the file's
	   run: the DSP makes no sample while it is up, and the run is the
	   68030's longest part (EPlay 1.18: the ring dry on Erez's Falcon) */
	if (psg_on && psg_att >= 0) {
		psg.att = psg_att;
		psg.mute = psg_mute;
		psg_att = -1;
		sncmd_reamp(&psg);
	}
	if (st_wait && (HISR & 1)) {
		unsigned long w = HRX32, u = (w >> 11) & 0x1fff;
		st_least = (long)(w & 0x7ff);
		st_spare += (long)((u - st_u) & 0x1fff) * 16;
		st_u = (long)u;
		st_spare_at = st_req;
		st_wait = 0;
	}
	live = opnd_tick(&chip, run, at, v, n, put, 0);
	if (!st_wait && ++st_due >= 50) {
		st_req = HZ200;
		put(0, OPNC_STATUS);
		st_wait = 1;
		st_due = 0;
	}
	HICR &= ~8;
	burst = 0;
	return live;
}

long dspopn_least(void)
{
	return st_least;
}

/* the DSP's spare time since it played: the SSI's words while its ring was
   full (running on; its STATUS every 100 ms) */
long dspopn_spare(unsigned long *at)
{
	long v;
	do {
		v = st_spare;
		*at = st_spare_at;
	} while (v != st_spare);
	return v;
}

void dspopn_hush(void)
{
	int c;
	if (!on)
		return;
	for (c = 0; c < 6; c++)
		opnd_write(&chip, 0, 0x28, (c >= 3 ? 4 : 0) | c % 3);
	opnd_write(&chip, 0, 0x2b, 0);
	opnd_send(&chip, put, 0);
	if (psg_on)
		for (c = 0; c < 4; c++)
			sncmd_write(&psg, 0x9f | c << 5);
	HICR &= ~8;
	burst = 0;
}

void dspopn_volume(int att, int mute)
{
	gain_due = mute ? 0 : (int)((long long)OPN_OUTG * att_q15(att) >> 15);
	psg_mute = mute;
	psg_att = att;
}

/* the ring's least lead since PLAY (STATUS: words; -1 no answer) */
static long least;

static long status(void)
{
	unsigned long t0;
	least = -1;
	if (st_wait) {
		/* (the tick's answer first) */
		t0 = HZ200;
		while (!(HISR & 1))
			if (HZ200 - t0 > 40)
				return 0;
		(void)HRX32;
		st_wait = 0;
	}
	put(0, OPNC_STATUS);
	t0 = HZ200;
	while (!(HISR & 1))
		if (HZ200 - t0 > 40)
			return 0;
	least = (long)(HRX32 & 0x7ff);
	return 0;
}

static long hf0_down(void)
{
	HICR &= ~8;
	burst = 0;
	return 0;
}

void dspopn_close(void)
{
	if (on && !failed) {
		Supexec(status);
		if (least >= 0)
			elog("VGM: the DSP's ring's least lead %ld words (%ld ms)%s", least,
			     least * 500 / (rate ? rate : 24585), least < 64 ? ": it fell behind" : "");
		else
			elog("VGM: the DSP didn't say how it kept up");
	}
	if (on && failed) {
		/* the DSP stopped taking words: the last burst's first ones */
		elog("VGM: the DSP stopped taking the 68030's words after %lu; HISR $%02X; the last burst began "
		     "%lX %lX %lX %lX %lX %lX %lX %lX", f_sent, f_hisr,
		     last_w[0], last_w[1], last_w[2], last_w[3], last_w[4], last_w[5], last_w[6], last_w[7]);
	}
	if (on) {
		/* HF0 down (supervisor mode: the host port): left up by a stop in
		   a burst or a DSP that stopped, the next program's bootstrap (an
		   MP3's, the SN76489's, this one's) would end early */
		Supexec(hf0_down);
		snd_dsp_off();
		on = 0;
	}
	if (locked) {
		Dsp_Unlock();
		locked = 0;
	}
}

void dspopn_term(void)
{
	on = 0;
	psg_on = 0;
}
