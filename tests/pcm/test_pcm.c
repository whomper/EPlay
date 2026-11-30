/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * test_pcm.c - src/pcm.c against sox: each FILE is probed (its rate,
 * channels and bits must be RATE CH BITS) and made 16-bit stereo, and
 * that must equal RAW, sox's own 16-bit stereo of it (no dither). An IMA
 * ADPCM WAV's blocks are decoded first (pcm_adpcm_block), as play.c reads
 * them, then made stereo: sox's decoding, bit for bit.
 *
 *     test_pcm FILE RAW RATE CH BITS
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pcm.h"

int main(int argc, char **argv)
{
	static unsigned char buf[8 << 20], raw[8 << 20];
	static short out[4 << 20], wide[16 << 20], dec[4 << 20];
	PCMFMT f;
	const char *why;
	FILE *fp;
	long n, nr, i, bad = 0;

	if (argc != 6)
		return 2;
	fp = fopen(argv[1], "rb");
	n = (long)fread(buf, 1, sizeof(buf), fp);
	fclose(fp);
	fp = fopen(argv[2], "rb");
	nr = (long)fread(raw, 1, sizeof(raw), fp);
	fclose(fp);
	if (!pcm_probe(buf, n, &f, &why)) {
		printf("%s: not taken: %s\n", argv[1], why);
		return 1;
	}
	if (f.rate != atol(argv[3]) || f.channels != atoi(argv[4]) || f.bits != atoi(argv[5])) {
		printf("%s: %ld Hz %d ch %d bits, not %s %s %s\n", argv[1], f.rate, f.channels, f.bits,
		       argv[3], argv[4], argv[5]);
		return 1;
	}
	/* (an ADPCM file's frames are fact's, its own length: sox decodes the
	   last block whole, its padding too) */
	if (f.adpcm ? f.frames * 4 > nr || nr / 4 - f.frames >= f.spb : f.frames * 4 != nr) {
		printf("%s: %ld frames, sox has %ld\n", argv[1], f.frames, nr / 4);
		return 1;
	}
	if (f.adpcm) {
		/* (its blocks decoded in turn, the last one short; then the
		   samples as the queue holds them, the machine's own order) */
		static const unsigned short one = 1;
		const unsigned char *src = buf + f.data;
		long got = 0, left = n - f.data;
		while (got < f.frames && left > 0) {
			long b = left < f.align ? left : f.align, k = pcm_adpcm_block(&f, src, b, dec + got * f.channels);
			if (k <= 0)
				break;
			got += k;
			src += b;
			left -= b;
		}
		if (got < f.frames) {
			printf("%s: %ld frames decoded, %ld in it\n", argv[1], got, f.frames);
			return 1;
		}
		f.big = !*(const unsigned char *)&one;
		memcpy(buf + f.data, dec, (size_t)f.frames * f.bytes);
	}
	pcm_convert(&f, buf + f.data, out, f.frames);
	for (i = 0; i < f.frames * 2; i++) {
		short s = (short)(raw[2 * i] | raw[2 * i + 1] << 8);	/* sox: little-endian */
		if (s != out[i] && !bad++)
			printf("%s: sample %ld: %d, sox %d\n", argv[1], i, out[i], s);
	}
	/* the sound ring's four tracks: the same words, the other six as they were */
	for (i = 0; i < f.frames * 8; i++)
		wide[i] = (short)(0x5a5a ^ i);
	pcm_convert_to(&f, buf + f.data, wide, f.frames, 8);
	for (i = 0; i < f.frames * 8; i++) {
		short want = (i & 7) < 2 ? out[i / 8 * 2 + (i & 7)] : (short)(0x5a5a ^ i);
		if (wide[i] != want && !bad++)
			printf("%s: four tracks, word %ld: %d, not %d\n", argv[1], i, wide[i], want);
	}
	printf("%-24s %s%s %6ld Hz %d ch %2d bits %6ld frames: %s\n", strrchr(argv[1], '/') + 1,
	       f.kind == PCM_WAV ? "WAV " : "AIFF", f.adpcm ? " ADPCM" : "", f.rate, f.channels, f.bits, f.frames,
	       bad ? "DIFFERENT" : "the same");
	return bad != 0;
}
