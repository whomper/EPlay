/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * stream.c - dsp/mp3.a56's STREAM (12) on Hatari's DSP core, as EPlay
 * plays an MP3: the SSI clocked as the matrix clocks it (a time slot each
 * STREAM_SLOT cycles, two a frame), a packet sent whenever the DSP asks
 * (HF2), a word whenever the host port has room, and its status words
 * read. It counts the frames the DSP says it decoded, the granules late
 * and the packets broken, and fails when the DSP stops: the stream's own
 * parts (the host receive's interrupt, the ring, the waits), which sim.c's
 * FRAME (7) never runs. As the file's rate (an external clock), or with
 * SIMRS=1 resampled to the Falcon's clock above it (sim.c's falcon_rate).
 * SIMLOAD=P plays the output P % fast, as a DSP P % slower than Hatari's;
 * SIMLAT=N has the 68030 ready with each word N cycles after the last.
 * And what the SSI sends, word by word, against the model's decoding of
 * the same packets (mp3dsp.c: copied at the file's rate, or resampled),
 * bit for bit. SIMGAIN=N moves every packet's global_gain by N steps
 * (ReplayGain: louder or quieter). SIMDROP=F:AT:N puts a drop (gapless, PK_DROP) on frame F's
 * packet: after AT of its samples, N left out, the model the same.
 * SIMCORRUPT=SEED:N makes one byte in N of the file a random one.
 * SIMTUE=N raises the SSI's transmit with exception (an underrun's, which
 * Hatari's core never raises) for every Nth slot in place of its plain
 * one: tue's word the same, the frames it came in counted in the status
 * words ("with a slot missed"; 16 Nov 2026: clicks on the Falcon's
 * clock that no late granule showed).
 *
 *     stream FILE.MP3 [FRAMES]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp_core.h"
#include "dsp_cpu.h"
#include "mp3frame.h"
#include "mp3dsp.h"
#include "mp3tab.h"
#include "mp3_prog.h"
#include "../dspsim.h"

/* 32 MHz cycles a time slot (two a frame): the output's rate's */
static unsigned long long slot_cycles = 325, next_slot;
static int slot0 = 1;
static long tue_every, slot_n;	/* SIMTUE=N */
static long tde_miss, tde_first = -1;	/* slots whose word wasn't written since the last: a real underrun */
#define CAP_MAX (1L << 22)
static unsigned short cap[CAP_MAX];	/* what the SSI sent, a word each slot */
static long ncap;
/* the left's slots: those the frame sync starts (slot0), cap's index mod 2
   (-1: none yet); a stream is in step when the model's left words land in
   them. Until 1.54 the sound was looked for anywhere in what was sent, so
   left and right swapped (by an underrun before the music) still passed,
   and salign's step back, after the sound was found, did not */
static int left_par = -1;
/* SIMFRAME8=1: the DSP port's frame as the Falcon's matrix makes it, 128
   bits, eight 16-bit slots, the SSI's two words (DC 1) in the first two:
   the right's word wanted one slot (16 bits) after the frame begins, the
   left's seven later. Until 1.54 the two slots were spread over the whole
   frame, so a word written late by up to half a frame was in time; the
   Falcon's right channel crackled (1.53, Output DSP, 77 % of frames with a
   slot missed). miss_pc: where the DSP was at each slot missed */
static int frame8, late8;
#define MISS_PCS 64
static unsigned miss_pc[MISS_PCS], miss_slot0[MISS_PCS], miss_pc0[MISS_PCS], pc_at_slot;
static long nmiss_pc;
/* the transmit interrupt's wait: 32 MHz clocks from a slot's start (TDE)
   to its word written (TDE clear again), the most, and how many slots
   waited longer than a slot of the 128-bit frame (the right's window) */
static unsigned long long tde_t0, tde_max;
static int tde_wait;
static long tde_over[4];	/* over 1/4, 1/2, 3/4 of the right's window */
static unsigned tde_pc0, long_pc[0x10000];	/* (SIMMISSPC: where the long waits began) */
#define URUN_MAX 256
static long urun_at[URUN_MAX], nurun;	/* cap's index at each underrun */

/* the matrix: a time slot when its time comes */
static void clock_ssi(void)
{
	while (cycles >= next_slot) {
		dsp_core_ssi_Receive_SC2(slot0);
		/* (the word for this slot not written since the last slot began:
		   on a Falcon the SSI's transmit underrun, a click; Hatari's core
		   raises none, so it is counted here) */
		if (dsp_core.ssi.crb_te && (dsp_core.periph[DSP_SPACE_X][DSP_SSI_SR] & (1 << DSP_SSI_SR_TDE))) {
			if (tde_first < 0)
				tde_first = ncap;
			tde_miss++;
			if (nurun < URUN_MAX)
				urun_at[nurun++] = ncap;
			if (nmiss_pc < MISS_PCS) {
				miss_pc[nmiss_pc] = dsp_core.pc;
				miss_pc0[nmiss_pc] = pc_at_slot;
				miss_slot0[nmiss_pc++] = slot0;
			}
		}
		if (slot0 && left_par < 0)
			left_par = (int)(ncap & 1);
		dsp_core_ssi_Receive_SCK();
		if (tue_every && ++slot_n % tue_every == 0) {
			dsp_set_interrupt(DSP_INTER_SSI_TRX_DATA, 0);
			dsp_set_interrupt(DSP_INTER_SSI_TRX_DATA_E, 1);
		}
		if (ncap < CAP_MAX)
			cap[ncap++] = (unsigned short)dsp_core.ssi.transmit_value;
		pc_at_slot = dsp_core.pc;	/* (where the DSP was as this slot began) */
		if (dsp_core.ssi.crb_te && (dsp_core.periph[DSP_SPACE_X][DSP_SSI_SR] & (1 << DSP_SSI_SR_TDE))) {
			tde_t0 = cycles;
			tde_pc0 = dsp_core.pc;
			tde_wait = 1;
		}
		slot0 = !slot0;
		/* (slot0 now the next slot's: with the 128-bit frame, the right
		   one slot after the left, the left seven after the right) */
		next_slot += frame8 ? (slot0 ? 7 : 1) * (slot_cycles / 4) : slot_cycles;
	}
}

static unsigned dropchk_pc;	/* SIMLEAD=1: the lead each time the drop looks */
static int sstep(void)
{
	int r;
	if (dropchk_pc && dsp_core.pc == dropchk_pc) {
		long out = (long)dsp_core.ramint[DSP_SPACE_X][0x9c], r7 = (long)dsp_core.registers[DSP_REG_R7];
		long fr = r7 - out;
		if (fr < 0)
			fr += 3352;
		if (3352 - fr < 512)
			fprintf(stderr, "lead %ld words: the drop's %ld samples left played\n", 3352 - fr,
				(long)(dsp_core.ramext[0x999] & 0xffffff));
	}
	r = step();
	clock_ssi();
	if (tde_wait && !(dsp_core.periph[DSP_SPACE_X][DSP_SSI_SR] & (1 << DSP_SSI_SR_TDE))) {
		unsigned long long w = cycles - tde_t0, win = slot_cycles / 4;
		tde_wait = 0;
		if (w > tde_max)
			tde_max = w;
		if (w * 4 > win)
			tde_over[0]++;
		if (w * 2 > win) {
			tde_over[1]++;
			long_pc[tde_pc0 & 0xffff]++;
		}
		if (w * 4 > win * 3) {
			tde_over[2]++;
			if (getenv("SIMMISSPC"))
				printf("  a wait of %llu clocks from P:%04x\n", w, tde_pc0);
		}
	}
	return r;
}

static long falcon_rate(long rin)
{
	static const long k10[] = { 10, 15, 20, 25, 30, 40, 50, 60 };	/* (k x 10) */
	long best = 49170;
	int i;
	for (i = 0; i < 8; i++)
		if (491700 / k10[i] >= rin)
			best = 491700 / k10[i];
	return best;
}

/* a word within a frame and a half of an underrun: an underrun puts the
   words a slot late (the DSP56001's manual: the word before sent again,
   the late one in the next slot; Hatari's core does the same), left and
   right swapped until salign, once a frame, puts r7 one word on. A frame
   of 1,152 stereo samples is 2,304 words, more where the DSP resamples up */
static int in_urun(long c)
{
	long i;
	for (i = 0; i < nurun; i++)
		if (c >= urun_at[i] && c < urun_at[i] + 3 * 2304 + 64)
			return 1;
	return 0;
}

int main(int argc, char **argv)
{
	static unsigned char buf[16 << 20];
	static unsigned long pk[PK_MAX];
	static MP3PARSE ps;
	long n, off = 0, want = argc > 2 ? atol(argv[2]) : 200, sent = 0, frames = 0, late = 0, rsy = 0, miss = 0, aln = -1;
	long pkn = 0, pki = -1;		/* the packet going: its words, the next (-1: its count) */
	long waits = 0;	/* (the status words' waits: the Load window's DSP share) */
	int have = 0, i, rsmode = getenv("SIMRS") ? atoi(getenv("SIMRS")) : 0, f4 = 0, l6 = 0, r4 = 0, m2 = 0;
	static MP3DSP md;		/* the model, the same packets */
	static MP3RS mrs;
	static dw pcm[2][1152], mo[2][MP3RS_MAX];
	static unsigned short *exp_w, *ref_w;	/* (ref_w: the same without the gain, SIMGAIN's reference) */
	static MP3DSP md0;		/* (its model) */
	static MP3RS mrs0;
	static unsigned long pk0[PK_MAX];
	long nref = 0;
	long nexp = 0, nfr = 0, drop_f = -1, drop_at = 0, drop_n = 0;
	int sim_gain = getenv("SIMGAIN") ? atoi(getenv("SIMGAIN")) : 0;
	if (getenv("SIMDROP"))
		sscanf(getenv("SIMDROP"), "%ld:%ld:%ld", &drop_f, &drop_at, &drop_n);
	exp_w = malloc(CAP_MAX * sizeof(*exp_w));
	ref_w = malloc(CAP_MAX * sizeof(*ref_w));
	if (getenv("SIMLEAD"))
		dropchk_pc = (unsigned)strtoul(getenv("SIMLEAD"), 0, 16);
	mp3dsp_reset(&md);
	mp3dsp_reset(&md0);
	unsigned long long quiet = 0, next_word = 0, lat = getenv("SIMLAT") ? strtoull(getenv("SIMLAT"), 0, 10) : 0;
	FILE *f;
	if (argc < 2 || !(f = fopen(argv[1], "rb"))) {
		fprintf(stderr, "usage: stream FILE.MP3 [FRAMES]\n");
		return 2;
	}
	n = (long)fread(buf, 1, sizeof(buf), f);
	fclose(f);
	if (getenv("SIMCORRUPT")) {
		/* SIMCORRUPT=SEED:N: one byte in N of the file a random one (a
		   stream damaged on its way: the decoder must go on) */
		unsigned long seed = 1, every = 1000, x;
		long k;
		sscanf(getenv("SIMCORRUPT"), "%lu:%lu", &seed, &every);
		x = seed * 2654435761UL + 1;
		for (k = 0; k < n; k++) {
			x = x * 1103515245UL + 12345UL;
			if ((x >> 8) % every == 0) {
				x = x * 1103515245UL + 12345UL;
				buf[k] = (unsigned char)(x >> 16);
			}
		}
	}
	sim_start(dsp_mp3_prog);
	put(6);
	put(DSP_MP3_PROG_EXT_AT);
	put(DSP_MP3_PROG_EXT_N);
	for (i = 0; i < DSP_MP3_PROG_EXT_N; i++)
		put(dsp_mp3_prog_ext[i]);
	for (i = 0; i < (int)(sizeof(mp3dsp_load) / sizeof(mp3dsp_load[0])); i++)
		load(mp3dsp_load[i].space, mp3dsp_load[i].addr, mp3dsp_load[i].w, mp3dsp_load[i].n);
	load(4, 0x0010, t_dpair, T_DPAIR_N);
	put(5);				/* RESET */
	mp3_reset(&ps);
	{
		/* the first frame's rate: the output's, or up to the Falcon's */
		MP3HDR h;
		long o = 0, rin = 44100, rout;
		while (o + 4 <= n && !mp3_header(buf + o, &h))
			o++;
		if (o + 4 <= n)
			rin = h.rate;
		rout = rsmode ? falcon_rate(rin) : rin;
		/* SIMLOAD=P: the output P % faster, as a DSP P % slower than
		   Hatari's would be (a real Falcon's: external memory, the bus) */
		slot_cycles = 32000000ULL * 100 / (2ULL * (unsigned long long)rout *
						     (unsigned long long)(getenv("SIMLOAD") ? atoi(getenv("SIMLOAD")) : 100));
		tue_every = getenv("SIMTUE") ? atol(getenv("SIMTUE")) : 0;
		frame8 = getenv("SIMFRAME8") && atoi(getenv("SIMFRAME8"));
		mp3rs_set(&mrs, rin, rout);
		mp3rs_set(&mrs0, rin, rout);
		if (rsmode) {
			MP3RS rs;
			mp3rs_set(&rs, rin, rout);
			load(4, 0x0100, rs.tab, 256);		/* RSTAB */
			put(13);
			put((unsigned long)(rin / rout));
			put((unsigned long)(((unsigned long long)(rin % rout) << 24) / (unsigned long long)rout));
			put(rin > rout ? 2 : 1);
			put(32);
		}
	}
	put(12);			/* STREAM */
	while (!dead && frames < want) {
		unsigned isr;
		if (!sstep()) {
			dead = 1;
			break;
		}
		isr = dsp_core_read_host(CPU_HOST_ISR);
		/* a status word from the DSP: the counts that run on */
		if (isr & 1) {
			unsigned long w = (unsigned long)dsp_core_read_host(CPU_HOST_RXH) << 16;
			w |= (unsigned long)dsp_core_read_host(CPU_HOST_RXM) << 8;
			w |= dsp_core_read_host(CPU_HOST_RXL);
			if ((w & 0xfc0000) == 0x840000)
				aln = (long)(w & 0xffff);	/* salign's steps (every 8th frame) */
			if (!(w & 0x800000)) {
				int nf4 = (int)(w >> 19) & 15, nl6 = (int)(w >> 9) & 63, nr4 = (int)(w >> 15) & 15;
				int nm2 = (int)(w >> 7) & 3;
				frames += (nf4 - f4) & 15;
				if ((nf4 - f4) & 15)
					waits += (long)(w & 127) * 32 * ((nf4 - f4) & 15);
				miss += (nm2 - m2) & 3;
				m2 = nm2;
				late += (nl6 - l6) & 63;
				rsy += (nr4 - r4) & 15;
				f4 = nf4;
				l6 = nl6;
				r4 = nr4;
				quiet = 0;
			}
		}
		/* the next packet, when the DSP asks (HF2) */
		if (!have && (isr & 8)) {
			for (;;) {
				MP3HDR h;
				int np;
				if (off + 4 > n) {
					pkn = 0;	/* the end: count 0 */
					break;
				}
				if (!mp3_header(buf + off, &h) || off + h.length > n) {
					off++;
					continue;
				}
				np = mp3_packet(&ps, &h, buf + off, pk);
				off += h.length;
				if (np < 0)
					continue;
				pkn = np;
				memcpy(pk0, pk, sizeof(pk0));
				if (sim_gain)
					mp3_packet_gain(pk, sim_gain);	/* (ReplayGain louder or quieter) */
				if (nfr == drop_f) {
					pk[0] |= PK_DROP | (unsigned long)drop_n << 12;
					pk[1] |= (unsigned long)drop_at << 11;
				}
				{
					/* the model: this packet's output, as the DSP's should be */
					int ns, nch = mp3dsp_frame(&md, pk, pcm, &ns), k, j;
					mp3_drop_set(&mrs, pk);
					k = rsmode ? mp3rs_run(&mrs, pcm, ns, nch, mo) : mp3_copy_run(&mrs, pcm, ns, nch, mo);
					for (j = 0; j < k && nexp + 2 <= CAP_MAX; j++) {
						exp_w[nexp++] = (unsigned short)((mo[0][j] >> 8) & 0xffff);
						exp_w[nexp++] = (unsigned short)((mo[nch == 2 ? 1 : 0][j] >> 8) & 0xffff);
					}
				}
				if (sim_gain > 0) {
					/* (the same packet without the gain: the louder one's
					   reference, word for word) */
					int ns, nch, k, j;
					if (nfr == drop_f) {
						pk0[0] |= PK_DROP | (unsigned long)drop_n << 12;
						pk0[1] |= (unsigned long)drop_at << 11;
					}
					nch = mp3dsp_frame(&md0, pk0, pcm, &ns);
					mp3_drop_set(&mrs0, pk0);
					k = rsmode ? mp3rs_run(&mrs0, pcm, ns, nch, mo) : mp3_copy_run(&mrs0, pcm, ns, nch, mo);
					for (j = 0; j < k && nref + 2 <= CAP_MAX; j++) {
						ref_w[nref++] = (unsigned short)((mo[0][j] >> 8) & 0xffff);
						ref_w[nref++] = (unsigned short)((mo[nch == 2 ? 1 : 0][j] >> 8) & 0xffff);
					}
				}
				nfr++;
				break;
			}
			pki = -1;
			have = 1;
		}
		/* SIMLAT=N: the 68030 ready with its next word N cycles after
		   the last (its interrupt, its tick, GEM holding it) */
		if (have && (isr & 2) && cycles >= next_word) {
			next_word = cycles + lat;
			unsigned long w = pki < 0 ? 0x800000UL | (unsigned long)pkn : pk[pki] & 0xffffff;
			dsp_core_write_host(CPU_HOST_TRXH, (w >> 16) & 255);
			dsp_core_write_host(CPU_HOST_TRXM, (w >> 8) & 255);
			dsp_core_write_host(CPU_HOST_TRXL, w & 255);
			if (++pki >= pkn) {
				have = 0;
				sent++;
				if (!pkn)
					break;
			}
		}
		if (++quiet > 40000000ULL) {
			fprintf(stderr, "stream: no status word for 40 million steps: the DSP at P:%04x, "
				"%ld packets sent, ISR $%02x, a packet going %d (word %ld of %ld)\n",
				dsp_core.pc, sent, isr, have, pki, pkn);
			dead = 1;
		}
	}
	if (sim_gain > 0) {
		/* louder: what reaches full scale held there, never wrapped: a
		   word near full scale whose sign is the opposite of the same
		   word's without the gain (a jump from one end to the other alone
		   can be the music's: a click clipped at both ends, CI's mix320 of
		   13 Nov 2026, +13,498 then -8,708 at 0 dB) */
		long k, full = 0, wraps = 0;
		for (k = 0; k < nexp; k++) {
			short v = (short)exp_w[k];
			full += v == 32767 || v == -32768;
			if (k < nref) {
				short u = (short)ref_w[k];
				if (labs(v) > 24576 && labs(u) > 256 && (v < 0) != (u < 0))
					wraps++;
			}
		}
		printf("SIMGAIN=%d: %ld words at full scale, %ld wrapped\n", sim_gain, full, wraps);
		if (wraps)
			return 1;
	}
	{
		/* the sound: the model's first sound found in what the SSI sent,
		   then every word after it the same, to the end of either */
		long e0 = 0, at = -1, k, bad = 0, first_bad = -1, cmpn;
		while (e0 < nexp && !exp_w[e0])
			e0++;
		e0 &= ~1L;
		/* (in a left's slot, and past any underrun's window: left and
		   right out of step there until salign puts them back. The
		   model's first 64 words; where they fall in a window, a later
		   64. A tone repeats, so each place a 64 is met is tried, and
		   the one where most words are the model's taken) */
		{
			long j, best = 0x7fffffffL, cand;
			for (j = e0; j + 64 <= nexp && j < e0 + 32768 && best == 0x7fffffffL; j += 2) {
				for (k = 0; k + 64 <= ncap; k++) {
					long m, n, wrong = 0;
					if ((left_par >= 0 && (k & 1) != left_par) || in_urun(k) || in_urun(k + 63) ||
					    memcmp(cap + k, exp_w + j, 64 * sizeof(*cap)))
						continue;
					cand = k - j;
					n = nexp < ncap - cand ? nexp : ncap - cand;
					for (m = e0; m < n && wrong < best; m++)
						if (cand + m >= 0 && cap[cand + m] != exp_w[m] && !in_urun(cand + m))
							wrong++;
					if (wrong < best) {
						best = wrong;
						at = cand;
						if (!wrong)
							break;
					}
				}
			}
		}
		if (at < 0) {
			printf("%s: the model's sound not found in what the SSI sent\n", argv[1]);
			dead = 1;
		} else {
			cmpn = nexp < ncap - at ? nexp : ncap - at;
			cmpn -= 2304;		/* (the end: the last granule's, played or not yet) */
			for (k = e0; k < cmpn; k++)
				if (cap[at + k] != exp_w[k] && !in_urun(at + k)) {
					if (first_bad < 0)
						first_bad = k;
					bad++;
				}
			printf("%s: %ld words of sound, as the model's%s", argv[1] && strrchr(argv[1], '/') ?
			       strrchr(argv[1], '/') + 1 : argv[1], cmpn - e0, bad ? "" : "\n");
			if (bad) {
				printf(": %ld differ, the first at word %ld (%04x, the model %04x)\n", bad, first_bad,
				       cap[at + first_bad], exp_w[first_bad]);
				dead = 1;
			}
		}
	}
	printf("%s: %ld slots with no word written in time (the SSI's underruns), the first at slot %ld\n",
	       argv[1], tde_miss, tde_first);
	if (frame8 || getenv("SIMMISSPC"))
		printf("  the transmit interrupt's wait: %llu clocks at most (a slot of the 128-bit frame: %llu); "
		       "past a quarter of it %ld times, half %ld, three quarters %ld\n",
		       tde_max, slot_cycles / 4, tde_over[0], tde_over[1], tde_over[2]);
	/* (the 128-bit frame: the right's word written within three quarters
	   of its slot, a quarter to spare for a DSP slower than Hatari's; 1.53
	   took up to 78 of the 81 clocks, and the Falcon missed it) */
	if (frame8 && tde_over[2]) {
		printf("%s: the right's word later than three quarters of its slot %ld times\n", argv[1], tde_over[2]);
		late8 = 1;
	}
	if (getenv("SIMMISSPC")) {
		long i;
		for (i = 0; i < 0x10000; i++)
			if (long_pc[i] > 20)
				printf("  waits past half a slot from P:%04lx: %u\n", i, long_pc[i]);
		for (i = 0; i < nmiss_pc; i++)
			printf("  missed: slot %s, the DSP at P:%04x, at P:%04x as the slot before began\n",
			       miss_slot0[i] ? "0 (left)" : "1 (right)", miss_pc[i], miss_pc0[i]);
	}
	printf("%s: %ld frames decoded, %ld granules late, %ld packets broken, %ld with a slot missed, left and right "
	       "put back in step %ld times, %ld packets sent; the system stack %u deep at most (P:%04x)%s\n",
	       strrchr(argv[1], '/') ? strrchr(argv[1], '/') + 1 : argv[1], frames, late, rsy, miss, aln, sent,
	       sp_most, sp_most_at, dead ? "; the DSP stopped" : "");
	/* (the Load window's DSP share: the spare words told, half a step
	   added a frame, over the words played, a slot each) */
	if (frames > 0 && cycles > 0) {
		double played = (double)cycles / (double)slot_cycles, spare = (double)waits + 16.0 * (double)frames;
		printf("%s: the DSP spare %.0f of %.0f words played: busy %.1f %%\n",
		       strrchr(argv[1], '/') ? strrchr(argv[1], '/') + 1 : argv[1], spare, played, 100.0 - 100.0 * spare / played);
		if (spare <= 0 || spare >= played)
			return 1;
	}
	/* (SIMTUE: each frame's misses counted, at most one a frame) */
	if (tue_every && (miss == 0 || miss > frames))
		return 1;
	if (!tue_every && miss)
		return 1;
	return dead || late8 || frames < want || rsy;
}
