/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * mp3frame.h - the 68030's part of an MP3 decode: it finds the frames,
 * reads their headers and side information, keeps the bit reservoir, and
 * makes each frame a packet of 24-bit words for the DSP (mp3dsp.c is the
 * DSP's part). No decoding happens here: a packet is the frame's side
 * information, laid out for the DSP, and its main data from where
 * main_data_begin points.
 *
 * A packet:
 *   word 0      flags: PK_STEREO, PK_MS, PK_IS, PK_MUTE, PK_LSF (MPEG-2 or
 *               2.5: one granule), the rate (PK_RATE)
 *   word 1      N, the main data words at the end
 *   then for each granule (two, or one with PK_LSF), each channel, PK_GC
 *   words:
 *     0  part2_3_length (bits)
 *     1  big_values * 2 (lines)
 *     2  global_gain
 *     3  MPEG-1: slen1 | slen2 << 4; MPEG-2: slen[0..3] in 4 bits each,
 *        and the row of nr_of_sfb (0..5) << 16
 *     4  block_type | mixed << 2 | scalefac_scale << 3 | preflag << 4
 *        | count1table_select << 5 | intensity_scale << 6 (MPEG-2, the
 *        right channel) | scfsi << 8 (MPEG-1, granule 1)
 *     5  table_select[0] | [1] << 5 | [2] << 10
 *     6  region 1's first line
 *     7  region 2's first line
 *     8  subblock_gain[0] | [1] << 3 | [2] << 6
 *   then the N words of main data, 23 bits each in bits 22-0 (so that every
 *   word is positive, as the DSP's bit reader needs: dsp/huff.a56), the
 *   first bit highest: from main_data_begin bytes back, the bits of every
 *   granule.
 * A PK_MUTE packet (no reservoir yet, after a seek) has no granules: the
 * DSP plays its 1152 samples as silence.
 */
#ifndef MP3FRAME_H
#define MP3FRAME_H

#define PK_STEREO	0x01
#define PK_MS		0x02
#define PK_IS		0x04
#define PK_MUTE		0x08
#define PK_LSF		0x100
#define PK_PCM		0x400	/* WAV, AIFF through the DSP: 576 frames (PK_LSF too),
				   each sample a word, (s + 32768) << 7: no bit 23 */
#define PK_DROP		0x800	/* gapless: from this frame's output, after word 1's
				   bits 11-21 of its samples, the flags' bits 12-22
				   left out (the encoder's padding, the next file's
				   delay); word 1's bits 0-10 are N as ever */
#define PK_DROP_N(f)	(((f) >> 12) & 0x7ff)
#define PK_DROP_AT(w1)	(((w1) >> 11) & 0x7ff)
#define PK_N(w1)	((w1) & 0x7ff)
#define PK_RATE(f)	(((f) >> 4) & 15)	/* 0-2: 44.1, 48, 32 kHz; 3-5: 22.05,
						 * 24, 16; 6-8: 11.025, 12, 8 */
#define PK_GC		9
#define PK_MAXDATA	700	/* main data words: 511 + 1441 bytes at most, 23 bits a word */
#define PK_MAX		(2 + 4 * PK_GC + PK_MAXDATA)

typedef struct {
	int version;		/* 1: MPEG-1, 2: MPEG-2, 25: MPEG-2.5 */
	int layer;		/* 3 */
	int crc;		/* 1: a CRC follows the header */
	int bitrate;		/* kbit/s */
	int rate;		/* Hz */
	int rate_index;		/* 0..8, as PK_RATE */
	int padding;
	int mode;		/* 0 stereo, 1 joint, 2 dual, 3 mono */
	int mode_ext;
	int channels;
	int length;		/* the frame's bytes */
	int samples;		/* a channel's samples: 1152, or 576 for MPEG-2 */
} MP3HDR;

typedef struct {
	unsigned char res[4096 + 4];	/* main data of the last frames (+4: the packing's reads) */
	int nres;
} MP3PARSE;

/* the header at p (4 bytes): 1 and h filled, or 0 if it isn't one EPlay
 * plays (MPEG-1, 2 or 2.5 layer III, not free format) */
int mp3_header(const unsigned char *p, MP3HDR *h);

void mp3_reset(MP3PARSE *ps);

/* the file's frames, from a header in its first frame f (h): LAME's and
 * Xing's "Xing" (VBR) or "Info" (CBR), Fraunhofer's "VBRI"; 0 when it has
 * none. *vbr 1 for Xing and VBRI. The frame itself holds no sound. */
long mp3_info_frames(const unsigned char *f, const MP3HDR *h, int *vbr);
/* 1 when the frame is a Xing, Info or VBRI frame (no sound), whatever fields it has */
int mp3_info_is(const unsigned char *f, const MP3HDR *h);

/* a Xing frame's table (VBR): toc[i] is where i % of the time begins, in
   256ths of the file's frames' bytes; 1, or 0 when it has none */
int mp3_info_toc(const unsigned char *f, const MP3HDR *h, unsigned char *toc);

/* LAME's tag, after the Xing or Info frame's own fields (ffmpeg's encoders
   write it too): the encoder's delay at the start and its padding at the
   end, in samples (gapless: the file's own sound is the frames' samples
   less both, past the decoder's 529); its ReplayGain fields as written. 1
   with l filled, 0 if the frame has none */
typedef struct {
	char encoder[10];	/* "LAME3.100", "Lavc61.3." */
	int delay, padding;	/* samples */
	int radio_gain;		/* the track gain's 16 bits as written (0: none) */
	int audiophile_gain;	/* the album's, the same way */
	long peak;		/* the peak, 32-bit float's bits (0: none) */
} MP3LAME;
int mp3_info_lame(const unsigned char *f, const MP3HDR *h, MP3LAME *l);

/* the frame at f, of h->length bytes, as a packet: its words, or -1 if the
 * frame is bad (the reservoir is kept) */
int mp3_packet(MP3PARSE *ps, const MP3HDR *h, const unsigned char *f, unsigned long *pk);
/* the packet's global_gain moved by up steps of 2^(1/4) (less than 0:
   quieter), held to 0..255: the volume and ReplayGain on an MP3, with no
   DSP time. A muted packet is left as it is */
void mp3_packet_gain(unsigned long *pk, int up);

#endif
