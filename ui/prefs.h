/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * prefs.h - (once settings.h: common has its settings.c, the Settings engine, which builds the dialog) EPlay's Settings (Options > Settings..., ^,) and EPLAY.INF,
 * next to the program (a PRG-only app: the guidelines' 6.1). Output: how
 * EPlay plays (Erez, 2 Nov 2026): Auto, FDI or DSP (the 68030 dropped: Erez,
 * 3 Nov 2026). A change takes
 * effect at the next Play; what plays goes on as it is.
 */
#ifndef EPLAY_PREFS_H
#define EPLAY_PREFS_H

enum { OUT_AUTO, OUT_FDI, OUT_DSP };
/* (Quality is no longer a setting: Erez, 4 Nov 2026. An MP3 plays at High
   and goes to Normal by itself where the DSP falls behind: play.c. An
   INF's QUALITY= is read no more). The granules late at High that make
   it Normal: 3, or QLATE= (the play rig's, 0: at once; never written) */
int settings_mp3cpu(void);	/* MP3CPU=1: the rigs' */
int settings_vgmcpu(void);
long settings_stallat(void);
int settings_gsd_slow(void);	/* GSDSLOW=: this version's synth on the DSP measured too slow on this 68030 */
void settings_set_gsd_slow(void);	/* so measured: remembered (EPLAY.INF) */
int settings_gsdtest(void);		/* GSDTEST=1: the rigs' DSP that never starts (the synth's PLAY not sent) */
long settings_gsdbusy(long dflt);	/* GSDBUSY=%: the rigs' limit for the synth on the DSP (dflt: EPlay's) */
long settings_crashat(void);	/* CRASHAT=ms: the rigs' (EPlay ends there, playing, by an illegal instruction) */
/* Options > Write a log (LOG= in EPLAY.INF, off until ticked: the
   guidelines' 6.5); its setting at once */
int settings_log(void);
void settings_set_log(int on);	/* STALLAT=ms: the rigs' (an MP3 on the DSP taken as stalled there, once) */	/* VGMCPU=1: the rigs' (a VGM's chips on a 68060's CPU, the DSP there or not) */
int settings_qlate(void);
long settings_diskkbs(void);	/* DISKKBS=, the rigs': a file read at most this many KB a second (0: as it comes) */
/* a VGM on the DSP goes on at a lower rate when its ring's least lead is
   under 256 words, or VGMLOW= (the play rig's; never written) */
int settings_vgmlow(void);
/* a WAV or AIFF on the TT's or STE's DMA goes on at a lower rate at its
   first underrun past its first second, or DMA8LOW='s (the play rig's,
   0: at once; never written) */
int settings_dma8low(void);

void settings_read(void);	/* EPLAY.INF read (once, the start's first thing): NATFEATS= */
void settings_load(void);	/* EPLAY.INF, at the start */
void prefs_dialog(void);	/* the dialog (Settings); saved on OK when it changed */
enum { MIDI_SYNTH, MIDI_PORT };
int settings_midi(void);	/* MIDI_...: as set, or the one the machine has */
int settings_output(void);	/* OUT_...: as set, or Auto where the machine hasn't it */
const char *settings_output_name(int out);	/* "Auto", "FDI", ... (the log) */

/* ReplayGain (phase 8b, Erez, 9 Nov 2026): RG_OFF, RG_TRACK, RG_ALBUM or
   RG_AUTO (rgain.h; REPLAYGAIN= in the INF, AUTO when not given) */
int settings_rgain(void);

/* the volume (0 silent to VOL_FULL, steps of 1.5 dB), VOLUME= in the INF,
   saved by settings_flush at the end when it changed */
#define VOL_FULL 24	/* (play.h's VOL_MAX) */
int settings_volume(void);
void settings_set_volume(int v);
void settings_flush(void);
/* Shuffle and Repeat (SHUFFLE=, REPEAT= OFF, ALL or ONE: order.h's REP_),
   saved by settings_flush too */
int settings_shuffle(void);
void settings_set_shuffle(int on);
int settings_repeat(void);
void settings_set_repeat(int r);
/* the mini player (MINI= in the INF), saved by settings_flush too */
int settings_mini(void);
/* the full window's place (WINDOW=x,y,w,h in the INF: D43), saved by
   settings_flush: 1 with it, 0 with none kept */
int settings_window(short *x, short *y, short *w, short *h);
void settings_set_window(short x, short y, short w, short h);
/* the mini player's own place (MINIWINDOW=x,y: Erez, 21 Nov 2026), saved
   by settings_flush: 1 with it, 0 with none kept */
int settings_miniwindow(short *x, short *y);
void settings_set_miniwindow(short x, short y);
/* the library window's place and whether it was open at the end
   (LIBWINDOW=x,y,w,h,open: Erez, 30 Nov 2026), saved by settings_flush:
   1 with a place, 0 with none kept */
int settings_libwindow(short *x, short *y, short *w, short *h);
/* the content font: FONT=id,points (1 the system font) */
void settings_font(short *id, short *pt);
void settings_set_font(short id, short pt);
/* the Performance window's place, whether it was open at the end and
   whether it was one line (LOADWINDOW=x,y,open,line: 3 and 4 Dec 2026;
   1.69's x,y,open the full window), saved by settings_flush: 1 with a
   place, 0 with none kept */
int settings_loadwindow(short *x, short *y);
int settings_loadwindow_open(void);
void settings_set_loadwindow(short x, short y, int open);
int settings_loadwindow_line(void);
void settings_set_loadwindow_line(int line);
int settings_libwindow_open(void);
void settings_set_libwindow(short x, short y, short w, short h, int open);
void settings_set_mini(int on);
int settings_kept(void);		/* the list kept in EPLAY.M3U at the last quit */
void settings_set_kept(int on);

/* the Add files dialog's folder and its last folders (ADDDIR=, FOLDER1=
   to FOLDER10= in the INF), saved by settings_flush once changed */
#include "filepick.h"
#include "urlhist.h"
char *settings_add_dir(void);
char (*settings_recent(void))[FP_PATH];
void settings_recent_changed(void);

/* phase 7, stations: Through the Gateway (1) or a Direct connection (0),
   the Options menu's; the Gateway's address and port (Settings; port 0:
   not given); the last stations opened (Open URL), the newest first */
#define URL_RECENT 10
#define URL_MAX 256
int settings_gateway(void);
void settings_set_gateway(int on);
const char *settings_gate(void);
long settings_gateport(void);
const URLHIST *settings_urlhist(void);	/* Open URL's last stations, the newest first */
void settings_url_used(const char *url);
const char *settings_url_typed(void);
void settings_set_url_typed(const char *t);
/* Find station's last search (FIND= "genre,country,language,sort,words") */
const char *settings_find(void);
void settings_set_find(const char *f);

/* the library (LIBRARY=, LIBSERVER=, LIBUSER=, LIBUID=, LIBKEY=, LIBDEVICE=,
   LIBKBPS=): the platform, 0 none, else ml_adapter(n - 1); the account
   (medialib.h's), changed in place, then settings_lib_changed */
#include "medialib.h"
int settings_libplat(void);
void settings_set_libplat(int p);
ML_ACCOUNT *settings_lib(void);
void settings_lib_changed(void);

#endif
