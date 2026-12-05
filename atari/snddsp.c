/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * snddsp.c - EPlay's own work at the Falcon's DSP port, beyond common's
 * sound (snd.c): the FDI (its driver's sign, its rate set as Cubase Audio
 * sets it, its lines put back at the end), the DSP's SSI routed to the DAC
 * and the port, and the ring to the DSP's receive (an MP3's resampler, the
 * synth). Where the sound is the XBIOS's alone (the FireBee's edition,
 * sndxb.o) each answers as absent. From snd.c, when it moved to common.
 */
#include <stdio.h>
#include "tos.h"
#include "snd.h"
#include "snddsp.h"

int snd_fdi;			/* the FDI's driver answers (Sndstatus $DD02: $4711) */
int snd_ext_only;		/* Settings' Output: FDI (the external clock at any ratio) */
int snd_fdi_nosig;		/* the last try found no signal at the FDI's input to follow */
char snd_fdi_note[512];
unsigned short snd_matrix[4];	/* $FF8930-$FF8937 after snd_dsp_out (the log) */

#ifdef SND_XB_ONLY
/* (the FireBee's edition: the XBIOS's sound alone, none of this there) */
void snd_fdi_init(void)
{
}

long snd_rate_dsp(long rate, int *ext)
{
	return snd_rate_for(rate, ext);
}

int snd_fdi_set(long rate)
{
	(void)rate;
	return 0;
}

void snd_dsp_out(long rate, int ext)
{
	(void)rate;
	(void)ext;
}

void snd_dsp_off(void)
{
}

void snd_mfp_note(char *b, int n)
{
	if (n > 0)
		b[0] = 0;
}

int snd_open_feed(long rate, int ext)
{
	(void)rate;
	(void)ext;
	return 0;
}

int snd_open_gms(long rate, int ext)
{
	(void)rate;
	(void)ext;
	return 0;
}
#else
#include "sndcall.h"

#ifdef SND_XB_ON
#include "cmp3.h"
#define SND_XB_NOW snd_xb
/* (snd.c's weak one: a Vampire's 68080 plays through the XBIOS's calls) */
int snd_is_080(void)
{
	return cmp3_is080();
}
#else
#define SND_XB_NOW 0
#endif
#define XB(v) do { if (SND_XB_NOW) return v; } while (0)
#define XBV() do { if (SND_XB_NOW) return; } while (0)

#pragma GCC diagnostic ignored "-Warray-bounds"	/* fixed hardware addresses */

/* (after snd_init) the FDI's driver: a Falcon's matrix alone */
void snd_fdi_init(void)
{
	if (SND_XB_NOW || snd_dma8)
		return;
	snd_fdi = trap14_ww(140, 0xDD02) == 0x4711;	/* Sndstatus: the FDI driver's sign */
	snd_port_digital = snd_fdi;	/* (the codec kept silent on the FDI's clock: sndroute.h) */
}

/* the FDI set to rate (44.1 or 48 kHz) as Cubase Audio does it: 4 on
   its lines, 50 ms, then 2 for 44.1 or 3 for 48 (Cubase's 8-track modes,
   its own clock), 5 or 7 (its 16-track modes' for the same: 0.30, as
   Erez's FDI gave 48 kHz at 2 and at 3 in every log from 0.4 to 0.29),
   the other rate's two (measured, in case its lines are the other way
   round), and 0 (Cubase's "S/PDIF controls the clock": the clock of what
   comes into its S/PDIF input), with time for it to settle. Each is
   measured, and the first at rate kept; the log has every reading. 1
   when the clock is at rate (snd_ext_rate, snd_ext_pre set); else the lines
   as they were */
int snd_fdi_nosig;		/* the last try found no signal at the FDI's input to follow */
int snd_fdi_changed;		/* EPlay changed the FDI's lines (put back at the end) */
char snd_fdi_note[512];

static void wait_ms(long ms)
{
	unsigned long t0 = tos_ms();
	while ((long)(tos_ms() - t0) < ms)
		;
}

int snd_fdi_set(long rate)
{
	XB(0);
	static const int v44[5] = { 2, 5, 3, 7, 0 }, v48[5] = { 3, 7, 2, 5, 0 };
	const int *v;
	int k, n = 0;
	snd_fdi_nosig = 0;
	if (!snd_fdi || (rate != 44100 && rate != 48000))
		return 0;
	if (snd_ext_rate == rate)
		return 1;
	v = rate == 44100 ? v44 : v48;
	snd_fdi_note[0] = 0;
	/* (Cubase Audio 2.06 resets the sound system first, Sndstatus(1),
	   each time it sets the FDI's rate or input: read from Erez's copy,
	   5 Nov 2026. The matrix is put back after each measure) */
	trap14_ww(140, 1);
	/* and then, before the lines, as its routine at $2ACE/$2E16 does:
	   16-bit stereo, four tracks, the monitor the first */
	Setmode(STEREO16);
	Settracks(TRACKS - 1, 0);
	Setmontracks(0);
	for (k = 0; k < 5; k++) {
		long got;
		int t;
		Gpio(0, 7);
		Gpio(2, 4);
		wait_ms(50);
		Gpio(2, v[k]);
		wait_ms(v[k] ? 50 : 200);	/* (the input's clock: its receiver to lock) */
		/* (Cubase's next: the DSP's transmit to the port and the DAC
		   on the external clock at prescale 1, through the FDI driver's
		   Devconnect; it measures nothing after 2 or 3) */
		Devconnect(DSPXMIT, DAC | EXTOUT, CLKEXT, 1, NO_SHAKE);
		snd_fdi_changed = 1;
		got = snd_ext_measure();
		n += snprintf(snd_fdi_note + n, sizeof(snd_fdi_note) - (size_t)n, "%s%d: %ld Hz", n ? "; " : "",
			      v[k], snd_ext_raw);
		if (n >= (int)sizeof(snd_fdi_note))
			n = (int)sizeof(snd_fdi_note) - 1;
		/* the FDI's own clock off the rate asked: measured again 200 and
		   500 ms on, in case it takes longer to change than Cubase's
		   50 ms (Erez, 5 Nov 2026: Cubase changes it between 44.1 and 48;
		   EPlay read 48 kHz at 2 and at 3) */
		for (t = 0; k < 2 && got != rate && t < 2; t++) {
			wait_ms(t ? 300 : 150);
			got = snd_ext_measure();
			n += snprintf(snd_fdi_note + n, sizeof(snd_fdi_note) - (size_t)n, ", %ld Hz at %d ms", snd_ext_raw,
				      t ? 500 : 200);
			if (n >= (int)sizeof(snd_fdi_note))
				n = (int)sizeof(snd_fdi_note) - 1;
		}
		/* the input's receiver may lock later than 200 ms: 0.10 measured
		   39,300 Hz there, 44.1 kHz with its first 25 ms missing; 0.9
		   44.1 kHz. Measured again, three times at most */
		if (!v[k]) {
			if (got != rate && snd_ext_raw > 1000) {
				/* the input's clock off its rate: timed by the 200 Hz
				   clock too, so that the log tells a clock at another
				   rate from a measure thrown off (0.25 and 0.26 read
				   38,593 Hz there, where 0.12 to 0.17 read 44.1 kHz;
				   the FDI's 48 kHz read 33,988 once at the start) */
				long r1 = snd_ext_raw;
				snd_ext_by200 = 1;
				snd_ext_measure();
				snd_ext_by200 = 0;
				n += snprintf(snd_fdi_note + n, sizeof(snd_fdi_note) - (size_t)n,
					      " (by the 200 Hz clock %ld Hz)", snd_ext_raw);
				if (n >= (int)sizeof(snd_fdi_note))
					n = (int)sizeof(snd_fdi_note) - 1;
				snd_ext_raw = r1;
			}
			for (t = 0; t < 3 && got != rate && snd_ext_raw > 1000; t++) {
				wait_ms(100);
				got = snd_ext_measure();
				n += snprintf(snd_fdi_note + n, sizeof(snd_fdi_note) - (size_t)n, ", %ld Hz",
					      snd_ext_raw);
				if (n >= (int)sizeof(snd_fdi_note))
					n = (int)sizeof(snd_fdi_note) - 1;
			}
			/* nothing at 44.1 or 48 kHz there: no signal it locks to
			   (Erez's 0.30: 39.3 kHz, its receiver free, until he
			   plugged the optical cable in again), told in the window */
			snd_fdi_nosig = !got;
		}
		snd_ext_rate = got;
		if (got == rate)
			return 1;
	}
	Gpio(2, snd_gpio_data);		/* (neither: as the FDI's program left it) */
	wait_ms(50);
	snd_ext_rate = snd_ext_measure();
	return 0;
}

/* the MFP's interrupt set-up and its inputs, for the log: GPIP, AER,
   IERA, IERB, IMRA, IMRB (bit 3 of GPIP is the FDI's line its program
   reads; IERB bit 3 its interrupt) */
static unsigned char mfp_now[6];
static long mfp_read(void)
{
	static const unsigned char at[6] = { 0x01, 0x03, 0x07, 0x09, 0x13, 0x15 };
	int i;
	for (i = 0; i < 6; i++)
		mfp_now[i] = *(volatile unsigned char *)(0xfffffa00L + at[i]);
	return 0;
}

void snd_mfp_note(char *b, int n)
{
	if (SND_XB_NOW) {
		if (n > 0)
			b[0] = 0;
		return;
	}
	Supexec(mfp_read);
	snprintf(b, (size_t)n, "GPIP $%02X, AER $%02X, IERA $%02X, IERB $%02X, IMRA $%02X, IMRB $%02X", mfp_now[0],
		 mfp_now[1], mfp_now[2], mfp_now[3], mfp_now[4], mfp_now[5]);
}

unsigned short snd_matrix[4];	/* $FF8930-$FF8937 after snd_dsp_out (the log) */
static long read_matrix(void)
{
	volatile unsigned short *r = (volatile unsigned short *)0xffff8930L;
	int i;
	for (i = 0; i < 4; i++)
		snd_matrix[i] = r[i];
	return 0;
}

/* the matrix: the DSP's SSI (DSPXMIT) to the FDI (EXTOUT), on the
   external clock, Cubase Audio's way; on the Falcon's clock (at the
   rate's prescale) to the DAC as well. The DAC on the FDI's clock played
   white noise on Erez's Falcon (0.9), and so did the Analog 8's channel 3;
   the DSP joined to the matrix (Dsptristate) */
void snd_dsp_out(long rate, int ext)
{
	XBV();
	short pre = 1;
	unsigned i;
	if (ext)
		pre = snd_ext_pre;
	else
		for (i = 0; i < sizeof(snd_rates) / sizeof(snd_rates[0]); i++)
			if (snd_rates[i] == rate)
				pre = snd_prescales[i];
	Buffoper(0);
	/* one stereo pair out: the matrix's tracks as another program left
	   them (Cubase Audio leaves 4) put channels past 2 on the DSP port,
	   heard as a third channel at full scale on Erez's SoundPool Analog 8 */
	Settracks(0, 0);
	Setmontracks(0);
	/* (an external clock with no FDI's driver, a clock alone such as
	   Cubase Audio's CAC: no digital out to take the port's sound, so the
	   DAC too, on that clock, as Cubase Audio plays there; silent before,
	   a tester's CT63 with a CAC, 27 Nov 2026. With the FDI the port
	   alone, as before) */
	snd_connect(DSPXMIT, ext, pre);
	Dsptristate(1, 1);
	Supexec(read_matrix);
}

/* the DSP off the matrix, the matrix as EPlay found it */
void snd_dsp_off(void)
{
	XBV();
	Dsptristate(0, 0);
	Supexec(snd_put_regs);
}

/* the clock an MP3 plays on from the DSP when the FDI can't be put at its
   rate: the external clock as it is (the FDI's 44.1 or 48 kHz) when the
   DSP's resampler reaches it (x0.9 to x1.12), else the Falcon's lowest
   at or above the rate (49170 for 44.1 kHz: x1.115). The DSP resamples */
long snd_rate_dsp(long rate, int *ext)
{
	XB(snd_rate_for(rate, ext));
	long best = snd_rates[0];
	unsigned i;
	*ext = 0;
	if (snd_ext_use && snd_ext_rate &&
	    (snd_ext_only ? snd_ext_rate * 100 >= rate * 50 && snd_ext_rate * 100 <= rate * 200 :
			    snd_ext_rate * 100 >= rate * 90 && snd_ext_rate * 100 <= rate * 112)) {
		*ext = 1;
		return snd_ext_rate;
	}
	for (i = 0; i < sizeof(snd_rates) / sizeof(snd_rates[0]); i++)
		if (snd_rates[i] >= rate)
			best = snd_rates[i];
	return best;
}


/* the ring to the DSP's receive (one track, through the matrix), at the
   DSP's output rate: a WAV or AIFF it resamples (XSTREAM), no host-port
   word a sample */
int snd_open_feed(long rate, int ext)
{
	XB(0);
	return snd_open_to(rate, ext, 1);
}

/* the ring to the DSP's receive as two stereo tracks (4 words a frame),
   at the output's rate, for the synth on the DSP (dsp/gms.a56): its
   transmit set to the DAC and the port first (snd_dsp_out) */
int snd_open_gms(long rate, int ext)
{
	XB(0);
	return snd_open_to(rate, ext, 3);
}

/* (snd_exit, before the sound is given back: snd.c's weak hook) the FDI's
   lines as its program left them */
void snd_exit_hook(void)
{
	if (snd_fdi_changed) {
		Gpio(0, snd_gpio_dir);
		Gpio(2, snd_gpio_data);
		snd_fdi_changed = 0;
	}
}
#endif
