/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * snddsp.h - EPlay's own at the Falcon's DSP port, beyond common's snd.h:
 * the FDI and the DSP's routing (snddsp.c).
 */
#ifndef SNDDSP_H
#define SNDDSP_H

extern int snd_ext_only;	/* Settings' Output: FDI (it at any ratio) */
extern int snd_fdi;		/* the FDI's driver is there */
extern int snd_fdi_nosig;	/* snd_fdi_set found no signal at the FDI's input */
extern char snd_fdi_note[];	/* snd_fdi_set's tries: each value and its measure */
extern unsigned short snd_matrix[4];	/* $FF8930-7 after snd_dsp_out */

void snd_fdi_init(void);	/* (after snd_init) the FDI's driver looked for */
int snd_fdi_set(long rate);	/* the FDI to 44.1 or 48 kHz: 1 when its clock is at it */
void snd_dsp_out(long rate, int ext);	/* the DSP's SSI to the DAC and the FDI, at rate */
void snd_dsp_off(void);		/* off the matrix again */
void snd_mfp_note(char *b, int n);	/* the MFP's interrupts and inputs now, for the log */
long snd_rate_dsp(long rate, int *ext);	/* an MP3 from the DSP: the clock it resamples to */
int snd_open_feed(long rate, int ext);	/* the ring to the DSP's receive (one track): XSTREAM */
int snd_open_gms(long rate, int ext);	/* the ring to the DSP's receive, two tracks: the synth's blocks */

#endif
