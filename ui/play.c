/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * play.c - a file played (play.h), in two halves that meet in a queue in
 * memory (TT RAM where there is some, as big as a third of the largest
 * free block, 8 MB at most):
 *
 *   GEM's steps (play_step) read the file in pieces of up to 32 KB into
 *   the queue: a WAV's or AIFF's samples as they are, an MP3's frames
 *   made into the DSP's packets (src/mp3/mp3frame.c).
 *
 *   The tick (atari/feed.c, a thousand times a second, in an interrupt)
 *   takes from the queue into the sound ring in ST RAM (atari/snd.c): the
 *   samples converted (src/pcm.c), or a packet sent to the DSP and its
 *   frame read back when decoded (atari/dspmp3.c).
 *
 * So the music doesn't wait for GEM: a menu held open, the file selector,
 * a dialog or another program stop only the reading, and the queue holds
 * seconds to minutes of music (a stock Falcon's 4 MB: about 3 s of CD
 * sound, 12 s of MP3 at 320 kbit/s; the owner's 128 MB TT RAM: 47 s, minutes).
 * The DMA starts when a quarter of a second is in the ring; after the
 * file's end, silence follows until the last sample has played.
 *
 * Phase 1 plays at the file's own rate where the Falcon has it: through an
 * external clock (the FDI's 44.1 or 48 kHz), or the Falcon's own 49170,
 * 32780... Hz. Other rates play at the nearest of those (so faster or
 * slower) until phase 2's resampling.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "tos.h"
#include "tickcode.h"
#include "play.h"
#include "snd.h"
#include "snddsp.h"
#include "feed.h"
#include "dspmp3.h"
#include "dspgms.h"
#include "gmsdsp.h"
#include "cmp3.h"
#include "hostirq.h"
#include "../src/pcm.h"
#include "mp3frame.h"
#include "elog.h"
#include "prefs.h"
#include "mp3dsp.h"
#include "tags.h"
#include "netsrc.h"
#include "plat.h"
#include "conn.h"
#include "busy.h"
#include "vgm.h"
#include "midiplay.h"
#include "vgmfile.h"
#include "vgmplay.h"
#include "xalloc.h"
#include "resamp.h"

#define FBUF (64L * 1024)	/* the file's start: what it is, where it starts */
#define PIECE 32768L		/* the most read at once (guidelines 6.5) */
#define QMIN (128L * 1024)
#define QMAX (8L * 1024 * 1024)

char play_name[64], play_info[80], play_out[80];
int play_nosig;
TAGS play_tags;
long play_kbps, play_hz;
const char *play_via = "";
int play_tags_late;		/* a VGZ's GD3 come once it unpacked as it played */
int play_busy_turn;

static int state = PS_IDLE, kind, fh = -1, eof;
static int dsp;			/* the DSP decodes it: an MP3 */
static int vgm;			/* a VGM or VGZ plays on the YM2149 (phase 9: vgmplay.c) */
static int mid;			/* a MIDI file plays out of the MIDI port (midiplay.c, decided 25 Nov 2026) */
/* an MP3 decoded on the CPU (MP3FPU.OVL, cmp3.c: a 68060 with no Falcon DSP
   free), played as a WAV is: its frames decoded into the queue by fill,
   resampled there to the output's rate (16-bit big-endian stereo) */
static int cmp;
static int cmp_vgm;		/* (phase 11) a VGM's chips made on the CPU (vp_render), not a file's frames */
static int cmp_mid;		/* a MIDI file made into sound by the internal synth (mp_render, 26 Nov 2026) */
static int gsd;			/* a MIDI file on the internal synth on the Falcon's DSP (dsp/gms.a56; 0 in the STE's edition) */
/* (the 68030's share of the synth on the DSP, its blocks written by the
   tick, is the limit: a dense piece's 16 voices some 40 % of Hatari's
   Falcon at 32 MHz with TT RAM, more than a 68030 as sold has: measured
   as it plays, below) */
/* (28 Nov 2026: art_cpu_turns, a loop reading TOS's 200 Hz count in ST
   RAM, measured the memory more than the 68030: the owner's 50 MHz DFB1
   gave 519 where Hatari's 16 MHz Falcon gives 1,171, and was sent to the
   port. Now the synth on the DSP starts on any 68030 with the DSP, and the
   68030's own work for it decides: over GSD_BUSY % of the time in its
   first GSD_JUDGE_MS, or GSD_UNDER underruns in its first 30 s, and it
   goes on from there on the port, this version remembering it in
   EPLAY.INF. The DSP's own pace too: GSD_LATE blocks late in its first
   30 s (the DSP behind: the sound slow and broken) and the same; the
   gate's 4 MB Falcon in Hatari, 280 of 604, the owner's none) */
#define GSD_JUDGE_MS 2000L
#define GSD_BUSY 50
#define GSD_UNDER 3
#define GSD_LATE 8
#ifndef EPLAY_ST
static int gsd_too_slow, gsd_judged;
/* the synth on the DSP faulty for this play (it sent nothing, never
   started, stopped answering, or its input fell out of step): the port
   for this file's next open alone (the seek to its place), never kept in
   EPLAY.INF (a fault isn't the machine's speed: 29 Nov 2026) */
static int gsd_fault;
static long gsd_skip_mark;		/* the words passed over at the last second's look, and when */
static unsigned long gsd_skip_at;
#define GSD_SKIP 2048		/* words passed over in a second, music still coming: its input out of step (4 blocks; a
				   start passes over some 500, and the silence after the music all it gets) */
#define GSD_QUIET 1000		/* ms with no word from the DSP: it stopped */
static unsigned long gsd_busy, gsd_from;	/* (200 Hz ticks: the records' making, and since when) */
/* (3 Dec 2026: a dense passage, its notes high and long, overloaded the
   owner's 50 MHz 68030 a minute into a piece: underruns, its input out of
   step, the port) the 68030's share looked at each half second: over
   GSD_SHED %, an underrun, or a voice left out of a block for its room,
   and fewer voices sound (gms_most: those let go end, then the oldest
   notes), GSD_FLOOR at the fewest; under GSD_EASE for 4 s, one more, to
   the voices it started with. Not a fault, nor too slow: only at the
   floor do its share and underruns judge it */
#define GSD_SHED 45
#define GSD_EASE 30
#define GSD_FLOOR 4
static unsigned long gw_at, gw_tb, gw_tl, gw_gb, gw_left;
static long gw_under, gw_pc, gsd_excused;
static int gw_calm, gsd_cap, gsd_sheds;
#endif
/* (the info line's: where the sound is made) */
#ifdef EPLAY_FB
#define OUT_HW "FireBee"
#else
#define OUT_HW (SND_XB ? "XBIOS" : "Falcon")	/* (phase 11, step 4: the XBIOS's sound alone) */
#endif
/* (the log's: whose clock the sound plays on; "the Falcon's clock" was
   all it said until a FireBee's log, 6 Dec 2026) */
static const char *out_clock(void)
{
#ifdef EPLAY_FB
	return "the AC'97's clock, through FireTOS's XBIOS";
#else
	if (SND_XB)
		return "the XBIOS's clock";
	if (snd_dma8)
		return "the 8-bit DMA's clock";
	return "the Falcon's clock";
#endif
}
#define CMP_IN 16384
#define CMP_NET_LEAD_S 6	/* a station the CPU decodes: seconds queued before it plays */
static unsigned char cmp_in[CMP_IN];
static long cmp_at, cmp_n;		/* the file's bytes waiting in cmp_in */
static short cmp_pcm[1152 * 2];
static long cmp_rin;			/* the file's rate */
static RESAMP cmp_lin;		/* (common's resamp.c: the straight line between samples) */
#ifdef EPLAY_FB
/* the FireBee: the DSP's 8-tap filter a sample at a time (mp3rss, its
   sums on the EMAC) in place of the straight line between two samples
   (22 Nov 2026: "Firebee optimization ... sample rate"); set up at
   the first samples after each play_open (cmp_rs_ok 0) */
static MP3RSS cmp_rs;
static long cmp_rs_out;			/* the output's rate */
static int cmp_rs_ok;
/* the straight line again for the rest of this play, the ColdFire behind
   with the filter (cmp_watch): when, in the sound's ms (-1 not) */
static int cmp_rs_cheap;
static long cmp_rs_cheap_at = -1;
static short cmp_rsbuf[(1152 * 7 + 8) * 2];	/* (1,152 in, 8 kHz to 49,170 Hz: 7,080 out) */
#define CMP_RS_RESET() (cmp_rs_ok = 0, cmp_rs_cheap = 0, cmp_rs_cheap_at = -1)
#else
#define CMP_RS_RESET() ((void)0)
#endif
/* LAME's delay and padding (its tag), the decoder's 529 samples with it:
   the samples left out at the start, and how many there are to play (-1:
   not known: a file with no tag, or played from a place in it) */
static long cmp_skip, cmp_keep;
#if defined(EPLAY_FB) || defined(SND_XB_ON)
/* (the FireBee, and the XBIOS's sound alone in EPLAY.PRG: a WAV or AIFF
   through the same path, its frames made 16-bit stereo by pcm_convert in
   place of an MP3 frame's decoding, so that it is resampled to the
   output's rate as an MP3 on the CPU is: the XBIOS's sound plays at the
   Falcon's rates alone, 49,170 Hz here) */
static int cmp_wav;
static PCMFMT wfmt;		/* the file's own format */

#define CMP_WAV cmp_wav
static int wav_frame(const unsigned char *in, int n, short *pcm, MP3OVL_INFO *fi)
{
	int k = n / wfmt.bytes;
	if (k > 1152)
		k = 1152;
	fi->channels = 2;
	fi->frame_bytes = k * wfmt.bytes;
	if (k > 0)
		pcm_convert(&wfmt, in, pcm, k);
	return k;
}
#else
#define CMP_WAV 0
#endif
static long open_fs;			/* the file's samples by its Xing frame (0: none) */
static void cmp_trim(int has_lt, const MP3LAME *lt, long fs, int from_start)
{
	cmp_skip = 0;
	cmp_keep = -1;
	if (has_lt && from_start) {
		cmp_skip = lt->delay + 529;
		if (fs > 0)
			cmp_keep = fs - lt->delay - lt->padding;
	}
}
/* a WAV or AIFF the DSP resamples (XSTREAM: 4 Nov 2026, the right
   pitch at any rate): the ring at the DSP's rate, through the matrix to
   its receive, a frame with a sample where the step has one (pcm_spread).
   xs_acc the step's phase; xs_in the file's frames sent; xs_sil the end's
   silence still to send (frames with samples: the last packets out);
   xs_end_at the frames written when it was in (-1: not yet) */
static int xs, xs_dry_now;
static long xs_acc, xs_in, xs_sil, xs_end_at = -1, xs_dry;	/* xs_dry: the queue's dry stretches */
#define XS_BUF 1024
static short xsbuf[XS_BUF * 2];
static int s_ext;		/* on the FDI's clock (the volume digital) */

/* the volume (3 Nov 2026: a bar like the position's, and + and -):
   0 silent, VOL_MAX full (0 dB); since 1.46 logarithmic, 24 steps (decided
   17 Nov 2026: "it should be logarithmic and not linear. The lower volume
   is not low enough just before full off"): vol_att's 1.5 dB steps down,
   fine at the top, 60 dB down at 1. The codec takes 22.5 dB at most: past
   it the rest goes on the samples. The Falcon's own
   output by the codec's attenuation (its steps, 0 to 22.5 dB; silent: the
   DAC's adder off). The FDI's digital, in the same steps: an MP3's
   global_gain lowered (each is 2^(1/4), 1.505 dB: no DSP time, and the
   DSP's arithmetic as it is), WAV and AIFF scaled as the tick writes
   them. At 0 dB nothing is touched: the samples bit for bit */
static int vol = VOL_MAX;
int play_vol_att(int v)
{
	return snd_vol_att(v);	/* (common's sndvol.c, from this file's: the same steps) */
}
static volatile long t_gain = 32768;	/* WAV, AIFF on the FDI: Q15; 32768 as they are */
static volatile int t_gsub;		/* MP3 on the FDI: off each global_gain */
/* ReplayGain (phase 8b, 9 Nov 2026: Auto by default, louder only
   as far as the peak lets it): in the volume's steps, on top of it. Kept
   digital where the samples are touched anyway (an MP3's global_gain, WAV
   and AIFF scaled by the tick), so that the gapless join changes it where
   the next file's first sound is made, not when it is heard; on the STE's
   68000 (no gain on its samples) the LMC1992 takes the cut, and nothing is
   made louder. rg_now the file the queue is in, rg_next the next's (once
   the tick has passed into it, rg_crossed: rg_next is what it makes) */
static RGAIN rgv_now, rgv_next;
static MP3LAME open_lt;
static int open_has_lt;
static int rg_now, rg_next;
static volatile int rg_crossed;
static volatile long t_gain_nx = 32768;
static volatile int t_gsub_nx;
static const long boost_tab[RG_BOOST + 1] = {
	32768, 38968, 46341, 55109, 65536, 77936, 92682, 110218, 131072
};

/* d steps down (less than 0: up) as Q15 and as global_gain's */
static void gain_at(int d, long *g, int *sub)
{
	if (d < 0) {
		*g = boost_tab[-d > RG_BOOST ? RG_BOOST : -d];
		*sub = d;
	} else {
		*g = snd_gain_of(d);
		*sub = d;
	}
}

static void apply_volume(void)
{
	int a = play_vol_att(vol);	/* 0..40 steps of 1.5 dB down, while vol is 1 or more */
	int sub, subn, digital = !(snd_dma8 && !snd_dma8_interp);	/* (not the STE's 68000) */
	long g, gn;
	if (vgm) {
		vp_volume(a, !vol);	/* (vgmplay.c: the chips' ways) */
		return;
	}
	if (mid
#ifndef EPLAY_ST
	    || gsd
#endif
	    ) {
		mp_volume(a, !vol);	/* (the GM master volume) */
#ifndef EPLAY_ST
		if (gsd)
			snd_dac_volume(0, 0);	/* (the synth's own level; the FDI's way too) */
#endif
		return;
	}
	/* (the Falcon's own clock too: the matrix sends the sound to the FDI
	   as well as the DAC, and the codec's attenuation is the DAC's alone:
	   16 Nov 2026, Output DSP's volume heard only at 0. Volume on
	   the samples there, the codec at 0 dB) */
	int matrix = !snd_dma8 && !SND_XB;
	if ((s_ext || matrix || (snd_dma8 && snd_dma8_interp)) && play_is_open()) {
		snd_set_att(0, 0);	/* (the hardware at 0 dB: all of it on the samples) */
		gain_at(a - rg_now, &g, &sub);
		gain_at(a - rg_next, &gn, &subn);
	} else {
		int cut = !digital && rg_now < 0 ? -rg_now : 0;
		/* (past the codec's 22.5 dB, the rest on the samples where they
		   are touched; the STE's LMC1992 takes the whole of it) */
		int over = digital && a > 15 ? a - 15 : 0;
		if (matrix)
			snd_dac_volume(vol ? a : 15, !vol);	/* (no file open: the codec at the volume, EPlay's own) */
		else
			snd_set_att(a + cut, !vol);	/* (common's: the STE's LMC1992, the XBIOS's codec) */
		gain_at(digital ? over - rg_now : 0, &g, &sub);
		gain_at(digital ? over - rg_next : 0, &gn, &subn);
	}
	if (!vol) {
		g = gn = 0;
		sub = subn = 255;
	}
	/* (the tick may pass into the next file between: asked again after) */
	t_gain_nx = gn;
	t_gsub_nx = subn;
	t_gain = rg_crossed ? gn : g;
	t_gsub = rg_crossed ? subn : sub;
	if (rg_crossed) {
		t_gain = gn;
		t_gsub = subn;
	}
}

/* the tick's: the queue has passed into the next file */
static void rg_cross(void)
{
	if (rg_crossed)
		return;
	t_gain = t_gain_nx;
	t_gsub = t_gsub_nx;
	rg_crossed = 1;
}

/* the file's gain: its tags', else LAME's tag's (l: 0 where none) */
static void rg_take(RGAIN *r, const TAGS *t, const MP3LAME *l)
{
	*r = t->rg;
	if (l) {
		if (r->track == RG_NONE)
			r->track = rg_lame(l->radio_gain, 1);
		if (r->album == RG_NONE)
			r->album = rg_lame(l->audiophile_gain, 2);
		if (!r->tpeak)
			r->tpeak = rg_float_q16((unsigned long)l->peak);
	}
}

static int rg_of(const RGAIN *r)
{
	return rg_pick(r, settings_rgain(), settings_shuffle());
}

/* Settings or Shuffle changed: the gain again, as it glides */
void play_rgain_changed(void)
{
	rg_now = rg_of(&rgv_now);
	rg_next = rg_of(&rgv_next);
	apply_volume();
}

void play_set_volume(int v)
{
	if (v < 0)
		v = 0;
	if (v > VOL_MAX)
		v = VOL_MAX;
	vol = v;
	apply_volume();
}

int play_volume(void)
{
	return vol;
}

static PCMGAIN gs = { 32768, 32768, 0, 0 };	/* the tick's: the volume gliding to t_gain */
static volatile int loading;	/* MP3: the DSP's program still going in (the tick's);
				   2 while GEM's steps reset the DSP, after Play's draw */
static PCMFMT fmt;
static long rate, out_rate, len_ms, file_size;
/* phase 7: a station or stream in place of the file (netsrc.c): its
   bytes from the network, the queue filled with what has come */
static int net;
static long net_pend_at, net_pend_n;	/* the first audio, read with the probe: in fbuf */
int play_net_lost;		/* the connection ended: play_step connects again */
static int net_song;		/* a library's song: its end is the end (play_net_song) */
/* a library's song that can be gone into: its address from a place in it
   (play_net_song's), its length; kept over Pause (0: a station, or none) */
static int (*net_url)(long at_ms, char *url, int n, char *err, int en);
static long net_len;
static int net_lib;		/* a library's song or episode is the one open (over Pause too) */
static int net_reopening;	/* (play_open called by net_reopen: net_url kept) */
/* a library's song its server sends whole, whatever place is asked (a
   Jellyfin that streams the file as it is, not made anew: 30 Nov 2026):
   its length in bytes, the first answer's; and net_bytes once a place
   asked came back the whole, the places then asked by their bytes */
static long net_whole;
static int net_bytes;
static int net_reopen(long ms, char *err, int n);
const char *art_state(void);		/* (art.c's, for the stall's log line) */
static unsigned char *fbuf;	/* the file's first bytes, fpos..fend */
static long fpos, fend;
static MP3PARSE parse;		/* the tick's */
#define PKS_MAX (1 + 1152 > PK_MAX ? 1 + 1152 : PK_MAX)	/* (a PCM packet: 576 frames) */
static unsigned long pks[2][PKS_MAX];	/* the tick's packets: one going to the DSP, */
static unsigned long *pk = pks[0];	/* the next made in the other */
static unsigned char fr[2048];	/* the tick's: a frame, whole */
static long last_sec = -1;
static long data_left;		/* bytes still to read into the queue */
static char cur_path[SURL_PATH];	/* the file open (play_seek opens it again); a library song's address too (its universal one some 360 characters, 2 Dec 2026) */

const char *play_path(void)
{
	return cur_path;
}
/* Quality, by itself (4 Nov 2026: no longer a setting): an MP3 on
   the DSP and the Falcon's clock plays at High (49,170 Hz); one the DSP
   falls behind with (granules late) goes on at Normal (32,780 Hz, up to
   about 15 kHz) from where it is, until another file opens (granules
   late: settings_qlate's 3) */
static int q_normal;
int play_note_new;		/* what plays changed by itself (Normal): the bar and info line again */
static long seek_ms, base_ms;	/* play_seek's place for play_open; where this play began */
static long seek_byte;		/* MP3: Pause's frame, where Play takes it up (0: by seek_ms) */
static long q_base;		/* MP3: where the queue's first byte is in the file */
#define FR_RING 32
static long fr_at[FR_RING];	/* MP3: the last frames sent, where each is in the file (the tick's) */
static long fr_sent;		/* (and how many: their index) */
static int paused;		/* Pause: stopped where it was, Play goes on from there */
static long pause_ms, pause_byte;
static long bitrate;		/* MP3: the first frame's, kbit/s (a stream's: as its frames come, net_rate) */
static unsigned long rate_at;	/* (net_rate's last look, 200 Hz) */
static unsigned char xtoc[100];	/* MP3: its Xing frame's table (VBR), if has_toc */
static int has_toc;
static long xing_at;		/* MP3: where its frames begin (the Xing frame's, where it has one) */

/* the queue: the file's bytes from its first sample or frame on, as
   they are. q_w is GEM's, q_r the tick's: totals */
static unsigned char *q;
static long q_size;		/* bytes (WAV, AIFF: whole sample frames) */
static volatile long q_w, q_r;
static long q_woff, q_roff;	/* where they are in the queue (GEM's, the tick's) */
static int bshift;		/* a sample frame's bytes as a shift; -1 when not a power of 2 */
#define FR2B(k)	(bshift >= 0 ? (k) << bshift : (k) * fmt.bytes)
#define B2FR(b)	(bshift >= 0 ? (b) >> bshift : (b) / fmt.bytes)
static volatile int src_done;	/* the whole file is in the queue */

/* gapless (phase 8a): the next file follows on in the same queue and the
   same stream when its sound is the same (an MP3 at the same rate; a WAV
   or AIFF of the same format), opened as this one's last bytes go into
   the queue; the bar, the title and the time become its own when its
   first sound is heard */
static volatile long chain_q = -1;	/* the queue's total where the next file's bytes begin; -1 none */
static volatile long chain_frame = -1;	/* MP3: the DSP frame its first packet is (t_frames then) */
static volatile int chain_cross;	/* MP3: the tick has reached chain_q (the parser begun again) */
static long chain_at;			/* MP3: the next file's first frame, in its file */
static int chain_asked;			/* play_wants_next said so for this file */
static int chain_heard;			/* the next file's sound has begun: play_chained says so once */
static long fr_base, pcm_base;		/* the DSP's frames and the samples played before this file's */
static struct {
	char path[256], name[64], info[80];
	TAGS tags;
	long len_ms, kbps, bitrate, xing_at;
	int has_toc;
	unsigned char xtoc[100];
} nx;					/* the next file's, until it is heard */
static volatile int pk_chain;		/* MP3: the packet made is the next file's first */
/* gapless, LAME's tag (mp3_info_lame): this file's padding and the next's
   delay, in samples (-1: no tag); the drop (PK_DROP) put on a packet once */
static volatile int cur_pad = -1, nx_delay = -1, nx_pad = -1;
static volatile int drop_set;

/* the tick's own */
static volatile int t_end, t_dsp, t_failed;
static volatile long t_ended_at;	/* the frames written when the file's end came; -1 before */
static volatile long t_frames;	/* MP3 frames sent to the DSP */

static unsigned long ms_now(void)
{
	return tos_ms();
}

/* ---- MiNT: a bigger share of the CPU while the CPU makes the sound ----
   (6 Dec 2026: a FireBee's station broke up while a browser was busy
   beside it; MiNT shares the CPU among the programs by their priority.)
   Pnice(d) adds d to the Unix-way priority, less is more, and gives back
   minus it in a word (FreeMiNT's k_resource.c); refused (EACCES) for a
   process not the superuser's, and EINVFN (-32) where GEMDOS has no MiNT.
   Prusage: the process's system and user time in ms, MiNT's count, so the
   log tells EPlay's own time from what other programs took */
#define Pnice(d)   trap1_ww(0x10a, (d))
#define Prusage(r) trap1_wl(0x11e, (long)(r))
#define CPU_NICE 10
static int nice_by;			/* how much higher EPlay's priority is, to give back */
static int nice_said;			/* a refusal logged once a run */
static long use_ms0 = -1;		/* Prusage's sum as the CPU began, -1 not counting */
static unsigned long use_t0;

static long use_ms(void)
{
	long r[8];
	if (Prusage(r) < 0)
		return -1;
	return r[0] + r[1];
}

static void cpu_share_on(void)
{
	long b, a;
	if (!cmp || nice_by || use_ms0 >= 0)
		return;
	b = Pnice(0);
	if (b < 0)
		return;				/* (not MiNT: the CPU is EPlay's alone anyway) */
	use_ms0 = use_ms();
	use_t0 = ms_now();
	a = Pnice(-CPU_NICE);
	if (a < 0) {
		if (!nice_said)
			elog("MiNT: a bigger share of the CPU refused (%ld): EPlay isn't the superuser's", a);
		nice_said = 1;
		return;
	}
	nice_by = (short)a - (short)b;	/* (the word's minus: what was gained) */
	if (nice_by > 0)
		elog("MiNT: EPlay's priority %d higher while the CPU makes the sound (the Unix way, %d to %d)",
		     nice_by, -(short)b, -(short)a);
	else
		nice_by = 0;			/* (at the top already) */
}

/* the log's line: EPlay's own time against the clock's, since it began */
static void cpu_share_note(void)
{
	long now;
	unsigned long wall;
	if (use_ms0 < 0 || (now = use_ms()) < 0)
		return;
	wall = ms_now() - use_t0;
	elog("the CPU: EPlay's own %ld ms of the %lu ms since it began (MiNT's count; the rest EPlay waiting, other "
	     "programs and the system: where its work above took more of the clock than this, others had the CPU)%s",
	     now - use_ms0, wall, nice_by ? "; its priority raised" : "");
}

static void cpu_share_off(void)
{
	if (nice_by > 0) {
		long r = Pnice(nice_by);
		elog("MiNT: EPlay's priority given back (the Unix way, %d)", r < 0 ? 0 : -(short)r);
	}
	nice_by = 0;
	use_ms0 = -1;
}

/* the buffer topped up from the file: what is left moved to its start */
static long refill_cap = 32768;	/* a read's most (play_chain's: 8 KB, its turn short) */
static void refill(void)
{
	long n;
	if (eof || fend - fpos > FBUF / 2)
		return;
	if (fpos) {
		memmove(fbuf, fbuf + fpos, (size_t)(fend - fpos));
		fend -= fpos;
		fpos = 0;
	}
	n = net ? ns_read(fbuf + fend, (FBUF - fend) > refill_cap ? refill_cap : FBUF - fend, 1) :
		  Fread(fh, (FBUF - fend) > refill_cap ? refill_cap : FBUF - fend, fbuf + fend);
	if (n <= 0)
		eof = 1;
	else
		fend += n;
}

/* an IMA ADPCM WAV (pcm.c, 30 Nov 2026): its blocks read and decoded as
   the queue takes them, so that all after the read is a 16-bit WAV's;
   ad_out the block decoded, ad_pos to ad_len what is left of it (bytes),
   ad_drop the bytes left out of the first block at a seek's place. The
   buffers kept for the next such file (grown, never given back) */
static PCMFMT adf;
static unsigned char *ad_in;
static short *ad_out;
static long ad_in_n, ad_out_n, ad_pos, ad_len, ad_drop;
static int ad_on;

static int ad_buffers(const PCMFMT *f)
{
	long in = f->align, out = (long)f->spb * f->bytes;
	if (in > ad_in_n) {
		unsigned char *p = malloc((size_t)in);
		if (!p)
			return 0;
		free(ad_in);
		ad_in = p;
		ad_in_n = in;
	}
	if (out > ad_out_n) {
		short *p = malloc((size_t)out);
		if (!p)
			return 0;
		free(ad_out);
		ad_out = p;
		ad_out_n = out;
	}
	return 1;
}

/* n bytes of the file's samples, as the queue holds them: the file's own
   bytes, or an ADPCM file's decoded (whole blocks read); 0 at the end */
static long src_read(void *dst, long n)
{
	long got = 0;
	if (!ad_on)
		return Fread(fh, n, dst);
	while (got < n) {
		long k;
		if (ad_pos >= ad_len) {
			long r = Fread(fh, adf.align, ad_in);
			long f = r > 0 ? pcm_adpcm_block(&adf, ad_in, r, ad_out) : 0;
			if (f <= 0)
				break;
			ad_len = f * adf.bytes;
			ad_pos = ad_drop < ad_len ? ad_drop : ad_len;
			ad_drop = 0;
			continue;
		}
		k = ad_len - ad_pos;
		if (k > n - got)
			k = n - got;
		memcpy((char *)dst + got, (char *)ad_out + ad_pos, (size_t)k);
		ad_pos += k;
		got += k;
	}
	return got;
}

static void close_file(void)
{
	if (net) {
		ns_close();
		net = 0;
	}
	if (fh >= 0) {
		Fclose(fh);
		fh = -1;
	}
}

static const char *base_name(const char *p)
{
	const char *b = p, *s;
	for (s = p; *s; s++)
		if (*s == '\\' || *s == '/' || *s == ':')
			b = s + 1;
	return b;
}

static long tag_read(void *u, long at, unsigned char *buf, long n)
{
	if (Fseek(at, fh, 0) != at)
		return 0;
	return Fread(fh, n, buf);
}

static void khz(char *out, int n, long hz)
{
	if (hz % 1000)
		snprintf(out, n, "%ld.%ld kHz", hz / 1000, (hz % 1000) / 100);
	else
		snprintf(out, n, "%ld kHz", hz / 1000);
}

/* an MP3's first frame, where it is in the file: its header two frames
   running, after any ID3v2 tag */
static long first_at;		/* find_mp3's frame, in fbuf */

static long find_mp3(MP3HDR *h)
{
	long at = 0, base = 0;		/* (where fbuf starts in the file) */
	if (fend >= 10 && !memcmp(fbuf, "ID3", 3))
		at = 10 + ((long)(fbuf[6] & 127) << 21 | (long)(fbuf[7] & 127) << 14 |
			   (long)(fbuf[8] & 127) << 7 | (fbuf[9] & 127));
	while (net && at >= fend && !eof) {	/* (a stream's tag: read past, as it comes) */
		at -= fend;
		fpos = fend = 0;
		refill();
	}
	if (!net && at >= fend) {	/* a tag longer than what was read: past it */
		Fseek(at, fh, 0);
		base = at;
		fpos = fend = 0;
		refill();
		at = 0;
	}
	for (; at + 4 <= fend; at++) {
		MP3HDR h2;
		if (mp3_header(fbuf + at, h) && at + h->length + 4 <= fend &&
		    mp3_header(fbuf + at + h->length, &h2) && h2.rate == h->rate) {
			first_at = at;
			return base + at;
		}
	}
	return -1;
}

/* a frame in fbuf from its start: its header, and the next frame's of the
   same rate after it (so that a place inside a frame isn't taken for
   one); its place in fbuf, or -1 */
static long sync_mp3(int rate_want)
{
	long at;
	for (at = 0; at + 4 <= fend; at++) {
		MP3HDR h, h2;
		if (mp3_header(fbuf + at, &h) && h.rate == rate_want && at + h.length + 4 <= fend &&
		    mp3_header(fbuf + at + h.length, &h2) && h2.rate == rate_want)
			return at;
	}
	return -1;
}

/* ---- the tick: the queue into the ring (interrupt: no TOS, GEM, VDI) ---- */

/* the tick's q_r moved on n bytes */
TICK_CODE("13adv")
static void adv(long n)
{
	q_r += n;
	q_roff += n;
	if (q_roff >= q_size)
		q_roff -= q_size;
}

/* (no division or modulo here: the tick runs a thousand times a second) */
static int raw8;		/* the STE's way: snd_put8_raw (set at the play's start) */

/* the queue run dry (the disk, or a station, held up: GEM's turns read
   them, and the AES holds those while a menu of the menu bar is down):
   silence a little ahead of the DMA, not its ring's old sound played
   round again (a fault reported 27 Nov 2026: a WAV through the FDI, the
   sound stuck while a menu was held, and broken up after it); and the
   music again only once a second of it is in the queue (pcm_resume
   bytes), so that it doesn't go straight back to running dry. Each such
   stretch counts as an underrun; pcm_sil is the silence's frames, out of
   the position (play_ms) */
static volatile char pcm_dry;
static volatile long pcm_sil;
static long pcm_quiet_lead, pcm_quiet_n, pcm_resume;	/* (set at the start: no division here) */

TICK_CODE("12tick_quiet")
static void tick_quiet(void)
{
	long room, w0, k;
	if (snd_written() - snd_played() >= pcm_quiet_lead)
		return;
	room = snd_room();
	if (room > pcm_quiet_n)
		room = pcm_quiet_n;
	w0 = snd_written();
	while (room > 0) {
		short *p = snd_ptr(&k);
		long i;
		if (k > room)
			k = room;
		for (i = 0; i < k; i++, p += SND_STEP)
			*(long *)(void *)p = 0;
		snd_wrote(k);
		room -= k;
	}
	pcm_sil += snd_written() - w0;
}

TICK_CODE("12tick_pcm")
static void tick_pcm(void)
{
	/* (a tick short: GEM goes on between; 4 times what plays. The XBIOS's
	   sound alone: feedfb.c's turn calls the tick until the room is filled) */
	long room = snd_room(), cap = 1024;
	if (pcm_dry) {
		if (q_w - q_r < pcm_resume && !src_done) {
			tick_quiet();
			return;
		}
		pcm_dry = 0;		/* (a second of it there, or all of it: on) */
	}
	while (room > 0 && cap > 0) {
		long hb = q_w - q_r, tail = q_size - q_roff, k, kb;
		short *p;
		if (hb < fmt.bytes) {
			if (src_done) {
				/* (the end once the ring too is short: until then GEM
				   may still put the next file on, gapless, where a long
				   ring, the XBIOS's 12 s, took the queue in early) */
				if (snd_written() - snd_played() < out_rate / 2)
					t_end = 1;
			}
			else if (snd_played() > 0 && snd_written() - snd_played() < pcm_quiet_lead &&
				 (net || data_left > 0)) {
				/* (the ring's own lead short too: the queue merely empty
				   while the ring still holds some isn't dry; nor the
				   start's, before the DMA has played any (a 68060's MP3
				   counted one at 0 ms); nor a file read to its end, whose
				   last turn says so after the tick has played what it
				   made: the CPU's MP3s counted an underrun at each end) */
				pcm_dry = 1;
				if (!snd_underruns++)
					snd_first_under = snd_played();
				tick_quiet();
			}
			return;
		}
		if (chain_q >= 0 && q_r >= chain_q)
			rg_cross();
		if (hb > tail)
			hb = tail;
		if (raw8) {
			/* the STE: the file's bytes straight to the ring (the volume
			   the LMC1992's), as many as fit; no snd_ptr, nor snd_room
			   again: on the 68000 each is a multiply in libgcc */
			long top = fmt.big ? 0 : fmt.bits / 8 - 1;
			k = snd_put8_raw(q + q_roff, B2FR(hb), fmt.bytes, (int)top,
					 (int)(fmt.channels == 2 ? top + fmt.bits / 8 : top),
					 fmt.bits == 8 && !fmt.sign8 ? 0x80 : 0);
			if (!k)
				return;
			adv(FR2B(k));
			room -= k;		/* (snd_put8_raw keeps to the ring's room itself) */
			cap -= k;		/* (a tick short, as below) */
			continue;
		}
		p = snd_ptr(&k);
		if (k > room)
			k = room;
		if (k > cap)
			k = cap;
		kb = FR2B(k);
		if (kb > hb) {
			k = B2FR(hb);
			kb = FR2B(k);
		}
		pcm_convert_to(&fmt, q + q_roff, p, k, SND_STEP);
		if (!pcm_gain_idle(&gs, t_gain))
			pcm_gain(&gs, t_gain, p, k, SND_STEP);
		adv(kb);
		snd_wrote(k);
		room -= k;
		cap -= k;
	}
}

/* n bytes of the queue from q_r on, into fr (the queue's end crossed) */
/* the tick timed for the log (its share of the 68030), by the 200 Hz
   clock and Timer C's count within its 5 ms (192 steps of 26 us): a
   clock that doesn't wrap however long a tick is (Timer A's own count
   did, past a tick's 1 ms) */
#define TCDR (*(volatile unsigned char *)0xfffffa23L)
#define HZ200 (*(volatile unsigned long *)0x4baL)
static volatile unsigned long t_busy, t_parse, t_push, t_t0, t_last;	/* (the tick's: GEM can't read the clocks) */
/* the frames' making and sending timed apart (t_parse, t_push) only for
   EPLAY.LOG, the one place they are told: each costs two reads of the
   clock, and the tick runs a thousand times a second (the hub's profile,
   7 Dec 2026: fine_now ~2,700 calls a second on Falcon-4:16) */
static int t_split;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"	/* (fixed hardware addresses) */
#define IPRB (*(volatile unsigned char *)0xfffffa0dL)
static unsigned long fn_last;	/* fine_now's last time */

TICK_CODE("14fine_now")
static unsigned long fine_now(void)
{
	unsigned long h, h2, v;
	unsigned c, c2, p;
#if defined(EPLAY_FB)
	return HZ200 * 192;	/* (no MFP read: the 200 Hz clock alone) */
#endif
	/* Timer C reloaded and its interrupt still pending (the tick runs
	   at level 5, the MFP's 200 Hz at 6, but it may be waiting): HZ200
	   a step behind its count, which once made a time 5 ms early */
	do {
		h = HZ200;
		c = TCDR;
		p = IPRB & 0x20;
		c2 = TCDR;
		h2 = HZ200;
	} while (h != h2 || c2 > c);
	if (p)
		h++;
	v = h * 192 + (192 - (c ? c : 192));
	/* Timer C reloaded, its interrupt taken but in service, HZ200 not yet
	   counted (the hub, 1.73: interrupts held off around it): no pending
	   bit to see, and the time a step early. A time that went backwards by
	   a step or less is that step, still to be counted; never earlier than
	   the last */
	if ((long)(v - fn_last) < 0) {
		if ((long)(fn_last - v) <= 192)
			v += 192;
		if ((long)(v - fn_last) < 0)
			v = fn_last;
	}
	fn_last = v;
	return v;
}
#pragma GCC diagnostic pop

TICK_CODE("1Bpeek")
static void peek(long n)
{
	long at = q_roff, k = q_size - at;
	if (k >= n) {
		memcpy(fr, q + at, (size_t)n);
	} else {
		memcpy(fr, q + at, (size_t)k);
		memcpy(fr + k, q, (size_t)(n - k));
	}
}

/* the next n bytes whole: where they are in the queue, else (round its
   end) copied into fr */
TICK_CODE("1Abytes_at")
static const unsigned char *bytes_at(long n)
{
	if (q_size - q_roff >= n)
		return q + q_roff;
	peek(n);
	return fr;
}

/* the next frame made into a packet for the DSP (pk, pk_n words): 1
   when there is one; a byte that starts none (a tag, damage) passed,
   4096 at most a call */
static int pk_n;		/* the packet made, waiting to go; 0 for none */
static long pk_samples;
static int src_out;		/* no frame left in the queue, nor to come */

/* a frame whose header was read and whose rest hasn't come (a station's
   queue nearly dry): its header kept, not read again each tick (the hub's
   profile: mp3_header 4.6% of the CPU on Falcon-4:16) */
static MP3HDR hd;
static long hd_r = -1;

TICK_CODE("18next_packet")
static void next_packet(void)
{
	int scan;
	for (scan = 0; scan < 4096 && !pk_n; scan++) {
		MP3HDR h;
		long have = q_w - q_r;
		int np;
		if (chain_q >= 0 && !chain_cross && q_r >= chain_q) {
			/* the next file's first byte: its frames from here, the
			   bit reservoir begun again (its first frame's is empty) */
			mp3_reset(&parse);
			q_base = chain_at - chain_q;
			chain_cross = 1;
			pk_chain = 2;		/* (the next packet made is its first) */
			rg_cross();
		}
		if (have < 4) {
			if (src_done)
				src_out = 1;
			return;
		}
		if (q_r == hd_r)
			h = hd;		/* (its header read already, the rest of it awaited) */
		else if (!mp3_header(bytes_at(4), &h)) {
			adv(1);
			continue;
		}
		if (have < h.length) {
			hd = h;
			hd_r = q_r;
			if (src_done)
				src_out = 1;	/* (a frame cut short at the file's end) */
			return;
		}
		if (t_split) {
			unsigned long a = fine_now();
			np = mp3_packet(&parse, &h, bytes_at(h.length), pk);
			t_parse += fine_now() - a;
		} else
			np = mp3_packet(&parse, &h, bytes_at(h.length), pk);
		hd_r = -1;
		{
			long at = q_base + q_r;	/* (the frame's place, before it is passed) */
			adv(h.length);
			if (np > 0 && t_gsub)
				mp3_packet_gain(pk, -t_gsub);	/* (the volume and ReplayGain: global_gain) */
			if (np > 0 && chain_q >= 0 && !drop_set && nx_delay >= 0) {
				/* gapless: the join's silence left out on the DSP
				   (LAME's tag: this file's padding past the decoder's
				   529, then the next's delay and the 529): from this
				   file's last frame, or the next's first */
				long k = (long)nx_delay + (cur_pad >= 0 ? cur_pad : 529), off = -1;
				if (!chain_cross && q_r >= chain_q && cur_pad >= 529) {
					off = (long)h.samples - (cur_pad - 529);
					if (off < 0) {
						k += off;	/* (padding past a frame: what is left of it played) */
						off = 0;
					}
				} else if (pk_chain == 2) {
					/* (the next's first frame: the padding reaching into
					   it, else its delay alone, as the last frame here
					   wasn't found where it should end) */
					off = cur_pad >= 0 && cur_pad < 529 ? 529 - cur_pad : 0;
					if (cur_pad < 0 || cur_pad >= 529)
						k = (long)nx_delay + 529;
				}
				if (off >= 0) {
					if (k > 2047)
						k = 2047;
					if (k > 0) {
						pk[0] |= PK_DROP | (unsigned long)k << 12;
						pk[1] |= (unsigned long)off << 11;
					}
					drop_set = 1;
				}
			}
			if (np > 0) {
				pk_n = np;
				if (pk_chain == 2)
					pk_chain = 1;	/* (offered: its frame noted) */
				pk_samples = h.samples;
				fr_at[fr_sent % FR_RING] = at;
				fr_sent++;
			}
		}
	}
}

/* WAV, AIFF through the DSP (PSTREAM): a packet of 576 frames from the
   queue, the last one filled with silence; each sample a word, (s +
   32768) << 7 (no data word has bit 23). No division here either */
static short pcmbuf[576 * 2];
static long pcm_got;		/* frames in pcmbuf so far */

TICK_CODE("19next_pcm_packet")
static void next_pcm_packet(void)
{
	unsigned long *w;
	long i;
	while (pcm_got < 576) {
		long hb = q_w - q_r, tail = q_size - q_roff, k = 576 - pcm_got, kb;
		if (hb < fmt.bytes)
			break;
		if (chain_q >= 0 && q_r >= chain_q)
			rg_cross();
		if (hb > tail)
			hb = tail;
		kb = FR2B(k);
		if (kb > hb) {
			k = B2FR(hb);
			kb = FR2B(k);
		}
		pcm_convert(&fmt, q + q_roff, pcmbuf + 2 * pcm_got, k);
		if (!pcm_gain_idle(&gs, t_gain))
			pcm_gain(&gs, t_gain, pcmbuf + 2 * pcm_got, k, 2);
		adv(kb);
		pcm_got += k;
	}
	if (pcm_got < 576) {
		if (!src_done)
			return;		/* (more to come: what was taken waits here) */
		if (!pcm_got) {
			src_out = 1;
			return;
		}
		memset(pcmbuf + 2 * pcm_got, 0, (size_t)(576 - pcm_got) * 4);
	}
	w = pk;
	if (fmt.channels == 2) {
		*w++ = PK_PCM | PK_LSF | PK_STEREO;
		for (i = 0; i < 1152; i++)
			*w++ = (unsigned long)((long)pcmbuf[i] + 32768) << 7;
		pk_n = 1153;
	} else {			/* mono: the left of each frame (the DMA's twice) */
		*w++ = PK_PCM | PK_LSF;
		for (i = 0; i < 1152; i += 2)
			*w++ = (unsigned long)((long)pcmbuf[i] + 32768) << 7;
		pk_n = 577;
	}
	pk_samples = 576;
	pcm_got = 0;
}

TICK_CODE("17make_packet")
static void make_packet(void)
{
	if (kind) {
		if (t_split) {
			unsigned long a = fine_now();
			next_pcm_packet();
			t_parse += fine_now() - a;
		} else
			next_pcm_packet();
	} else
		next_packet();
}

/* The DSP plays from its SSI (STREAM; PSTREAM for WAV and AIFF). Its
   packets as it asks for them; at the file's end two frames of silence
   (the ring's two halves), then the count 0, and the end */
static int s_started, s_end;	/* s_end: 1, 2 silences offered, 3 the end */
static int s_sblim = 32;	/* the subbands the DSP keeps (Quality Normal: fewer) */
static unsigned long s_flags, s_mute[1];
static long s_spf;		/* a frame's samples (1152, or 576 for MPEG-2 and 2.5) */

TICK_CODE("15tick_mp3")
static void tick_mp3(void)
{
	dspmp3_tick_status();
	if (t_split) {
		unsigned long a = fine_now();
		dspmp3_tick_push();
		t_push += fine_now() - a;
	} else
		dspmp3_tick_push();
	if (dspmp3_tick_asks() && s_end < 3) {
		if (!pk_n)
			make_packet();
		if (pk_n) {
			if (pk_chain == 1) {
				chain_frame = t_frames;	/* (the next file's first frame) */
				pk_chain = 0;
			}
			dspmp3_tick_offer(pk, pk_n);
			s_flags = pk[0];
			s_spf = pk_samples;
			t_frames++;
			pk_n = 0;
			pk = pk == pks[0] ? pks[1] : pks[0];	/* (the next made in the other) */
		} else if (src_out) {
			s_mute[0] = s_flags | 8;	/* (bit 3: silence) */
			dspmp3_tick_offer(s_mute, s_end < 2 ? 1 : 0);
			s_end++;
		}
		if (t_split) {
			unsigned long a = fine_now();
			dspmp3_tick_push();
			t_push += fine_now() - a;
		} else
			dspmp3_tick_push();
	}
	if (s_end == 3 && !dspmp3_tick_pushing())
		t_end = 1;			/* (the count 0 gone: the DSP's last silence plays) */
	if (!pk_n && !dspmp3_tick_pushing())
		make_packet();		/* (once the one going is in: not while the DSP
					   waits for its words) */
}

/* XSTREAM: the ring filled at the DSP's rate from the queue, the file's
   frames spread over it (pcm_spread); at the file's end two packets of
   silence that has samples (the last packet out, as PSTREAM's two), then
   zeros, and the end word to the DSP once the DMA has played them */
TICK_CODE("16tick_xs")
static void tick_xs(void)
{
	long room = snd_room(), cap = 1024;
	dspmp3_tick_push();		/* (the end word, going) */
	while (room > 0 && cap > 0) {
		long kout, kin, used, need;
		short *p = snd_ptr(&kout);
		if (kout > room)
			kout = room;
		if (kout > cap)
			kout = cap;
		need = (xs_acc + kout * rate) / out_rate;	/* the file's frames those take */
		if (need > XS_BUF)
			need = XS_BUF;
		if (s_end == 0) {
			long hb = q_w - q_r, tail = q_size - q_roff;
			if (chain_q >= 0 && q_r >= chain_q)
				rg_cross();
			if (hb < fmt.bytes) {
				if (src_done) {
					s_end = 1;
					xs_sil = 2 * 576;
					break;
				}
				/* the queue dry (the disk held up): once the ring's
				   lead is short, frames without a sample, so that the
				   DSP waits in silence rather than the DMA playing the
				   ring's old frames again; each such stretch is an
				   underrun */
				if (snd_written() - snd_played() >= out_rate / 20)
					break;
				if (!xs_dry_now) {
					xs_dry_now = 1;
					xs_dry++;
				}
				{
					long i;
					for (i = 0; i < kout; i++, p += SND_STEP)
						*(long *)(void *)p = 0;
				}
				snd_wrote(kout);
				room -= kout;
				cap -= kout;
				continue;
			}
			xs_dry_now = 0;
			if (hb > tail)
				hb = tail;
			kin = B2FR(hb);
			if (kin > need)
				kin = need;
			pcm_convert_to(&fmt, q + q_roff, xsbuf, kin, 2);
			if (!pcm_gain_idle(&gs, t_gain))
				pcm_gain(&gs, t_gain, xsbuf, kin, 2);
			kout = pcm_spread(xsbuf, kin, p, kout, SND_STEP, rate, out_rate, &xs_acc, &used);
			adv(FR2B(used));
			xs_in += used;
			t_frames = xs_in / 576;
		} else if (s_end == 1) {
			kin = need < xs_sil ? need : xs_sil;
			memset(xsbuf, 0, (size_t)kin * 4);
			kout = pcm_spread(xsbuf, kin, p, kout, SND_STEP, rate, out_rate, &xs_acc, &used);
			xs_sil -= used;
			if (!xs_sil)
				s_end = 2;
		} else {
			long i;			/* zeros: no sample, the DSP takes none */
			for (i = 0; i < kout; i++, p += SND_STEP)
				*(long *)(void *)p = 0;
		}
		snd_wrote(kout);
		if (s_end == 2 && xs_end_at < 0)
			xs_end_at = snd_written();
		room -= kout;
		cap -= kout;
		if (!kout)
			break;
	}
	if (s_end == 2 && xs_end_at >= 0 && snd_played() >= xs_end_at) {
		s_mute[0] = PK_PCM | PK_LSF | PK_STEREO;
		dspmp3_tick_offer(s_mute, 0);	/* the count 0: the end */
		dspmp3_tick_push();
		s_end = 3;
	}
	if (s_end == 3 && !dspmp3_tick_pushing())
		t_end = 1;
}

static void tick_body(void);
#ifndef EPLAY_ST
static void gsd_budget_start(void);
static void gsd_budget(void);
/* (the synth on the Falcon's DSP, dsp/gms.a56: a 68030's, 27 Nov 2026) the
   tick writes each block of 128 frames (the voices' headers and 8-bit
   points, gmsdsp.h) into the two-track ring the DMA plays into the DSP's
   receive, gsd_lead frames ahead (some 250 ms), three a tick at most; its records not
   made in time, an empty block (silence, an underrun), never the ring's
   old blocks again; after the end, frames of zeros (no block in them) */
static long gsd_lead;
static int gsd_zeros;	/* (EPLAY.INF's GSDTEST=2, the rigs': empty blocks without GMSD_MAGIC first) */

static void gsd_zero(short *p)
{
	long *l = (long *)(void *)p;
	int i;
	for (i = 0; i < GMSD_WORDS / 2; i++)
		l[i] = 0;
}

static void tick_gms(void)
{
	int k;
	for (k = 0; k < 3; k++) {
		long n, lead = snd_written() - snd_played();
		short *p;
		int r;
		if (lead >= gsd_lead || snd_room() < GMSD_FRAMES)
			return;
		p = snd_ptr(&n);
		if (n < GMSD_FRAMES)
			return;		/* (the ring a whole number of blocks: never) */
		if (t_end || gsd_zeros > 0) {
			if (gsd_zeros > 0)
				gsd_zeros--;
			gsd_zero(p);
			snd_wrote(GMSD_FRAMES);
			continue;
		}
		r = mp_dsp_block((unsigned short *)p);
		if (r < 0) {
			if (lead >= 2 * GMSD_FRAMES)
				return;		/* (its records next tick) */
			gsd_zero(p);
			p[0] = (short)GMSD_MAGIC;	/* (an empty block: no voice) */
			if (!snd_underruns++)
				snd_first_under = snd_played();
			snd_wrote(GMSD_FRAMES);
			continue;
		}
		if (r == 0) {
			t_end = 1;
			t_ended_at = snd_written();
			gsd_zero(p);
		}
		snd_wrote(GMSD_FRAMES);
	}
}
#endif
#ifndef EPLAY_ST
static volatile char cmp_tick_ok;	/* (tick_syn's) */
static long cmp_tick_low;
static void tick_syn(void);
#endif

/* MP3, once the DSP is loaded: the tick feeds it, polling the host port
   (its words read, a packet's sent as there is room). 0.4 to 0.6 had the
   DSP's own host interrupt do it, which a Falcon with the FDI on its
   input's clock answered with spurious interrupts (24 bombs in 0.5; 111
   in 10 s and a hang in 0.6, the host port's requests found off); Cubase
   Audio doesn't use it either */
static long start_stream(void)
{
	dspmp3_tick_stream(rate, out_rate, xs ? 2 : kind != 0, s_sblim);
	return 0;
}

/* what the log says of the stream (play_stream_note): the tick's
   longest gap once the sound runs (interrupts held off, by whom), the
   matrix as another program may have set it while EPlay played */
static volatile unsigned long t_gap;	/* (fine_now's steps) */
static volatile long t_gap_at = -1;	/* t_frames then */
static volatile long m_changed_at = -1;
static unsigned short m_now[4];

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"	/* (fixed hardware addresses) */
TICK_CODE("1Cwatch_matrix")
static void watch_matrix(void)
{
	volatile unsigned short *r = (volatile unsigned short *)0xffff8930L;
	int i;
	if (m_changed_at >= 0)
		return;
	for (i = 0; i < 4; i++)
		if (r[i] != snd_matrix[i]) {
			for (i = 0; i < 4; i++)
				m_now[i] = r[i];
			m_changed_at = t_frames;
			return;
		}
}
#pragma GCC diagnostic pop

TICK_CODE("10tick")
static void tick(void)
{
	unsigned long a = fine_now();
	if (!t_t0)
		t_t0 = a;
	else if (dsp ? s_started && t_frames > 4 : snd_playing()) {
		long d = (long)(a - t_last);	/* (never less than 0, but guarded) */
		if (d > 0 && (unsigned long)d > t_gap) {
			t_gap = (unsigned long)d;
			t_gap_at = dsp ? t_frames : snd_played();	/* (frames: ms for the log) */
		}
		if (dsp)
			watch_matrix();
	}
	tick_body();
	t_last = fine_now();
	t_busy += t_last - a;
}

TICK_CODE("11tick_body")
static void tick_body(void)
{
	if (!dsp || xs)
		snd_update();
	if (loading) {			/* the DSP's program first, a piece a tick */
		int r;
		if (loading == 2) {	/* the DSP's reset: after Play's draw (60 ms), each
					   wait 6 ms at least (here, not in GEM's steps,
					   which the file selector holds) */
			if (dspmp3_tick_reset(30, 3))
				loading = 1;
			return;
		}
		r = dspmp3_tick_load();
		if (r < 0)
			t_failed = 1;
		else if (r)
			loading = 0;
		return;
	}
#ifndef EPLAY_ST
	if (gsd) {
		dspgms_poll();
		if (!t_failed)
			tick_gms();
	} else
#endif
	if (!t_end && !t_failed && !dsp) {
		tick_pcm();
#ifndef EPLAY_ST
		if (cmp_tick_ok)
			tick_syn();
#endif
	}
	if (dsp && s_started) {
		dspmp3_tick_status();	/* (its words read even at the end) */
		if (!t_end && !t_failed) {
			if (xs)
				tick_xs();
			else
				tick_mp3();
		}
	}
	if (dsp && dspmp3_failed())
		t_failed = 1;
	if (t_end && !dsp && !gsd) {
		/* silence after the end, so that the ring isn't played again */
		long room = snd_room(), k;
		if (t_ended_at < 0)
			t_ended_at = snd_written();
		while (room > 0) {
			short *p = snd_ptr(&k);
			if (k > room)
				k = room;
			long i;
			for (i = 0; i < k; i++, p += SND_STEP)
				*(long *)(void *)p = 0;
			snd_wrote(k);
			room -= k;
		}
	}
}

/* ---- GEM's side: the file into the queue ---- */

static void free_queue(void)
{
	if (q) {
		Mfree(q);
		q = 0;
	}
}

/* the queue taken for this file: 0 if there isn't the memory */
static int take_queue(int unit)
{
	long big = (long)x_alloc(-1L, 3), n = big / 3;
	free_queue();
	if (n > QMAX)
		n = QMAX;
	if (n < QMIN)
		n = QMIN;
	if (n > big - 32768)
		return 0;
	n -= n % unit;
	q = x_alloc(n, 3);		/* TT RAM where there is some */
	if ((long)q <= 0) {
		q = 0;
		return 0;
	}
	q_size = n;
	q_w = q_r = q_woff = q_roff = 0;
	hd_r = -1;
	src_done = 0;
	bshift = unit == 1 ? 0 : unit == 2 ? 1 : unit == 4 ? 2 : unit == 8 ? 3 : -1;
	return 1;
}

/* how the disk kept up, for the log (play_disk_note): the bytes read,
   the time the reads took (the 200 Hz clock's, summed), the queue's
   least lead once a second has played; -1 before */
static long rd_bytes, rd_ms, rd_forced, q_least = -1;
/* a station's watch, for the log and the rigs (net_watch): the clock at
   its first byte and at the last line, the bytes then, the queue's least
   lead since the last line, its dry stretches and when this one began
   (0: not dry) */
static unsigned long nw_t0, nw_last, nw_dry_t;
static long nw_bytes, nw_least, nw_dry;
/* why a station's queue runs dry, told on the info line (the words Erez's,
   7 Dec 2026: the short form, the Gateway's way in the help): the fills
   since it last held music, and those that read all there was (the
   station or the network the slower); few such and still dry, the
   computer is too slow for what comes (TLS's records, the decoding).
   nw_said: told once a station */
static long nw_fills, nw_empty;
static int nw_said;
/* a backlog: a quarter of a second of the music left unread as a fill
   ends (a slow link trickles in less between two fills; a computer behind
   leaves whole TLS records, 16 KB, waiting; bitrate in kbit/s) */
static long nw_backlog(void)
{
	return bitrate > 0 ? bitrate * 32 : 4096;
}
static long disk_kbs;		/* DISKKBS=, the rigs': the file read at most this many KB a second (0: as it comes) */

/* the file read into the queue, a piece at a time, for about ms */
/* the queue's lead: ms of music it holds, at the rate it is played (a
   WAV the DMA plays at another rate: at that one) */
/* 1 for an MP3 (or a station's) the CPU decodes: its queue holds the
   output's frames (a synth's and chips' too, but those keep short leads
   of their own, the tick making theirs while GEM is held) */
static int cmp_mp3(void)
{
#ifndef EPLAY_ST
	if (cmp_mid)
		return 0;
#endif
	return cmp && !cmp_vgm;
}

static long q_ms(long ahead);
static long q_lead_ms(void)
{
	return q_ms(q_w - q_r);
}

/* the queue's bytes as ms of music */
static long q_ms(long ahead)
{
	long r = kind && !dsp ? out_rate : rate;
	if (cmp_mp3() && out_rate > 0) {
		/* (an MP3 the CPU decodes: the queue
		   holds the output's 16-bit stereo, 4 bytes a frame, not the
		   file's bytes; taken at the file's bitrate, 12 s ahead was some
		   1 s of a 128 kbit/s MP3, and a menu held down emptied it) */
		ahead /= 4;
		return ahead / out_rate * 1000 + ahead % out_rate * 1000 / out_rate;
	}
	if (kind)
		return r > 0 ? ahead / fmt.bytes / r * 1000 + ahead / fmt.bytes % r * 1000 / r : 0;
	return bitrate ? ahead / bitrate * 8 : 0;
}

/* a stream's MP3 on the DSP (a station, a library song): its bit rate from
   the last FR_RING frames sent, once a second, where it differs by a
   quarter from the one taken (a VBR file's first frame, 2 Dec 2026: the
   queue's lead taken at a quarter of the rate, four times what it held);
   the info line with it (not in the STE's edition: no DSP there) */
#ifndef EPLAY_ST
static void net_rate(void)
{
	long k, j, bytes, ms, kb;
	if (!net || !dsp || kind || cmp_mp3() || state != PS_PLAYING || tos_hz200() - rate_at < 200)
		return;
	rate_at = tos_hz200();
	k = fr_sent - 1;
	j = k - (FR_RING - 1);
	if (j < 0 || pk_samples <= 0 || rate <= 0)
		return;
	bytes = fr_at[k % FR_RING] - fr_at[j % FR_RING];
	ms = (k - j) * (long)pk_samples * 1000 / rate;
	if (bytes <= 0 || ms <= 0)
		return;
	kb = bytes * 8 / ms;
	if (kb < 8 || kb > 640 || (kb * 4 > bitrate * 3 && kb * 4 < bitrate * 5))
		return;
	elog("the stream's bit rate as its frames come: %ld kbit/s (taken as %ld)", kb, bitrate);
	bitrate = kb;
	play_kbps = kb;
	{
		char *p = strstr(play_info, " kbit/s");
		if (!strncmp(play_info, "MP3  ", 5) && p) {
			char rest[80];
			snprintf(rest, sizeof(rest), "%s", p);
			snprintf(play_info, sizeof(play_info), "MP3  VBR %ld%s", kb, rest);
			play_note_new = 1;
		}
	}
}
#endif

/* the queue filled from the file for ms, a piece at a time. low (the lead
   short): a piece read whatever the turn has left, and pieces of half the
   size, so that a turn stays near its 50 ms (4 Nov 2026, a stock
   Falcon: the turns' 20 ms often spent before the reading, which then
   came at 246 KB/s, the music 295: the queue ran dry in 4 s) */
/* (cmp) ns samples a channel from cmp_pcm (ch channels) into the queue at
   the output's rate, linearly between the file's samples, as 16-bit
   big-endian stereo: the queue's room was checked */
static short cmp_bounce[2 * 256];	/* (cmp_put: the samples across the queue's end; m up to 255) */
static void cmp_put(int from, int ns, int ch)
{
	long at = q_woff, put = 0;
	int i;
#ifdef EPLAY_FB
	if (cmp_rs_out > 0 && cmp_rin != cmp_rs_out && !cmp_rs_cheap) {
		int n;
		if (!cmp_rs_ok) {
			mp3rss_set(&cmp_rs, cmp_rin, cmp_rs_out);
			cmp_rs_ok = 1;
		}
		n = mp3rss_run(&cmp_rs, cmp_pcm + from * ch, ns, ch, cmp_rsbuf, (int)(sizeof(cmp_rsbuf) / 4));
		if (n > (int)(sizeof(cmp_rsbuf) / 4))
			n = (int)(sizeof(cmp_rsbuf) / 4);
		for (i = 0; i < n; i++) {
			short *o = (short *)(q + at);
			o[0] = cmp_rsbuf[2 * i];
			o[1] = cmp_rsbuf[2 * i + 1];
			at += 4;
			if (at >= q_size)
				at = 0;
		}
		q_woff = at;
		q_w += 4L * n;		/* (last: the tick sees the samples there) */
		return;
	}
#endif
	{
		/* (common's rs_run writes straight into the queue up to its end;
		   the few samples across the end through cmp_bounce) */
		const short *in = cmp_pcm + (long)from * ch;
		long left = ns, m = (long)(65536UL / cmp_lin.step + 1), room, k, n;
		while (left > 0) {
			room = (q_size - at) / 4;
			k = rs_most(&cmp_lin, left) <= room ? left : (room - 1) / m;
			if (k > 0) {
				n = rs_run(&cmp_lin, in, k, ch, (short *)(q + at));
				at += 4 * n;
				if (at >= q_size)
					at = 0;
			} else {
				k = (long)(sizeof(cmp_bounce) / 4 - 1) / m;
				if (k > left)
					k = left;
				if (k < 1)
					break;	/* (an input under 200 Hz: never so; not a hang) */
				n = rs_run(&cmp_lin, in, k, ch, cmp_bounce);
				for (i = 0; i < n; i++) {
					short *o = (short *)(q + at);
					o[0] = cmp_bounce[2 * i];
					o[1] = cmp_bounce[2 * i + 1];
					at += 4;
					if (at >= q_size)
						at = 0;
				}
			}
			put += 4 * n;
			in += k * ch;
			left -= k;
		}
	}
	q_woff = at;
	q_w += put;			/* (last: the tick sees the samples there) */
}

/* (cmp) an MP3 on the CPU, for the log: the time its turns took, reads
   left out, and the sound decoded in them (16 Nov 2026: "let's see
   the real numbers and then decide": a 68060's, a 68080's) */
static unsigned long cmp_busy_ms, cmp_snd;
static long cmp_hz;
static void fill_cmp_(unsigned long t0, int ms, int low);

#ifndef EPLAY_ST
/* (the synth, and a VGM's chips on the CPU) GEM's leave for the tick to
   make the next piece itself (cmp_tick_ok): set at the end of a turn that
   made some, while it plays, and cleared at the next turn's start and
   wherever GEM changes the synth or the chips (Pause, Stop, an open). The AES holds GEM's turns while a menu of the menu bar
   is down, for as long as it is held: then the queue ran dry, and the DMA
   played its ring's old sound round and round (a fault reported 27 Nov
   2026). The tick makes a piece only when the queue's lead is under
   cmp_tick_low bytes (200 ms), so GEM's turns make the rest as before */
#define CMP_TICK_N 256		/* (5 to 10 ms: more than a tick's 4 ms) */

/* (not among the tick's pinned code: it runs only while GEM is held) */
static void tick_syn(void)
{
	long lead = q_w - q_r, need;
	int ns;
	if (lead >= cmp_tick_low || src_done)
		return;
	need = (long)((unsigned long)CMP_TICK_N * 65536UL / cmp_lin.step + 8) * 4 + 64;
	if (q_size - lead < need)
		return;
	if (cmp_vgm)
		ns = vp_render(cmp_pcm, CMP_TICK_N);	/* (the chips on the CPU: memory alone) */
	else
		ns = mp_render_tick(cmp_pcm, CMP_TICK_N);
	if (ns < 0)
		return;
	if (!ns) {
		src_done = 1;	/* (its end, its notes sounded out: tick_pcm ends it) */
		cmp_tick_ok = 0;
		return;
	}
	cmp_snd += (unsigned long)ns;
	cmp_put(0, ns, 2);
}
#endif

/* (the FireBee) the share of the time the decoding and the 8-tap filter
   took over each 2 s of sound; over 90 %, and the queue's lead under 2 s,
   the straight line between samples (1.51's, much cheaper) for the rest
   of this play, said in the log: a station at 320 kbit/s with another
   program working broke up, the ColdFire at 143 % (a tester's log, 1 Dec
   2026). Its better sound otherwise, as since 1.55 */
#ifdef EPLAY_FB
static unsigned long win_busy, win_snd;
#endif
static void cmp_watch(void)
{
#ifdef EPLAY_FB
	unsigned long ds, dms, busy;
	if (cmp_rs_cheap || cmp_rs_out <= 0 || cmp_rin == cmp_rs_out || cmp_hz <= 0)
		return;
	if (cmp_snd < win_snd || cmp_busy_ms < win_busy) {	/* (a new file's counts) */
		win_snd = cmp_snd;
		win_busy = cmp_busy_ms;
		return;
	}
	ds = cmp_snd - win_snd;
	if (ds < 2UL * (unsigned long)cmp_hz)
		return;
	dms = ds / (unsigned long)cmp_hz * 1000UL + ds % (unsigned long)cmp_hz * 1000UL / (unsigned long)cmp_hz;
	busy = cmp_busy_ms - win_busy;
	win_snd = cmp_snd;
	win_busy = cmp_busy_ms;
	if (busy * 10UL > dms * 9UL && q_lead_ms() < 2000) {
		cmp_rs_cheap = 1;
		cmp_rs_cheap_at = play_ms();
		rs_restart(&cmp_lin);	/* (the line starts at the next sample: a few dropped, no click) */
		elog("the ColdFire behind (%lu ms of work for %lu ms of sound, the queue %ld ms ahead): the straight "
		     "line between samples in place of the 8-tap filter for this play", busy, dms, q_lead_ms());
	}
#endif
}

/* (the log's) how the filter did */
static const char *cmp_rs_note(void)
{
#ifdef EPLAY_FB
	static char n[120];
	extern long em_rs_disturbed;
	n[0] = 0;
	if (cmp_rs_cheap_at >= 0)
		snprintf(n, sizeof(n), "; the straight line from %ld ms, the ColdFire behind", cmp_rs_cheap_at);
	if (em_rs_disturbed)
		snprintf(n + strlen(n), sizeof(n) - strlen(n), "; the filter in plain C, the EMAC used by another program");
	return n;
#else
	return "";
#endif
}

static void fill_cmp(unsigned long t0, int ms, int low)
{
	unsigned long a = ms_now();
	long r0 = rd_ms;
#ifndef EPLAY_ST
	cmp_tick_ok = 0;	/* (the synth GEM's alone while its turn makes some) */
#endif
	fill_cmp_(t0, ms, low);
	cmp_busy_ms += ms_now() - a - (unsigned long)(rd_ms - r0);
	cmp_watch();
#ifndef EPLAY_ST
	cmp_tick_ok = (cmp_mid || cmp_vgm) && state == PS_PLAYING && !src_done;
#endif
}

/* (cmp) the queue filled for ms by decoding the file's frames on the CPU */
static void fill_cmp_(unsigned long t0, int ms, int low)
{
	int must = low;
	while (!src_done && (must || ms_now() - t0 < (unsigned long)ms)) {
		/* a frame's room: 1,152 samples, at most 49,170 / 22,050 times as
		   many resampled up, 4 bytes each */
		long room = q_size - (q_w - q_r);
		int ns;
		MP3OVL_INFO fi;
		/* (from the step: an 8 kHz MP3 to 49,170 Hz has 6.15 outputs an
		   input, more than the 49,170 / 22,050 this took until 1.53) */
		long need = cmp_lin.step ? (long)(1152UL * 65536UL / cmp_lin.step + 8) * 4 + 64 : 1152L * 9 / 4 * 4 + 64;
		if (room < need)
			break;
		must = 0;
#ifndef EPLAY_ST
		if (cmp_mid) {
			/* (the synth's next samples, made here) */
			ns = mp_render(cmp_pcm, 1152);
			if (ns <= 0) {
				src_done = 1;
				break;
			}
			cmp_snd += (unsigned long)ns;
			cmp_hz = cmp_rin;
			cmp_put(0, ns, 2);
			continue;
		}
#endif
		if (cmp_vgm) {
			/* (phase 11: the VGM's chips' next frames, made here) */
			ns = vp_render(cmp_pcm, 1152);
			if (ns <= 0) {
				src_done = 1;
				break;
			}
			cmp_snd += (unsigned long)ns;	/* (for the log: the CPU's share, #100) */
			cmp_hz = vp_cpu_rate();
			cmp_put(0, ns, 2);
			continue;
		}
		if (cmp_n < CMP_IN / 2 && data_left > 0) {
			long want = CMP_IN - cmp_at - cmp_n, r;
			if (cmp_at > 0) {
				memmove(cmp_in, cmp_in + cmp_at, (size_t)cmp_n);
				cmp_at = 0;
				want = CMP_IN - cmp_n;
			}
			if (want > data_left)
				want = data_left;
			if (net) {
				/* (a station, task 83: what the probe read first, then
				   what has come; nothing yet, a later turn's) */
				if (net_pend_n > 0) {
					r = want < net_pend_n ? want : net_pend_n;
					memcpy(cmp_in + cmp_n, fbuf + net_pend_at, (size_t)r);
					net_pend_at += r;
					net_pend_n -= r;
				} else {
					r = ns_read(cmp_in + cmp_n, want, 0);
					nw_fills++;
					if (r >= 0 && ns_waiting() < nw_backlog())
						nw_empty++;	/* (all read: the station the slower) */
					if (r < 0) {
						play_net_lost = 1;	/* (play_step connects again) */
						r = 0;
					}
				}
				if (r > 0) {
					cmp_n += r;
					rd_bytes += r;
				}
			} else {
				unsigned long a = ms_now();
				r = src_read(cmp_in + cmp_n, want);
				rd_ms += (long)(ms_now() - a);
				if (r > 0) {
					cmp_n += r;
					data_left -= r;
					rd_bytes += r;
				} else
					data_left = 0;
			}
		}
		/* (a station: a frame's bytes not come yet, or the connection
		   lost: the next turn's, not the end) */
		if (net && (play_net_lost || cmp_n < 2048))
			break;
		if (cmp_n < 4) {
			src_done = 1;
			break;
		}
#if defined(EPLAY_FB) || defined(SND_XB_ON)
		ns = cmp_wav ? wav_frame(cmp_in + cmp_at, (int)cmp_n, cmp_pcm, &fi) :
			       cmp3_frame(cmp_in + cmp_at, (int)cmp_n, cmp_pcm, &fi);
#else
		ns = cmp3_frame(cmp_in + cmp_at, (int)cmp_n, cmp_pcm, &fi);
#endif
		if (fi.frame_bytes <= 0) {
			/* no frame in what is here: more of the file, or the end (a
			   station's: what isn't a frame passed, more next turn) */
			if (net) {
				if (cmp_n >= CMP_IN / 2) {
					cmp_at += cmp_n - 1024;
					cmp_n = 1024;
				}
				break;
			}
			if (data_left > 0 && cmp_n < CMP_IN / 2)
				continue;
			src_done = 1;
			break;
		}
		if (fi.frame_bytes > cmp_n)
			fi.frame_bytes = (int)cmp_n;
		cmp_at += fi.frame_bytes;
		cmp_n -= fi.frame_bytes;
		if (ns > 0) {
			/* the delay left out, then no more than there is to play */
			int from = 0;
			cmp_snd += (unsigned long)ns;
			cmp_hz = fi.hz;
			if (cmp_skip > 0) {
				from = cmp_skip < ns ? (int)cmp_skip : ns;
				cmp_skip -= from;
			}
			ns -= from;
			if (cmp_keep >= 0 && ns > cmp_keep)
				ns = (int)cmp_keep;
			if (cmp_keep >= 0)
				cmp_keep -= ns;
			if (ns > 0)
				cmp_put(from, ns, fi.channels == 2 ? 2 : 1);
		}
	}
}

static unsigned long fill_last;	/* (fill's: when the last turn read) */
static long q_bps;			/* the queue's bytes a second of music (a file's PCM; 0: none) */

static void fill_one(unsigned long t0, int ms, int low);
static int ld_on;			/* the Load window open: fill's time measured */
static unsigned long ld_fill;		/* (200 Hz ticks: unbiased over many turns) */

/* the queue topped up (GEM's turn): its time counted while the Load
   window is open (two reads of the clock a turn, none when it's shut) */
static void fill(unsigned long t0, int ms, int low)
{
	unsigned long a;
	if (!ld_on) {
		fill_one(t0, ms, low);
		return;
	}
	a = tos_hz200();
	fill_one(t0, ms, low);
	ld_fill += tos_hz200() - a;
}

static void fill_one(unsigned long t0, int ms, int low)
{
	long piece = low ? PIECE / 2 : PIECE;
	int must = low;
	long owe = 0, got = 0;
#ifdef EPLAY_ST
	int reads = 0;
#endif
	unsigned long now = ms_now();
#ifndef EPLAY_ST
	if (gsd) {
		unsigned long a = tos_hz200();
		mp_dsp_step(ms);	/* (the records made ahead; the tick writes the blocks) */
		gsd_busy += tos_hz200() - a;	/* (200 Hz: unbiased over many turns) */
		return;
	}
#endif
	if (cmp) {
		fill_cmp(t0, ms, low);
		return;
	}
	/* (the lead short, a file's PCM: what the music took since the last
	   turn and a quarter more, whatever the turn's time, three pieces at
	   most. Half a piece a turn read less than a heavy file takes where
	   the turns are long, though the disk is faster than the music: the
	   queue drained as it played and never caught up; a fault reported
	   27 Nov 2026) */
	if (low && q_bps > 0 && !net && fill_last && play_ms() >= 2000) {	/* (not the start's turns: 1.60's) */
		unsigned long d = now - fill_last;
		if (d > 1000)
			d = 1000;
		owe = (long)d * (q_bps / 800);
		if (owe > 3 * PIECE)
			owe = 3 * PIECE;
	}
	fill_last = now;
	if (net && !src_done)
		nw_fills++;		/* (with nw_empty: why the queue runs dry) */
	while (!src_done && (must || got < owe || ms_now() - t0 < (unsigned long)ms)) {
		long free = q_size - (q_w - q_r), at = q_woff, n = q_size - at, r;
#ifdef EPLAY_ST
		/* (the STE, a file's PCM: three pieces a turn at most, as a disk
		   gives in the turn's time. A read that answers at once (Hatari's
		   drive, a RAM disk) went on for the whole queue's room, ten
		   pieces at a file's start; the tick then took all of them into
		   its ring in one go, 150 ms of the 68000, GEM stopped; 6 Dec
		   2026) */
		if (!net && reads >= 3 && !must && got >= owe)
			break;
#endif
		if (n > free)
			n = free;
		if (n > piece)
			n = piece;
		if (n > data_left)
			n = data_left;
		/* a whole piece, else wait for the room (but the file's end and
		   the queue's end are read as they come) */
		if (n <= 0 || (!net && n < piece && n < data_left && at + n < q_size))
			break;		/* (a station: what has come, as it comes) */
		if (must) {
			must = 0;
			if (ms_now() - t0 >= (unsigned long)ms)
				rd_forced++;	/* (the turn's time gone: read all the same) */
		}
		if (net) {
			if (net_pend_n > 0) {
				r = n < net_pend_n ? n : net_pend_n;
				memcpy(q + at, fbuf + net_pend_at, (size_t)r);
				net_pend_at += r;
				net_pend_n -= r;
			} else {
				r = ns_read(q + at, n, 0);
				if (r == 0)
					break;	/* (nothing more yet) */
				if (r < 0) {
					play_net_lost = 1;	/* (play_step connects again) */
					break;
				}
			}
		} else {
			unsigned long a = ms_now();
#ifdef EPLAY_ST
			reads++;
#endif
			r = src_read(q + at, n);
			if (disk_kbs > 0 && r > 0)
				/* (the rigs' DISKKBS=: each read takes a real disk's
				   time, as GEM's; Hatari's answers at once) */
				while ((long)(ms_now() - a) < r / disk_kbs)
					;
			rd_ms += (long)(ms_now() - a);
		}
		if (r > 0) {
			rd_bytes += r;
			got += r;
		}
		if (r <= 0) {
			src_done = 1;
			break;
		}
		q_woff += r;
		if (q_woff >= q_size)
			q_woff -= q_size;
		q_w += r;			/* (last: the tick sees the bytes there) */
		data_left -= r;
		if (data_left <= 0)
			src_done = 1;
	}
	if (net && !src_done && ns_waiting() < nw_backlog())
		nw_empty++;		/* (all read: the station the slower) */
}

static int out_set;		/* Settings' Output at this Play */

int play_open(const char *path, char *err, int n)
{
	const char *why;
	char kr[20];
	int ext;

	play_log_stop();		/* (another file while one plays: what the first did) */
	play_stop();
	open_has_lt = 0;
	if (path != cur_path) {
		snprintf(cur_path, sizeof(cur_path), "%s", path);
		q_normal = 0;		/* (a file starts at High; a seek or Play keeps its own) */
		vp_new_track();		/* (a VGM at its most: vp_lower) */
		snd_dma8_max = 0;	/* (the 8-bit DMA's too) */
	}
	base_ms = 0;
	if (!fbuf) {
		fbuf = x_alloc(FBUF, 3);	/* TT RAM where there is some */
		if ((long)fbuf <= 0)
			fbuf = x_alloc(FBUF, 0);
		if ((long)fbuf <= 0) {
			fbuf = 0;
			snprintf(err, n, "There isn't the memory to play.");
			return 0;
		}
	}
	net = surl_is(path);
	net_song = 0;
	ad_on = 0;			/* (an ADPCM WAV's reader: set by its probe) */
	if (!net_reopening)
		net_url = 0, net_lib = 0, net_whole = 0, net_bytes = 0;
	if (net) {
		/* a station: connected and its answer read (Esc stops it), the
		   first few KB of its audio for the probe; no tags, no length,
		   no seeking (8 Nov 2026: Pause connects again) */
		if (!ns_open(path, err, n)) {
			net = 0;
			return 0;
		}
		play_net_lost = 0;
		file_size = 0x7fffffffL;
		if (!net_reopening)		/* (a seek in a track keeps its name and tags) */
			memset(&play_tags, 0, sizeof(play_tags));
		seek_ms = seek_byte = 0;
		fpos = fend = 0;
		eof = 0;
		while (!eof && fend < 8192)
			refill();
		if (!net_reopening)
			snprintf(play_name, sizeof(play_name), "%s", ns_name());
	} else {
	fh = (int)Fopen(path, 0);
	if (fh < 0) {
		snprintf(err, n, "%s can't be opened.", base_name(path));
		fh = -1;
		return 0;
	}
	file_size = Fseek(0, fh, 2);
	/* what the file says it is (a few short reads: frames passed over by
	   seeking, the album art only found); a seek's or Pause's file again
	   keeps them (the position bar's release on a stock Falcon: 55 ms) */
	if (path != cur_path)
		tags_read(&play_tags, tag_read, 0, file_size);
	Fseek(0, fh, 0);
	fpos = fend = 0;
	eof = 0;
	refill();
	snprintf(play_name, sizeof(play_name), "%s", base_name(path));
	}
	dsp = xs = 0;
	cmp = cmp_vgm = cmp_mid = 0;
#if defined(EPLAY_FB) || defined(SND_XB_ON)
	cmp_wav = 0;
#endif
	pcm_got = 0;
	{
		/* (an address without its query: a library's key stays out of the log.
		   A station: the address it plays from, after a station list or a
		   redirect, not the list's; a FireBee's log, 6 Dec 2026) */
		const char *u = net && ns_url()[0] ? ns_url() : path;
		const char *q = net ? strchr(u, '?') : 0;
		/* (a library's song, an episode, a web track: a whole file whose
		   length the server said; a station: no length) */
		if (net && ns_whole() && ns_from() > 0)
			elog("open %.*s (a file of %ld bytes, from its byte %ld)", (int)(q ? q - u : (long)strlen(u)), u,
			     ns_total(), ns_from());
		else if (net && ns_whole())
			elog("open %.*s (a file of %ld bytes)", (int)(q ? q - u : (long)strlen(u)), u, ns_total());
		else if (net && file_size == 0x7fffffffL)
			elog("open %.*s (a stream, its length not known)", (int)(q ? q - u : (long)strlen(u)), u);
		else
			elog("open %.*s (%ld bytes)", (int)(q ? q - u : (long)strlen(u)), u, file_size);
	}
	if (play_tags.title[0] || play_tags.artist[0] || play_tags.album[0] || play_tags.pic_end)
		elog("tags: \"%s\", \"%s\", \"%s\"; album art %ld bytes%s", play_tags.title, play_tags.artist,
		     play_tags.album, play_tags.pic_end - play_tags.pic_at, play_tags.pic_unsync ? " (unsynchronised)" : "");
	if (net || !vgm_magic(fbuf, fend))
		vp_forget();	/* (a VGM's unpacked file, kept for its next open, given back) */
	if (net || !mp_magic(fbuf, fend))
		mp_forget();	/* (a MIDI file's bytes, the same) */
	if (!net && mp_magic(fbuf, fend)) {
		/* a MIDI file (decided 25 Nov 2026): made into the port's bytes by
		   MIDI.OVL, sent by the tick */
		int syn = 0;
#ifndef EPLAY_ST
		syn = settings_midi() == MIDI_SYNTH;
		gsd = 0;
		if (syn && get_cookie(0x5F435055L) < 40 && !SND_XB && (get_cookie(0x5F534E44L) & 8) &&
		    (gsd_too_slow || gsd_fault || settings_gsd_slow())) {
			if (gsd_fault)
				elog("the synth on the DSP: faulty in this play; the port for the rest of it");
			else
				elog("the synth on the DSP: measured too slow on this machine%s; the port",
				     gsd_too_slow ? "" : " (EPLAY.INF's GSDSLOW, this version)");
			gsd_fault = 0;
		}
		else if (syn && get_cookie(0x5F435055L) < 40 && !SND_XB && (get_cookie(0x5F534E44L) & 8)) {
			/* (a 68030 with the Falcon's DSP: the synth there, the
			   68030 writing its blocks; the DSP in use, on the CPU or
			   to the port as before) */
			const char *why;
			if (dspgms_open(&why)) {
				gsd = 1;
				syn = 2;
				gsd_busy = 0;	/* (its share measured from here: GSD_JUDGE_MS) */
				gsd_from = tos_hz200();
				gsd_judged = 0;
				gsd_skip_mark = 0;
				gsd_skip_at = gsd_from;
			} else
				elog("the synth on the DSP: %s; the CPU's or the port", why);
		}
#endif
		if (!mp_open(fh, file_size, seek_ms, play_name, syn, &play_tags, play_info, sizeof(play_info), play_out,
			     sizeof(play_out), &len_ms, err, n)) {
#ifndef EPLAY_ST
			if (gsd)
				dspgms_close(0, 0, 0);
			gsd = 0;
#endif
			close_file();
			return 0;
		}
		base_ms = seek_ms < len_ms ? seek_ms : len_ms;
#ifndef EPLAY_ST
		syn = mp_on_synth();	/* (a 68030 too slow for it: the port) */
		if (syn && gsd) {
			/* the synth on the DSP: no queue; the output as a WAV's,
			   44.1 kHz (the FDI there) or the nearest */
			memset(&fmt, 0, sizeof(fmt));
			fmt.kind = kind = PCM_WAV;
			fmt.bits = 16;
			fmt.channels = 2;
			fmt.bytes = 4;
			fmt.big = 1;
			fmt.rate = rate = 44100L;
			data_left = 0;
			src_done = 1;		/* (no file read: the tick ends it) */
			play_hz = 0;
			play_kbps = 0;
			play_via = "";
			elog("MIDI: %s; the internal synth on the DSP; %ld ms%s", play_info, len_ms,
			     base_ms ? " (from a place in it)" : "");
			goto made_ahead;
		}
		if (syn) {
			/* (the internal synth, 26 Nov 2026: made on the CPU, ahead,
			   into the queue as a VGM's chips there are; its rate set
			   once the output's is known, below) */
			cmp = cmp_mid = 1;
			cmp_busy_ms = cmp_snd = 0;
			cmp_hz = 0;
			memset(&fmt, 0, sizeof(fmt));
			fmt.kind = kind = PCM_WAV;
			fmt.bits = 16;
			fmt.channels = 2;
			fmt.bytes = 4;
			fmt.big = 1;
			/* (the rate asked of the output: a 68030 makes 24,585 Hz
			   on the Falcon's clock, or half the FDI's; the rest 44.1
			   kHz, or the nearest) */
			fmt.rate = rate = get_cookie(0x5F435055L) < 40 && !snd_fdi && !snd_ext_rate ? 24585L : 44100L;
			cmp_rin = rate;
			cmp_at = cmp_n = 0;
			CMP_RS_RESET();
			cmp_skip = 0;
			cmp_keep = -1;
			data_left = 0;
			play_hz = 0;
			play_kbps = 0;
			play_via = "";
			if (!take_queue(4)) {
				snprintf(err, n, "There isn't the memory to play.");
				close_file();
				return 0;
			}
			elog("MIDI: %s; the internal synth; %ld ms%s", play_info, len_ms, base_ms ? " (from a place in it)" : "");
			goto made_ahead;
		}
#endif
		mid = 1;
		play_via = "";
		rate = 44100;
		play_hz = 0;
		play_kbps = 0;
		elog("MIDI: %s; %s; %ld ms%s", play_info, play_out, len_ms, base_ms ? " (from a place in it)" : "");
		return 1;
	}
	if (!net && vgm_magic(fbuf, fend)) {
		/* a VGM or VGZ (phase 9): read whole, played by the tick on
		   the YM2149 */
		if (!vp_open(fh, file_size, seek_ms, &play_tags, play_info, sizeof(play_info), play_out,
			     sizeof(play_out), &len_ms, err, n, play_name, path)) {
			close_file();
			return 0;
		}
		base_ms = seek_ms < len_ms ? seek_ms : len_ms;
		if (vp_cpu()) {
			/* (phase 11, 14 Nov 2026: the chips made on the CPU,
			   ahead, into the queue: from here a WAV of 16-bit stereo at
			   the output's rate, fill_cmp's, as an MP3 on the CPU) */
			cmp = cmp_vgm = 1;
			cmp_busy_ms = cmp_snd = 0;	/* (this file's share, for the log) */
			cmp_hz = 0;
			memset(&fmt, 0, sizeof(fmt));
			fmt.kind = kind = PCM_WAV;
			fmt.bits = 16;
			fmt.channels = 2;
			fmt.bytes = 4;
			fmt.big = 1;
			fmt.rate = rate = vp_cpu_rate();
			cmp_rin = rate;
			cmp_at = cmp_n = 0;
			CMP_RS_RESET();
			cmp_skip = 0;
			cmp_keep = -1;
			data_left = 0;
			play_hz = 0;
			play_kbps = 0;
			if (!take_queue(4)) {
				snprintf(err, n, "There isn't the memory to play.");
				vp_stop();
				close_file();
				return 0;
			}
			elog("VGM: %s; made on the CPU; %ld ms%s", play_info, len_ms, base_ms ? " (from a place in it)" : "");
			goto made_ahead;
		}
		vgm = 1;
		play_via = vp_via();	/* (the bar's badge: 11 Nov 2026, saw none) */
		rate = VGM_RATE;
		play_hz = 0;
		play_kbps = 0;
		elog("VGM: %s; %s; %ld ms%s", play_info, play_out, len_ms, base_ms ? " (from a place in it)" : "");
		return 1;
	}
	if (!net && pcm_probe(fbuf, fend, &fmt, &why)) {
		kind = fmt.kind;
		rate = fmt.rate;
		len_ms = fmt.frames / rate * 1000 + fmt.frames % rate * 1000 / rate;	/* (no overflow past 13 minutes) */
		data_left = fmt.frames > 0 ? fmt.frames * fmt.bytes : file_size - fmt.data;
		{
			/* play_seek's place: whole sample frames on */
			long skip = 0;
			if (seek_ms > 0 && len_ms > 0) {
				skip = seek_ms / 1000 * rate + seek_ms % 1000 * rate / 1000;
				if (skip > data_left / fmt.bytes)
					skip = data_left / fmt.bytes;
				base_ms = seek_ms < len_ms ? seek_ms : len_ms;
				elog("from %ld ms: sample frame %ld", base_ms, skip);
			}
			data_left -= skip * fmt.bytes;
			if (fmt.adpcm) {
				/* (the block that holds the place, from its start;
				   the frames before the place left out as it is decoded) */
				long b = skip / fmt.spb;
				if (!ad_buffers(&fmt)) {
					snprintf(err, n, "There isn't the memory to play.");
					close_file();
					return 0;
				}
				adf = fmt;
				ad_on = 1;
				ad_pos = ad_len = 0;
				ad_drop = (skip - b * fmt.spb) * fmt.bytes;
				Fseek(fmt.data + b * fmt.align, fh, 0);
			} else
			Fseek(fmt.data + skip * fmt.bytes, fh, 0);	/* the samples read from here into the queue */
		}
#if defined(EPLAY_FB) || defined(SND_XB_ON)
		if (SND_XB) {
			/* (the FireBee, the XBIOS's sound alone: its frames into the
			   queue as 16-bit big-endian stereo, resampled to the output's
			   rate: fill_cmp) */
			wfmt = fmt;
			cmp = cmp_wav = 1;
			cmp_rin = fmt.rate;
			cmp_at = cmp_n = 0;
			cmp_skip = 0;
			cmp_keep = -1;
			CMP_RS_RESET();
			fmt.bits = 16;
			fmt.channels = 2;
			fmt.bytes = 4;
			fmt.big = 1;
		}
#endif
		if (!take_queue(fmt.bytes)) {
			snprintf(err, n, "There isn't the memory to play.");
			close_file();
			return 0;
		}
		{
#if defined(EPLAY_FB) || defined(SND_XB_ON)
			const PCMFMT *wf = SND_XB ? &wfmt : &fmt;	/* (the file's, not the queue's) */
#else
			const PCMFMT *wf = &fmt;
#endif
			khz(kr, sizeof(kr), rate);
			play_hz = rate;
			play_kbps = (rate * wf->channels * (wf->adpcm ? 4 : wf->bits) + 500) / 1000;
			if (wf->adpcm)
				snprintf(play_info, sizeof(play_info), "WAV  IMA ADPCM  %s  %s", kr,
					 wf->channels == 2 ? "stereo" : "mono");
			else
			snprintf(play_info, sizeof(play_info), "%s  %d bits  %s  %s", kind == PCM_WAV ? "WAV" : "AIFF",
				 wf->bits, kr, wf->channels == 2 ? "stereo" : "mono");
			elog("%s: %ld Hz, %d bits, %d ch, %ld frames from %ld; %ld ms%s", kind == PCM_WAV ? "WAV" : "AIFF",
			     wf->rate, wf->adpcm ? 4 : wf->bits, wf->channels, wf->frames, wf->data, len_ms,
			     wf->adpcm ? " (IMA ADPCM, decoded as it is read)" : "");
		}
	} else {
		MP3HDR h;
		long at = find_mp3(&h);
		if (at < 0 && net) {
			snprintf(err, n, "%s doesn't send MP3: play it through the Gateway.", play_name);
			close_file();
			return 0;
		}
		if (at < 0) {
			snprintf(err, n, "%s isn't a file EPlay plays: %s, nor an MP3.", play_name, why);
			close_file();
			return 0;
		}
		kind = 0;
		dsp = 1;
		rate = h.rate;
		bitrate = h.bitrate;
		{
			/* a Xing, Info or VBRI frame: the file's frames, so its
			   length (a VBR file's first frame's bit rate is no
			   guide); the frame holds no sound and isn't played */
			int vbr;
			long nf = !net && first_at + h.length <= fend ? mp3_info_frames(fbuf + first_at, &h, &vbr) : 0;
			long bytes = file_size - at;
			open_fs = 0;
			if (nf > 0) {
				long fs = nf * h.samples;
				MP3LAME lt;
				open_fs = fs;
				open_has_lt = mp3_info_lame(fbuf + first_at, &h, &lt);
				cur_pad = open_has_lt ? lt.padding : -1;
				open_lt = lt;
				has_toc = mp3_info_toc(fbuf + first_at, &h, xtoc);
				xing_at = at;
				at += h.length;
				bytes -= h.length;
				len_ms = fs / rate * 1000 + fs % rate * 1000 / rate;
				if (vbr && len_ms > 0)
					bitrate = bytes / len_ms * 8 + (bytes % len_ms) * 8 / len_ms;
			} else {
				vbr = 0;
				cur_pad = -1;
				has_toc = 0;
				xing_at = at;
				len_ms = h.bitrate && !net ? bytes * 8 / h.bitrate : 0;	/* (a station: Live) */
			}
			if (net && first_at + h.length + 4 <= fend && mp3_info_is(fbuf + first_at, &h)) {
				/* (a library song's file from its start: its Xing or
				   Info frame's rate is no guide, often 64 kbit/s for a
				   256 kbit/s file (2 Dec 2026); the next frame's, the
				   queue's lead and the start's 3 s taken by it, and
				   net_rate's as they come) */
				MP3HDR h2;
				if (mp3_header(fbuf + first_at + h.length, &h2) && h2.bitrate > 0)
					bitrate = h2.bitrate;
			}
			rate_at = tos_hz200();
			khz(kr, sizeof(kr), rate);
			play_hz = rate;
			play_kbps = bitrate;
			snprintf(play_info, sizeof(play_info), "MP3  %s%ld kbit/s  %s  %s", vbr ? "VBR " : "",
				 bitrate, kr, h.channels == 2 ? "stereo" : "mono");
			elog("MP3 at %ld: MPEG-%s, %d kbit/s first frame, %d Hz, %d ch, CRC %d; header frames %ld%s; %ld ms",
			     at, h.version == 1 ? "1" : h.version == 2 ? "2" : "2.5", h.bitrate, h.rate, h.channels,
			     h.crc, nf, vbr ? " (VBR)" : "", len_ms);
		}
		if (seek_byte > 0) {
			/* Pause's frame: there, as it is (its header checked) */
			MP3HDR hs;
			unsigned char b4[4];
			if (Fseek(seek_byte, fh, 0) == seek_byte && Fread(fh, 4, b4) == 4 && mp3_header(b4, &hs) &&
			    hs.rate == rate) {
				at = seek_byte;
				base_ms = seek_ms;
				elog("from %ld ms: byte %ld (where Pause was)", seek_ms, at);
			}
		} else if (seek_ms > 0 && len_ms > 0) {
			/* play_seek's place: by the Xing frame's table, else by the
			   bytes (CBR, or a VBRI file: near enough), then the first
			   whole frame from there */
			long ms = seek_ms < len_ms ? seek_ms : len_ms, bytes = file_size - xing_at, to, k;
			if (has_toc) {
				long pc = (long)((long long)ms * 100 / len_ms), r = (long)((long long)ms * 100 % len_ms);
				int fa, fb;
				if (pc > 99)
					pc = 99;
				fa = xtoc[pc];
				fb = pc < 99 ? xtoc[pc + 1] : 256;
				to = xing_at + (long)((long long)bytes * (fa * (long long)len_ms + (fb - fa) * (long long)r) /
						      (256 * (long long)len_ms));
			} else
				to = xing_at + (long)((long long)bytes * ms / len_ms);
			if (to < at)
				to = at;
			/* (4 KB: two frames' headers, 1,441 bytes each at most;
			   refill's 64 KB were half a stock Falcon's seek) */
			Fseek(to, fh, 0);
			fpos = 0;
			fend = Fread(fh, 4096, fbuf);
			if (fend < 0)
				fend = 0;
			eof = 0;
			k = sync_mp3(rate);
			if (k >= 0) {
				at = to + k;
				base_ms = ms;
				elog("from %ld ms: byte %ld%s", ms, at, has_toc ? " (the Xing table's)" : "");
			}
		}
		data_left = file_size - at;
		if (!net && file_size >= 128) {
			/* (an ID3v1 tag at its end isn't sound: out of the queue, so
			   its last frame ends where the next file's begins: gapless) */
			unsigned char tg[3];
			if (Fseek(file_size - 128, fh, 0) == file_size - 128 && Fread(fh, 3, tg) == 3 && !memcmp(tg, "TAG", 3))
				data_left -= 128;
		}
		q_base = at;
		fr_sent = 0;
		if (net) {
			net_pend_at = at;	/* (what the probe read goes first) */
			net_pend_n = fend - at;
		} else
			Fseek(at, fh, 0);	/* the frames read from here into the queue */
		{
			/* the DSP where it is there and free; else, on a 68060 or a
			   68080, the CPU: MP3FPU.OVL on its FPU (12 Nov 2026),
			   MP3INT.OVL without one (16 Nov 2026), a station's too */
			int asked = settings_mp3cpu() && cmp3_can();	/* (Settings: MP3 on the CPU) */
			int dr = asked ? DSPMP3_BUSY : dspmp3_open();
			if (dr != DSPMP3_OK && (dr == DSPMP3_NONE || dr == DSPMP3_BUSY) && cmp3_can()) {
				if (!cmp3_load(err, n)) {
					close_file();
					return 0;
				}
				cmp = 1;
				dsp = 0;
				elog("MP3 on the %s (%s): %s", cmp3_cpu(), cmp3_what(), asked ? "as Settings asks" :
				     dr == DSPMP3_BUSY ? "the DSP in use" : "the DSP not there");
			}
			if (!take_queue(cmp ? 4 : 1)) {
				snprintf(err, n, "There isn't the memory to play.");
				if (dr == DSPMP3_OK)
					dspmp3_close();
				close_file();
				return 0;
			}
			if (cmp) {
				/* from here a WAV of 16-bit big-endian stereo, its rate
				   the output's once chosen (fill_cmp resamples to it) */
				memset(&fmt, 0, sizeof(fmt));
				fmt.kind = kind = PCM_WAV;
				fmt.bits = 16;
				fmt.channels = 2;
				fmt.bytes = 4;
				fmt.big = 1;
				fmt.rate = rate;
				cmp_rin = rate;
				cmp_at = cmp_n = 0;
				cmp_busy_ms = cmp_snd = 0;
				CMP_RS_RESET();
				cmp3_reset();
				cmp_trim(open_has_lt, &open_lt, open_fs, base_ms == 0);
			}
			if (!cmp) switch (dr) {
		case DSPMP3_OK:
			break;
		case DSPMP3_BUSY:
			snprintf(err, n, "The DSP is in use by another program.");
			close_file();
			return 0;
		case DSPMP3_NONE:
			snprintf(err, n, "MP3 needs a Falcon's DSP.");
			close_file();
			return 0;
		default:
			snprintf(err, n, "The DSP didn't answer.");
			close_file();
			return 0;
		}
		}
		mp3_reset(&parse);
		if (net && !cmp) {
			/* a station: about 3 s in the queue before it plays, so the
			   network's pauses don't reach the music (the bee shows;
			   Esc or Undo stops it, as connecting); decoded on the CPU,
			   below, once the output's rate is known */
			long want = (bitrate > 0 ? bitrate : 128) * 125 * 3;
			unsigned long t0 = ms_now();
			if (want > q_size / 2)
				want = q_size / 2;
			while (q_w < want && !conn_stop && ms_now() - t0 < 20000) {
				fill(ms_now(), 50, 0);
				if (play_net_lost)
					break;
				if (q_w < want && pf_idle)
					pf_idle();
			}
			if (q_w < want && (conn_stop || play_net_lost)) {
				snprintf(err, n, conn_stop ? "Connecting to the station was stopped." :
					 "The station closed the connection.");
				dspmp3_close();
				close_file();
				return 0;
			}
			elog("the station: %ld KB in the queue before it plays, in %ld ms", q_w / 1024,
			     (long)(ms_now() - t0));
		}
	}
made_ahead:
	if (!snd_take()) {
		snd_fdi_note[0] = 0;
		snprintf(err, n, "Another program is using the sound.");
		play_stop();
		return 0;
	}
	/* Settings' Output, as it is at this Play (2 Nov 2026): Auto and
	   FDI put the FDI at the file's rate where they can; FDI then plays on
	   its clock as it is, resampled; DSP leaves the FDI and its clock out */
	out_set = settings_output();
	s_sblim = 32;
	snd_ext_use = out_set != OUT_DSP;
	snd_ext_only = out_set == OUT_FDI;
	snd_fdi_note[0] = 0;	/* (only this play's tries in the log: 0.15 repeated the last
				   play's with Output DSP, where the FDI isn't touched) */
	if (!kind) {
		/* MP3 from the DSP: the FDI at the file's rate where it can be,
		   else a clock the DSP resamples to (snd_rate_dsp) */
		char mn[100];
		spurious_on();		/* (from here: 0.5 met 24 bombs as it began) */
		snd_mfp_note(mn, sizeof(mn));
		elog("the MFP before: %s", mn);
		if (out_set != OUT_DSP && snd_fdi_set(rate)) {
			ext = 1;
			out_rate = rate;
		} else
			out_rate = snd_rate_dsp(rate, &ext);
		/* Normal (q_normal: the DSP fell behind at High), on the Falcon's
		   clock: 32,780 Hz, the subbands above about 15 kHz left out (the
		   DSP's time that resampling up to 49,170 Hz lacked); the FDI's
		   clock, or a rate of 32 kHz or less, as High */
		if (!ext && q_normal && rate > 32780) {
			out_rate = 32780;
			s_sblim = MP3_SBLIM(rate);
		}
		if (snd_fdi_note[0]) {
			elog("the FDI to %ld Hz: %s", rate, snd_fdi_note);
			snd_mfp_note(mn, sizeof(mn));
			elog("the MFP after: %s", mn);
		}
	} else {
		/* WAV, AIFF: the DMA at the file's rate, the FDI put at it where
		   it can be; else through the DSP, resampled (XSTREAM: the DMA's
		   ring to its receive, no host-port word a sample: a word each
		   was 70 % of a stock Falcon's 68030 for CD's stereo), when it
		   is free and the file's rate is below its output's (a frame
		   carries a sample at most); else the DMA at the nearest rate */
		out_rate = snd_rate_for(rate, &ext);
		if (out_rate != rate && snd_fdi && out_set != OUT_DSP) {
			spurious_on();
			if (snd_fdi_set(rate)) {
				ext = 1;
				out_rate = rate;
			}
			if (snd_fdi_note[0])
				elog("the FDI to %ld Hz: %s", rate, snd_fdi_note);
		}
#ifndef EPLAY_ST
		if (gsd) {
			char e2[80];
			rate = fmt.rate = out_rate;	/* (no resampling: the DSP's rate is the output's) */
			if (!mp_dsp_prepare(out_rate / 2, 16, e2, sizeof(e2))) {
				snprintf(err, n, "%s", e2);
				play_stop();
				return 0;
			}
			/* (a quarter of a second and a block: the DMA starts once a
			   quarter is written, play_step; 125 ms never started it) */
			gsd_lead = (out_rate / 4) / GMSD_FRAMES * GMSD_FRAMES + GMSD_FRAMES;
			dspgms_out(out_rate, ext);
			gsd_budget_start();
		}
#endif
		if (cmp) {
#ifndef EPLAY_ST
			if (cmp_mid) {
				/* (the synth at the output's rate; half of it on a
				   68030 above 30 kHz, made up to it by cmp_put) */
				long sr = out_rate;
				if (get_cookie(0x5F435055L) < 40 && sr > 30000)
					sr = out_rate / 2;
				mp_synth_rate(sr);
				cmp_rin = sr;
				elog("the synth at %ld Hz to the output's %ld Hz", sr, out_rate);
			}
#endif
			/* (an MP3 on the CPU: fill_cmp resamples to the output's
			   rate, so the queue plays at it as it is) */
			rs_init(&cmp_lin, cmp_rin, out_rate);
			if (CMP_WAV)
				cmp_lin.pos = 0;	/* (a WAV's line from its first sample, as before: one 0 first) */
#ifndef EPLAY_ST
			cmp_tick_low = out_rate * 4 / 5;	/* (200 ms of the queue's 4-byte frames) */
#endif
#ifdef EPLAY_FB
			cmp_rs_out = out_rate;
			cmp_rs_ok = 0;
			cmp_rs_cheap = 0;
			cmp_rs_cheap_at = -1;
#endif
			rate = fmt.rate = out_rate;
			if (cmp_rin != out_rate)
#ifdef EPLAY_FB
				elog("%ld Hz to the XBIOS's %ld Hz by the ColdFire, as it decodes (the DSP's 8-tap filter, "
				     "its sums on the EMAC where it multiplies signed)", cmp_rin, out_rate);
#else
				elog("%ld Hz to the DMA's %ld Hz by the CPU, as it decodes", cmp_rin, out_rate);
#endif
			if (net) {
				/* a station decoded on the CPU (task 83): 6 s in the
				   queue before it plays, decoded and resampled to the
				   output's rate (its step known only now). 3 s, the
				   DSP's, until a FireBee's tester heard a 320 kbit/s
				   station break up while a browser was busy beside it:
				   the CPU shared, the queue has to ride out its bursts
				   (the owner, 6 Dec 2026) */
				long want = out_rate * 4L * CMP_NET_LEAD_S;
				unsigned long t0;
				cpu_share_on();		/* (the queue filled with the bigger share too) */
				t0 = ms_now();
				if (want > q_size / 2)
					want = q_size / 2;
				while (q_w < want && !conn_stop && ms_now() - t0 < 20000) {
					fill(ms_now(), 50, 0);
					if (play_net_lost)
						break;
					if (q_w < want && pf_idle)
						pf_idle();
				}
				if (q_w < want && (conn_stop || play_net_lost)) {
					snprintf(err, n, conn_stop ? "Connecting to the station was stopped." :
						 "The station closed the connection.");
					play_stop();
					return 0;
				}
				elog("the station: %ld ms of sound in the queue before it plays, decoded in %ld ms",
				     q_w / 4 * 1000 / out_rate, (long)(ms_now() - t0));
			}
		}
		snd_in_rate = rate;	/* (the 8-bit DMA resamples from it) */
		raw8 = snd_dma8 && !snd_dma8_interp;
		if (snd_dma8) {
			if (out_rate != rate)
				elog("%ld Hz %s to the DMA's %ld Hz by the 68%s0: %s", rate, out_rate > rate ? "up" : "down",
				     out_rate,
				     snd_dma8_interp ? "03" : "00", snd_dma8_interp ? "interpolated, dithered to 8 bits" :
				     "the nearest sample");
		} else if (out_rate != rate) {
			int dext, r;
			long dr = snd_rate_dsp(rate, &dext);
			if (dr <= rate)
				elog("%ld Hz is the DSP's output or above: the DMA at the nearest rate", rate);
			else if ((r = dspmp3_open()) == DSPMP3_OK) {
				dsp = xs = 1;
				out_rate = dr;
				ext = dext;
			} else
				elog("the DSP %s: the DMA at the nearest rate", r == DSPMP3_BUSY ? "in use" :
				     r == DSPMP3_NONE ? "not there" : "didn't answer");
		}
		if (gsd ? !snd_open_gms(out_rate, ext) : xs ? !snd_open_feed(out_rate, ext) :
			  !dsp && !snd_open(out_rate, ext)) {
			snprintf(err, n, "There isn't the ST RAM to play.");
			play_stop();
			return 0;
		}
	}
	khz(kr, sizeof(kr), out_rate);
	play_via = ext ? "FDI" : dsp || gsd ? "DSP" : "DMA";
	s_ext = ext;
	rg_take(&rgv_now, &play_tags, open_has_lt ? &open_lt : 0);
	rgv_next = rgv_now;
	rg_now = rg_next = rg_of(&rgv_now);
	rg_crossed = 0;
	apply_volume();
	pcm_gain_set(&gs, t_gain);	/* (a file starts at its volume: no glide) */
	if (rg_now) {
		/* (steps of 1.5 dB; common's printf has no %+d) */
		int a = rg_now < 0 ? -rg_now : rg_now;
		elog("ReplayGain: %c%d.%d dB", rg_now < 0 ? '-' : '+', a * 3 / 2, a * 3 % 2 ? 5 : 0);
	}
	play_nosig = 0;
	if (snd_dma8 && out_rate != rate) {	/* (the TT's or STE's DMA, resampled by the 68030 or 68000) */
		char fr[16];
		khz(fr, sizeof(fr), rate);
		snprintf(play_out, sizeof(play_out), "DMA 8 bits  %s (from %s)", kr, fr);
	} else if (snd_dma8)
		snprintf(play_out, sizeof(play_out), "DMA 8 bits  %s", kr);
	else if (dsp && out_rate != rate) {	/* (the DSP resamples) */
		char fr[16];
		khz(fr, sizeof(fr), rate);
		if (ext && snd_fdi_nosig && out_set != OUT_DSP) {
			/* the FDI couldn't follow its input (7 Nov 2026: the
			   words his): the window's info line says it alone */
			snprintf(play_out, sizeof(play_out), "FDI %s (from %s): no signal at the FDI's input", kr, fr);
			play_nosig = 1;
		} else
			snprintf(play_out, sizeof(play_out), "%s  %s (from %s)", ext ? "External clock" : OUT_HW, kr,
				 fr);
	} else if (cmp && cmp_rin != out_rate) {	/* (an MP3 on the CPU, resampled as it decodes) */
		char fr[16];
		khz(fr, sizeof(fr), cmp_rin);
		snprintf(play_out, sizeof(play_out), "%s  %s (from %s)", ext ? "External clock" : OUT_HW, kr, fr);
	} else if (ext)
		snprintf(play_out, sizeof(play_out), "External clock  %s", kr);
	else if (out_rate == rate)
		snprintf(play_out, sizeof(play_out), "%s  %s", OUT_HW, kr);
	else
		snprintf(play_out, sizeof(play_out), "%s  %s (not the file's rate)", OUT_HW, kr);
	elog("output: %ld Hz, %s%s%s; queue %ld bytes (Settings: %s)", out_rate,
	     ext ? "the external clock" : out_clock(), dsp && out_rate != rate ? ", resampled on the DSP" : "",
	     s_sblim < 32 ? ", the subbands above about 15 kHz left out" : "", q_size, settings_output_name(out_set));
	t_end = t_dsp = t_failed = 0;
	t_frames = 0;
	s_started = s_end = 0;
	xs_acc = xs_in = xs_sil = xs_dry = 0;
	xs_dry_now = 0;
	xs_end_at = -1;
	s_spf = 1152;
	t_busy = t_parse = t_push = 0;
	t_split = elog_on();
	hd_r = -1;
	t_t0 = t_last = 0;
	t_gap = 0;
	t_gap_at = m_changed_at = -1;
	rd_bytes = rd_ms = rd_forced = 0;
	nw_t0 = nw_last = nw_dry_t = 0;
	nw_bytes = nw_dry = 0;
	nw_least = -1;
	nw_fills = nw_empty = 0;
	nw_said = 0;
	disk_kbs = settings_diskkbs();
	fill_last = 0;
	q_bps = kind && !cmp && !net ? (long)fmt.bytes * rate : 0;
	q_least = -1;
	pk_n = src_out = 0;
	t_ended_at = -1;
	pcm_dry = 0;
	pcm_sil = 0;
	pcm_quiet_lead = out_rate / 20;		/* (50 ms of silence ahead of the DMA, 20 ms a time) */
	pcm_quiet_n = out_rate / 50;
	/* (a second of the queue's; a tenth for the synth or a VGM's chips on
	   the CPU, which the tick makes itself 200 ms ahead) */
	pcm_resume = !kind ? 0 : cmp_mid || cmp_vgm ? 4L * out_rate / 10 : (long)fmt.bytes * (rate > 0 ? rate : out_rate);
	last_sec = -1;
	chain_q = chain_frame = -1;
	chain_cross = chain_asked = chain_heard = 0;
	pk_chain = 0;
	nx_delay = nx_pad = -1;
	drop_set = 0;
	fr_base = pcm_base = 0;
	return 1;
}

/* gapless: 1 once, when this file's last bytes are in the queue and the
   next could follow on (main.c then chooses it, as at a file's end, and
   gives it to play_chain) */
int play_wants_next(void)
{
	if (chain_asked || !src_done || net || paused || state != PS_PLAYING || chain_q >= 0 || t_end ||
	    (dsp && xs) || gsd)
		return 0;
	if (q_w - q_r < 32768L && snd_written() - snd_played() < out_rate / 2)
		return 0;		/* (too near the end to begin anything: the queue and
				   the ring both short; the XBIOS's ring of 12 s holds
				   the file's end long after the queue has gone) */
	chain_asked = 1;
	return 1;
}

/* gapless: path opened to follow on in the queue: 1 when its sound is
   the same as this one's (an MP3 at the same rate, its first frame found
   and its Xing frame passed; a WAV or AIFF of the same format), 0 (and
   nothing changed) when it isn't: it then opens at this one's end as
   before */
int play_chain(const char *path)
{
	int h2 = (int)Fopen(path, 0);
	long size, at, left;
	TAGS t;
	MP3LAME nx_lt;
	int nx_has_lt = 0;
	if (h2 < 0)
		return 0;
	{
		/* (its first bytes: a WAV or AIFF after an MP3, or the other way,
		   turned down at once, not its tags read and 8 KB searched for an
		   MP3 frame: the speed rig's drag, a row moved, 85 to 170 ms in
		   that turn on a stock Falcon) */
		unsigned char hd[4];
		int pcm2 = Fread((short)h2, 4, hd) == 4 && (!memcmp(hd, "RIFF", 4) || !memcmp(hd, "FORM", 4));
		/* (a WAV or AIFF through the CPU's path, the XBIOS's sound:
		   still a WAV's kind. 1.46 took it for an MP3's, so the next
		   opened at its end, a gap between: the FireBee's, 17
		   Nov 2026) */
		if (pcm2 != !(dsp || (cmp && !CMP_WAV))) {
			Fclose((short)h2);
			elog("gapless: %s is not this file's kind: it opens at this one's end", base_name(path));
			return 0;
		}
	}
	size = Fseek(0, (short)h2, 2);
	memset(&nx, 0, sizeof(nx));
	nx_delay = nx_pad = -1;
	drop_set = 0;
	{
		int was = fh;		/* (tag_read and refill read fh: the next file's here) */
		long wpos = fpos, wend = fend;
		int weof = eof;
		fh = h2;
		tags_read(&t, tag_read, 0, size);
		Fseek(0, (short)h2, 0);
		fpos = fend = 0;
		eof = 0;
		refill_cap = 8192;	/* (a header, the Xing frame, a frame or two: the
					   speed rig's Return held 345 ms with 32 KB here) */
		refill();
		if (dsp || (cmp && !CMP_WAV)) {
			MP3HDR h;
			int vbr = 0;
			long nf;
			at = find_mp3(&h);
			if (at < 0 || h.rate != (cmp ? cmp_rin : rate)) {
				fh = was;
				fpos = wpos;
				fend = wend;
				eof = weof;
				Fclose((short)h2);
				refill_cap = 32768;
				elog("gapless: %s is no MP3 at %ld Hz: it opens at this one's end", base_name(path),
				     cmp ? cmp_rin : rate);
				return 0;
			}
			nf = first_at + h.length <= fend ? mp3_info_frames(fbuf + first_at, &h, &vbr) : 0;
			nx.xing_at = at;
			left = size - at;
			if (cmp) {
				/* (an MP3 on the CPU: this one decoded to its end, the
				   decoder begun afresh for the next, its own delay and
				   padding left out) */
				MP3LAME lt0;
				int has = nf > 0 && mp3_info_lame(fbuf + first_at, &h, &lt0);
				cmp3_reset();
				cmp_at = cmp_n = 0;
				cmp_trim(has, &lt0, nf > 0 ? nf * h.samples : 0, 1);
			}
			if (nf > 0) {
				long fs = nf * h.samples;
				MP3LAME lt;
				if (mp3_info_lame(fbuf + first_at, &h, &lt)) {
					nx_delay = lt.delay;
					nx_pad = lt.padding;
					nx_lt = lt;
					nx_has_lt = 1;
				}
				nx.has_toc = mp3_info_toc(fbuf + first_at, &h, nx.xtoc);
				at += h.length;		/* (the Xing frame holds no sound) */
				left -= h.length;
				nx.len_ms = fs / rate * 1000 + fs % rate * 1000 / rate;
				nx.bitrate = vbr && nx.len_ms > 0 ? left / nx.len_ms * 8 + (left % nx.len_ms) * 8 / nx.len_ms :
								      h.bitrate;
			} else {
				nx.bitrate = h.bitrate;
				nx.len_ms = h.bitrate ? left * 8 / h.bitrate : 0;
			}
			{
				/* (an ID3v1 tag at its end isn't sound: left out of the queue) */
				unsigned char tg[3];
				if (size >= 128 && Fseek(size - 128, (short)h2, 0) == size - 128 && Fread((short)h2, 3, tg) == 3 &&
				    !memcmp(tg, "TAG", 3))
					left -= 128;
			}
			{
				char kr[20];
				khz(kr, sizeof(kr), rate);
				nx.kbps = nx.bitrate;
				snprintf(nx.info, sizeof(nx.info), "MP3  %s%ld kbit/s  %s  %s", vbr ? "VBR " : "", nx.bitrate,
					 kr, h.channels == 2 ? "stereo" : "mono");
			}
			chain_at = at;
		} else {
			PCMFMT f2;
			const char *why;
			/* (the file's own format: the queue's is 16-bit stereo on
			   the CPU's path, the XBIOS's sound) */
#if defined(EPLAY_FB) || defined(SND_XB_ON)
			const PCMFMT *ff = CMP_WAV ? &wfmt : &fmt;
#else
			const PCMFMT *ff = &fmt;
#endif
			/* (an ADPCM file, this or the next: opened at the end, its
			   reader set by play_open) */
			if (!pcm_probe(fbuf, fend, &f2, &why) || f2.adpcm || ff->adpcm || f2.kind != ff->kind || f2.rate != ff->rate ||
			    f2.channels != ff->channels || f2.bits != ff->bits || f2.big != ff->big || f2.sign8 != ff->sign8) {
				fh = was;
				fpos = wpos;
				fend = wend;
				eof = weof;
				Fclose((short)h2);
				refill_cap = 32768;
				elog("gapless: %s is not this file's format: it opens at this one's end", base_name(path));
				return 0;
			}
			at = f2.data;
			left = f2.frames > 0 ? f2.frames * f2.bytes : size - f2.data;
			nx.len_ms = f2.frames / f2.rate * 1000 + f2.frames % f2.rate * 1000 / f2.rate;
			nx.kbps = (f2.rate * f2.channels * f2.bits + 500) / 1000;
			{
				char kr[20];
				khz(kr, sizeof(kr), f2.rate);
				snprintf(nx.info, sizeof(nx.info), "%s  %d bits  %s  %s", f2.kind == PCM_WAV ? "WAV" : "AIFF",
					 f2.bits, kr, f2.channels == 2 ? "stereo" : "mono");
			}
		}
		refill_cap = 32768;
		if (was >= 0)
			Fclose((short)was);	/* (its bytes are all in the queue) */
	}
	Fseek(at, (short)h2, 0);
	nx.tags = t;
	/* its ReplayGain, for the tick to change to where its bytes begin */
	rg_take(&rgv_next, &t, nx_has_lt ? &nx_lt : 0);
	rg_next = rg_of(&rgv_next);
	rg_crossed = 0;
	apply_volume();
	snprintf(nx.path, sizeof(nx.path), "%s", path);
	snprintf(nx.name, sizeof(nx.name), "%s", base_name(path));
	chain_cross = 0;
	chain_frame = -1;
	pk_chain = 0;
	data_left = left;
	chain_q = q_w;			/* (its first byte goes there) */
	src_done = 0;			/* (last: the tick sees more to come) */
	elog("gapless: %s follows on (%ld bytes from %ld)", nx.name, left, at);
	return 1;
}

/* gapless: 1 once, when the file that followed on is heard: it is what
   plays now (its name, tags, length, the time from 0) */
int play_chained(void)
{
	if (!chain_heard)
		return 0;
	chain_heard = 0;
	return 1;
}

/* (play_step's: the next file's sound begun? its own from then) */
static void chain_check(void)
{
	if (chain_q < 0)
		return;
	if (dsp) {
		long fr, late, wmin, wavg;
		if (chain_frame < 0)
			return;
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		if (fr <= chain_frame)
			return;
		fr_base = chain_frame;
		cur_pad = nx_pad;		/* (its padding: the next join's) */
		nx_delay = -1;
		bitrate = nx.bitrate;
		xing_at = nx.xing_at;
		has_toc = nx.has_toc;
		memcpy(xtoc, nx.xtoc, sizeof(xtoc));
	} else {
		if (snd_played() < B2FR(chain_q))
			return;
		pcm_base = B2FR(chain_q);
	}
	snprintf(cur_path, sizeof(cur_path), "%s", nx.path);
	snprintf(play_name, sizeof(play_name), "%s", nx.name);
	snprintf(play_info, sizeof(play_info), "%s", nx.info);
	play_tags = nx.tags;
	len_ms = nx.len_ms;
	play_kbps = nx.kbps;
	base_ms = 0;
	chain_q = -1;
	rgv_now = rgv_next;		/* (the tick passed into it already: its gain made) */
	rg_now = rg_next;
	rg_crossed = 0;
	apply_volume();			/* (the STE's LMC1992 takes its cut now) */
	chain_asked = 0;
	chain_heard = 1;
	q_normal = 0;
	vp_new_track();
	snd_dma8_max = 0;	/* (from its next open: this one goes on as it is) */
	elog("gapless: %s heard after %ld ms of the queue", play_name, play_ms());
}


/* the place the next play_open of a file starts at (the list of the last
   session: its file where it was left, Erez, 13 Dec 2026); 0 for its start */
void play_open_at(long ms)
{
	seek_ms = ms > 0 ? ms : 0;
	seek_byte = 0;
}

int play_seek(long ms, char *err, int n)
{
	int was = state == PS_PLAYING, ok;
	unsigned long t0 = tos_ms(), t1;
	if (!cur_path[0])
		return 0;
	if (!was) {
		/* paused or stopped: the place kept for Play, nothing opened (the
		   DSP is taken only to play) */
		paused = 1;
		pause_ms = ms > 0 ? ms : 0;
		pause_byte = 0;
		return 1;
	}
	paused = 0;
	if (net_url)
		ok = net_reopen(ms > 0 ? ms : 0, err, n);
	else {
	seek_ms = ms > 0 ? ms : 0;
	ok = play_open(cur_path, err, n);
	seek_ms = 0;
	}
	t1 = tos_ms();
	if (ok && was)
		play_start();
	elog("the seek: opened again in %lu ms, started in %lu", t1 - t0, tos_ms() - t1);
	return ok;
}

void play_pause(void)
{
	long fr, late, wmin, wavg, k;
#ifndef EPLAY_ST
	cmp_tick_ok = 0;	/* (first: the synth GEM's again) */
#endif
	if (state != PS_PLAYING)
		return;
	if (mid)
		mp_halt();	/* (first: its place then this one; the notes off) */
	if (vgm)
		vp_halt();	/* (first: Play goes on from the copy of the run taken as its tick
				   stopped, which then is this place; read before, it was some
				   11 ms behind it, and Play ran the file there again) */
	pause_ms = play_ms();
	pause_byte = 0;
	if (dsp && !kind && s_started) {
		/* the frame playing: the DSP's count of frames decoded, less the
		   one it plays (play_ms's), where the tick sent it from */
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		k = fr > 1 ? fr - 1 : 0;
		if (k < fr_sent && fr_sent - k <= FR_RING)
			pause_byte = fr_at[k % FR_RING];
	}
	play_log_stop();
	elog("paused at %ld ms%s", pause_ms, pause_byte ? "" : " (Play takes it up by the time)");
	play_stop();			/* (and the DSP given back: the DSP rule) */
	paused = 1;
	play_give_soon();
}

int play_resume(char *err, int n)
{
	int ok;
	if (!paused || !cur_path[0])
		return 0;
	paused = 0;
	if (net_url)
		ok = net_reopen(pause_ms, err, n);	/* (a library's song: from where it was) */
	else if (net_lib) {
		/* (an episode that can't be gone into: the whole again, its end
		   still its end) */
		long len = net_len;
		net_reopening = 1;
		ok = play_open(cur_path, err, n);
		net_reopening = 0;
		if (ok)
			play_net_song(len, 0, 0);
	} else {
	seek_ms = pause_ms;
	seek_byte = pause_byte;
	ok = play_open(cur_path, err, n);
	seek_ms = seek_byte = 0;
	}
	if (ok)
		play_start();
	return ok;
}

int play_paused(void)
{
	return paused;
}

void play_start(void)
{
	if (vgm && state != PS_PLAYING) {
		state = PS_PLAYING;
		vp_start();
		apply_volume();
		return;
	}
	if (mid && state != PS_PLAYING) {
		state = PS_PLAYING;
		mp_start();
		apply_volume();
		return;
	}
	if ((fh >= 0 || net) && state != PS_PLAYING) {
		state = PS_PLAYING;
		cpu_share_on();		/* (where the CPU makes the sound: MiNT's bigger share) */
		if (dsp) {
			snd_dsp_out(out_rate, out_rate == snd_ext_rate);
			elog("the matrix: $%04X $%04X $%04X $%04X", snd_matrix[0], snd_matrix[1], snd_matrix[2],
			     snd_matrix[3]);
		}
		loading = dsp ? 2 : 0;	/* (the tick loads the DSP first: not waiting for GEM) */
#ifndef EPLAY_ST
		if (gsd) {
			dspgms_noplay = settings_gsdtest() == 1;
			gsd_zeros = settings_gsdtest() == 2 ? 32 : 0;
			dspgms_play();	/* (it hunts for the first block; the DMA starts once some are written) */
		}
#endif
		/* (the DMA: 1024 frames a tick, 4 times what plays, XSTREAM too;
		   the DSP: its next packet at once. The STE's 125 a second: its
		   tick's own work, some 1,750 cycles each whatever it moves, was
		   15 % of the 68000 at 250 while a CD's WAV played; its ring
		   holds half a second) */
		feed_on(tick, dsp && !xs ? 500 : raw8 ? 125 : 250);
	}
}

static int give_due;
static unsigned long give_at;

void play_stop(void)
{
	paused = 0;
	cpu_share_off();		/* (MiNT: the priority given back, as the DSP is) */
#ifndef EPLAY_ST
	cmp_tick_ok = 0;	/* (first: the synth GEM's again) */
#endif
	if (cmp_vgm) {
		vp_stop();		/* (phase 11: the CPU's chips, the file kept for its next open) */
		cmp_vgm = 0;
	}
	cmp_mid = 0;			/* (the synth's: its records kept for the next open) */
	if (vgm) {
		vp_stop();		/* (silent: the chip as the machine had it) */
		vgm = 0;
	}
	if (mid) {
		mp_stop();		/* (every channel's notes off; the bytes kept for its next open) */
		mid = 0;
	}
	feed_off();			/* first: the tick and the DSP's interrupt no longer run */
	hostirq_off();
#ifndef EPLAY_ST
	if (gsd) {
		long nb, late, skip, lead = dspgms_skipped_lead();
		dspgms_close(&nb, &late, &skip);
		elog("the synth on the DSP: %ld blocks rendered, %ld late, %ld words passed over finding them (%ld before "
		     "the first); %s", nb, late, skip, lead, mp_synth_log());
		gsd = 0;
	}
#endif
	if (hirq_spur)
		elog("spurious interrupts while playing: %lu", (unsigned long)hirq_spur);
	spurious_off();
	loading = 0;
	snd_close();
	t_dsp = 0;
	if (dsp && state == PS_PLAYING)
		snd_dsp_off();		/* (the DSP left as it is: whoever takes it
					   next resets it) */
	if (dsp)
		dspmp3_close();
	close_file();
	free_queue();
	state = PS_IDLE;
	give_due = 1;			/* (the sound system given back once nothing has
					   played for 2 s: play_idle_give) */
	give_at = ms_now() + 2000;
}

/* the end of a turn (main.c): the sound system for other programs once
   nothing has played for 2 s; kept from one file to the next (the next
   opens a turn or two after the last stopped: Return held 175 ms when it
   was given back and taken again between) */
/* (a Pause or a Stop the user made: the sound system for others at the
   next turn, not 2 s on; the 2 s are for one file to the next, guidelines
   5.13: another program's bell may ring while EPlay is paused, the hub,
   27 Nov 2026) */
void play_give_soon(void)
{
	if (give_due)
		give_at = ms_now();
}

void play_idle_give(void)
{
	if (give_due && state != PS_PLAYING && !play_is_open() && (long)(ms_now() - give_at) >= 0) {
		snd_give();
		give_due = 0;
	}
}

int play_state(void)
{
	return state;
}

int play_is_open(void)
{
	return fh >= 0 || net;
}

/* a station is what plays or is paused (its address, not a file) */
/* a station's queue under 2 s of its sound (DSP's MP3: the bytes ahead at
   its bit rate): main.c's turn reads it even where it drew (the hub, 17
   Nov 2026: refill before drawing on a lead that low; the owner's slow DFB1X
   session starved at 14.3 KB/s) */
int play_net_low(void)
{
	if (!net || cmp || state != PS_PLAYING || bitrate <= 0)
		return 0;
	return (q_w - q_r) / bitrate * 8 < 2000;
}

int play_is_net(void)
{
	return net || (cur_path[0] && surl_is(cur_path));
}

int play_is_live(void)
{
	return play_is_net() && !net_song && !net_lib;
}

/* the bar's for a station: the song now ("" before its first title) */
/* the station's picture's address ("" none), and whether it changed */
const char *play_net_picture(int *changed)
{
	if (!net) {
		if (changed)
			*changed = 0;
		return "";
	}
	return ns_picture(changed);
}

/* a station's new title: to the log, the rigs' console, the bar */
static void net_titles(void)
{
	int changed;
	const char *t;
	if (!net)
		return;
	t = ns_title(&changed);
	if (changed) {
		char l[200];
		elog("the station's title: %s", t);
		snprintf(l, sizeof(l), "EPLAY title: %s\n", t);
		nf_debug(l);
		play_note_new = 1;	/* (the bar and info line again) */
	}
}

/* a station's queue topped up from what has come, and its titles (sart.c's
   waits: a picture fetched while the station plays); never inside
   play_step */
void play_feed(void)
{
	if (state == PS_PLAYING && net && !src_done) {
		fill(ms_now(), 5, 0);
		net_titles();
	}
}

const char *play_net_title(void)
{
	return net ? ns_title_peek() : "";
}

long play_read_at(long at, void *buf, long n)
{
	long here, r;
	if (fh < 0)
		return -1;
	here = Fseek(0, fh, 1);		/* (the queue's reads go on from here) */
	if (Fseek(at, fh, 0) != at) {
		Fseek(here, fh, 0);
		return -1;
	}
	r = Fread(fh, n, buf);
	Fseek(here, fh, 0);
	return r;
}

long play_ms(void)
{
	long f;
	if (paused)
		return pause_ms;
	if (vgm)
		return vp_ms();
	if (mid)
		return mp_ms();
	if (dsp) {			/* (the file's samples: at its rate, resampled or not) */
		long fr, late, wmin, wavg;
		if (!s_started)
			return base_ms;		/* (the counts are the last stream's until this one's start) */
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		fr -= fr_base;		/* (a file followed on: its own frames) */
		f = fr > 1 ? (fr - 1) * s_spf : 0;
		return base_ms + (rate ? (f / rate) * 1000 + (f % rate) * 1000 / rate : 0);
	}
	f = snd_played() - pcm_base - pcm_sil;
	return base_ms + (rate ? (f / rate) * 1000 + (f % rate) * 1000 / rate : 0);
}

/* the tick's share of the 68030, % */
long play_tick_share(void)
{
	unsigned long all = t_t0 ? t_last - t_t0 : 0;
	return all ? (long)(t_busy * 100 / all) : 0;
}

/* the Load window's figures (play_load): each call's over the time
   since the last */
static unsigned long ld_at, ld_tb, ld_tl, ld_fl;
static long ld_vu;			/* (a VGM: its tick's us at the last look) */
#ifndef EPLAY_ST
static unsigned long ld_dt, ld_vt;
static long ld_dw, ld_df, ld_gb, ld_vs;
#endif
static int ld_was;			/* what played at the last look */

void play_load_watch(int on)
{
	ld_on = on;
	ld_at = 0;
}

/* the DSP's spare time while it decodes or resamples: the SSI's words
   played while it waited (w, a frame's count short by half a step: in
   32s, rounded down), over those played in t 200 Hz ticks (2 a frame at
   out_rate): its idle share, % */
#ifndef EPLAY_ST
static long ld_idle(long w, long f, unsigned long t)
{
	long words = (long)t * (out_rate / 100);	/* (t / 200 s x out_rate x 2, / 100) */
	w += f * 16;
	return words > 0 ? w * 100 / words : 0;	/* (w some 10^5 a second: x 100 fits) */
}
#endif

void play_load(PLAYLOAD *l)
{
	unsigned long now = tos_hz200(), tb = t_busy, tl = t_last, dt = now - ld_at;
	int what = state == PS_PLAYING ? 1 + dsp + 2 * gsd : 0;
	l->cpu = l->dsp = -1;
	l->dsp_what = "";
	l->voices = l->of = 0;
	l->lead_ms = l->lead_most = -1;
	if (state != PS_PLAYING || paused) {
		ld_at = 0;
		return;
	}
	/* the music ready: the queue (a file, an MP3 on the DSP, one made on
	   the CPU), the synth on the DSP's records made ahead; none for a
	   VGM on the YM2149 or MIDI to the port (nothing kept ahead) */
#ifndef EPLAY_ST
	if (gsd) {
		l->lead_most = mp_dsp_ahead_most();
		l->lead_ms = mp_dsp_ahead();
	} else
#endif
	if (!vgm && !mid) {
		l->lead_ms = q_lead_ms();
		l->lead_most = q_ms(q_size);
	}
	if (!ld_at || what != ld_was || dt < 40) {
		if (!ld_at || what != ld_was) {	/* (a new look: figures from the next) */
			ld_at = now;
			ld_tb = tb;
			ld_tl = tl;
			ld_fl = ld_fill;
			ld_vu = vgm ? vp_tick_us() : 0;
			ld_was = what;
#ifndef EPLAY_ST
			if (dsp)
				dspmp3_load_counts(&ld_dw, &ld_df, &ld_dt);
			ld_gb = gsd ? dspgms_busy() : -1;
			if (vgm && vp_on_dsp()) {
				long r;
				ld_vs = vp_dsp_spare(&ld_vt, &r);
			}
#endif
		}
		return;
	}
	/* the processor: the tick's share (its own clock) and GEM's turns
	   filling the queue or making the synth's records */
	l->cpu = (int)((tl > ld_tl && tb >= ld_tb && ld_tl ? (long)((tb - ld_tb) * 100 / (tl - ld_tl)) : 0) +
		       (long)((ld_fill - ld_fl) * 100 / dt));
	if (vgm) {
		/* (its tick is its own: its time, us, over dt x 5,000) */
		long u = vp_tick_us();
		l->cpu = (int)((u - ld_vu) / ((long)dt * 50));
		ld_vu = u;
	}
	if (l->cpu > 100)
		l->cpu = 100;
	ld_at = now;
	ld_tb = tb;
	ld_tl = tl;
	ld_fl = ld_fill;
#ifndef EPLAY_ST
	if (dsp) {
		long w, f;
		unsigned long at;
		dspmp3_load_counts(&w, &f, &at);
		if (f > ld_df && at != ld_dt) {
			long idle = ld_idle(w - ld_dw, f - ld_df, at - ld_dt);
			l->dsp = idle >= 100 ? 0 : (int)(100 - idle);
			ld_dw = w;
			ld_df = f;
			ld_dt = at;
		} else
			l->dsp = 100;	/* (no frame in a second: it's behind) */
		l->dsp_what = kind ? "resampler" : "MP3 decoder";
	} else if (gsd) {
		long b = dspgms_busy();
		if (b >= 0 && ld_gb >= 0 && out_rate > 0) {
			/* (its transmit's words while it made blocks, 21 bits
			   running on; 4 a frame) */
			long d = (b - ld_gb) & 0x1fffffL;
			long words = (long)dt * (out_rate / 50);	/* (dt / 200 s x rate x 4) */
			l->dsp = words > 0 ? (int)(d * 100 / words) : 0;
			if (l->dsp > 100)
				l->dsp = 100;
		}
		ld_gb = b;
		l->dsp_what = "synth";
		l->voices = mp_dsp_most_now();
		l->of = gsd_cap;
	} else if (vgm && vp_on_dsp()) {
		/* (its STATUS every 100 ms: the spare time over the words played
		   between two of them, 2 a sample at the SSI's rate) */
		unsigned long at;
		long r, sp = vp_dsp_spare(&at, &r);
		if (at && ld_vt && at != ld_vt && r > 0) {
			long words = (long)(at - ld_vt) * (r / 100);	/* ((at - ld_vt) / 200 s x r x 2) */
			long idle = words > 0 ? (sp - ld_vs) * 100 / words : 0;
			l->dsp = idle >= 100 ? 0 : idle < 0 ? 100 : (int)(100 - idle);
		}
		if (at != ld_vt) {
			ld_vs = sp;
			ld_vt = at;
		}
		l->dsp_what = "VGM chips";
	} else
		l->dsp = 0;
#endif
}

#ifndef EPLAY_ST
/* (the synth on the DSP's budget, GSD_SHED: its look from here) */
static void gsd_budget_start(void)
{
	gw_at = tos_hz200();
	gw_tb = t_busy;
	gw_tl = t_last;
	gw_gb = gsd_busy;
	gw_left = mp_dsp_left();
	gw_under = snd_underruns;
	gw_pc = 0;
	gw_calm = 0;
	gsd_excused = 0;
	gsd_sheds = 0;
	gsd_cap = mp_dsp_most_now();
}

/* its look each half second: fewer voices, or one more */
static void gsd_budget(void)
{
	unsigned long now = tos_hz200(), tb = t_busy, tl = t_last, left;
	long under;
	int most = mp_dsp_most_now();
	if (now - gw_at < 100)
		return;
	gw_pc = (tl > gw_tl && tb >= gw_tb && gw_tl ? (long)((tb - gw_tb) * 100 / (tl - gw_tl)) : 0) +
		(long)((gsd_busy - gw_gb) * 100 / (now - gw_at));
	under = snd_underruns - gw_under;
	left = mp_dsp_left() - gw_left;
	if ((gw_pc > GSD_SHED || under > 0 || left > 0) && most > GSD_FLOOR) {
		int n = most - (gw_pc > GSD_SHED + 15 || under > 0 ? 4 : 2);
		if (n < GSD_FLOOR)
			n = GSD_FLOOR;
		mp_dsp_most(n);
		gsd_excused += under;
		gsd_sheds++;
		gw_calm = 0;
		elog("the synth on the DSP: the 68030 busy %ld%% with it, %ld underruns, %lu voices left out of its "
		     "blocks in half a second: %d voices at most from %ld ms", gw_pc, under, left, n, play_ms());
	} else if (gw_pc < GSD_EASE && !under && !left) {
		if (++gw_calm >= 8 && most < gsd_cap) {
			mp_dsp_most(most + 1);
			gw_calm = 0;
		}
	} else
		gw_calm = 0;
	gw_at = now;
	gw_tb = tb;
	gw_tl = tl;
	gw_gb = gsd_busy;
	gw_left += left;
	gw_under += under;
}
#endif

long play_push_share(void)
{
	unsigned long all = t_t0 ? t_last - t_t0 : 0;
	return all ? (long)(t_push * 100 / all) : 0;
}

long play_parse_share(void)
{
	unsigned long all = t_t0 ? t_last - t_t0 : 0;
	return all ? (long)(t_parse * 100 / all) : 0;
}

/* frames at this rate as ms (-1 stays -1) */
static long f_ms(long f)
{
	return f < 0 || !rate ? -1 : (f / rate) * 1000 + (f % rate) * 1000 / rate;
}

/* MP3 frames (or the DMA's frames) as ms, for the log (-1 stays -1) */
static long fr_ms(long f)
{
	return f < 0 ? -1 : f_ms(dsp ? f * s_spf : f);
}

/* the stream's events, for the log: the tick's longest gap (what held
   interrupts off), the first late granule and broken packet, the rate
   the frames came at (the clock the DSP played on), the matrix if
   another program changed it */
const char *play_stream_note(void)
{
	static char b[400];	/* (about 300 at most) */
	long g = (long)(t_gap / 192 * 5000UL + t_gap % 192 * 5000UL / 192);	/* (us; no overflow) */
	int n = snprintf(b, sizeof(b), "the tick's longest gap %ld.%ld ms, at %ld ms", g / 1000, g % 1000 / 100,
			 fr_ms(t_gap_at));
	if (dsp) {
		long la, ra, fps = dspmp3_stream_fps1000();
		dspmp3_stream_firsts(&la, &ra);
		if (la >= 0)
			n += snprintf(b + n, sizeof(b) - n, "; the first granule late at %ld ms", fr_ms(la));
		if (ra >= 0)
			n += snprintf(b + n, sizeof(b) - n, "; the first packet broken at %ld ms", fr_ms(ra));
		if (fps)
			n += snprintf(b + n, sizeof(b) - n, "; the file's samples came at %ld Hz", fps * s_spf / 1000);
		if (dspmp3_stream_aligns() >= 0)	/* (Output DSP's clicks: 16 Nov 2026) */
			n += snprintf(b + n, sizeof(b) - n, "; left and right put back in step %ld times",
				      dspmp3_stream_aligns());
		if (dspmp3_stream_slots() >= 0)
			n += snprintf(b + n, sizeof(b) - n, "; the DSP port's frame: %d slots (EPlay fills 2), "
				      "%ld polls in 256", dspmp3_stream_slots(), dspmp3_stream_polls());
		if (m_changed_at >= 0)
			snprintf(b + n, sizeof(b) - n, "; the matrix changed by %ld ms: $%04X $%04X $%04X $%04X",
				 fr_ms(m_changed_at), m_now[0], m_now[1], m_now[2], m_now[3]);
		else
			snprintf(b + n, sizeof(b) - n, "; the matrix as EPlay set it");
	}
	return b;
}

/* bytes a second the music takes, as it comes: an MP3 decoded on the CPU
   is an MP3's bit rate, not the sound it makes (a FireBee's log, 6 Dec
   2026) */
static long need_bps(void)
{
	int coded = !kind || (cmp_mp3()
#if defined(EPLAY_FB) || defined(SND_XB_ON)
			      && !cmp_wav
#endif
			      );
	return !coded ? (dsp ? rate : out_rate) * fmt.bytes : bitrate * 125;
}

/* got bytes in ms against what the music takes then, in per cent (-1:
   not known); by 16 bytes and tenths of a second, so that an hour's WAV
   doesn't pass 2^32 */
static long nw_pct(unsigned long got, unsigned long ms)
{
	unsigned long e = (unsigned long)need_bps() / 16 * (ms / 100) / 10;
	return e ? (long)(got / 16 * 100 / e) : -1;
}

/* a station's watch, each turn once a second has played (play_step):
   every 20 s a line (what came in that time and since the start against
   what the music takes, the queue's lead and its least, its dry
   stretches, the underruns and the DSP's late granules), a line as the queue runs dry and
   one as it holds music again; each with its NatFeats line for the rigs.
   (Its log written once in 20 s: the disk's time is the queue's, which
   holds seconds) */
#define NW_EVERY 20000UL

/* the queue dry: the computer or the station, on the info line (alone, as
   the FDI's "no signal"), once a station; the Gateway suggested only when
   it isn't the way already */
static void net_why(void)
{
	int cpu;
	if (nw_said || nw_fills < 8)
		return;
	cpu = nw_empty * 4 < nw_fills;	/* (fewer than a quarter of the fills read all there was) */
	elog("the station's queue dry: %ld of %ld fills read all there was: %s", nw_empty, nw_fills,
	     cpu ? "the computer doesn't keep up" : "the station sends too slowly");
	if (cpu)
		snprintf(play_out, sizeof(play_out), "%s", settings_gateway() ?
			 "This computer can't keep up with this station." :
			 "This computer can't keep up: try the Gateway.");
	else
		snprintf(play_out, sizeof(play_out), "The station is sending too slowly.");
	play_nosig = 1;
	play_note_new = 1;
	nw_said = 1;
}

static void net_watch(long lead)
{
	unsigned long now = ms_now();
	char l[100];
	if (!nw_t0) {
		if (!rd_bytes)
			return;
		nw_t0 = nw_last = now;
		nw_bytes = rd_bytes;
	}
	if (nw_least < 0 || lead < nw_least)
		nw_least = lead;
	if (!nw_dry_t && lead < 200) {
		nw_dry_t = now ? now : 1;
		nw_dry++;
		elog("the station's queue ran dry at %ld ms played: %ld KB come in %lu s, %ld%% of what the music "
		     "takes", play_ms(), rd_bytes / 1024, (now - nw_t0) / 1000, nw_pct((unsigned long)rd_bytes, now - nw_t0));
		snprintf(l, sizeof(l), "EPLAY net dry at %ld\n", play_ms());
		nf_debug(l);
		net_why();
	} else if (nw_dry_t && lead >= 1000) {
		elog("the station's queue %ld ms ahead again, after %lu ms", lead, now - nw_dry_t);
		snprintf(l, sizeof(l), "EPLAY net again after %lu\n", now - nw_dry_t);
		nf_debug(l);
		nw_dry_t = 0;
		nw_fills = nw_empty = 0;
	}
	if (now - nw_last >= NW_EVERY) {
		long w = nw_pct((unsigned long)(rd_bytes - nw_bytes), now - nw_last),
		     a = nw_pct((unsigned long)rd_bytes, now - nw_t0), fr = 0, late = 0, wmin, wavg;
		if (dsp)
			dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		elog("the station, %lu s in: %ld KB in the last %lu s, %ld%% of what the music takes (%ld%% since it "
		     "began); the queue %ld ms ahead, its least %ld ms; dry %ld times; %ld underruns, %ld granules late",
		     (now - nw_t0) / 1000, (rd_bytes - nw_bytes) / 1024, (now - nw_last) / 1000, w, a, lead, nw_least,
		     nw_dry, (long)snd_underruns, late);
		snprintf(l, sizeof(l), "EPLAY net %ld%% all %ld%% lead %ld least %ld dry %ld\n", w, a, lead, nw_least, nw_dry);
		nf_debug(l);
		nw_last = now;
		nw_bytes = rd_bytes;
		nw_least = -1;
	}
}

const char *play_disk_note(void)
{
	static char b[220];
	long need = need_bps() / 1024;
	char sp[24];
	if (net && nw_t0) {
		unsigned long t = ms_now() - nw_t0;
		snprintf(b, sizeof(b), "%ld KB come in %lu s (%ld KB/s, %ld%% of the music's %ld KB/s); the queue's least "
			 "lead %ld ms; dry %ld times", rd_bytes / 1024, t / 1000,
			 t >= 1000 ? rd_bytes / 1024 * 10 / (long)(t / 100) : 0, nw_pct((unsigned long)rd_bytes, t), need,
			 q_least, nw_dry);
		return b;
	}
	if (rd_ms > 0)
		snprintf(sp, sizeof(sp), "%ld KB/s", rd_bytes / rd_ms * 1000 / 1024);
	else
		snprintf(sp, sizeof(sp), "too fast to time");	/* (the 200 Hz clock's 5 ms) */
	snprintf(b, sizeof(b), "%ld KB read in %ld ms of reads (%s; the music takes %ld KB/s); the queue's least "
		 "lead %ld ms; %ld pieces read past a turn's time", rd_bytes / 1024, rd_ms, sp, need, q_least, rd_forced);
	return b;
}

void play_log_stop(void)
{
	if (state == PS_PLAYING) {
		elog("stopped at %ld ms; %ld underruns (%s)", play_ms(), snd_underruns, play_keep_up());
		elog("the stream: %s", play_stream_note());
		elog("%s: %s", net ? "the network" : "the disk", play_disk_note());
		cpu_share_note();
	}
}

/* the sound made on the CPU, in ms: by whole seconds first (cmp_snd times
   1000 passed 2^32 after some 90 s at 48 kHz: a FireBee tester's log said
   8839 % for a 10-minute station, about 47 % in truth) */
static long cmp_snd_ms(void)
{
	unsigned long hz = (unsigned long)cmp_hz;
	return hz ? (long)(cmp_snd / hz * 1000UL + cmp_snd % hz * 1000UL / hz) : 0;
}

/* how the sound kept up, for the log: the first gap and the least lead */
const char *play_keep_up(void)
{
	static char b[260];
	if (cmp && cmp_vgm && cmp_hz > 0) {
		/* (the chips made on the CPU, ahead: its share of the time, as
		   an MP3's is, the measure for the 68060 and 68080 work, #100) */
		long snd_ms = cmp_snd_ms();
		snprintf(b, sizeof(b), "%s; the %s making the chips %ld%% of the time (%lu ms for %ld ms of sound)",
			 snd_underruns ? "underruns" : "no underrun", cmp3_cpu(),
			 snd_ms > 0 ? (long)(cmp_busy_ms * 100UL / (unsigned long)snd_ms) : 0L, cmp_busy_ms, snd_ms);
		return b;
	}
#ifndef EPLAY_ST
	if (cmp && cmp_mid && cmp_hz > 0) {
		long snd_ms = cmp_snd_ms();
		snprintf(b, sizeof(b), "%s; the %s's synth %ld%% of the time; %s", snd_underruns ? "underruns" : "no underrun",
			 cmp3_cpu(), snd_ms > 0 ? (long)(cmp_busy_ms * 100UL / (unsigned long)snd_ms) : 0L,
			 mp_synth_log());
		return b;
	}
#endif
	if (vgm) {
		snprintf(b, sizeof(b), "its chips from the tick");
		return b;
	}
	if (mid)
		return mp_log();
	if (dsp) {
		long fr, late, wmin, wavg;
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		snprintf(b, sizeof(b), "%ld frames decoded, %ld granules late, %ld packets broken, %ld with a slot "
			 "missed; the DSP's spare time a frame, the SSI's words: least %ld, mean %ld; the tick %ld%% of the 68030 (frames made "
			 "%ld%%, sent %ld%%)", fr, late, dspmp3_stream_resyncs(), dspmp3_stream_misses(), wmin, wavg,
			 play_tick_share(), play_parse_share(), play_push_share());
		return b;
	}
#if defined(EPLAY_FB) || defined(SND_XB_ON)
	if (cmp && !cmp_vgm && !cmp_wav && cmp_hz > 0) {
#else
	if (cmp && !cmp_vgm && cmp_hz > 0) {
#endif
		long snd_ms = cmp_snd_ms();
		char u[32];
		snprintf(u, sizeof(u), snd_underruns ? "the first at %ld ms" : "no underrun", f_ms(snd_first_under));
		snprintf(b, sizeof(b), "%s; the %s decoding and resampling %ld%% of the time (%lu ms for %ld ms of "
			 "sound, %s)%s", u, cmp3_cpu(),
			 snd_ms > 0 ? (long)(cmp_busy_ms * 100UL / (unsigned long)snd_ms) : 0L, cmp_busy_ms, snd_ms,
			 cmp3_what(), cmp_rs_note());
		return b;
	}
	if (snd_underruns)
		snprintf(b, sizeof(b), "the first at %ld ms; the least lead %ld ms; the tick %ld%% of the 68030",
			 f_ms(snd_first_under), f_ms(snd_least_lead), play_tick_share());
	else
		snprintf(b, sizeof(b), "the least lead %ld ms; the tick %ld%% of the 68030", f_ms(snd_least_lead),
			 play_tick_share());
	return b;
}

long play_len_ms(void)
{
	return len_ms;
}

void play_net_song(long ms, long at, int (*url)(long at_ms, char *u, int n, char *err, int en))
{
	if (net) {
		net_song = 1;
		len_ms = net_len = ms;
		net_lib = 1;
		base_ms = at;		/* (the server sends it from there: the time shown counts on) */
		net_url = url;
		if (!net_whole && at == 0 && !ns_from())
			net_whole = ns_total();	/* (the first answer's: the whole file's bytes, -1 not said) */
	}
}

/* a library's song whose first answer said its length: the original file
   (Jellyfin's universal audio sends a song it makes anew with none), its
   places asked by their bytes at once, not by their time first */
void play_net_by_bytes(void)
{
	if (net && net_whole > 0)
		net_bytes = 1;
}

int play_net_seekable(void)
{
	return net_url != 0 && net_len > 0;
}

/* the song's address for ms: by the server's own place (its time), or, net_bytes,
   its address from the start with the place's bytes asked (Range), at the
   file's bytes a second */
static int net_bytes_url(int (*f)(long, char *, int, char *, int), long ms, char *u, int un, char *err, int n)
{
	long r, at;
	if (!net_bytes)
		return f(ms, u, un, err, n);
	if (!f(0, u, un, err, n))
		return 0;
	r = net_len >= 1000 ? net_whole / (net_len / 1000) : 0;
	at = r * (ms / 1000) + r * (ms % 1000) / 1000;
	ns_range(at < net_whole ? at : 0);
	return 1;
}

/* a library's song from ms: its address asked again and opened (the server
   sends it from that place), as a seek or Play after Pause; the address,
   which holds the key, not left about */
static int net_reopen(long ms, char *err, int n)
{
	static char u[sizeof(cur_path)];
	int (*f)(long, char *, int, char *, int) = net_url;
	long len = net_len;
	int ok;
	if (ms >= len)
		ms = len - 1;
	if (!net_bytes_url(f, ms, u, (int)sizeof(u), err, n))
		return 0;
	net_reopening = 1;
	ok = play_open(u, err, n);
	net_reopening = 0;
	memset(u, 0, sizeof(u));
	if (ok && ms > 0 && !net_bytes && !ns_from() && !ns_range_refused() && net_whole > 0 &&
	    ns_total() == net_whole) {
		/* (the place asked by its time, the whole file sent: asked again
		   by the place's bytes, and so from now for this song; not when
		   its bytes were what was asked, as an episode's are) */
		elog("the server sent the whole, not from %ld ms: asked by its bytes", ms);
		net_bytes = 1;
		if (!net_bytes_url(f, ms, u, (int)sizeof(u), err, n))
			return 0;
		net_reopening = 1;
		ok = play_open(u, err, n);
		net_reopening = 0;
		memset(u, 0, sizeof(u));
	}
	if (ok && ns_range_refused()) {
		/* (an episode's server that sends only the whole: from its
		   start, and no place to go to in it from now) */
		elog("the server sent the whole, not from %ld ms: played from the start", ms);
		ms = 0;
		f = 0;
	}
	if (ok)
		play_net_song(len, ms, f);
	return ok;
}

/* CRASHAT=-ms (the rigs'): a routine of EPlay's on the VBL queue, off it
   again, then an illegal instruction at interrupt time (common's crash.c
   since 16 Nov 2026 lands none there: TOS's bombs, no file written) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"	/* (system variables' fixed addresses) */
static void (**crash_slot)(void);
static void crash_vbl(void)
{
	*crash_slot = 0;
	__asm__ volatile("illegal");
}

static long crash_vbl_on(void)
{
	short n = *(volatile short *)0x454L, i;		/* nvbls */
	void (**q)(void) = *(void (***)(void))0x456L;	/* _vblqueue */
	for (i = 0; i < n; i++)
		if (!q[i]) {
			crash_slot = &q[i];
			q[i] = crash_vbl;
			break;
		}
	return 0;
}
#pragma GCC diagnostic pop

#ifndef EPLAY_ST
/* a station's DSP that stopped answering: its program loaded again, the
   DSP kept locked, the connection and the queue kept, the stream taken
   up from the queue's next frame (the frames the DSP held, a few hundred
   ms, passed over). A reconnect was two TLS handshakes on Direct, 9.5 to
   11.5 s of silence, a fault reported 7 Dec 2026. 1 when done */
static int dsp_again(void)
{
	long at;
	if (!dsp || xs || kind || cmp || gsd || state != PS_PLAYING || !net || net_url || net_lib)
		return 0;
	at = play_ms();
	feed_off();		/* the tick and the DSP's interrupt stopped, as play_stop */
	hostirq_off();
	dspmp3_again();
	base_ms = at;
	t_end = t_dsp = t_failed = 0;
	t_frames = 0;
	s_started = s_end = 0;
	s_spf = 1152;
	fr_sent = 0;
	fr_base = 0;
	pk_n = 0;
	t_t0 = t_last = 0;
	t_gap = 0;
	t_gap_at = -1;
	state = PS_IDLE;
	play_start();		/* (loading 2: the tick resets and loads the DSP) */
	return 1;
}

#endif
int play_step(int ms)
{
	unsigned long t0 = ms_now();
	long sec;
	if (state != PS_PLAYING)
		return 0;
#if defined(EPLAY_FB) || defined(SND_XB_ON)
	if (SND_XB) {
		/* (Buffptr here, never in the tick; then the tick itself: no
		   interrupt with the XBIOS's sound alone, feedfb.c) */
		snd_poll();
		feed_poll();
	}
#endif
	if (mid) {
		/* (its records ahead of the music; little in a busy turn or one
		   that draws the time, as a VGZ's pieces) */
		mp_step(play_busy_turn || play_ms() / 1000 != last_sec ? 2 : ms > 20 ? ms : 10);
		if (mp_ended()) {
			nf_debug("EPLAY ended: 0 underruns\n");	/* (the rigs) */
			elog("played to the end: %ld ms, a MIDI file (%s)", play_ms(), mp_log());
			play_stop();
			elog_save();
			return 1;
		}
		sec = play_ms() / 1000;
		if (sec != last_sec) {
			last_sec = sec;
			return 1;
		}
		return 0;
	}
	if (vgm) {
		/* a big VGZ unpacking as it plays: a piece each turn; its GD3 once
		   it is all there */
		/* (a turn's 10 ms at least: some 30 KB on a 32 MHz Falcon; none
		   in a turn that draws the time, its 25 ms on a stock Falcon,
		   as none in a busy turn: the two in one turn were 35 ms of
		   GEM's, 26 Nov 2026) */
		int draws = play_ms() / 1000 != last_sec;
		int st = vp_step(play_busy_turn || draws ? -1 : ms > 20 ? ms : 10);
		if (st == 2) {
			vp_tags(&play_tags);
			play_tags_late = 1;	/* (main.c: the list's row again) */
			return 1;
		}
		if (vp_lower()) {
			/* (the DSP behind, or the OPL3's second bank keyed: opened
			   again from here, a moment's break, as an MP3's Normal) */
			char err[160];
			if (!play_seek(play_ms(), err, sizeof(err)))
				elog("%s", err);
			play_via = vp_via();
			play_note_new = 1;
			return 1;
		}
		if (vp_ended()) {
			nf_debug("EPLAY ended: 0 underruns\n");	/* (the rigs) */
			elog("played to the end: %ld ms, a VGM (its chips from the tick)", play_ms());
			play_stop();
			elog_save();
			return 1;
		}
		sec = play_ms() / 1000;
		if (sec != last_sec) {
			last_sec = sec;
			return 1;
		}
		return 0;
	}
	if (dsp && !loading && !s_started && !t_failed) {
		if (xs)
			s_spf = 576;	/* (the DSP's packets, for play_ms) */
		Supexec(start_stream);	/* loaded: the stream, fed by the tick */
		s_started = 1;
		if (settings_stallat() < 0) {
			static int done;	/* (the rigs' STALLAT=-1: once) */
			if (!done) {
				done = 1;
				dspmp3_start_fail_test();
				t_failed = 1;
			}
		}
	}
	if (xs && s_started && !snd_playing() && (snd_written() >= out_rate / 8 || s_end))
		snd_play();		/* (the DSP listening: its first frames not lost) */
	if (dsp && s_started && settings_stallat() > 0 && play_ms() >= settings_stallat()) {
		static int done;
		if (!done) {
			done = 1;
			dspmp3_stall_test();
		}
	}
	/* (a station's queue under 2 KB, less than an MP3's largest frame: the
	   DSP may be waiting for EPlay, not stopped) */
	if (dsp && s_started && dspmp3_stream_stalled(tos_hz200(), net && !src_done && q_w - q_r < 2048))
		t_failed = 1;
	if (settings_crashat() > 0 && play_ms() >= settings_crashat())
		__asm__ volatile("illegal");	/* (the rigs': a crash while playing, the locks given back by term.c) */
	if (settings_crashat() < 0 && play_ms() >= -settings_crashat()) {
		/* (the rigs': a crash at interrupt time, from a VBL routine in
		   EPlay's code: TOS's bombs, nothing written, term.c on Pterm) */
		static int done;
		if (!done) {
			done = 1;
			Supexec(crash_vbl_on);
		}
	}
	if (t_failed) {
		int what, hisr;
		long at, of;
		dspmp3_fail_info(&what, &at, &of, &hisr);
		if (what == 4)
			elog("the DSP stopped answering while it played: no frame for 2 s after its frame %ld (host "
			     "status $%02X), %ld frames sent; %ld ms played", at, hisr, t_frames, play_ms());
		else
			elog("the DSP stopped answering %s word %ld of %ld (host status $%02X), frame %ld; %ld ms "
			     "played, %ld underruns", what == 1 ? "sending" : what == 2 ? "reading" : "loading", at, of,
			     hisr, t_frames, play_ms(), snd_underruns);
		elog("the sound: %s", play_keep_up());
		elog("the stream: %s", play_stream_note());
		/* (and a DSP that stopped answering as its stream started, no
		   frame yet: a fault reported 17 Nov 2026, a DFB1 under load through
		   the Gateway, the DSP taking no word of its program: started again
		   the same way, its program loaded afresh) */
		if (what == 4 || (what == 3 && t_frames == 0)) {
			char note[160];
			static unsigned long last_again;
			unsigned long now = tos_hz200();
			if (what == 4) {
				dspmp3_stall_note(note, sizeof(note));
				elog("the stream then: %s", note);
				elog("the picture's job then: %s", art_state());
			}
			/* (14 Nov 2026: a station through the FDI stalled twice
			   in 5 minutes, the DSP waiting, its packets all taken) once in
			   20 s, from where it was: a file at its place, a station
			   connected again; the FDI's clock measured again first (a
			   clock gone, the Falcon's), its figures in the log */
			if (!last_again || now - last_again > 20UL * 200) {
				char err[160];
				long at = play_ms();
				last_again = now;
				if (s_ext)
					snd_ext_rate = 0;
				elog("the DSP stalled: started again from %ld ms%s", at,
				     s_ext ? ", the external clock measured again" : "");
				t_failed = 0;
#ifndef EPLAY_ST
				if (dsp_again()) {
					elog("the DSP's program loaded again; the station's connection and queue kept");
					elog_save();
					play_note_new = 1;
					return 1;
				}
#endif
				if (play_seek(at, err, sizeof(err))) {
					elog_save();
					play_note_new = 1;
					return 1;
				}
				elog("%s", err);
			}
		}

		play_stop();
		elog_save();
		snprintf(play_out, sizeof(play_out), "The DSP stopped answering.");
		return 1;
	}
#ifndef EPLAY_ST
	net_rate();
#endif
	fill(t0, ms, !src_done && q_lead_ms() < 3000);
#ifndef EPLAY_ST
	if (gsd) {	/* (the DSP watched the whole play; its speed judged until gsd_judged is 2) */
		/* the 68030's share of the synth on the DSP, measured as it plays:
		   the tick writing its blocks and the turns making its records,
		   over its first GSD_JUDGE_MS; and its underruns (records not made
		   in time) over its first 30 s. Kept, or the port from here */
		long in = play_ms() - base_ms;
		unsigned long all = tos_hz200() - gsd_from;
		long pc = play_tick_share() + (all ? (long)(gsd_busy * 100 / all) : 0), late = dspgms_late();
		int step = dspgms_step();
		long skip = dspgms_skipped_since(), quiet = dspgms_quiet_ms();	/* (not those before its first block) */
		const char *fault = 0;
		int slow;
		/* first the DSP itself (29 Nov 2026: on a real Falcon it sent
		   nothing after PLAY, or its input came out of step, and the
		   68030's share, busy finding blocks, was taken for its speed):
		   where it stopped, in the log; the port for this play alone */
		if (quiet >= GSD_QUIET)
			fault = step == 0 ? "sent nothing after PLAY" :
				step == 1 ? "set its sound output going but no frame came (its SSI's clock)" :
				step == 2 ? "stopped waiting for its first block" : "stopped answering";
		else if (!gsd_judged && in >= GSD_JUDGE_MS && step < 3)
			fault = step == 1 ? "has had no frame on its sound output (its SSI's clock)" :
				"has had no block from the DMA";
		else if (tos_hz200() - gsd_skip_at >= 200) {
			if (skip - gsd_skip_mark >= GSD_SKIP && play_ms() + 2000 < len_ms)
				fault = "passed over too many words finding its blocks (its input out of step)";
			gsd_skip_mark = skip;
			gsd_skip_at = tos_hz200();
		}
		if (fault) {
			char err[160];
			long at = play_ms(), moves;
			int ring, ssisr;
			elog("the synth on the DSP %s: step %d, %ld words passed over (and %ld before its first block), "
			     "%ld blocks late, %ld ms since its last word, %ld ms played; the port from %ld ms for this play",
			     fault, step, skip, dspgms_skipped_lead(), late, quiet, in, at);
			dspgms_waiting(&ring, &moves, &ssisr);
			/* (where it waited for its first block: whether the DMA's
			   words reached its receive, and the SSI's flags then:
			   bit 7 receive full, 6 transmit empty, 5 receive overrun,
			   4 transmit underrun, 3 and 2 the frame syncs) */
			elog("the synth on the DSP, as it waited for its first block: the receive at %d in its ring, "
			     "moved %ld times; the SSI's status $%02X%s%s; the DMA played to %ld frames", ring, moves, ssisr,
			     ssisr & 0x20 ? " (receive overruns)" : "", ssisr & 0x10 ? " (transmit underruns)" : "",
			     snd_played());
			gsd_judged = 2;
			gsd_fault = 1;
			if (play_seek(at, err, sizeof(err))) {
				elog_save();
				play_note_new = 1;
				return 1;
			}
			elog("%s", err);
			gsd_fault = 0;
		}
		/* (fewer voices first: only at the floor its share and its
		   underruns judge it, those of a half second not yet looked at
		   excused above it) */
		gsd_budget();
		{
			int most = mp_dsp_most_now();
			long under = snd_underruns - gsd_excused - (most > GSD_FLOOR ? snd_underruns - gw_under : 0);
			long busy = settings_gsdbusy(GSD_BUSY);
			if (pc > busy && gw_pc <= busy)
				pc = gw_pc;	/* (as it is now, with fewer voices) */
			slow = under >= GSD_UNDER || late >= GSD_LATE ||
			       (!gsd_judged && in >= GSD_JUDGE_MS && pc > busy && most <= GSD_FLOOR);
			if (!slow && !gsd_judged && in >= GSD_JUDGE_MS && pc > busy)
				pc = -1;	/* (fewer voices still coming down: judged later) */
		}
		if (gsd_judged < 2 && slow) {
			char err[160];
			long at = play_ms();
			elog("the synth on the DSP: the 68030 busy %ld%% with it over %ld ms, %ld underruns, %ld blocks late "
			     "on the DSP: too slow; the port from %ld ms (remembered in EPLAY.INF for this version)", pc, in,
			     (long)snd_underruns, late, at);
			gsd_judged = 2;
			gsd_too_slow = 1;
			settings_set_gsd_slow();
			if (play_seek(at, err, sizeof(err))) {
				elog_save();
				play_note_new = 1;
				return 1;
			}
			elog("%s", err);
		} else if (!gsd_judged && in >= GSD_JUDGE_MS && pc >= 0) {
			gsd_judged = 1;
			elog("the synth on the DSP: the 68030 busy %ld%% with it over %ld ms, %ld underruns, %ld blocks late "
			     "on the DSP, %ld words passed over (and %ld before its first block): kept", pc, in,
			     (long)snd_underruns, late, skip, dspgms_skipped_lead());
		} else if (gsd_judged == 1 && in >= 30000L)
			gsd_judged = 2;		/* (no underrun in its first 30 s: kept for good) */
	}
#endif
	net_titles();
	chain_check();
	if (net && net_song && play_net_lost && !src_done) {
		/* (a library's song: the server closes at its end; what the
		   queue holds plays, then the next) */
		elog("the song's stream ended after %ld ms played", play_ms());
		play_net_lost = 0;
		src_done = 1;
	}
	if (net && play_net_lost && !src_done) {
		/* the station's connection ended: again, every 2 s at most and
		   five times, while the queue plays on from memory (the music
		   doesn't wait for it); the new connection's audio follows on
		   in the queue (the tick finds its first frame by itself) */
		static unsigned long last_try;
		static int tries;
		if (play_net_lost == 1) {
			elog("the station's connection ended after %ld ms played; connecting again", play_ms());
			play_net_lost = 2;
			tries = 0;
			last_try = ms_now() - 2000;
		}
		if (ms_now() - last_try >= 2000) {
			char err[160];
			int ok;
			last_try = ms_now();
			conn_stop = 0;
			busy_bee(1);		/* (Esc or Undo gives it up: the music
						   plays on from memory meanwhile) */
			ok = ns_reopen(err, sizeof(err));
			busy_bee(0);
			if (ok) {
				elog("connected again (try %d)", tries + 1);
				play_net_lost = 0;
			} else if (conn_stop || ++tries >= 5) {
				elog(conn_stop ? "connecting again stopped" : "not connected again after 5 tries: %s", err);
				conn_stop = 0;
				src_done = 1;	/* (what the queue holds plays, then the end) */
				snprintf(play_out, sizeof(play_out), "The station's connection ended.");
			}
		}
	}
	/* the TT's or STE's DMA past what was written, a second into this play:
	   the CPU (or the disk) behind, so the next lower rate from here, for
	   this track (14 Nov 2026), half the CPU's work a frame; a moment's
	   break, as an MP3's Normal. Not a station: it can't be opened again
	   where it was */
	if (snd_dma8 && kind && !net && !t_end && snd_underruns >= settings_dma8low() && play_ms() - base_ms > 1000 &&
	    out_rate > 12517) {
		char err[160];
		long at = play_ms(), next = out_rate > 25033 ? 25033 : out_rate > 12517 ? 12517 : 6258;
		elog("the 68%s0 behind at %ld Hz (%ld underruns): %ld Hz from %ld ms, for this track",
		     snd_dma8_interp ? "03" : "00", out_rate, snd_underruns, next, at);
		snd_dma8_max = next;
		if (!play_seek(at, err, sizeof(err)))
			elog("%s", err);
		play_note_new = 1;
		return 1;
	}
	/* (not a station: its frames late are the network's, not the DSP's,
	   and it can't be opened again where it was) */
	if (dsp && !kind && !net && s_started && !s_ext && !q_normal && rate > 32780 && s_sblim == 32) {
		/* High, and the DSP behind: Normal from here (a moment's break) */
		long fr, late, wmin, wavg;
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		/* (and the frames in which the SSI missed a slot: the DSP behind
		   by a sample, a click, though no granule was late: 16 Nov
		   2026, Output DSP) */
		long miss = dspmp3_stream_misses();
		if ((late >= settings_qlate() || miss >= settings_qlate()) && fr >= 8) {	/* (past the start: its first frames) */
			char err[160];
			long at = play_ms();
			q_normal = 1;
			elog("the DSP behind at 49,170 Hz (%ld granules late, %ld frames with a slot missed, by its frame "
			     "%ld): Normal from %ld ms, 32,780 Hz, up to about 15 kHz", late, miss, fr, at);
			if (!play_seek(at, err, sizeof(err)))
				elog("%s", err);
			play_note_new = 1;
			return 1;
		}
	}
	if (!src_done && play_ms() - base_ms > 1000) {
		long ahead = q_w - q_r, lead;
		lead = kind ? ahead / fmt.bytes / rate * 1000 + ahead / fmt.bytes % rate * 1000 / rate :
			      bitrate ? ahead / bitrate * 8 : 0;
		if (q_least < 0 || lead < q_least)
			q_least = lead;
		if (net)
			net_watch(lead);
	}
	if (dsp && t_end) {
		long fr, late, wmin, wavg;
		char l[60];
		dspmp3_stream_info(&fr, &late, &wmin, &wavg);
		if (xs)
			late += xs_dry;	/* (fed by the DMA: the queue's dry stretches too) */
		snprintf(l, sizeof(l), "EPLAY ended: %ld underruns\n", late);
		nf_debug(l);			/* (the rigs) */
		elog("played to the end: %ld ms, %ld frames to the DSP (%s)", play_ms(), t_frames, play_keep_up());
		elog("the stream: %s", play_stream_note());
		elog("%s: %s", net ? "the network" : "the disk", play_disk_note());
		cpu_share_note();
		if (xs && xs_dry)
			elog("the queue ran dry %ld times (the DSP waited for samples: silence)", xs_dry);
		play_stop();
		elog_save();
		return 1;
	}
	if (!dsp && !snd_playing() && (snd_written() >= out_rate / 4 || t_end))
		snd_play();
	if (t_end && t_ended_at >= 0 && snd_played() >= t_ended_at) {
		char l[60];
		snprintf(l, sizeof(l), "EPLAY ended: %ld underruns\n", snd_underruns);
		nf_debug(l);			/* (the rigs; nothing on the Atari) */
		elog("played to the end: %ld ms, %ld frames to the DSP, %ld underruns (%s)", play_ms(), t_frames,
		     snd_underruns, play_keep_up());
		elog("%s: %s", net ? "the network" : "the disk", play_disk_note());
		cpu_share_note();
		play_stop();
		elog_save();
		return 1;
	}
	sec = play_ms() / 1000;
	if (sec != last_sec) {
			last_sec = sec;
		return 1;
	}
	return 0;
}

/* how long the GEM loop may wait before the next step: the queue's
   reading needs no hurry once it holds a few seconds */
int play_wait_ms(void)
{
	long ahead;
	if (state != PS_PLAYING)
		return 500;
	if (mid)
		return SND_XB ? 0 : 100;	/* (the GEM turns are the port's tick there) */
	if (src_done || vgm)
		return 100;	/* (the synth on the DSP too: src_done) */
	ahead = q_w - q_r;		/* seconds of music, near enough */
	ahead = cmp_mp3() ? q_lead_ms() / 1000 : kind ? ahead / fmt.bytes / rate : bitrate ? ahead / (bitrate * 125) : 9;
	/* (a file read on to 12 s ahead in turns that wait for nothing, a
	   station's 4: GEM's turns read it, and the AES holds them while a
	   menu of the menu bar is down: a fault reported 27 Nov 2026. Its
	   first 2 s to 4 s ahead, as before: the start's turns no longer,
	   an STE's start with a list 1,950 to 1,970 ms otherwise) */
#ifdef EPLAY_ST
	/* (the STE's 68000: 4 s ahead, as 1.60's; reading on to 12 s cost
	   its start with a list 150 ms and its keys while it read) */
	return ahead >= 4 || q_size - (q_w - q_r) < PIECE ? 100 : 0;
#else
	return ahead >= (net || play_ms() < 2000 ? 4 : 12) || q_size - (q_w - q_r) < PIECE ? 100 : 0;
#endif
}
