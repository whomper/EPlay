/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * gmsdref.c - gmsd_write as 1.67 had it (a point at a time), the
 * reference its faster copying is held to word for word (test_gmsdsp.c
 * includes it)
 */
static long ref_clamp(long g)
{
	return g < 0 ? 0 : g > (32767L << 15) ? 32767L << 15 : g;
}

static int ref_write(GMSYN *s, const unsigned char *pool, const signed char *pts8, unsigned short *w)
{
	const short *base = (const short *)(const void *)(pool + s->g->o_smp);
	int nw = 2, nv = 0, k;
	gms_block_ctl(s, GMSD_N);
	for (k = 0; k < s->voices; k++) {
		GMS_VOICE *v = &s->v[k];
		unsigned long end, sfrac, sinc;
		long np, gl, gr, first, j, span;
		int looped, dec = 0;
		if (!v->on)
			continue;
		looped = v->le > v->ls;
		span = v->le - v->ls;
		end = (v->frac & 0xffffUL) + v->inc * GMSD_N;
		gl = ref_clamp(v->gl + v->dgl * GMSD_N);
		gr = ref_clamp(v->gr + v->dgr * GMSD_N);
		first = (long)((const short *)(const void *)v->w - base);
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
			{
				unsigned short *o = w + nw + GMSD_HEAD;
				const signed char *q = pts8 + first;
				long i = at, st = 1L << dec, le = v->le, len = looped ? le : v->len, todo = np;
				if (looped)
					while (i >= le)
						i -= span;
				if (st == 1 && i + np <= len) {
					/* (most blocks: a point a step, no loop's end or
					   sample's in it: the points as they are, a word
					   at a time where they start on one) */
					const unsigned char *u = (const unsigned char *)q + i;
					long nh = np >> 1;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
					if (!((unsigned long)u & 1)) {	/* (a 68k's words: the first byte high) */
						const unsigned short *u2 = (const unsigned short *)(const void *)u;
						for (j = 0; j < nh; j++)
							*o++ = *u2++;
					} else
#endif
						for (j = 0; j < nh; j++, u += 2)
							*o++ = (unsigned short)((unsigned)u[0] << 8 | u[1]);
					if (np & 1)
						*o = (unsigned short)((unsigned)((const unsigned char *)q)[i + np - 1] << 8);
					todo = 0;	/* (done: the loop below passed over) */
				}
				for (j = 0; j < todo; j += 2) {
					unsigned hi, lo = 0;
					/* (the DMA's words big-endian: the first point high) */
					hi = i < len ? (unsigned char)q[i] : 0;
					i += st;
					if (looped)
						while (i >= le)
							i -= span;
					if (j + 1 < np) {
						lo = i < len ? (unsigned char)q[i] : 0;
						i += st;
						if (looped)
							while (i >= le)
								i -= span;
					}
					*o++ = (unsigned short)(hi << 8 | lo);
				}
			}
			nw += GMSD_HEAD + (int)((np + 1) / 2);
			nv++;
		}
		/* its place and gains as the block leaves them */
		v->pos += (long)(end >> 16);
		v->frac = end & 0xffffUL;
		v->gl = gl;
		v->gr = gr;
		if (v->pos >= v->le) {
			if (!looped) {
				gms_voice_off(s, v);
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
