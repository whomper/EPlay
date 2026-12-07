/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * termapp.c - EPlay's part of the terminate handler (common's term.c,
 * from EPlay's own, 1.72): in supervisor mode, after the tick is put away
 * and before the sound is, the host port's interrupt as it was and the DSP
 * given back where EPlay holds it (Dsp_Unlock), or where an album art's
 * decode does. A tester's CT60 under FreeMiNT, 15 Nov 2026, found the
 * sound and the DSP still locked after a crash, until a reboot.
 */
#include "tos.h"
#include "hostirq.h"
#include "term.h"
#include "dsplock.h"
#include "pic.h"

volatile short dsp_held;

void term_app(void)
{
	hostirq_term();
	if (dsp_held)
		dsp_unlock();
	/* (common's: the DSP given back where an album art's decode holds it,
	   dspjpeg.c's own note; weak, absent where no picture code is linked) */
	if (pic_dsp_give_back)
		pic_dsp_give_back();
	nf_debug("EPLAY term: the DSP given back\n");	/* (the rigs': a crash's end too) */
}
