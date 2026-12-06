/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libovl.h - LIBRARY.OVL, beside EPLAY.PRG (common's ovl.c loads it, as
 * MIDI.OVL), loaded the first time File > Library... is chosen or a
 * library song plays. The overlay holds the library window's logic and
 * its adapters, common's: libwin.c, libpod.c (the Podcasts tab),
 * medialib.c, libjf.c, json.c, pod.c and rss.c, with libovl/head.c's table
 * first. The program keeps the GEM side, common's libgem.c (ui/libhost.c
 * gives it EPlay's settings, list and drawing), and hands the window
 * common's ML_HOST through the calls start() gives.
 */
#ifndef LIBOVL_H
#define LIBOVL_H

#include "libwin.h"

#define LIBOVL_MAGIC 0x4C49424FL	/* 'LIBO' */
#define LIBOVL_MAJOR 2			/* a change the program must know of (2: common's library, 1.72) */

typedef struct {
	long magic;			/* LIBOVL_MAGIC */
	short major;			/* LIBOVL_MAJOR */
	short size;			/* sizeof(LIBOVL) as it was built */
	const char *version;		/* the overlay's own */
	const char *what;		/* "Jellyfin" */
	/* once, after the load: its adapters registered (medialib.h), the
	   window's calls (libwin.h's, init() to be called with the host) */
	const ML_WINOPS *(*start)(void);
	const ML_SOURCE *podcasts;	/* the Podcasts tab's rows (libpod.h's) */
} LIBOVL;

#endif
