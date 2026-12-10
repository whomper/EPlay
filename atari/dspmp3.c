/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dspmp3.c - the MP3 decoder on the Falcon's DSP (dspmp3.h), through the
 * host port as common's dspec.c drives it: Dsp_Lock, the DSP held in reset
 * and let go (its bootstrap then takes 512 words), then mp3.a56's own
 * commands: LOADP for its outer part, LOADX and LOADY for the tables
 * (tools/mkmp3tab.py's mp3dsp_load), RESET, then PLAY a frame at a time.
 *
 * Every word waits for the host port's flag (TXDE to send, RXDF to read):
 * never a transfer timed by the 68030's speed, which other players do and
 * an accelerated Falcon outruns. The host port is reached in supervisor
 * mode: through Supexec from GEM's side, and from the tick (an interrupt,
 * supervisor already).
 */
#include "tos.h"
#include "dsplock.h"
#include "tickcode.h"
#include "dspmp3.h"
#include "snd.h"
#include "mp3tab.h"
#include "mp3_prog.h"
#include "mp3frame.h"
#include "mp3dsp.h"
#include <stdio.h>

#pragma GCC diagnostic ignored "-Warray-bounds"	/* fixed hardware addresses */
#pragma GCC diagnostic ignored "-Wunused-const-variable"	/* mp3tab.h's model tables */

#define HZ200  (*(volatile unsigned long *)0x4baL)	/* (supervisor mode only) */
#define HISR   (*(volatile unsigned char *)0xffffa202L)
#define HTX32  (*(volatile unsigned long *)0xffffa204L)	/* 0, then the word's 3 bytes */
#define HRX16  (*(volatile short *)0xffffa206L)		/* the word's low 16 bits */

#define Dsp_Lock()	dsp_lock()	/* (dsplock.h: EPlay's own note of it, for term.c) */
#define Dsp_Unlock()	dsp_unlock()
#define Ongibit(b)	trap14_ww(30, (b))
#define Offgibit(b)	trap14_ww(29, (b))

static int locked, failed;
static int f_what, f_hisr;	/* how it failed: 1 sending, 2 reading, 3 loading; the host status */
static long f_at, f_of;		/* at which word of how many */
static long put_i, put_n;	/* the word going, of how many (the tick's packets) */
static int rst;			/* dspmp3_reset_step's: 3 done */
static int t_rst, t_cnt;	/* dspmp3_tick_reset's */
static unsigned long rst_t;

/* a word to the DSP; a second at most for its room */
static void put(unsigned long w)
{
	if (failed)
		return;
	if (!(HISR & 2)) {
		unsigned long t0 = HZ200;
		while (!(HISR & 2))
			if (HZ200 - t0 > 200) {
				failed = 1;
				f_what = put_n ? 1 : 3;
				f_at = put_i;
				f_of = put_n;
				f_hisr = HISR;
				return;
			}
	}
	HTX32 = w & 0xffffff;
}

/* the load, a piece at a time (dspmp3_tick_load): the items are the
   bootstrap's 512 words, the decoder's outer part (LOADP), the tables
   (mp3tab.h's mp3dsp_load) and t_dpair into internal Y, then RESET */
#define NTAB ((int)(sizeof(mp3dsp_load) / sizeof(mp3dsp_load[0])))
static int item;		/* the one going: 0 the bootstrap, 1 the outer part, 2.. the tables */
static long done_w;		/* its words sent */
static long chunk;		/* the words this piece may send */

static void item_of(int k, int *cmd, unsigned *addr, const unsigned long **w, long *n)
{
	if (k == 0) {
		*cmd = 0, *addr = 0, *w = dsp_mp3_prog, *n = 512;
	} else if (k == 1) {
		*cmd = 6, *addr = DSP_MP3_PROG_EXT_AT, *w = dsp_mp3_prog_ext, *n = DSP_MP3_PROG_EXT_N;
	} else if (k - 2 < NTAB) {
		*cmd = mp3dsp_load[k - 2].space, *addr = mp3dsp_load[k - 2].addr;
		*w = mp3dsp_load[k - 2].w, *n = mp3dsp_load[k - 2].n;
	} else {
		*cmd = 4, *addr = 0x0010, *w = t_dpair, *n = T_DPAIR_N;	/* internal Y */
	}
}

static long load_some(void)
{
	long left = chunk;
	while (left > 0 && item <= NTAB + 2 && !failed) {
		int cmd;
		unsigned addr;
		const unsigned long *w;
		long n;
		item_of(item, &cmd, &addr, &w, &n);
		if (done_w == 0 && cmd) {	/* (the bootstrap takes its words bare) */
			put((unsigned long)cmd);
			put(addr);
			put((unsigned long)n);
		}
		while (done_w < n && left > 0) {
			put(w[done_w++]);
			left--;
		}
		if (done_w == n) {
			item++;
			done_w = 0;
		}
	}
	if (item == NTAB + 3 && !failed) {
		put(5);			/* RESET */
		item++;
	}
	return 0;
}

/* a piece of the load from the tick (supervisor already): 32 words a
   tick, so the load takes two thirds of a second and leaves GEM most of
   a stock Falcon's 68030 meanwhile (Play's stretch: 256 a tick 190 ms,
   64 105 ms, 32 75 ms) */
int dspmp3_tick_load(void)
{
	if (item <= NTAB + 3 && !failed) {
		chunk = 32;
		load_some();
	}
	return failed ? -1 : item > NTAB + 3;
}

int dspmp3_open(void)
{
	if (!(get_cookie(0x5F534E44L) & 8) || SND_XB)	/* _SND bit 3: a DSP (and the matrix's sound) */
		return DSPMP3_NONE;
	if (Dsp_Lock() == -1)
		return DSPMP3_BUSY;
	locked = 1;
	failed = 0;
	f_what = 0;
	put_n = 0;
	item = 0;
	done_w = 0;
	rst = 0;
	t_rst = t_cnt = 0;
	return DSPMP3_OK;
}

/* the DSP held in reset (the sound chip's port A, bit 4) and let go, a
   step at a time from GEM's steps: each wait a tick of the 200 Hz clock
   or two, not in Play's stretch. 1 when its bootstrap waits for its
   512 words */
int dspmp3_reset_step(void)
{
	switch (rst) {
	case 0:
		Ongibit(0x10);
		rst_t = tos_ms();
		rst = 1;
		return 0;
	case 1:
		if (tos_ms() - rst_t < 5)
			return 0;
		Offgibit(~0x10);
		rst_t = tos_ms();
		rst = 2;
		return 0;
	case 2:
		if (tos_ms() - rst_t < 5)
			return 0;
		rst = 3;
		/* fall through */
	default:
		return 1;
	}
}

/* the same from the tick (an interrupt, supervisor), so that nothing the
   music needs waits on GEM: the file selector opened at once held GEM's
   steps, and with them the DSP's reset and so its load (the play rig's
   fsel, now and then). The sound chip's port A bit 4 set and cleared as
   Ongibit and Offgibit do, the processor's level 7 meanwhile (TOS's own
   writes to the chip are at 7 too). After `after` ticks (Play's redraw
   first), each wait at least `wait` ticks; 1 when done */
#define PSG_SEL (*(volatile unsigned char *)0xffff8800L)
#define PSG_WR  (*(volatile unsigned char *)0xffff8802L)
static void psg_bit4(int on)
{
	unsigned short sr;
	unsigned char v;
	__asm__ volatile("move.w %%sr,%0\n\tori.w #0x0700,%%sr" : "=d"(sr) : : "cc");
	PSG_SEL = 14;
	v = PSG_SEL;
	PSG_WR = on ? (unsigned char)(v | 0x10) : (unsigned char)(v & ~0x10);
	__asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "cc");
}

int dspmp3_tick_reset(int after, int wait)
{
	switch (t_rst) {
	case 0:
		if (++t_cnt < after)
			return 0;
		psg_bit4(1);
		t_cnt = 0;
		t_rst = 1;
		return 0;
	case 1:
		if (++t_cnt < wait)
			return 0;
		psg_bit4(0);
		t_cnt = 0;
		t_rst = 2;
		return 0;
	case 2:
		if (++t_cnt < wait)
			return 0;
		t_rst = 3;
		/* fall through */
	default:
		return 1;
	}
}

/* the program loaded again with the DSP kept locked (no other program
   can take it between): its next reset and load from the tick, as after
   dspmp3_open (a station's stall: its connection and queue kept) */
void dspmp3_again(void)
{
	failed = 0;
	f_what = 0;
	put_n = 0;
	item = 0;
	done_w = 0;
	rst = 0;
	t_rst = t_cnt = 0;
}

void dspmp3_close(void)
{
	if (locked) {
		Dsp_Unlock();
		locked = 0;
	}
}

static long reset_cmd(void)
{
	put(5);
	return 0;
}

void dspmp3_reset(void)
{
	Supexec(reset_cmd);
}

/* the frame's packet, in supervisor mode (the tick) */
void dspmp3_tick_send(const unsigned long *pk, int n)
{
	int i;
	put_n = n + 2;
	put_i = 0;
	put(11);			/* PLAY */
	put_i++;
	put((unsigned long)n);
	for (i = 0; i < n; i++) {
		put_i++;
		put(pk[i]);
	}
	put_n = 0;
}

int dspmp3_tick_ready(void)
{
	return HISR & 1;
}

/* the frame's samples, in supervisor mode (the tick): while a word is
   there at once, a run of four instructions a word (the flag, the word,
   the count); when one isn't, the wait for it, a second at most */
void dspmp3_tick_read(short *to, long frames)
{
	long n = frames * 2;
	while (n > 0 && !failed) {
		__asm__ volatile("1:\tbtst\t#0,0xffffa202.w\n"
				 "\tbeq.s\t2f\n"
				 "\tmove.w\t0xffffa206.w,(%0)+\n"
				 "\tsubq.l\t#1,%1\n"
				 "\tbne.s\t1b\n"
				 "2:"
				 : "+a"(to), "+d"(n) : : "cc", "memory");
		if (n > 0 && !(HISR & 1)) {
			unsigned long t0 = HZ200;
			while (!(HISR & 1))
				if (HZ200 - t0 > 200) {
					failed = 1;
					f_what = 2;
					f_at = frames * 2 - n;
					f_of = frames * 2;
					f_hisr = HISR;
					break;
				}
		}
	}
}

void dspmp3_fail_info(int *what, long *at, long *of, int *hisr)
{
	*what = f_what;
	*at = f_at;
	*of = f_of;
	*hisr = f_hisr;
}

TICK_CODE("45dspmp3_failed")
int dspmp3_failed(void)
{
	return failed;
}

/* ---- STREAM (12): the DSP plays its frames from its SSI on the
   matrix's clock. A packet goes when the DSP asks (HF2: its packet
   buffer free), a word whenever the host port has room, never waiting
   for it: what doesn't go this tick goes the next. After each frame the
   DSP says how it kept up: granules late (bits 16-23, a count that runs
   on) and its waits for the sound to move on (bits 0-15: the time it had
   to spare) */
#define HF2 0x08
static const unsigned long *s_buf;	/* the packet going (the player's, kept until sent) */
static int s_n, s_i, s_have;		/* its words, the next (-1: its count) */
static long s_frames, s_late, s_wmin, s_wsum, s_rsy;
static long s_miss;		/* frames in which the SSI missed a slot (tue) */
static int s_m2;
static int s_f4, s_l6, s_r4;
static unsigned long s_last;		/* HZ200 at the last status word */
static int s_slots = -1;		/* the DSP port's frame, time slots (-1: not told) */
static long s_polls = -1;		/* the DSP's polls in 256 slots (their time; -1: not told) */
static long s_aln = -1;			/* salign's steps: left and right put back in step (-1: not told) */
static long s_late_at, s_rsy_at;	/* the frames at the first late granule, broken packet (-1: none) */
static long s_f100;			/* the frames at s_t100, when past 100 (the rate, measured) */
static unsigned long s_t100;

/* the taps, up or down (mp3dsp.h's MP3RS_DOWN), into the DSP's RSTAB,
   loaded with the program as t_rsup: LOADY (4), before every stream
   resampled, as the last may have left another table there (one slot
   since 7 Nov 2026: the output ring took the room of the second) */
static void load_taps(long rin, long rout)
{
	static const unsigned long *const tabs[3] = { t_rsdn, t_rsdn441, t_rsdn48 };
	const unsigned long *t = rin > rout ? tabs[MP3RS_DOWN(rin, rout)] : t_rsup;
	unsigned i, at = 0;
	for (i = 0; i < sizeof(mp3dsp_load) / sizeof(mp3dsp_load[0]); i++)
		if (mp3dsp_load[i].w == t_rsup)
			at = mp3dsp_load[i].addr;
	put(4);
	put(at);
	put(256);
	for (i = 0; i < 256; i++)
		put(t[i]);
}

void dspmp3_tick_stream(long rin, long rout, int pcm, int sblim)
{
	s_have = 0;
	s_frames = s_late = s_wsum = s_rsy = s_miss = 0;
	s_m2 = 0;
	s_wmin = -1;
	s_f4 = s_l6 = s_r4 = 0;
	s_late_at = s_rsy_at = -1;
	s_slots = -1;
	s_polls = -1;
	s_aln = -1;
	s_f100 = 0;
	s_last = HZ200;
	if (rin != rout && rin > 0 && rout > 0) {
		/* RSSET (13): the step, rin / rout input samples an output, as
		   si + sf / 2^24 (mp3dsp.c's mp3rs_set); the taps up, or down */
		load_taps(rin, rout);
		put(13);
		put((unsigned long)(rin / rout));
		put((unsigned long)(((unsigned long long)(rin % rout) << 24) / (unsigned long long)rout));
		put(rin > rout ? 2 : 1);
		put((unsigned long)(sblim > 0 && sblim < 32 ? sblim : 32));
	}
	put(pcm == 2 ? 15 : pcm ? 14 : 12);	/* XSTREAM (from the SSI's receive), PSTREAM, STREAM */
}

TICK_CODE("41dspmp3_tick_asks")
int dspmp3_tick_asks(void)
{
	return !s_have && (HISR & HF2);
}

TICK_CODE("42dspmp3_tick_offer")
void dspmp3_tick_offer(const unsigned long *pk, int n)
{
	s_buf = pk;
	s_n = n;
	s_i = -1;
	s_have = 1;
}

TICK_CODE("43dspmp3_tick_push")
void dspmp3_tick_push(void)
{
	while (s_have) {
		if (!(HISR & 2)) {
			/* the DSP takes a word each 1.2 us while it listens
			   (its waits, its packet's start): a few us for it,
			   else (it is decoding) the interrupt when it takes one */
			int k = 24;
			while (!(HISR & 2) && --k)
				;
			if (!k)
				break;
		}
		if (s_i < 0) {
			HTX32 = 0x800000UL | (unsigned long)s_n;	/* (bit 23: a count) */
			s_i = 0;
		} else
			HTX32 = s_buf[s_i++] & 0xffffff;
		if (s_i == s_n)
			s_have = 0;
	}
}

TICK_CODE("44dspmp3_tick_pushing")
int dspmp3_tick_pushing(void)
{
	return s_have;
}

/* the Load window's: the waits told so far, the frames, and the 200 Hz
   clock at the last (GEM's; read whole between the tick's words) */
void dspmp3_load_counts(long *waits, long *frames, unsigned long *at)
{
	volatile long *vf = &s_frames, *vw = &s_wsum;
	volatile unsigned long *vt = &s_last;
	do {
		*frames = *vf;
		*waits = *vw;
		*at = *vt;
	} while (*frames != *vf);
}

TICK_CODE("40dspmp3_tick_status")
void dspmp3_tick_status(void)
{
	while (HISR & 1) {
		unsigned long w = HTX32 & 0xffffff;
		long waits = (long)(w & 127) * 32;	/* (the spare time: the SSI's words in 32s, to 4,064) */
		int f4 = (int)(w >> 19) & 15, r4 = (int)(w >> 15) & 15, l6 = (int)(w >> 9) & 63, df;
		int m2 = (int)(w >> 7) & 3;	/* (the SSI's misses: a slot it had no word for) */
		if (w & 0x800000) {
			if (w & 0x10000)	/* the DSP port's frame: its time slots */
				s_slots = (int)(w & 0xff);
			else if (w & 0x20000)	/* the polls in 256 slots */
				s_polls = (long)(w & 0xffff);
			else if (w & 0x40000)	/* salign's steps so far (every 8th frame) */
				s_aln = (long)(w & 0xffff);
			continue;		/* (else a packet wanted: HF2 says it) */
		}
		/* counts that run on: a word read twice adds nothing, one
		   missed nothing lost */
		df = (f4 - s_f4) & 15;
		if (!df)
			continue;
		s_f4 = f4;
		s_late += (l6 - s_l6) & 63;
		s_l6 = l6;
		s_rsy += (r4 - s_r4) & 15;
		s_r4 = r4;
		s_miss += (m2 - s_m2) & 3;
		s_m2 = m2;
		if (s_frames >= 4 && (s_wmin < 0 || waits < s_wmin))
			s_wmin = waits;		/* (past the start, the ring's first fill) */
		s_wsum += waits * df;
		s_frames += df;
		s_last = HZ200;
		if (s_late && s_late_at < 0)
			s_late_at = s_frames;
		if (s_rsy && s_rsy_at < 0)
			s_rsy_at = s_frames;
		if (!s_f100 && s_frames >= 100) {
			s_f100 = s_frames;
			s_t100 = s_last;
		}
	}
}

/* GEM's side: two seconds without a frame from the stream is a DSP
   that stopped (hz: the 200 Hz clock now); what both sides were doing
   then is kept for the log (dspmp3_stall_note) */
extern volatile unsigned char hirq_want, hirq_busy;
static unsigned char st_isr, st_icr, st_want, st_busy;
static int st_have, st_i, st_n;

static long stall_snap(void)
{
	st_isr = HISR;
	st_icr = *(volatile unsigned char *)0xffffa200L;
	st_want = hirq_want;
	st_busy = hirq_busy;
	st_have = s_have;
	st_i = s_i;
	st_n = s_n;
	return 0;
}

void dspmp3_stall_test(void)
{
	/* (the rigs' STALLAT=: as if no frame for 2 s. A flag, not s_last
	   moved back: the tick's next status word could set s_last again
	   before the check read it, and the stall was lost, 1 run in 40.
	   The flag is f_what at -1, read only after a failure: a variable
	   of its own made the data 256 bytes longer, and the Falcon-4:16
	   VGM start 55 ms slower) */
	f_what = -1;
}

/* the rigs' STALLAT=-1: the DSP taken as not answering as its stream
   starts, no frame yet (a fault reported 17 Nov 2026: the DSP took no word
   of its program) */
void dspmp3_start_fail_test(void)
{
	failed = 1;
	f_what = 3;
	f_at = f_of = 0;
	f_hisr = 0;
}

/* GEM's, each turn while it plays (hz: the 200 Hz clock now; dry: a
   station's queue without a frame for the DSP). A dry queue sends no
   packet, so no frame comes: the 2 s without one count from the last turn
   it was dry, not as a DSP that stopped (10 Dec 2026: a station at 70 % of
   the music's rate, its queue dry for over 2 s, was taken for a stall, the
   DSP's program loaded again, and a second within 20 s ended the play:
   "The DSP stopped answering."). GEM's, not the tick's: the tick's code
   as 1.74's, its places in the 68030's cache with it (marked in the tick,
   a Falcon's start with a WAV through the DSP came out 10 ms slower) */
static unsigned long s_dry;

int dspmp3_stream_stalled(unsigned long hz, int dry)
{
	/* (f_what: 0 while nothing failed, and set with failed by every
	   failure, so f_what > 0 is failed; -1 the rigs' stall. f_of isn't
	   read for a stall. The function as long as 1.53's: the code after
	   it where it was) */
	if (f_what > 0)
		return 1;
	if (dry)
		s_dry = hz;
	/* (signed: hz is read before this, and the tick may set s_last or
	   s_dry from a 200 Hz count one later in between: unsigned, hz -
	   s_last was then 4,294,967,295, "no frame for 2 s" with the DSP
	   decoding as ever, the DSP's program loaded again for nothing. That
	   was the stall seen in Hatari since 1.71, host status $06, every
	   packet taken: caught 10 Dec 2026 with s_last at 20145, hz 20144) */
	if (f_what < 0 || ((long)(hz - s_last) > 400 && (long)(hz - s_dry) > 400)) {
		Supexec(stall_snap);
		failed = 1;
		f_what = 4;
		f_at = s_frames;
		f_hisr = st_isr;
		return 1;
	}
	return 0;
}

/* the stall's state: the host port's ISR (bit 3 HF2: the DSP asks for a
   packet; 0 RXDF, 1 TXDE) and ICR (the 68030's requests), the handler's,
   and the packet going (its word of how many: -1 its count) */
void dspmp3_stall_note(char *b, int n)
{
	snprintf(b, (size_t)n, "ISR $%02X (HF2 %d, RXDF %d, TXDE %d), ICR $%02X, wanted %d, busy %d; "
		 "a packet going %d, word %d of %d", st_isr, (st_isr >> 3) & 1, st_isr & 1, (st_isr >> 1) & 1,
		 st_icr, st_want, st_busy, st_have, st_i, st_n);
}

long dspmp3_stream_resyncs(void)
{
	return s_rsy;
}

/* the frames in which the SSI had no word for a slot (an underrun: the
   sound played the last one again), counted on the DSP (16 Nov
   2026: clicks on the Falcon's clock that no late granule showed) */
long dspmp3_stream_misses(void)
{
	return s_miss;
}

void dspmp3_stream_firsts(long *late_at, long *rsy_at)
{
	*late_at = s_late_at;
	*rsy_at = s_rsy_at;
}

int dspmp3_stream_slots(void)
{
	return s_slots;
}

long dspmp3_stream_polls(void)
{
	return s_polls;
}

long dspmp3_stream_aligns(void)
{
	return s_aln;
}

/* the frames a second, x 1000, from the 100th to the last (0: too few) */
long dspmp3_stream_fps1000(void)
{
	unsigned long t = s_last - s_t100;
	long f = s_frames - s_f100;
	if (!s_f100 || t < 200 || f <= 0)
		return 0;
	return (long)((unsigned long long)f * 200000ULL / t);
}

void dspmp3_stream_info(long *frames, long *late, long *wmin, long *wavg)
{
	*frames = s_frames;
	*late = s_late;
	*wmin = s_wmin;
	*wavg = s_frames ? s_wsum / s_frames : 0;
}
