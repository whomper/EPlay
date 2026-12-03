/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dspgms.h - the internal synth on the Falcon's DSP (dsp/gms.a56): its
 * program loaded and the stream started, the DSP's transmit to the DAC
 * and the port at the output's rate, the sound DMA's two tracks into its
 * receive (snd_open_gms: the 68030 writes the blocks, gmsdsp.h); stopped,
 * its counts for the log.
 */
#ifndef EPLAY_DSPGMS_H
#define EPLAY_DSPGMS_H

/* the DSP locked and its program loaded: 1, else 0 with why set */
int dspgms_open(const char **why);
/* its transmit to the DAC and the port at rate (the external clock's,
   ext): before the DMA's ring is opened (snd_open_gms) */
void dspgms_out(long rate, int ext);
/* the stream started (the DMA's ring opened and written first) */
void dspgms_play(void);
extern int dspgms_noplay;	/* (the rigs': PLAY not sent, the DSP silent as on a real Falcon, 29 Nov 2026) */
/* the tick: the DSP's late count read if it sent one (never waits) */
void dspgms_poll(void);
/* the blocks late so far (their segment already playing): the DSP falling
   behind, as play.c's judge counts it */
long dspgms_busy(void);		/* the DSP's busy words, 21 bits running on (-1: none yet) */
long dspgms_late(void);
/* the words it passed over finding blocks so far: its input out of step
   (a block's start not where the last ended) */
long dspgms_skipped(void);
long dspgms_skipped_lead(void);	/* those before its first block (the matrix's zeros before the DMA plays) */
long dspgms_skipped_since(void);	/* those since: its input out of step */
/* how far it got (0 nothing heard since PLAY, 1 its sound output set
   going and its first frame waited for, 2 waiting for its first block, 3
   rendering), and the ms since it last sent a word */
int dspgms_step(void);
/* while it waits for its first block (step 2): the receive's place in its
   ring (0 to 2047), how often it moved (the DMA's words coming), and the
   SSI's status register, as the DSP's words last said (the log's) */
void dspgms_waiting(int *ring, long *moves, int *ssisr);
long dspgms_quiet_ms(void);
/* the stream stopped, the DSP given back; its counts: the blocks
   rendered, those late, the words passed over finding blocks (-1: not
   answered) */
void dspgms_close(long *blocks, long *late, long *skipped);
void dspgms_term(void);		/* (term.c: EPlay ending however it ends) */

#endif
