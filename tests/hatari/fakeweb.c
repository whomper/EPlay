/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * fakeweb.c - EWeb's stand-in for play_test.py's back case (the round
 * trip with EWeb, guidelines 4.6: EPlay alone, the stand-in this repo's).
 * Started by EPlay at its Quit (--back=C:\FAKEWEB.PRG on a single-tasking
 * AES), it says its command line on the emulator's console ("FAKEWEB
 * tail: ...") and in C:\FAKEWEB.TXT, and ends.
 */
#include <string.h>
#include "tos.h"
#include "gem.h"

long nf_on = 1;

int main(void)
{
	static char line[160];
	const unsigned char *t = (const unsigned char *)_BasePage + 0x80;	/* p_cmdlin */
	long fh;
	int n = t[0] < 126 ? t[0] : 126;
	appl_init();
	strcpy(line, "FAKEWEB tail: ");
	memcpy(line + strlen(line), t + 1, (size_t)n);
	line[14 + n] = 0;
	strcat(line, "\n");
	nf_debug(line);
	fh = Fcreate("C:\\FAKEWEB.TXT", 0);
	if (fh >= 0) {
		Fwrite((short)fh, (long)strlen(line), line);
		Fclose((short)fh);
	}
	appl_exit();
	return 0;
}
