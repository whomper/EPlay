/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * prefs.c - (once settings.c) Settings and EPLAY.INF (settings.h). One page, so no sidebar:
 * a sentence on what Output is, then its three choices as radio buttons
 * (Erez, 2 Nov 2026: the choices need no notes). (Quality, Normal and
 * High, was the second: chosen by itself since 4 Nov 2026, Erez.) A
 * choice the machine hasn't is greyed: the FDI without its driver, the
 * DSP without a DSP.
 * (The 68030 is no longer a choice: Erez, 3 Nov 2026, as no 68030 keeps up
 * with MP3; an INF's OUTPUT=68030 reads as Auto.) The INF is written
 * as EPLAY.IN$ first and renamed over EPLAY.INF (the guidelines, 2.3), both
 * named in lowercase, as every file of the family's (6.6: MiNT's ext2).
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "tos.h"
#include "gem.h"
#include "dialog.h"
#include "settings.h"
#include "inf.h"
#include "snd.h"
#include "snddsp.h"
#include "elog.h"
#include "play.h"
#include "prefs.h"
#include "rgain.h"
#include "alert.h"
#include "midiplay.h"
#include "medialib.h"
#include "libhost.h"

static int output = OUT_AUTO;
static int volume = VOL_FULL, volume_saved = VOL_FULL;	/* the bar's (0 to VOL_FULL), saved at the end */
static char add_dir[FP_PATH], recent[FP_RECENT][FP_PATH];	/* the Add files dialog's */
static int recent_dirty;
static int mini, mini_saved;		/* the mini player (View > Mini player), saved at the end */
static short win[4], win_saved[4];	/* the window's place (WINDOW=x,y,w,h; D43): 0 wide, none */
static short font_[2] = { 1, 0 }, font_saved[2] = { 1, 0 };	/* FONT=id,points (Options > Font...; 1 the system font) */
static short lwin[5], lwin_saved[5];	/* the library window's (LIBWINDOW=x,y,w,h,open; Erez, 30 Nov 2026): [2] 0 none */
static short ldwin[5], ldwin_saved[5];	/* the Performance window's (LOADWINDOW=x,y,open,one line; 3 and 4 Dec 2026): [3] 1 when kept, [4] its one line (BSS: the 68030's pads) */
static short mwin[3], mwin_saved[3];	/* the mini player's own (MINIWINDOW=x,y; Erez, 21 Nov 2026): [2] 1 when kept */
static int log_on;			/* LOG=: Options > Write a log (guidelines 6.5): off until ticked */
static char gsdslow[12];		/* GSDSLOW=: the version whose synth on the DSP this 68030 couldn't keep up with */
static long gsdbusy = -1;
static int gsdtest;		/* GSDTEST=: the rigs' (read, never written). 1: the synth's PLAY not sent, the DSP silent; 2: 32 empty blocks (no GMSD_MAGIC) before its first, as a real Falcon's matrix gives the DSP zeros before the DMA plays */		/* GSDBUSY=: the rigs' (read, never written): the synth on the DSP's limit, % */
static long stallat;			/* STALLAT=: the rigs' (read, never written). ms: an MP3 on the DSP taken as stalled there, once */
static long crashat;			/* CRASHAT=: the rigs' (read, never written). ms: EPlay ends there by an illegal instruction, playing, to try term.c; -ms: at interrupt time (a VBL routine of its), as TOS ends it */
static int vgmcpu;			/* VGMCPU=: the rigs' (read, never written). 1: on a 68060, a VGM's chips made on the CPU though the DSP is there (phase 11) */
static int mp3cpu;			/* MP3CPU=: the rigs' (read, never written). 1: on a 68060 with its FPU, MP3 on the CPU (MP3FPU.OVL) though the DSP is there: Hatari's DSP can't be taken away under EmuTOS */
static int dma8low = 1;		/* DMA8LOW=: the rigs' (read, never written): the TT's or STE's underruns at which a WAV goes on at a lower rate (0: at once) */
static int vgmlow = 256;		/* VGMLOW=: the rigs' (read, never written): the DSP's ring's least lead (words) under which a VGM goes on at a lower rate */
static long diskkbs;			/* DISKKBS=: the rigs' (read, never written). KB/s: a file read no faster than a real disk (Hatari's is at once) */
static int rigset = -1;			/* RIGSET=: the rigs' (read, never written). The page Settings opens on, then the next at each opening (settings_test.py) */
static int qlate = 1;			/* QLATE=: the rigs' (read, never written). 1: Normal at the first granule late past the start (3 let a heavy file crackle six times first: Erez, 5 Nov 2026) */
static int shuffle, shuffle_saved, repeat, repeat_saved;	/* the Play menu's, saved at the end */
static int klist, klist_saved;	/* EPLAY.M3U written at the last quit (KEPT=) */
static const char *const rnames[3] = { "OFF", "ALL", "ONE" };
#define NOUT 3
static const char *const names[NOUT] = { "AUTO", "FDI", "DSP" };
static const char *const labels[NOUT] = { "Auto", "FDI", "DSP" };
/* phase 7: how a station is reached (the Options menu: Direct connection
   or Through the Gateway; Erez, 8 Nov 2026), the Gateway's address and
   port (Settings), and the last stations opened (Open URL). The INF's keys
   are the family's: FALCON= (1: Direct connection), GATE=, GATEPORT= */
static int gateway, gateway_saved;
/* ReplayGain (phase 8b, Erez, 9 Nov 2026): Auto by default */
#define NRG 4
static int rgain = RG_AUTO;
static const char *const rg_names[NRG] = { "OFF", "TRACK", "ALBUM", "AUTO" };
static const char *const rg_labels[NRG] = { "Off", "Track", "Album", "Auto" };
/* MIDI files (decided 26 Nov 2026): the internal synth or the MIDI
   port; the synth by default where the edition has it */
#define NMIDI 2
#ifdef EPLAY_ST
static int midi_out = MIDI_PORT;
#else
static int midi_out = MIDI_SYNTH;
#endif
static const char *const mid_names[NMIDI] = { "SYNTH", "PORT" };
static const char *const mid_labels[NMIDI] = { "Synth", "MIDI port" };
static char gate[64];
static long gateport = 8580;	/* (the radio service's port: Erez, 8 Nov 2026) */
static char urls[URL_RECENT][URL_MAX];
static URLHIST urlhist = { &urls[0][0], URL_RECENT, URL_MAX };	/* (common's urlhist: urls[] its entries) */
static char url_typed[URL_MAX];	/* Open URL's field as last typed (URLTYPED=) */
static char find[96];			/* Find station's last search (FIND=) */
static int urls_dirty, gate_dirty;
/* the library (decided 28 Nov 2026): the platform (0 none, else
   ml_adapter(LIBRARY - 1)) and who is signed in where; only the key the
   sign-in gave is kept, never the password */
static int libplat;
static ML_ACCOUNT libacct = { "", "", "", "", "", 192, 0 };

#define INF_MAX 8192		/* (ten stations' addresses: up to 2.5 KB) */
static char inf[INF_MAX], *inf2, *inf3;	/* (the two a save writes into: taken for it) */
static long inf_n;

static void inf_path(char *p, int n, const char *file)
{
	snprintf(p, (size_t)n, "%s%s", app_dir(), file);
}

/* the machine has it (a choice it hasn't is greyed, and Auto plays) */
static int has(int out)
{
	switch (out) {
	case OUT_FDI:
		return snd_fdi;
	case OUT_DSP:
		return (get_cookie(0x5F534E44L) & 8) != 0 && !SND_XB;	/* _SND bit 3: the DSP (not with the XBIOS's sound alone) */
	}
	return 1;
}

static int inf_read;

void settings_read(void)
{
	char path[200], v[4];
	long h;
	inf_path(path, sizeof(path), "eplay.inf");
	inf_n = 0;
	inf_read = 1;
	h = Fopen(path, 0);
	if (h < 0) {
		inf_path(path, sizeof(path), "eplay.in$");	/* (a save cut short after the old one went) */
		h = Fopen(path, 0);
	}
	if (h >= 0) {
		long r = Fread((short)h, INF_MAX - 1, inf);
		Fclose((short)h);
		inf_n = r > 0 ? r : 0;
	}
	/* NATFEATS=1 (the rigs', never written; not in Settings): the
	   emulator's console looked for only then, before EPlay's first line
	   (decided 15 Nov 2026: for the tests, with no effect outside them).
	   Else nf_debug does nothing
	   and no machine runs NatFeats' probe */
	if (inf_get(inf, inf_n, "NATFEATS", v, sizeof(v)) && v[0] == '1')
		nf_on = 1;
	/* SNDXBIOS=1 (the rigs', never written): the sound through the XBIOS's
	   calls alone, as on a machine with no Atari sound of its own (phase
	   11, step 4), before snd_init */
	if (inf_get(inf, inf_n, "SNDXBIOS", v, sizeof(v)) && v[0] == '1')
		snd_xb_want = 1;
#ifdef EPLAY_FB
	/* MP3FB=0, 1 or 2 (a tester's, never written): the FireBee's MP3
	   decoder named, minimp3, EPlay's in integers, or with the EMAC, in
	   place of the fastest (cmp3fb.c) */
	{
		extern int cmp3fb_force;
		if (inf_get(inf, inf_n, "MP3FB", v, sizeof(v)) && v[0] >= '0' && v[0] <= '2')
			cmp3fb_force = v[0] - '0';
	}
#endif
}

void settings_load(void)
{
	char v[16];
	int i;
	if (!inf_read)
		settings_read();
	if (inf_get(inf, inf_n, "OUTPUT", v, sizeof(v)))
		for (i = 0; i < NOUT; i++)
			if (!strcmp(v, names[i]))
				output = i;
	if (inf_get(inf, inf_n, "VOLUME", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9') {
		volume = atoi(v);
		if (!strchr(v, '/')) {
			/* (1.45 and before: 0 to 16, 1.5 dB a step: the nearest of
			   1.46's 24 logarithmic steps) */
			int a = 16 - (volume > 16 ? 16 : volume), best = VOL_FULL, k;
			for (k = VOL_FULL; k >= 1; k--)
				if (abs(play_vol_att(k) - a) < abs(play_vol_att(best) - a))
					best = k;
			volume = volume <= 0 ? 0 : best;
		}
		if (volume > VOL_FULL)
			volume = VOL_FULL;
		volume_saved = volume;
	}
	inf_get(inf, inf_n, "ADDDIR", add_dir, sizeof(add_dir));
	for (i = 0; i < FP_RECENT; i++) {
		char k[12];
		snprintf(k, sizeof(k), "FOLDER%d", i + 1);
		inf_get(inf, inf_n, k, recent[i], FP_PATH);
	}
	if (inf_get(inf, inf_n, "MINI", v, sizeof(v)))
		mini = mini_saved = v[0] == '1';
	if (inf_get(inf, inf_n, "WINDOW", v, sizeof(v))) {
		long a[4];
		char *p = v, *e;
		int i, k = 0;
		for (i = 0; i < 4; i++) {
			a[i] = strtol(p, &e, 10);
			if (e == p)
				break;
			k++;
			p = *e == ',' ? e + 1 : e;
		}
		if (k == 4 && a[2] > 0 && a[3] > 0)
			for (i = 0; i < 4; i++)
				win[i] = win_saved[i] = (short)a[i];
	}
	if (inf_get(inf, inf_n, "LIBWINDOW", v, sizeof(v))) {
		long a[5];
		char *p = v, *e;
		int i, k = 0;
		for (i = 0; i < 5; i++) {
			a[i] = strtol(p, &e, 10);
			if (e == p)
				break;
			k++;
			p = *e == ',' ? e + 1 : e;
		}
		if (k == 5 && a[2] > 0 && a[3] > 0)
			for (i = 0; i < 5; i++)
				lwin[i] = lwin_saved[i] = (short)a[i];
	}
	if (inf_get(inf, inf_n, "FONT", v, sizeof(v))) {
		char *e;
		long id = strtol(v, &e, 10), pt = *e == ',' ? strtol(e + 1, 0, 10) : 0;
		if (id >= 1 && id < 32767 && pt >= 0 && pt < 200) {
			font_[0] = font_saved[0] = (short)id;
			font_[1] = font_saved[1] = (short)pt;
		}
	}
	if (inf_get(inf, inf_n, "LOADWINDOW", v, sizeof(v))) {
		long a[4];
		char *p = v, *e;
		int i, k = 0;
		for (i = 0; i < 4; i++) {
			a[i] = strtol(p, &e, 10);
			if (e == p)
				break;
			k++;
			p = *e == ',' ? e + 1 : e;
		}
		if (k >= 3 && a[0] >= 0 && a[1] >= 0 && a[0] < 32767 && a[1] < 32767) {
			for (i = 0; i < 3; i++)
				ldwin[i] = ldwin_saved[i] = (short)a[i];
			ldwin[3] = ldwin_saved[3] = 1;
			ldwin[4] = ldwin_saved[4] = (short)(k == 4 && a[3] == 1);	/* (1.69's three: the full window) */
		}
	}
	if (inf_get(inf, inf_n, "MINIWINDOW", v, sizeof(v))) {
		char *e;
		long mx = strtol(v, &e, 10), my;
		if (e != v && *e == ',') {
			char *f = e + 1;
			my = strtol(f, &e, 10);
			if (e != f) {
				mwin[0] = mwin_saved[0] = (short)mx;
				mwin[1] = mwin_saved[1] = (short)my;
				mwin[2] = mwin_saved[2] = 1;
			}
		}
	}
	if (inf_get(inf, inf_n, "QLATE", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9')
		qlate = atoi(v);
	if (inf_get(inf, inf_n, "RIGSET", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9')
		rigset = atoi(v);
	if (inf_get(inf, inf_n, "DISKKBS", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9')
		diskkbs = atoi(v);
	if (inf_get(inf, inf_n, "VGMLOW", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9')
		vgmlow = atoi(v);
	if (inf_get(inf, inf_n, "DMA8LOW", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9')
		dma8low = atoi(v);
	if (inf_get(inf, inf_n, "MP3CPU", v, sizeof(v)))
		mp3cpu = v[0] == '1';
	if (inf_get(inf, inf_n, "LOG", v, sizeof(v)))
		log_on = v[0] == '1';
	inf_get(inf, inf_n, "GSDSLOW", gsdslow, sizeof(gsdslow));
	if (inf_get(inf, inf_n, "GSDBUSY", v, sizeof(v)))
		gsdbusy = atol(v);
	if (inf_get(inf, inf_n, "GSDTEST", v, sizeof(v)))
		gsdtest = (int)atol(v);
	if (inf_get(inf, inf_n, "STALLAT", v, sizeof(v)) && ((v[0] >= '0' && v[0] <= '9') || v[0] == '-'))
		stallat = atol(v);	/* (less than 0: the DSP failing as its stream starts, once) */
	if (inf_get(inf, inf_n, "CRASHAT", v, sizeof(v)) && ((v[0] >= '0' && v[0] <= '9') || v[0] == '-'))
		crashat = atol(v);	/* (less than 0: at interrupt time, play.c's crash_vbl) */
	if (inf_get(inf, inf_n, "VGMCPU", v, sizeof(v)))
		vgmcpu = v[0] == '1';
	if (inf_get(inf, inf_n, "SHUFFLE", v, sizeof(v)))
		shuffle = shuffle_saved = v[0] == '1';
	if (inf_get(inf, inf_n, "REPEAT", v, sizeof(v)))
		for (i = 0; i < 3; i++)
			if (!strcmp(v, rnames[i]))
				repeat = repeat_saved = i;
	if (inf_get(inf, inf_n, "FALCON", v, sizeof(v)))
		gateway = gateway_saved = v[0] == '0';
	inf_get(inf, inf_n, "GATE", gate, sizeof(gate));
	if (inf_get(inf, inf_n, "GATEPORT", v, sizeof(v)) && atol(v) > 0 && atol(v) < 65536)
		gateport = atol(v);
	for (i = 0; i < URL_RECENT; i++) {
		char k[12];
		snprintf(k, sizeof(k), "URL%d", i + 1);
		inf_get(inf, inf_n, k, urls[i], URL_MAX);
	}
	inf_get(inf, inf_n, "URLTYPED", url_typed, URL_MAX);
	inf_get(inf, inf_n, "FIND", find, sizeof(find));
	if (inf_get(inf, inf_n, "LIBRARY", v, sizeof(v)) && atoi(v) > 0)
		libplat = atoi(v);
	inf_get(inf, inf_n, "LIBSERVER", libacct.server, sizeof(libacct.server));
	inf_get(inf, inf_n, "LIBUSER", libacct.user, sizeof(libacct.user));
	inf_get(inf, inf_n, "LIBUID", libacct.uid, sizeof(libacct.uid));
	inf_get(inf, inf_n, "LIBKEY", libacct.token, sizeof(libacct.token));
	inf_get(inf, inf_n, "LIBDEVICE", libacct.device, sizeof(libacct.device));
	if (inf_get(inf, inf_n, "LIBKBPS", v, sizeof(v)) && (atoi(v) == 128 || atoi(v) == 320))
		libacct.kbps = atoi(v);
	if (inf_get(inf, inf_n, "LIBVIEW", v, sizeof(v)))
		libacct.views = atoi(v) & 31;
	if (inf_get(inf, inf_n, "KEPT", v, sizeof(v)))
		klist = klist_saved = v[0] == '1';
	if (inf_get(inf, inf_n, "SYSFSEL", v, sizeof(v)))
		filepick_system = v[0] == '1';
	if (inf_get(inf, inf_n, "MIDI", v, sizeof(v)))
		for (i = 0; i < NMIDI; i++)
			if (!strcmp(v, mid_names[i]))
				midi_out = i;
	if (inf_get(inf, inf_n, "REPLAYGAIN", v, sizeof(v))) {
		int i;
		for (i = 0; i < NRG; i++)
			if (!strcmp(v, rg_names[i]))
				rgain = i;
	}
}

int settings_mp3cpu(void)
{
	return mp3cpu;
}

int settings_vgmcpu(void)
{
	return vgmcpu;
}

extern const char app_version[];
static void save(void);

int settings_gsd_slow(void)
{
	return gsdslow[0] && !strcmp(gsdslow, app_version);
}

void settings_set_gsd_slow(void)
{
	snprintf(gsdslow, sizeof(gsdslow), "%s", app_version);
	save();
}

int settings_gsdtest(void)
{
	return gsdtest;
}

long settings_gsdbusy(long dflt)
{
	return gsdbusy >= 0 ? gsdbusy : dflt;
}

long settings_stallat(void)
{
	return stallat;
}

long settings_crashat(void)
{
	return crashat;
}

long settings_diskkbs(void)
{
	return diskkbs;
}

int settings_qlate(void)
{
	return qlate;
}

int settings_vgmlow(void)
{
	return vgmlow;
}

int settings_dma8low(void)
{
	return dma8low;
}

static void save_in(void);

/* (8 KB less of the program's own memory: a stock Falcon under NVDI keeps
   the room a menu needs: the hub, 4 Nov 2026) */
static void save(void)
{
	inf2 = malloc(2 * INF_MAX);
	if (!inf2)
		return;
	inf3 = inf2 + INF_MAX;
	save_in();
	free(inf2);
	inf2 = inf3 = 0;
}

static void save_in(void)
{
	static const char note[] =
	    "; Output: how EPlay plays the music. AUTO (the FDI if its driver answers,\r\n"
	    "; else the DSP), FDI or DSP\r\n";
	static const char mnote[] = "; Mini player: 1 for the bar alone (View > Mini player), 0 with the list\r\n";
	static const char vnote[] =
	    "; Volume: 0 (silent) to 16 (full), steps of 1.5 dB; as the bar was left\r\n";
	char path[200], tmp[200], vs[8];
	long n = inf_set(inf, inf_n, "OUTPUT", names[output], note, inf2, INF_MAX), h;
	if (n < 0)
		return;
	snprintf(vs, sizeof(vs), "%d/%d", volume, VOL_FULL);	/* (the scale: 1.46's 24 steps) */
	n = inf_set(inf2, n, "VOLUME", vs, vnote, inf3, INF_MAX);
	if (n < 0)
		return;
	memcpy(inf2, inf3, (size_t)n);	/* (the folders' keys start from inf2) */
	{
		/* the Add files dialog's folders, a key at a time between the two
		   buffers, ending in inf2 */
		static const char dnote[] = "; Add files: the folder it opens at, and the last folders added from\r\n";
		char *a = inf2, *b = inf3, *t;
		int i;
		for (i = -1; i < FP_RECENT && n >= 0; i++) {
			char k[12];
			if (i < 0)
				n = inf_set(a, n, "ADDDIR", add_dir, dnote, b, INF_MAX);
			else {
				snprintf(k, sizeof(k), "FOLDER%d", i + 1);
				n = inf_set(a, n, k, recent[i], 0, b, INF_MAX);
			}
			t = a;
			a = b;
			b = t;
		}
		if (n < 0)
			return;
		if (a != inf2)
			memcpy(inf2, a, (size_t)n);
	}
	n = inf_set(inf2, n, "MINI", mini ? "1" : "0", mnote, inf3, INF_MAX);
	if (n < 0)
		return;
	if (win[2] > 0) {
		static const char wnote[] = "; The window's place: x,y,width,height (the full window's, not the mini player's)\r\n";
		char ws[32];
		snprintf(ws, sizeof(ws), "%d,%d,%d,%d", win[0], win[1], win[2], win[3]);
		n = inf_set(inf3, n, "WINDOW", ws, wnote, inf2, INF_MAX);
		if (n < 0)
			return;
		memcpy(inf3, inf2, (size_t)n);
	}
	if (font_[0] != 1 || font_saved[0] != 1) {
		static const char fnote[] = "; The lists' and the title's font (Options > Font...): its VDI id (1 the system font), its points\r\n";
		char fs[16];
		snprintf(fs, sizeof(fs), "%d,%d", font_[0], font_[1]);
		n = inf_set(inf3, n, "FONT", fs, fnote, inf2, INF_MAX);
		if (n < 0)
			return;
		memcpy(inf3, inf2, (size_t)n);
	}
	if (lwin[2] > 0) {
		static const char lwnote[] = "; The library window's place: x,y,width,height, and 1 if it was open at the end\r\n";
		char ws[40];
		snprintf(ws, sizeof(ws), "%d,%d,%d,%d,%d", lwin[0], lwin[1], lwin[2], lwin[3], lwin[4]);
		n = inf_set(inf3, n, "LIBWINDOW", ws, lwnote, inf2, INF_MAX);
		if (n < 0)
			return;
		memcpy(inf3, inf2, (size_t)n);
	}
	if (ldwin[3]) {
		static const char ldnote[] = "; The Performance window's place: x,y, 1 if it was open at the end, 1 if one line\r\n";
		char ws[32];
		snprintf(ws, sizeof(ws), "%d,%d,%d,%d", ldwin[0], ldwin[1], ldwin[2], ldwin[4]);
		n = inf_set(inf3, n, "LOADWINDOW", ws, ldnote, inf2, INF_MAX);
		if (n < 0)
			return;
		memcpy(inf3, inf2, (size_t)n);
	}
	if (mwin[2]) {
		static const char mwnote[] = "; The mini player's place: x,y (its own, apart from the full window's)\r\n";
		char ws[24];
		snprintf(ws, sizeof(ws), "%d,%d", mwin[0], mwin[1]);
		n = inf_set(inf3, n, "MINIWINDOW", ws, mwnote, inf2, INF_MAX);
		if (n < 0)
			return;
		memcpy(inf3, inf2, (size_t)n);
	}
	{
		static const char snote[] = "; Shuffle: 1 for a random order (Play > Shuffle), 0 the list's\r\n";
		static const char rnote[] = "; Repeat: OFF, ALL (the list again) or ONE (the file again)\r\n";
		n = inf_set(inf3, n, "SHUFFLE", shuffle ? "1" : "0", snote, inf2, INF_MAX);
		if (n < 0)
			return;
		n = inf_set(inf2, n, "REPEAT", rnames[repeat], rnote, inf3, INF_MAX);
		if (n < 0)
			return;
	}
	{
		static const char gnote[] =
		    "; ReplayGain: OFF, TRACK, ALBUM or AUTO (the album's in order, the track's\r\n"
		    "; shuffled); louder only as far as the peak lets it go\r\n";
		static const char fnote[] = "; Files: 1 for the system's file selector, 0 EPlay's own (Settings)\r\n";
		static const char lnote[] = "; Write a log: 1 to keep EPLAY.LOG beside EPlay (Options > Write a log), 0 not\r\n";
		n = inf_set(inf3, n, "REPLAYGAIN", rg_names[rgain], gnote, inf2, INF_MAX);
		if (n < 0)
			return;
		n = inf_set(inf2, n, "SYSFSEL", filepick_system ? "1" : "0", fnote, inf3, INF_MAX);
		if (n < 0)
			return;
		n = inf_set(inf3, n, "LOG", log_on ? "1" : "0", lnote, inf2, INF_MAX);
		if (n < 0)
			return;
		{
			static const char mnote[] = "; MIDI files: SYNTH for EPlay's own synth, PORT for the MIDI port (Settings)\r\n";
			static const char snote[] =
			    "; The synth on the DSP measured too slow on this 68030 by this version (EPlay's own: the MIDI port then)\r\n";
			static const char knote[] = "; The list kept in EPLAY.M3U for the next start: 1 kept, 0 none\r\n";
			n = inf_set(inf2, n, "MIDI", mid_names[midi_out], mnote, inf3, INF_MAX);
			if (n < 0)
				return;
			/* (EPLAY.M3U opened at the start only when it is there: a
			   missing file's Fopen cost the STE's start 60 ms) */
			n = inf_set(inf3, n, "KEPT", klist ? "1" : "0", knote, inf2, INF_MAX);
			if (n < 0)
				return;
			memcpy(inf3, inf2, (size_t)n);
			klist_saved = klist;
			if (gsdslow[0]) {
				n = inf_set(inf3, n, "GSDSLOW", gsdslow, snote, inf2, INF_MAX);
				if (n < 0)
					return;
				memcpy(inf3, inf2, (size_t)n);	/* (the keys' turns end in inf3, as before) */
			}
		}
	}
	{
		/* the stations' keys, a key at a time between the two buffers,
		   ending in inf3 */
		static const char cnote[] = "; Stations: 1 for a Direct connection, 0 Through the Gateway (Options menu)\r\n";
		static const char gnote[] = "; Through the Gateway: its address and port (Settings)\r\n";
		static const char unote[] = "; Open URL: the last stations opened\r\n";
		char *a = inf3, *b = inf2, *t, ps[8];
		int i;
		static const char lnote[] =
		    "; Library: 0 none, 1 Jellyfin; its server, the user signed in, the key the sign-in\r\n"
		    "; gave (never the password), this Atari's name to it, its MP3's kbit/s (Settings),\r\n"
		    "; the tabs shown as a gallery (Artists 1, Albums 2, Playlists 4, Songs 8, Podcasts 16)\r\n";
		char lp[8], lk[8];
		snprintf(ps, sizeof(ps), "%ld", gateport);
		snprintf(lp, sizeof(lp), "%d", libplat);
		snprintf(lk, sizeof(lk), "%d", libacct.kbps);
		for (i = -12; i < URL_RECENT && n >= 0; i++) {
			char k[12];
			if (i == -12)
				n = inf_set(a, n, "LIBRARY", lp, lnote, b, INF_MAX);
			else if (i == -11)
				n = inf_set(a, n, "LIBSERVER", libacct.server, 0, b, INF_MAX);
			else if (i == -10)
				n = inf_set(a, n, "LIBUSER", libacct.user, 0, b, INF_MAX);
			else if (i == -9)
				n = inf_set(a, n, "LIBUID", libacct.uid, 0, b, INF_MAX);
			else if (i == -8)
				n = inf_set(a, n, "LIBKEY", libacct.token, 0, b, INF_MAX);
			else if (i == -7)
				n = inf_set(a, n, "LIBDEVICE", libacct.device, 0, b, INF_MAX);
			else if (i == -6) {
				char lv[8];
				snprintf(lv, sizeof(lv), "%d", libacct.views);
				n = inf_set(a, n, "LIBKBPS", lk, 0, b, INF_MAX);
				/* (the library's tabs shown as a gallery, a bit each:
				   Artists 1, Albums 2, Playlists 4, Songs 8, Podcasts 16) */
				if (n >= 0)
					n = inf_set(a, n, "LIBVIEW", lv, 0, b, INF_MAX);
			}
			else if (i == -5)
				n = inf_set(a, n, "FIND", find, 0, b, INF_MAX);
			else if (i == -4)
				n = inf_set(a, n, "URLTYPED", url_typed, 0, b, INF_MAX);
			else if (i == -3)
				n = inf_set(a, n, "FALCON", gateway ? "0" : "1", cnote, b, INF_MAX);
			else if (i == -2)
				n = inf_set(a, n, "GATE", gate, gnote, b, INF_MAX);
			else if (i == -1)
				n = inf_set(a, n, "GATEPORT", gateport ? ps : "", 0, b, INF_MAX);
			else {
				snprintf(k, sizeof(k), "URL%d", i + 1);
				n = inf_set(a, n, k, urls[i], i ? 0 : unote, b, INF_MAX);
			}
			t = a;
			a = b;
			b = t;
		}
		if (n < 0)
			return;
		if (a != inf3)
			memcpy(inf3, a, (size_t)n);
	}
	/* (guidelines 6.1, Erez 12 Nov 2026: the INF written only when it
	   changes: the same text as read or last written, no file touched) */
	if (n == inf_n && !memcmp(inf, inf3, (size_t)n))
		return;
	inf_path(path, sizeof(path), "eplay.inf");
	inf_path(tmp, sizeof(tmp), "eplay.in$");
	h = Fcreate(tmp, 0);
	if (h < 0)
		return;
	if (Fwrite((short)h, n, inf3) != n) {
		Fclose((short)h);
		Fdelete(tmp);
		return;
	}
	Fclose((short)h);
	Fdelete(path);			/* (TOS doesn't rename over a file) */
	if (Frename(tmp, path) < 0)
		return;
	memcpy(inf, inf3, (size_t)n);
	inf_n = n;
	volume_saved = volume;
	recent_dirty = 0;
	mini_saved = mini;
	memcpy(win_saved, win, sizeof(win));
	memcpy(mwin_saved, mwin, sizeof(mwin));
	memcpy(lwin_saved, lwin, sizeof(lwin));
	memcpy(ldwin_saved, ldwin, sizeof(ldwin));
	memcpy(font_saved, font_, sizeof(font_));
	shuffle_saved = shuffle;
	repeat_saved = repeat;
	gateway_saved = gateway;
	urls_dirty = gate_dirty = 0;
}

int settings_output(void)
{
	return has(output) ? output : OUT_AUTO;
}

const char *settings_output_name(int out)
{
	return out >= 0 && out < NOUT ? labels[out] : "?";
}

/* ---- the dialog: the family's Settings (common's settings.c, the
   guidelines' 6.1; D24, D25): Playing (Output, ReplayGain and MIDI files,
   radio buttons, a choice the machine hasn't greyed), Library, Files (the
   system's file selector or EPlay's own, the log) and Gateway (the
   family's page, 2 Dec 2026: the Direct connection tick, in step with the
   Options menu's, and the Gateway's address and port, which were on a
   page of their own, Stations) ---- */

static short d_out, d_rg, d_fsel, d_mid, d_direct;

/* the machine has it: the synth in every edition but the STE's, the port
   where the MIDI ACIA is */
static int has_midi(int m)
{
#ifdef EPLAY_ST
	return m == MIDI_PORT && mp_port();
#else
	return m == MIDI_SYNTH ? mp_synth_can() : mp_port();
#endif
}

int settings_midi(void)
{
	if (has_midi(midi_out))
		return midi_out;
	return has_midi(MIDI_SYNTH) ? MIDI_SYNTH : MIDI_PORT;
}
static char d_gate[sizeof(gate)], d_port[6];
/* the Library page (decided 28 Nov 2026): the platform, the server, the
   user, the password (for Sign in only: never kept), the MP3's bit rate.
   Sign in works on a copy, taken on OK */
static short d_lplat, d_lkbps;
static ML_ACCOUNT d_lacct;
static char d_lpass[64], d_lstate[24];
static const char *const lplat_lab[] = { "None", "Jellyfin" };
static const char *const lkbps_lab[] = { "128 kbit/s", "192 kbit/s", "320 kbit/s" };
static const int lkbps_v[] = { 128, 192, 320 };
static short f_port;

static void page_playing(SETTINGS *s, short x, short y, void *user)
{
	short r;
	int i;
	(void)y;
	(void)user;
	set_text(s, x, set_y(s, 0), "Output:");
	r = set_radio(s, x, set_y(s, 1), 9, labels, NOUT, &d_out);
	for (i = 0; i < NOUT; i++)
		if (r && !has(i))
			set_radio_enable(s, r, (short)i, 0);
	set_text(s, x, set_y(s, 3), "ReplayGain:");
	set_radio(s, x, set_y(s, 4), 9, rg_labels, NRG, &d_rg);
	/* (its label above its buttons, in line with Output's and ReplayGain's;
	   the dialog taller, so they keep clear of Cancel and OK: Erez, 28 Nov
	   2026, the two side by side looked out of line) */
	set_text(s, x, set_y(s, 6), "MIDI files:");
	r = set_radio(s, x, set_y(s, 7), 9, mid_labels, NMIDI, &d_mid);
	for (i = 0; i < NMIDI; i++)
		if (r && !has_midi(i))
			set_radio_enable(s, r, (short)i, 0);
}

/* the family's words (the guidelines' Settings, 2 Dec 2026); the STE's
   edition has no TLS (its Direct connection: http stations alone), so
   the tick alone there */
static void page_gateway(SETTINGS *s, short x, short y, void *user)
{
	(void)y;
	(void)user;
#ifdef EPLAY_ST
	set_tick(s, x, set_y(s, 0), "Direct connection", &d_direct);
#else
	set_tick(s, x, set_y(s, 0), "Direct connection: TLS on this Atari", &d_direct);
	set_text(s, (short)(x + 3), set_y(s, 1), "(68020 or better)");
#endif
	set_text(s, x, set_y(s, 3), "Through the Gateway:");
	set_text(s, x, set_y(s, 4), "Address:");
	set_long(s, (short)(x + 10), set_y(s, 4), d_gate, 30, (short)(sizeof(d_gate) - 1), 0);
	set_text(s, x, set_y(s, 5), "Port:");
	f_port = set_field(s, (short)(x + 10), set_y(s, 5), d_port, 5, '9');
}

static void lib_state(void)
{
	snprintf(d_lstate, sizeof(d_lstate), "%s", d_lacct.token[0] ? "Signed in" : "Not signed in");
}

static void lib_signin(SETTINGS *s, void *user)
{
	char why[96];
	(void)s, (void)user;
	if (!d_lplat) {
		alert(1, "[1][Choose the library's platform first.][ OK ]");
		return;
	}
	/* (the server as typed, without a / at its end) */
	{
		size_t n = strlen(d_lacct.server);
		while (n && d_lacct.server[n - 1] == '/')
			d_lacct.server[--n] = 0;
	}
	if (libh_signin(d_lplat, &d_lacct, d_lpass, why, sizeof(why))) {
		elog("Settings: signed in to the library as %s", d_lacct.user);
		snprintf(d_lstate, sizeof(d_lstate), "Signed in");
	} else {
		elog("Settings: the library's sign-in refused: %s", why);
		snprintf(d_lstate, sizeof(d_lstate), "Not signed in");
		alert(1, "[3][Not signed in: %.60s.][ OK ]", why);
	}
	memset(d_lpass, 0, sizeof(d_lpass));
}

static short o_lserver, o_lpass, o_lsign;	/* the Library page's, for the rigs' clicks (drawn) */

static void page_library(SETTINGS *s, short x, short y, void *user)
{
	(void)y;
	(void)user;
	set_text(s, x, set_y(s, 0), "Platform:");
	set_popup(s, (short)(x + 10), set_y(s, 0), 12, lplat_lab, 2, &d_lplat);
	set_text(s, x, set_y(s, 2), "Server:");
	o_lserver = set_long(s, (short)(x + 10), set_y(s, 2), d_lacct.server, 30, (short)(sizeof(d_lacct.server) - 1), 0);
	set_text(s, x, set_y(s, 3), "User:");
	set_long(s, (short)(x + 10), set_y(s, 3), d_lacct.user, 20, (short)(sizeof(d_lacct.user) - 1), 0);
	set_text(s, x, set_y(s, 4), "Password:");
	o_lpass = set_long(s, (short)(x + 10), set_y(s, 4), d_lpass, 20, (short)(sizeof(d_lpass) - 1), '*');
	o_lsign = set_button(s, (short)(x + 10), set_y(s, 5), 10, "Sign in", lib_signin, 0);
	set_text(s, (short)(x + 22), set_y(s, 5), d_lstate);
	set_text(s, x, set_y(s, 7), "Its MP3 for the Falcon:");
	set_radio(s, x, set_y(s, 8), 12, lkbps_lab, 3, &d_lkbps);
}

static void page_files(SETTINGS *s, short x, short y, void *user)
{
	(void)y;
	(void)user;
	set_tick(s, x, set_y(s, 0), "Use the system file selector", &d_fsel);
	/* (Write a log: the Options menu alone, LOG=; no Advanced page
	   and no log in Settings, the guidelines' 3.1, 3 Dec 2026) */
}

enum { P_PLAYING, P_LIBRARY, P_FILES, P_GATEWAY, P_N };

/* (the rigs' clicks on the list of pages go by where the dialog is) */
static void drawn(OBJECT *tree, short band)
{
	char l[60];
	(void)band;
	snprintf(l, sizeof(l), "EPLAY settings %d %d %d %d\n", tree[0].ob_x, tree[0].ob_y, tree[0].ob_width,
		 tree[0].ob_height);
	nf_debug(l);
	/* (and the Library page's server, password and Sign in, the
	   middle of each: lib_test.py's signin case) */
	if (o_lsign > 0 && o_lserver > 0 && o_lpass > 0) {
		short o[3], k, x, y;
		o[0] = o_lserver, o[1] = o_lpass, o[2] = o_lsign;
		for (k = 0; k < 3; k++) {
			objc_offset(tree, o[k], &x, &y);
			snprintf(l, sizeof(l), "EPLAY settings %s %d %d\n", k == 0 ? "server" : k == 1 ? "password" : "signin",
				 x + tree[o[k]].ob_width / 2, y + tree[o[k]].ob_height / 2);
			nf_debug(l);
		}
	}
}

/* an out-of-range port refused, saying what to type (D30, C21); left
   empty: the radio service's port */
static int check(SETTINGS *s, void *user)
{
	long pv = atol(d_port);
	(void)user;
	if (!d_port[0] || (pv > 0 && pv <= 65535))
		return 1;
	alert(1, "[1][The port is a number from 1 to 65535.|The Gateway's radio service listens|on 8580.][ OK ]");
	set_show(s, P_GATEWAY);
	set_focus(s, f_port);
	return 0;
}

void prefs_dialog(void)
{
	static const SET_PAGE pages[P_N] = { { "Playing", page_playing }, { "Library", page_library },
					      { "Files", page_files }, { "Gateway", page_gateway } };
	SET_DEF d;
	long pv;
	int eff = settings_output();
	d_out = (short)eff;
	d_rg = (short)rgain;
	d_mid = (short)settings_midi();
	d_fsel = filepick_system;
	d_direct = (short)!gateway;
	snprintf(d_gate, sizeof(d_gate), "%s", gate);
	snprintf(d_port, sizeof(d_port), "%ld", gateport > 0 ? gateport : 8580L);
	d_lplat = (short)(libplat >= 0 && libplat <= 1 ? libplat : 0);
	d_lacct = libacct;
	d_lkbps = (short)(libacct.kbps == 128 ? 0 : libacct.kbps == 320 ? 2 : 1);
	memset(d_lpass, 0, sizeof(d_lpass));
	lib_state();
	memset(&d, 0, sizeof(d));
	d.title = "Settings";
	d.pages = pages;
	d.npages = P_N;
	/* (the fullest page, Library's, to its row 8 from row 2, no heading
	   over a page, and a row of air above Cancel and OK: the guidelines'
	   Settings, 3 Dec 2026) */
	d.height = 18;
	d.check = check;
	if (rigset >= 0) {
		d.first = (short)(rigset % P_N);
		rigset++;
		settings_drawn = drawn;
	}
	{
		int r = settings_dialog(&d);
		elog("Settings: %d of the pages' objects in the row above the buttons or outside the pages' area",
		     settings_crowded);
		if (!r) {
			memset(d_lpass, 0, sizeof(d_lpass));
			return;
		}
	}
	memset(d_lpass, 0, sizeof(d_lpass));
	if (d_direct == gateway) {
		gateway = !d_direct;
		elog("Settings: stations %s", gateway ? "through the Gateway" : "by a Direct connection");
	}
	{
		/* the library: a key kept only for the server and user it was
		   given for */
		ML_ACCOUNT a = d_lacct;
		size_t k = strlen(a.server);
		while (k && a.server[k - 1] == '/')
			a.server[--k] = 0;
		if (strcmp(a.server, libacct.server) || strcmp(a.user, libacct.user)) {
			if (strcmp(a.token, libacct.token) == 0)
				a.token[0] = a.uid[0] = 0;	/* (changed, not signed in again) */
		}
		a.kbps = lkbps_v[d_lkbps];
		if (d_lplat != libplat || memcmp(&a, &libacct, sizeof(a))) {
			libplat = d_lplat;
			libacct = a;
			urls_dirty = 1;
			save();
			elog("Settings: the library %s, %s", lplat_lab[libplat],
			     libacct.token[0] ? "signed in" : "not signed in");
		}
	}
	pv = d_port[0] ? atol(d_port) : 8580;
	if (strcmp(d_gate, gate) || pv != gateport) {
		snprintf(gate, sizeof(gate), "%s", d_gate);
		gateport = pv;
		gate_dirty = 1;
		save();
		elog("Settings: the Gateway at %s, port %ld", gate[0] ? gate : "(none)", gateport);
	}
	if (d_rg != rgain) {
		rgain = d_rg;
		save();
		elog("Settings: ReplayGain %s", rg_labels[rgain]);
	}
	if (d_mid != settings_midi()) {
		midi_out = d_mid;
		save();
		elog("Settings: MIDI files to %s (from the next Play)", mid_labels[midi_out]);
	}
	if (d_fsel != filepick_system) {
		filepick_system = d_fsel;
		save();
		elog("Settings: the system file selector %s", filepick_system ? "on" : "off");
	}
	/* (as it was, nothing saved: an FDI chosen and its driver not loaded
	   this time stays chosen) */
	if (d_out != eff) {
		output = d_out;
		save();
		elog("Settings: output %s (from the next Play)", labels[settings_output()]);
	}
}

int settings_log(void)
{
	return log_on;
}

/* (Options > Write a log, and Settings' tick: one setting) saved at once */
void settings_set_log(int on)
{
	if ((on != 0) == log_on)
		return;
	if (!on)
		elog("Write a log: off");
	log_on = on != 0;
	elog_switch(log_on);
	if (log_on)
		elog("Write a log: on");
	save();
}

int settings_rgain(void)
{
	return rgain;
}

int settings_volume(void)
{
	return volume;
}

void settings_set_volume(int v)
{
	volume = v;
}

/* at the end: the volume saved if it changed (not at each step of the
   bar: a write each time) */
void settings_flush(void)
{
	if (volume != volume_saved || mini != mini_saved || memcmp(win, win_saved, sizeof(win)) || memcmp(mwin, mwin_saved, sizeof(mwin)) || recent_dirty ||
	    memcmp(lwin, lwin_saved, sizeof(lwin)) || memcmp(ldwin, ldwin_saved, sizeof(ldwin)) || memcmp(font_, font_saved, sizeof(font_)) ||
	    shuffle != shuffle_saved ||
	    repeat != repeat_saved || gateway != gateway_saved || urls_dirty || gate_dirty || klist != klist_saved)
		save();
}

/* the list kept in EPLAY.M3U at the last quit (Erez, 13 Dec 2026) */
int settings_kept(void)
{
	return klist;
}

void settings_set_kept(int on)
{
	klist = on != 0;
}

char *settings_add_dir(void)
{
	return add_dir;
}

char (*settings_recent(void))[FP_PATH]
{
	return recent;
}

void settings_recent_changed(void)
{
	recent_dirty = 1;
}

int settings_window(short *x, short *y, short *w, short *h)
{
	if (win[2] <= 0)
		return 0;
	*x = win[0];
	*y = win[1];
	*w = win[2];
	*h = win[3];
	return 1;
}

int settings_miniwindow(short *x, short *y)
{
	if (!mwin[2])
		return 0;
	*x = mwin[0];
	*y = mwin[1];
	return 1;
}

void settings_set_miniwindow(short x, short y)
{
	mwin[0] = x;
	mwin[1] = y;
	mwin[2] = 1;
}

int settings_libwindow(short *x, short *y, short *w, short *h)
{
	if (lwin[2] <= 0)
		return 0;
	*x = lwin[0];
	*y = lwin[1];
	*w = lwin[2];
	*h = lwin[3];
	return 1;
}

void settings_font(short *id, short *pt)
{
	*id = font_[0];
	*pt = font_[1];
}

void settings_set_font(short id, short pt)
{
	font_[0] = id;
	font_[1] = pt;
	save();			/* (at once, as Settings' OK: the guidelines' 5.3) */
}

int settings_loadwindow(short *x, short *y)
{
	if (!ldwin[3])
		return 0;
	*x = ldwin[0];
	*y = ldwin[1];
	return 1;
}

int settings_loadwindow_open(void)
{
	return ldwin[3] && ldwin[2] == 1;
}

int settings_loadwindow_line(void)
{
	return ldwin[4] == 1;
}

void settings_set_loadwindow_line(int line)
{
	ldwin[4] = (short)(line != 0);
}

void settings_set_loadwindow(short x, short y, int open)
{
	ldwin[0] = x;
	ldwin[1] = y;
	ldwin[2] = (short)(open != 0);
	ldwin[3] = 1;
}

int settings_libwindow_open(void)
{
	return lwin[2] > 0 && lwin[4] == 1;
}

void settings_set_libwindow(short x, short y, short w, short h, int open)
{
	lwin[0] = x;
	lwin[1] = y;
	lwin[2] = w;
	lwin[3] = h;
	lwin[4] = (short)(open != 0);
}

void settings_set_window(short x, short y, short w, short h)
{
	win[0] = x;
	win[1] = y;
	win[2] = w;
	win[3] = h;
}

int settings_mini(void)
{
	return mini;
}

void settings_set_mini(int on)
{
	mini = on != 0;
}

int settings_shuffle(void)
{
	return shuffle;
}

void settings_set_shuffle(int on)
{
	shuffle = on != 0;
}

int settings_repeat(void)
{
	return repeat;
}

void settings_set_repeat(int r)
{
	repeat = r >= 0 && r < 3 ? r : 0;
}

int settings_gateway(void)
{
	return gateway;
}

void settings_set_gateway(int on)
{
	gateway = on != 0;
}

const char *settings_gate(void)
{
	return gate;
}

long settings_gateport(void)
{
	return gateport;
}

const URLHIST *settings_urlhist(void)
{
	return &urlhist;
}

/* Find station's last search: "genre,country,language,sort,words" */
const char *settings_find(void)
{
	return find;
}

void settings_set_find(const char *f)
{
	if (strlen(f) >= sizeof(find) || !strcmp(find, f))
		return;
	snprintf(find, sizeof(find), "%s", f);
	urls_dirty = 1;
}

/* Open URL's field: what was last typed in it, given back next time */
const char *settings_url_typed(void)
{
	return url_typed;
}

void settings_set_url_typed(const char *t)
{
	if (strlen(t) >= URL_MAX || !strcmp(url_typed, t))
		return;
	snprintf(url_typed, URL_MAX, "%s", t);
	urls_dirty = 1;
}

/* url to the top of the last stations (once: moved up if it was there) */
void settings_url_used(const char *url)
{
	if (uh_used(&urlhist, url))
		urls_dirty = 1;
}

/* the library's platform (0 none) and account: settings_lib_changed once
   either changed, for settings_flush */
int settings_libplat(void)
{
	return libplat;
}

void settings_set_libplat(int p)
{
	if (p != libplat) {
		libplat = p;
		urls_dirty = 1;
	}
}

ML_ACCOUNT *settings_lib(void)
{
	return &libacct;
}

void settings_lib_changed(void)
{
	urls_dirty = 1;
}
