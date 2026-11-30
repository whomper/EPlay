/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * pcm.h - WAV and AIFF: what a file holds (from its first bytes), and its
 * samples made into what the Falcon's sound DMA plays, 16-bit stereo,
 * big-endian, left first. Runs on the Atari and in the tests.
 */
#ifndef PCM_H
#define PCM_H

enum { PCM_NONE, PCM_WAV, PCM_AIFF };

typedef struct {
	int kind;		/* PCM_WAV or PCM_AIFF */
	long rate;		/* Hz */
	int channels;		/* 1 or 2 */
	int bits;		/* 8, 16, 24 or 32 */
	int bytes;		/* a frame's: channels * bits / 8 */
	int big;		/* big-endian samples (AIFF) */
	int sign8;		/* 8-bit samples are signed (AIFF) */
	long data;		/* where the samples start in the file */
	long frames;		/* how many frames */
	/* IMA ADPCM (a WAV's format 0x11, as samplers write: 30 Nov 2026):
	   bits, big and bytes are then the samples' as pcm_adpcm_block makes
	   them, 16-bit big-endian; the file holds blocks of align bytes, each
	   spb frames (the last block may be short) */
	int adpcm;
	int align;
	int spb;
} PCMFMT;

/* the format from the file's first n bytes (n >= 12; up to 4 KB looked
   at): 1 and f filled, 0 if it isn't a WAV or AIFF EPlay plays (PCM:
   8, 16, 24 or 32 bits; or a WAV's IMA ADPCM; mono or stereo), with why
   in *why */
int pcm_probe(const unsigned char *p, long n, PCMFMT *f, const char **why);

/* an IMA ADPCM block of n bytes (n <= f->align; a short last one too)
   into out as 16-bit frames (f->channels words each, in the machine's
   own order: big-endian on the Atari, as f->big says): the frames made, 0 for a block too short to hold any.
   Each sample a look-up in two tables made at the first call (89 x 16:
   the difference and the next step), bit for bit as the IMA's own
   arithmetic */
long pcm_adpcm_block(const PCMFMT *f, const unsigned char *in, long n, short *out);

/* n frames of f's samples from src into dst as 16-bit stereo frames
   (dst holds n * 2 shorts): 8 bits made 16, 24 and 32 cut to 16, mono
   made stereo */
void pcm_convert(const PCMFMT *f, const unsigned char *src, short *dst, long n);
/* the same, each frame step shorts after the last (2: packed; the sound
   ring's four tracks: 8, the other six words left as they are) */
void pcm_convert_to(const PCMFMT *f, const unsigned char *src, short *dst, long n, int step);
/* k frames into dst (a frame every step words) at the rate out, from
   src's frames (2 words each) at the rate in, in < out (the DSP's XSTREAM,
   which resamples them): a frame with a sample where the step comes to
   one, its two words' lowest bit set (no such frame is zeros: the DSP
   tells them apart so, and finds its step again from them), zeros where
   it doesn't. *acc is the step's phase (0 to out - 1), carried on; *used
   src's frames taken. The frames written: k, or fewer where src ran out */
long pcm_spread(const short *src, long n, short *dst, long k, int step, long in, long out, long *acc,
		long *used);

/* the volume on samples (the FDI's, where the codec's attenuation isn't
   heard): g in Q15, 32768 as they are. A change glides: g moves to the new
   value over PCM_RAMP frames, a step each frame, so a volume step is never
   a jump in the wave (the family's rule: a control on the sound never
   clicks). As they are when g is 32768 and not moving: bit for bit */
#define PCM_RAMP 256
typedef struct {
	long g, to, d, left;
} PCMGAIN;
void pcm_gain_set(PCMGAIN *s, long g);	/* at once (a file's start) */
/* n frames, step shorts apart (each frame's first two), scaled, g going to `to` */
void pcm_gain(PCMGAIN *s, long to, short *p, long n, int step);
int pcm_gain_idle(const PCMGAIN *s, long to);	/* 1: nothing to do (as they are) */

#endif
