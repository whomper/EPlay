/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libovl.h - LIBRARY.OVL, beside EPLAY.PRG (common's ovl.c loads it, as
 * MIDI.OVL), loaded the first time File > Library... is chosen. The
 * overlay holds the library window's own logic (libwin.c: the tabs, the
 * find text, the rows, the paging, what a click or a key does) and the
 * platforms (lib.c, libjf.c, json.c); the program keeps what is GEM's or
 * the network's or the list's, and hands them over through LIBHOST. So
 * the window is the same on every machine and is tested on the PC
 * (tests/lib/test_libwin.c) against a made-up host.
 *
 * The program owns the GEM window: it opens it at the size libwin asks
 * for, sets the clip to each rectangle of a WM_REDRAW and calls draw(),
 * passes clicks, keys and the slider on, and calls step() from bgwork
 * while the window is open. Every place given to the overlay or by it is
 * in pixels from the work area's top left.
 */
#ifndef LIBOVL_H
#define LIBOVL_H

#include "lib.h"

#define LIBOVL_MAGIC 0x4C49424FL	/* 'LIBO' */
#define LIBOVL_MAJOR 1			/* a change the program must know of */

/* text styles for LIBHOST.text, or'ed */
#define LT_BOLD 1
#define LT_INVERSE 2			/* white on black: the row picked */
#define LT_GREY 4			/* greyed: a button that does nothing now */
#define LT_SMALL 8			/* the system font's small size: a gallery tile's title */
#define LT_SMALL_W 6			/* (its cell: 6 wide, 8 high with its line's room) */
#define LT_SMALL_H 8
#define LT_CONTENT 16			/* the content font (Options > Font...): the rows' text */

typedef struct {
	short major;			/* LIBOVL_MAJOR */
	short size;			/* sizeof(LIBHOST) as the program was built */
	short cw, ch;			/* a character's cell in the font drawn, pixels */
	const char *version;		/* EPlay's, for the server's list of devices */

	void *(*alloc)(long n);		/* 0 when there isn't the memory */
	void (*release)(void *p);

	/* the platform chosen in Settings (0 none, else lib_platform(n - 1),
	   the overlay's), and its account, written back with account_saved
	   after a sign-in changed it */
	int (*platform)(void);
	LIB_ACCOUNT *(*account)(void);
	void (*account_saved)(void);

	/* a request sent to server and its answer read whole, up to max
	   bytes: 1 with it in *data (from alloc, a 0 after the last byte; the
	   caller releases it), *len and *status (the HTTP status); 0 with why.
	   The sound is fed while it waits (conn_tick) */
	int (*http)(const char *server, const LIB_REQ *r, long max, char **data, long *len, int *status, char *why,
		    int wn);

	/* the window (the program's GEM window) */
	void (*title)(const char *s);			/* its title bar's text */
	void (*slider)(long top, long shown, long total);	/* the vertical slider, in rows */
	void (*redraw)(short x, short y, short w, short h);	/* drawn again soon (a WM_REDRAW to itself) */

	/* drawing, inside the rectangle draw() was given (the clip is set) */
	void (*fill)(short x, short y, short w, short h, int black);
	void (*frame)(short x, short y, short w, short h);	/* a 1-pixel box */
	void (*line)(short x1, short y1, short x2, short y2);
	void (*text)(short x, short y, const char *s, short most, int style);	/* most: characters, 0 all */
	/* an item's picture (url: the platform's picture()), px square at x, y;
	   0 when it isn't there yet (it is fetched in the background and
	   asked to be drawn again when it is) */
	int (*picture)(const char *url, short x, short y, short px);

	/* EPlay's list: lines (lib_line's) with what each shows. replace: the
	   list replaced by these and the first played; else added at its end */
	int (*list_set)(const char *const *lines, const LIB_ITEM *const *items, int n, int replace);

	void (*shut)(void);			/* the window closed (its Close button) */

	/* a file beside EPlay (PODCASTS.TXT): its length, the text in *data
	   (from alloc, a 0 after it; the caller releases it); -1 if none */
	long (*load)(const char *name, char **data);
	int (*save)(const char *name, const char *data, long n);	/* 1 written */
	/* a document at url (http or https, redirects followed: a podcast's
	   feed, a directory's search) handed to piece as it comes, up to max
	   bytes; piece returns 0 to stop (not an error). 1 read, 0 with why */
	int (*fetch)(const char *url, long max, int (*piece)(void *ud, const char *p, long n), void *ud,
		     char *why, int wn);
	void (*alert)(const char *text);	/* a one-button alert, [1][text][ OK ] */
	void (*busy)(int on);			/* the busy bee while a request is out */
	/* the content font's cell (Options > Font...: the rows' and the
	   gallery's titles; Erez, 1 Dec 2026), and 1 when it is the system
	   font; 0 0: cw and ch. Set again before sized() when it changes */
	short fcw, fch, fsys;
} LIBHOST;

typedef struct {
	long magic;			/* LIBOVL_MAGIC */
	short major;			/* LIBOVL_MAJOR */
	short size;			/* sizeof(LIBOVL) as it was built */
	const char *version;		/* the overlay's own */
	const char *what;		/* "Jellyfin" */

	/* once, after the load: 0 if the host is one it can't use */
	int (*init)(const LIBHOST *h);
	/* the window opened: its size wanted (pixels, the work area). Opening
	   it again keeps where it was */
	void (*open)(short *w, short *h_);
	void (*close)(void);
	void (*sized)(short w, short h);		/* the work area's new size */
	void (*draw)(short x, short y, short w, short h);
	void (*click)(short x, short y, short clicks, short kstate);
	int (*key)(short ascii, short scan, short kstate);	/* 1 when it was the window's */
	void (*scroll)(int how, long to);		/* LS_* */
	int (*step)(void);				/* 1 while it has more to do */
	/* a song line's stream address (the account's server, key and bit
	   rate), for EPlay as it plays one; -1 if it isn't the library's */
	int (*stream)(const char *line, long at_ms, char *url, int n);
	/* Settings' Sign in: a (its server, user and device) signed in to
	   platform plat (lib_platform(plat - 1)) with password: 1 with its uid
	   and key set, 0 with why. The password is used for the one request
	   and kept nowhere; the window, if open, asks its rows again */
	int (*signin)(int plat, LIB_ACCOUNT *a, const char *password, char *why, int wn);
	/* a podcast's episode in EPlay's list (its line) heard to ms (-1: to
	   its end; 0 from the start again), rate its bytes a second (0 not
	   known): kept, beside EPlay; nothing for any other line */
	void (*heard)(const char *line, long ms, long rate);
	/* where that episode stopped last (0 none, or played to its end),
	   *rate its bytes a second then (0 not known) */
	long (*heard_at)(const char *line, long *rate);
	/* a song line's picture's address, px square at most (its album's, as
	   the window handed it to EPlay's list this session; else the song's
	   own): its length, -1 for a line that isn't the library's */
	int (*picture)(const char *line, int px, char *url, int n);
} LIBOVL;

enum { LS_UP, LS_DOWN, LS_PAGEUP, LS_PAGEDOWN, LS_TO };	/* LS_TO: the slider, to in 0..1000 */

#endif
