/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * gmsdsp.c - the internal synth on the Falcon's DSP (gmsdsp.h): the
 * blocks the 68030 writes into the sound DMA's ring, and the DSP's
 * arithmetic on them, its C model (dsp/gms.a56 is held to it bit for bit).
 * Integers alone, host-testable.
 */
#include "gmsdsp.h"

void gmsd_points8(const GMSET *g, const unsigned char *pool, signed char *pts8)
{
	const short *p = (const short *)(const void *)(pool + g->o_smp);
	long k;
	/* (the points halved by gms_prepare: 15 bits; their top 8) */
	for (k = 0; k < g->points; k++)
		pts8[k] = (signed char)(p[k] >> 7);
}

static long clamp_gain(long g)
{
	return g < 0 ? 0 : g > (32767L << 15) ? 32767L << 15 : g;
}

/* np points from q, the first at i, a step st (2^dec) on, into o two a
   word (the first high): a run at a time up to the loop's end (where it
   goes back by span) or the sample's (past it, zeros), so that no point
   asks where it is. On a 68k a step of 1 copies words as they are (the
   68030 reads a word at an odd address too), else the pairs are made from
   their bytes (3 Dec 2026: a dense piece's high voices, every second
   point or fewer, at some 77 of the 68030's cycles a word) */
#if (defined(__mc68020__) || defined(__mc68030__)) && !defined(__mcoldfire__)
typedef unsigned short __attribute__((aligned(1))) U16AT1;
typedef unsigned long __attribute__((aligned(1))) U32AT1;
#define FAST68K 1
#endif
static void put_points(unsigned short *o, const signed char *q, long i, long st, int dec, long np, int looped,
		       long le, long span, long len)
{
	unsigned hi = 0;
	int have = 0;
	if (looped)
		while (i >= le)
			i -= span;
	while (np > 0) {
		long run;
		const unsigned char *u;
		if (i >= len) {
			if (looped) {
				while (i >= le)
					i -= span;
				continue;
			}
			/* (past the sample's end: silence) */
			if (have) {
				*o++ = (unsigned short)(hi << 8);
				have = 0;
				np--;
			}
			for (; np > 1; np -= 2)
				*o++ = 0;
			if (np)
				*o = 0;
			return;
		}
		run = (len - i + st - 1) >> dec;
		if (run > np)
			run = np;
		u = (const unsigned char *)q + i;
		i += run << dec;
		np -= run;
		if (have) {
			*o++ = (unsigned short)(hi << 8 | u[0]);
			u += st;
			run--;
			have = 0;
		}
#ifdef FAST68K
		if (st == 1) {
			long nl = run >> 2;
			const U32AT1 *u4 = (const U32AT1 *)(const void *)u;
			U32AT1 *o4 = (U32AT1 *)(void *)o;
			for (; nl > 0; nl--)
				*o4++ = *u4++;
			o = (unsigned short *)(void *)o4;
			u = (const unsigned char *)(const void *)u4;
			if (run & 2) {
				*o++ = *(const U16AT1 *)(const void *)u;
				u += 2;
			}
		} else
#endif
		{
			long n2 = run >> 1, st2 = st << 1;
			for (; n2 > 0; n2--, u += st2)
				*o++ = (unsigned short)((unsigned)u[0] << 8 | u[st]);
		}
		if (run & 1) {
			hi = u[0];
			have = 1;
		}
	}
	if (have)
		*o = (unsigned short)(hi << 8);
}

/* (a voice's slot in the cache: the first place in it free of the
   others', its size; 0 none) */
static int c_alloc(GMSD_CACHE *c, int k, unsigned size)
{
	static const unsigned short lo[2] = { GMSD_C1, GMSD_C3 }, hi[2] = { GMSD_C2, GMSD_C4 };
	int r, j;
	for (r = 0; r < 2; r++) {
		unsigned at = lo[r];
		while (at + size <= hi[r]) {
			for (j = 0; j < GMSD_VOICES; j++)
				if (j != k && c->size[j] && c->at[j] < at + size && at < (unsigned)c->at[j] + c->size[j])
					break;
			if (j == GMSD_VOICES) {
				c->at[k] = (unsigned short)at;
				c->size[k] = (unsigned short)size;
				return 1;
			}
			at = (unsigned)c->at[j] + c->size[j];
		}
	}
	return 0;
}

static int write_blk(GMSYN *s, GMSD_CACHE *c, const unsigned char *pool, const signed char *pts8, unsigned short *w)
{
	const short *base = (const short *)(const void *)(pool + s->g->o_smp);
	int nw = 2, nv = 0, k;
	gms_block_ctl(s, GMSD_N);
	/* the loops' pieces first, GMSD_LOADW words at most (a crowded
	   block's room the voices' else, and no loop ever kept: some voices
	   left out of a block or two for it, then their headers alone) */
	if (c) {
		int lw = 0;
		for (k = 0; k < s->voices; k++) {
			GMS_VOICE *v = &s->v[k];
			long n;
			unsigned short *h;
			if (!c->size[k] || c->sent[k] >= c->size[k] || !v->on || c->age[k] != v->age)
				continue;	/* (a new note's slot: from its voice's turn below) */
			n = c->size[k] - c->sent[k];
			if (n > GMSD_PTS)
				n = GMSD_PTS;
			if (nv >= GMSD_VOICES || nw + GMSD_LHEAD + n / 2 > GMSD_WORDS || lw + GMSD_LHEAD + n / 2 > GMSD_LOADW)
				break;
			h = w + nw;
			h[0] = (unsigned short)(k | GMSD_LOAD);
			h[1] = (unsigned short)c->sent[k];
			h[2] = (unsigned short)n;
			h[3] = (unsigned short)(v->le - v->ls);
			h[4] = c->at[k];
			h[5] = c->tag[k];
			put_points(h + GMSD_LHEAD, pts8 + ((const short *)(const void *)v->w - base), v->ls + c->sent[k], 1, 0,
				   n, 1, v->le, v->le - v->ls, v->le);
			c->sent[k] += n;
			nw += GMSD_LHEAD + (int)(n / 2);
			lw += GMSD_LHEAD + (int)(n / 2);
			nv++;
			c->loads++;
		}
	}
	for (k = 0; k < s->voices; k++) {
		GMS_VOICE *v = &s->v[k];
		unsigned long end, sfrac, sinc;
		long np, gl, gr, first, span;
		int looped, dec = 0;
		if (!v->on) {
			if (c && c->age[k])
				c->age[k] = c->size[k] = 0;
			continue;
		}
		looped = v->le > v->ls;
		span = v->le - v->ls;
		end = (v->frac & 0xffffUL) + v->inc * GMSD_N;
		gl = clamp_gain(v->gl + v->dgl * GMSD_N);
		gr = clamp_gain(v->gr + v->dgr * GMSD_N);
		first = (long)((const short *)(const void *)v->w - base);
		if (c) {
			/* (its note's loop a slot, a new note's: its points sent
			   after the voices', a piece a block) */
			int ok = looped && span >= GMSD_CMIN && span <= GMSD_CMAX;
			if (c->age[k] != v->age) {
				c->age[k] = v->age;
				c->size[k] = 0;
				c->sent[k] = 0;
				if (ok && c_alloc(c, k, (unsigned)(span + 2) & ~1U))
					c->tag[k] = ++c->ntag;
			} else if (ok && !c->size[k] && c_alloc(c, k, (unsigned)(span + 2) & ~1U)) {
				c->sent[k] = 0;
				c->tag[k] = ++c->ntag;
			}
			if (c->size[k] && c->sent[k] >= c->size[k] && v->pos >= v->ls && (long)(v->inc >> 16) < span) {
				if (nv < GMSD_VOICES && nw + GMSD_CHEAD <= GMSD_WORDS) {
					unsigned short *h = w + nw;
					h[0] = (unsigned short)(k | GMSD_CACHED);
					h[1] = (unsigned short)(v->frac & 0xffffUL);
					h[2] = (unsigned short)(v->inc >> 16);
					h[3] = (unsigned short)(v->inc & 0xffffUL);
					h[4] = (unsigned short)(gl >> 15);
					h[5] = (unsigned short)(gr >> 15);
					h[6] = (unsigned short)(v->pos - v->ls);
					h[7] = c->tag[k];
					nw += GMSD_CHEAD;
					nv++;
					c->cached++;
				} else
					s->left++;
				goto moved;
			}
		}
		/* the points the block reaches; where more than the DSP holds,
		   every 2^dec-th of them, the step and the place in those */
		sfrac = v->frac & 0xffffUL;
		sinc = v->inc;
		np = (long)(end >> 16) + 2;
		while (np > GMSD_PTS && dec < 3) {
			dec++;
			sinc = v->inc >> dec;
			sfrac = (((unsigned long)(v->pos & ((1L << dec) - 1)) << 16) | (v->frac & 0xffffUL)) >> dec;
			np = (long)((sfrac + sinc * GMSD_N) >> 16) + 2;
		}
		if (np <= GMSD_PTS && nv < GMSD_VOICES && nw + GMSD_HEAD + (np + 1) / 2 <= GMSD_WORDS) {
			unsigned short *h = w + nw;
			long at = v->pos & ~((1L << dec) - 1);
			h[0] = (unsigned short)k;
			h[1] = (unsigned short)(sfrac & 0xffffUL);
			h[2] = (unsigned short)(sinc >> 16);
			h[3] = (unsigned short)(sinc & 0xffffUL);
			h[4] = (unsigned short)(gl >> 15);
			h[5] = (unsigned short)(gr >> 15);
			h[6] = (unsigned short)np;
			/* (the points the block reaches, the loop unrolled; past a
			   sample's end with no loop, silence; two a word, each
			   word written once: w is the DMA's ring, in ST RAM, slow
			   for a 68030 to read back) */
			put_points(w + nw + GMSD_HEAD, pts8 + first, at, 1L << dec, dec, np, looped, v->le, span,
				   looped ? v->le : v->len);
			nw += GMSD_HEAD + (int)((np + 1) / 2);
			nv++;
		} else
			s->left++;
moved:
		/* its place and gains as the block leaves them */
		v->pos += (long)(end >> 16);
		v->frac = end & 0xffffUL;
		v->gl = gl;
		v->gr = gr;
		if (v->pos >= v->le) {
			if (!looped) {
				gms_voice_off(s, v);
				if (c)
					c->age[k] = c->size[k] = 0;
				continue;
			}
			while (v->pos >= v->le)
				v->pos -= span;
		}
	}
	w[0] = GMSD_MAGIC;
	w[1] = (unsigned short)nv;
	s->to_upd -= GMSD_N;
	return nw;
}

int gmsd_write(GMSYN *s, const unsigned char *pool, const signed char *pts8, unsigned short *w)
{
	return write_blk(s, 0, pool, pts8, w);
}

int gmsd_write_c(GMSYN *s, GMSD_CACHE *c, const unsigned char *pool, const signed char *pts8, unsigned short *w)
{
	return write_blk(s, c, pool, pts8, w);
}

/* (the DSP's model: the tests' and the host's alone, not SYNTH.OVL's,
   whose 68060 code has no 64-bit multiply) */
#ifndef SYNTHOVL_VERSION
void gmsd_dsp_reset(GMSD_DSP *d)
{
	int k;
	for (k = 0; k < GMSD_VOICES; k++) {
		d->gl[k] = d->gr[k] = 0;
		d->seen[k] = 0;
		d->sl_at[k] = d->sl_len[k] = d->sl_tag[k] = 0;
		d->sl_have[k] = -1;
	}
}

/* (a 16-bit word as the DSP's w16 takes it: signed) */
static long s16(unsigned short x)
{
	return (long)(short)x;
}

/* (a voice's points or a piece's, as the DSP holds the count: 2 to
   GMSD_PTS, $8000 up the most) */
static int clamp_np(unsigned short x)
{
	long n = s16(x);
	return n < 0 || n > GMSD_PTS ? GMSD_PTS : n < 2 ? 2 : (int)n;
}

static long sat24(long long x)
{
	return x > 8388607 ? 8388607 : x < -8388608 ? -8388608 : (long)x;
}

/* (a >> b of a signed value: the DSP's a1, floor) */
static long long fl(long long a, int b)
{
	return a >= 0 ? a >> b : -((-a + (1LL << b) - 1) >> b);
}

void gmsd_dsp(GMSD_DSP *d, const unsigned short *w, long *lr)
{
	long L[GMSD_N], R[GMSD_N], P[GMSD_PTS];
	unsigned char now[GMSD_VOICES];
	int nv = w[0] == GMSD_MAGIC ? w[1] : 0, p = 2, v, k;
	for (k = 0; k < GMSD_N; k++)
		L[k] = R[k] = 0;
	for (k = 0; k < GMSD_VOICES; k++)
		now[k] = 0;
	if (nv > GMSD_VOICES)
		nv = 0;
	for (v = 0; v < nv; v++) {
		int id = w[p] & (GMSD_VOICES - 1), np = w[p + 6], j, cached = 0;
		long gl = d->seen[id] ? d->gl[id] : 0, gr = d->seen[id] ? d->gr[id] : 0;
		long tl = (long)w[p + 4] << 8, tr = (long)w[p + 5] << 8, sl, sr, cat = 0, clen = 0;
		long long ph = (long long)w[p + 1] << 8, inc = ((long long)w[p + 2] << 24) | ((long long)w[p + 3] << 8);
		if (w[p] & GMSD_CACHED) {
			/* a voice in its loop, the loop kept: rendered where its
			   load came whole, its tag the same, its place and step
			   within the loop; else not in the block */
			long len = d->sl_len[id], place = s16(w[p + 6]), step = s16(w[p + 2]);
			int ok = d->sl_have[id] == ((len + 2) & ~1L) && d->sl_tag[id] == s16(w[p + 7]) && place >= 0 &&
				 place < len && step >= 0 && step < len;
			p += GMSD_CHEAD;
			if (!ok)
				continue;
			cached = 1;
			cat = d->sl_at[id];
			clen = len;
			ph = ((long long)place << 24) | ph;
			inc = ((long long)step << 24) | ((long long)w[p - GMSD_CHEAD + 3] << 8);
		} else if (w[p] & GMSD_LOAD) {
			/* a piece of a voice's loop, kept: a new load's (its first
			   point 0) the slot's place, size and tag; each piece in
			   turn, wholly in the cache's memory */
			long off = s16(w[p + 1]), len = s16(w[p + 3]), at = s16(w[p + 4]), tag = s16(w[p + 5]), size;
			int n = clamp_np(w[p + 2]);
			size = (len + 2) & ~1L;
			int ok = !(n & 1) && len >= GMSD_CMIN && len <= GMSD_CMAX && off >= 0 && off + n <= size &&
				 ((at >= GMSD_C1 && at + size <= GMSD_C2) || (at >= GMSD_C3 && at + size <= GMSD_C4));
			if (off == 0) {
				d->sl_at[id] = at;
				d->sl_len[id] = len;
				d->sl_tag[id] = tag;
				d->sl_have[id] = ok ? 0 : -1;
			}
			if (ok && d->sl_at[id] == at && d->sl_len[id] == len && d->sl_tag[id] == tag && d->sl_have[id] == off) {
				for (j = 0; j < n; j++) {
					unsigned short ww = w[p + GMSD_LHEAD + (j >> 1)];
					signed char b = (signed char)((j & 1) ? ww & 0xff : ww >> 8);
					d->y[at + off + j] = (long)b * 32768L;
				}
				d->sl_have[id] += n;
			}
			p += GMSD_LHEAD + (n + 1) / 2;
			continue;
		}
		if (np > GMSD_PTS)
			np = GMSD_PTS;
		if (np < 2)
			np = 2;		/* (a damaged block's: the DSP's the same) */
		for (j = 0; !cached && j < np; j++) {
			unsigned short ww = w[p + GMSD_HEAD + (j >> 1)];
			signed char b = (signed char)((j & 1) ? ww & 0xff : ww >> 8);
			P[j] = (long)b * 32768L;	/* (Q23, halved: two points' difference fits) */
		}
		/* the gains: a step each GMSD_CHUNK samples, from where the last
		   block left them to its end (the CPU's engine's way too) */
		sl = (long)fl((long long)tl - gl, 2);
		sr = (long)fl((long long)tr - gr, 2);
		for (k = 0; k < GMSD_N; k++) {
			long idx = (long)(ph >> 24), f = (long)((ph & 0xffffff) >> 1), s0, s1, x;
			if (cached) {
				s0 = d->y[cat + idx];
				s1 = d->y[cat + idx + 1];
			} else {
				if (idx + 1 >= np)
					idx = np - 2;	/* (gmsd_write's count holds it within) */
				s0 = P[idx];
				s1 = P[idx + 1];
			}
			x = s0 + (long)fl((long long)(s1 - s0) * f, 23);
			L[k] = sat24((long long)L[k] + fl((long long)x * gl, 23));
			R[k] = sat24((long long)R[k] + fl((long long)x * gr, 23));
			if (k % GMSD_CHUNK == GMSD_CHUNK - 1) {
				gl += sl;
				gr += sr;
			}
			ph += inc;
			if (cached && (ph >> 24) >= clen)
				ph -= (long long)clen << 24;
		}
		d->gl[id] = tl;
		d->gr[id] = tr;
		now[id] = 1;
		if (!cached)
			p += GMSD_HEAD + (np + 1) / 2;
	}
	for (k = 0; k < GMSD_VOICES; k++) {
		d->seen[k] = now[k];
		if (!now[k])
			d->gl[k] = d->gr[k] = 0;
	}
	for (k = 0; k < GMSD_N; k++) {
		lr[2 * k] = L[k];
		lr[2 * k + 1] = R[k];
	}
}

void gmsd_up(long *prev, const long *lr, long *out)
{
	int j, c;
	for (j = 0; j < GMSD_N; j++)
		for (c = 0; c < 2; c++) {
			long a = lr[2 * j + c], m = (long)fl((long long)prev[c] + a, 1);
			out[4 * j + c] = sat24(2LL * m);
			out[4 * j + 2 + c] = sat24(2LL * a);
			prev[c] = a;
		}
}
#endif
