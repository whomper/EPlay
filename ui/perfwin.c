/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * perfwin.c - the Performance window (View > Performance; 3 Dec 2026 as
 * the Load window, named again 4 Dec 2026): how much of the processor
 * (68030, 68000 or ColdFire) and of the Falcon's DSP the music takes, and
 * the music ready ahead, a cyan bar on a scale of 1, 2, 5, 10, 20, 30 s
 * and on over the most seen this play (4 Dec 2026: the queue's whole size,
 * some 500 s of a station, left the bar a sliver). The window itself is
 * common's (ui/loadwin.c, from this file's, 1.72, decided 6 Dec 2026):
 * this gives it EPlay's rows, its figures once a second from play_load,
 * and EPLAY.INF's LOADWINDOW=x,y,open,line.
 */
#include <stdio.h>
#include <string.h>
#include "tos.h"
#include "gem.h"
#include "ui.h"
#include "prefs.h"
#include "play.h"
#include "loadwin.h"
#include "perfwin.h"

/* the rows: the processor's, the DSP's (a Falcon's) with what it does
   under it, the music ready */
static LW_ROW pw_rows[3];
static int pw_nrows, has_dsp;
static long pw_cap, pw_seen;		/* the queue's whole, the most ahead seen in it */

static const char *cpu_name(void)
{
#ifdef EPLAY_FB
	return "ColdFire";
#elif defined(EPLAY_ST)
	return "68000";
#else
	long c = get_cookie(0x5F435055L);	/* '_CPU' */
	return c >= 60 ? "68060" : c >= 40 ? "68040" : c >= 30 ? "68030" : c >= 20 ? "68020" : "68000";
#endif
}

static void look(void)
{
	PLAYLOAD l;
	char s[32], f[16], g[16], e[12], d[96];
	long ms, most;
	int lead = pw_nrows - 1;
	play_load(&l);
	snprintf(d, sizeof(d), "EPLAY load cpu %d dsp %d (%s) lead %ld of %ld\n", l.cpu, l.dsp, l.dsp_what, l.lead_ms,
		 l.lead_most);
	nf_debug(d);		/* (the rigs': nothing without NatFeats) */
	lw_meter(0, l.cpu, 0, 0);
	if (has_dsp) {
		if (l.voices > 0)
			snprintf(s, sizeof(s), "synth: %d of %d voices", l.voices, l.of);
		else if (l.dsp_what[0])
			snprintf(s, sizeof(s), "%s", l.dsp_what);
		else
			snprintf(s, sizeof(s), "%s", l.cpu < 0 ? "" : "not in use");
		lw_sub(1, s);
		lw_meter(1, l.dsp, 0, 0);
	}
	ms = l.lead_ms >= 0 ? l.lead_ms / 100 * 100 : -1;	/* (tenths of a second: drawn when they change) */
	if (l.lead_most != pw_cap || l.lead_ms < 0) {		/* (another play, or none) */
		pw_cap = l.lead_most;
		pw_seen = 0;
	}
	if (l.lead_ms > pw_seen)
		pw_seen = l.lead_ms;
	most = lw_scale_ms(pw_seen, pw_cap);
	snprintf(d, sizeof(d), "EPLAY load scale %ld\n", most);
	nf_debug(d);
	if (ms < 0) {
		snprintf(f, sizeof(f), "  -");
		snprintf(g, sizeof(g), "  -");
	} else {
		snprintf(f, sizeof(f), "%2ld.%ld s", ms / 1000, ms % 1000 / 100);
		snprintf(g, sizeof(g), "%ld.%lds", ms / 1000, ms % 1000 / 100);
	}
	if (most >= 60000 && !(most % 60000))
		snprintf(e, sizeof(e), "%ld min", most / 60000);
	else
		snprintf(e, sizeof(e), "%ld s", (most + 500) / 1000);
	lw_bar(lead, ms, most, f, g, most > 0 ? e : 0);
	lw_foot(l.cpu < 0 ? "Nothing plays." :
		l.voices > 0 && l.voices < l.of ? "Fewer voices for now: the oldest give way." : "Click for one line.");
}

static LW_DEF def = {
	pw_rows, 0, 13, "EPLAY load", "Nothing plays.", look, play_load_watch, draw_forget, settings_loadwindow,
	settings_set_loadwindow, settings_loadwindow_line, settings_set_loadwindow_line
};

int loadw_open(void)
{
	if (!lw_is_open()) {
#if defined(EPLAY_ST) || defined(EPLAY_FB)
		has_dsp = 0;
#else
		has_dsp = (get_cookie(0x5F4D4348L) >> 16) == 3;	/* '_MCH': a Falcon */
#endif
		pw_nrows = 0;
		memset(pw_rows, 0, sizeof(pw_rows));
		pw_rows[pw_nrows].kind = LW_METER;
		pw_rows[pw_nrows++].label = cpu_name();
		if (has_dsp) {
			pw_rows[pw_nrows].kind = LW_METER;
			pw_rows[pw_nrows].label = "DSP";
			pw_rows[pw_nrows++].sub = 1;
		}
		pw_rows[pw_nrows].kind = LW_BAR;
		pw_rows[pw_nrows].label = "Music ready";
		pw_rows[pw_nrows++].small = "Ready";
		def.nrows = pw_nrows;
		def.lab_cols = (short)(has_dsp ? 23 : 13);	/* ("synth: 16 of 16 voices"; "Music ready") */
		pw_cap = -1;
		pw_seen = 0;
	}
	return lw_open(&def);
}

void loadw_close(void)
{
	lw_close();
}

int loadw_is_open(void)
{
	return lw_is_open();
}

int loadw_message(short *msg)
{
	return lw_message(msg);
}

void loadw_step(void)
{
	lw_step();
}

void loadw_quitting(void)
{
	lw_quitting();
}

int loadw_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m))
{
	return lw_button(ev, idle, msg);
}
