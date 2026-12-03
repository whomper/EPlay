/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * test_route.c - where the matrix sends the sound (atari/sndroute.h): the
 * Falcon's own output (the codec) only on its own clock, or on an external
 * clock with no FDI's driver; on the FDI's clock the DSP port alone, a WAV
 * or AIFF played by the DMA at its own rate as much as an MP3 (the codec on
 * the FDI's clock plays white noise).
 */
#include <stdio.h>
#include "sndroute.h"

int main(void)
{
	static const struct {
		int ext, fdi, dac;
		const char *what;
	} t[] = {
		{ 0, 0, 1, "the Falcon's clock, no FDI: the codec" },
		{ 0, 1, 1, "the Falcon's clock, the FDI there (a rate it hasn't): the codec" },
		{ 1, 0, 1, "an external clock alone (a CAC): the codec, as Cubase Audio" },
		{ 1, 1, 0, "the FDI's clock (a WAV, an AIFF or an MP3 at 44.1 or 48 kHz): the port alone" },
	};
	int i, bad = 0;
	for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) {
		int got = snd_to_dac(t[i].ext, t[i].fdi);
		printf("%s  %s\n", got == t[i].dac ? "ok  " : "FAIL", t[i].what);
		bad += got != t[i].dac;
	}
	printf(bad ? "test_route: %d failed\n" : "test_route: all passed\n", bad);
	return bad != 0;
}
