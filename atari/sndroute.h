/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * sndroute.h - where the matrix sends the sound: the Falcon's own output
 * (the codec, DAC) or the DSP port alone (EXTOUT).
 *
 * The codec runs on the clock the matrix gives it. On the Falcon's own
 * clock it plays the sound; on the FDI's clock (44.1 or 48 kHz from its
 * receiver) it plays white noise (0.9, an MP3; 3 Dec 2026, a WAV or AIFF
 * played by the DMA at its own rate). So with the FDI's driver there the
 * port alone takes a sound on the external clock, whichever way it is
 * played; an external clock with no FDI's driver (a clock alone, such as
 * Cubase Audio's CAC: nothing digital to take the port's sound) the codec
 * too, as Cubase Audio plays there.
 */
#ifndef SNDROUTE_H
#define SNDROUTE_H

/* 1 when the codec takes the sound: ext, the external clock; fdi, the FDI's driver answers */
static inline int snd_to_dac(int ext, int fdi)
{
	return !ext || !fdi;
}

#endif
