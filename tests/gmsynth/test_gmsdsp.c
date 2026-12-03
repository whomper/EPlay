/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * test_gmsdsp.c GM16: the synth on the DSP (src/gmsdsp.c): the blocks the
 * 68030 writes and the DSP's C model on them, against the CPU's engine on
 * the same notes: a held flute note's pitch and level, a short piece's
 * likeness (8-bit points and the control a block at a time: alike, not
 * the same), every block within the DMA's words, and random MIDI bytes
 * with nothing broken (ASan/UBSan).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gmsdsp.h"

#define RATE 24585
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL  " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static GMSET g;
static GMSYN cpu, dsp;
static GMSD_DSP model;
static unsigned char *pool;
static signed char *pts8;
static unsigned short blk[GMSD_WORDS];
static short a[2 * RATE * 4], b[2 * RATE * 4];
static int most_words;

#include "gmsdref.c"

static void both(const unsigned char *m, int n)
{
	gms_midi(&cpu, m, n);
	gms_midi(&dsp, m, n);
}

static void m3(int x, int y, int z)
{
	unsigned char m[3];
	m[0] = (unsigned char)x;
	m[1] = (unsigned char)y;
	m[2] = (unsigned char)z;
	both(m, 3);
}

static void m2(int x, int y)
{
	unsigned char m[2];
	m[0] = (unsigned char)x;
	m[1] = (unsigned char)y;
	both(m, 2);
}

/* n samples (a multiple of GMSD_N) from both: the CPU's and the model's */
static void run(long at, long n)
{
	long k, lr[2 * GMSD_N];
	gms_render(&cpu, a + 2 * at, (int)n);
	for (k = 0; k < n; k += GMSD_N) {
		int i, nw = gmsd_write(&dsp, pool, pts8, blk);
		if (nw > most_words)
			most_words = nw;
		gmsd_dsp(&model, blk, lr);
		for (i = 0; i < 2 * GMSD_N; i++) {
			long x = lr[i] >> 7;	/* (the DSP's half scale, its top 16 bits twice) */
			b[2 * (at + k) + i] = (short)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
		}
	}
}

static double tone(const short *x, int n, double *rms)
{
	/* (the zero crossings' rate, the left channel) */
	int k, c = 0;
	double t = 0;
	for (k = 1; k < n; k++) {
		if (x[2 * (k - 1)] < 0 && x[2 * k] >= 0)
			c++;
		t += (double)x[2 * k] * x[2 * k];
	}
	*rms = sqrt(t / n);
	return (double)c * RATE / n;
}

int main(int argc, char **argv)
{
	FILE *f;
	long n;
	const char *why;
	double fa, fb, ra, rb, dot = 0, aa = 0, bb = 0;
	int k;
	if (argc < 2 || !(f = fopen(argv[1], "rb")))
		return 2;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	pool = calloc((size_t)n + 16, 1);
	if (fread(pool, 1, (size_t)n, f) != (size_t)n || !gm_open(&g, pool, n, &why))
		return 2;
	fclose(f);
	gms_prepare(&g, pool);
	pts8 = malloc((size_t)g.points + 16);
	gmsd_points8(&g, pool, pts8);
	gms_init(&cpu, &g, RATE, GMSD_VOICES);
	gms_init(&dsp, &g, RATE, GMSD_VOICES);
	gmsd_dsp_reset(&model);

	/* a flute's C6 held: the same pitch, the level within 1 dB */
	m2(0xc0, 73);
	m3(0x90, 84, 100);
	run(0, RATE / 64 * 64);
	fa = tone(a + RATE, RATE / 2, &ra);
	fb = tone(b + RATE, RATE / 2, &rb);
	printf("the flute: CPU %.1f Hz rms %.0f, the DSP's model %.1f Hz rms %.0f\n", fa, ra, fb, rb);
	CHECK(fabs(fa - fb) < 2 && fb > 1000, "the flute's pitch: %.1f against %.1f Hz", fb, fa);
	CHECK(fabs(20 * log10(rb / ra)) < 1, "the flute's level: %.1f dB from the CPU's", 20 * log10(rb / ra));
	m3(0x80, 84, 0);

	/* a piece: a piano chord, strings, a melody, the drums */
	gms_reset(&cpu);
	gms_reset(&dsp);
	m2(0xc0, 0);
	m2(0xc1, 48);
	m3(0x90, 48, 90);
	m3(0x90, 55, 90);
	m3(0x90, 64, 90);
	for (k = 0; k < 8; k++) {
		static const int mel[] = { 60, 62, 64, 65, 67, 69, 71, 72 };
		m3(0x91, mel[k], 100);
		m3(0x99, k % 2 ? 38 : 36, 110);
		m3(0x99, 42, 80);
		run((long)k * 6144, 6144);
		m3(0x81, mel[k], 0);
	}
	for (k = 0; k < 2 * 8 * 6144; k++) {
		dot += (double)a[k] * b[k];
		aa += (double)a[k] * a[k];
		bb += (double)b[k] * b[k];
	}
	printf("the piece: the DSP's model against the CPU's, correlation %.3f, level %.1f dB; a block at most %d words of %d\n",
	       dot / sqrt(aa * bb + 1), 10 * log10((bb + 1) / (aa + 1)), most_words, GMSD_WORDS);
	CHECK(dot / sqrt(aa * bb + 1) > 0.9, "the piece: correlation %.3f", dot / sqrt(aa * bb + 1));
	CHECK(most_words <= GMSD_WORDS, "a block of %d words", most_words);

	/* the copying (3 Dec 2026: runs between the loop's ends, words as
	   they are) against 1.67's, a point at a time: the same words, block
	   for block, through a dense piece of high notes, bends and stealing */
	{
		static GMSYN x, y;
		static unsigned short bx[GMSD_WORDS], by[GMSD_WORDS];
		static const int progs[] = { 48, 52, 89, 0, 73, 19, 61, 40, 16, 24, 32, 56, 65, 71, 53, 91 };
		unsigned long r = 7;
		long j, diff = 0, blocks = 0;
		gms_init(&x, &g, RATE, GMSD_VOICES);
		gms_init(&y, &g, RATE, GMSD_VOICES);
		for (j = 0; j < 6000; j++) {
			unsigned char m[3];
			int nx, ny;
			r = r * 1103515245UL + 12345UL;
			if (j % 7 == 0) {
				m[0] = (unsigned char)(0xc0 | (r >> 8 & 15));
				m[1] = (unsigned char)progs[r >> 12 & 15];
				gms_midi(&x, m, 2);
				gms_midi(&y, m, 2);
			} else if (j % 11 == 0) {
				m[0] = (unsigned char)(0xe0 | (r >> 8 & 15));
				m[1] = (unsigned char)(r >> 12 & 0x7f);
				m[2] = (unsigned char)(r >> 20 & 0x7f);
				gms_midi(&x, m, 3);
				gms_midi(&y, m, 3);
			} else {
				m[0] = (unsigned char)((r >> 30 ? 0x90 : 0x80) | (r >> 8 & 15));
				m[1] = (unsigned char)(24 + (r >> 12) % 104);
				m[2] = (unsigned char)(1 + (r >> 20) % 127);
				gms_midi(&x, m, 3);
				gms_midi(&y, m, 3);
			}
			nx = gmsd_write(&x, pool, pts8, bx);
			ny = ref_write(&y, pool, pts8, by);
			blocks++;
			if (nx != ny || memcmp(bx, by, (size_t)nx * 2))
				diff++;
		}
		printf("the copying against 1.67's: %ld of %ld blocks differ\n", diff, blocks);
		CHECK(diff == 0, "the copying: %ld blocks differ from 1.67's", diff);
	}

	/* the loops kept on the DSP (gmsd_write_c, 3 Dec 2026): notes low
	   enough that every point is sent (no 2^dec) sound the same, bit for
	   bit, as without; a dense high piece much alike, fewer words; a lost
	   block of loads the one note silent, the rest the same */
	{
		static GMSYN x, y, z;
		static short zo[2 * GMSD_N];
		double sxz = 0, syz = 0, szz = 0;
		static GMSD_CACHE c;
		static GMSD_DSP dx, dy;
		static unsigned short bx[GMSD_WORDS], by[GMSD_WORDS];
		long lx[2 * GMSD_N], ly[2 * GMSD_N], j, differ = 0, wx = 0, wy = 0, same = 0;
		double sxy = 0, sxx = 0, syy = 0;
		int k, pass, dec;
		for (pass = 0; pass < 2; pass++) {
			unsigned char m[3];
			gms_init(&x, &g, RATE, 16);
			gms_init(&y, &g, RATE, 16);
			gms_init(&z, &g, RATE, 16);
			memset(&c, 0, sizeof(c));
			gmsd_dsp_reset(&dx);
			gmsd_dsp_reset(&dy);
			for (k = 0; k < 8; k++) {
				m[0] = (unsigned char)(0xc0 | k);
				m[1] = (unsigned char)(pass ? (k * 11 + 48) & 127 : k * 9 + 16);
				gms_midi(&x, m, 2);
				gms_midi(&y, m, 2);
				gms_midi(&z, m, 2);
			}
			for (j = 0; j < 1500; j++) {
				if (j % 20 == 0) {
					k = (int)(j / 20);
					m[0] = (unsigned char)(0x90 | (k & 7));
					m[1] = (unsigned char)(pass ? 60 + (k * 7) % 36 : 40 + (k * 5) % 24);
					m[2] = 100;
					gms_midi(&x, m, 3);
					gms_midi(&y, m, 3);
					gms_midi(&z, m, 3);
				}
				if (j % 20 == 10 && j > 200) {
					k = (int)(j / 20) - 10;
					m[0] = (unsigned char)(0x80 | (k & 7));
					m[1] = (unsigned char)(pass ? 60 + (k * 7) % 36 : 40 + (k * 5) % 24);
					m[2] = 0;
					gms_midi(&x, m, 3);
					gms_midi(&y, m, 3);
					gms_midi(&z, m, 3);
				}
				/* (a block where a voice's points are more than the DSP
				   holds: without the loops kept, every second one sent,
				   not alike bit for bit) */
				dec = 0;
				for (k = 0; k < y.voices; k++)
					if (y.v[k].on && (long)(((y.v[k].frac & 0xffffUL) + y.v[k].inc * GMSD_N) >> 16) + 2 >
							     GMSD_PTS)
						dec = 1;
				wx += gmsd_write_c(&x, &c, pool, pts8, bx);
				wy += gmsd_write(&y, pool, pts8, by);
				CHECK(bx[1] <= GMSD_VOICES, "the loops kept: %d entries", bx[1]);
				gmsd_dsp(&dx, bx, lx);
				gmsd_dsp(&dy, by, ly);
				gms_render(&z, zo, GMSD_N);
				for (k = 0; k < 2 * GMSD_N; k++) {
					sxz += (double)(lx[k] >> 7) * zo[k];
					syz += (double)(ly[k] >> 7) * zo[k];
					szz += (double)zo[k] * zo[k];
				}
				if (!dec)
					same++;
				for (k = 0; k < 2 * GMSD_N; k++) {
					if (lx[k] != ly[k] && !dec)
						differ++;
					sxy += (double)lx[k] * ly[k];
					sxx += (double)lx[k] * lx[k];
					syy += (double)ly[k] * ly[k];
				}
			}
			if (!pass) {
				printf("the loops kept, a low piece: %ld samples differing in %ld blocks with every point sent, "
				       "%lu loads, %lu cached entries; %ld words a block against %ld\n", differ, same, c.loads,
				       c.cached, wx / 1500, wy / 1500);
				CHECK(differ == 0 && same > 500 && c.cached > 1000, "the loops kept: %ld samples differ, %lu cached",
				      differ, c.cached);
			} else {
				double rx = sxz / sqrt(sxx / 16384 * szz + 1), ry = syz / sqrt(syy / 16384 * szz + 1);
				printf("the loops kept, a high piece: against the CPU's engine, correlation %.4f (without: "
				       "%.4f); %lu loads, %lu cached entries; %ld words a block against %ld\n", rx, ry, c.loads,
				       c.cached, wx / 1500, wy / 1500);
				CHECK(rx > 0.9 && rx >= ry && wx < wy, "the loops kept, high: correlation %.4f (without %.4f), "
				      "words %ld against %ld", rx, ry, wx, wy);
			}
			differ = 0;
			sxy = sxx = syy = sxz = syz = szz = 0;
			wx = wy = 0;
		}
	}

	/* fewer voices (gms_most, 3 Dec 2026): the oldest notes end, a let-go
	   one before them, the rest sound on; new notes keep within it */
	{
		static GMSYN z;
		int k, n, oldest_ended = 1, j;
		unsigned char m[3];
		gms_init(&z, &g, RATE, 16);
		m[0] = 0xc0;
		m[1] = 48;
		gms_midi(&z, m, 2);
		for (k = 0; k < 12; k++) {
			m[0] = 0x90;
			m[1] = (unsigned char)(60 + k);
			m[2] = 100;
			gms_midi(&z, m, 3);
		}
		m[0] = 0x80;
		m[1] = 71;	/* (the newest let go) */
		m[2] = 0;
		gms_midi(&z, m, 3);
		gms_most(&z, 6);
		for (k = n = 0; k < z.voices; k++) {
			GMS_VOICE *v = &z.v[k];
			int ended = v->on && v->eg1st == EG_RELEASE && v->eg1inc == 0;
			if (v->on && !ended && v->eg1st != EG_OFF)
				n++;
			if (v->on && v->note < 60 + 5 && !ended)
				oldest_ended = 0;
			if (v->on && v->note == 71 && !ended)
				oldest_ended = 0;
		}
		CHECK(n == 6, "fewer voices: %d sounding, not 6", n);
		CHECK(oldest_ended, "fewer voices: not the let-go and the oldest ended");
		for (k = 0; k < 4; k++) {
			m[0] = 0x90;
			m[1] = (unsigned char)(80 + k);
			m[2] = 100;
			gms_midi(&z, m, 3);
		}
		for (j = 0; j < 40; j++)
			gmsd_write(&z, pool, pts8, blk);
		CHECK(z.live == 6, "fewer voices: %d still on after their ramps, not 6", z.live);
		gms_most(&z, 16);
	}

	/* random MIDI bytes: nothing broken */
	{
		unsigned long x = 99;
		long j, lr[2 * GMSD_N];
		for (j = 0; j < 100000; j++) {
			unsigned char m[3];
			x = x * 1103515245UL + 12345UL;
			m[0] = (unsigned char)(0x80 | (x >> 16 & 0x7f));
			m[1] = (unsigned char)(x >> 8 & 0x7f);
			m[2] = (unsigned char)(x >> 24 & 0x7f);
			gms_midi(&dsp, m, 3);
			if (j % 50 == 0) {
				int nw = gmsd_write(&dsp, pool, pts8, blk);
				CHECK(nw <= GMSD_WORDS, "random: %d words", nw);
				gmsd_dsp(&model, blk, lr);
			}
		}
	}
	printf("%s\n", fails ? "gmsdsp: FAILED" : "gmsdsp: all passed");
	return fails != 0;
}
