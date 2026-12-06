/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libhost.c - the library window in EPlay (libhost.h): common's libgem.c,
 * the family's window on GEM (1.72, decided 6 Dec 2026), given EPlay's
 * settings, list and drawing. The window's logic and its adapters are in
 * LIBRARY.OVL (src/libovl.h), loaded the first time File > Library... is
 * chosen or a library song plays, and kept.
 */
#include <stdio.h>
#include <string.h>
#include "tos.h"
#include "gem.h"
#include "ui.h"
#include "ovl.h"
#include "alert.h"
#include "elog.h"
#include "prefs.h"
#include "list.h"
#include "libovl.h"
#include "libgem.h"
#include "libhost.h"
#include "art.h"
#include "netsrc.h"
#include "play.h"

extern const char app_version[];

/* the platforms' tags, as a song line starts (medialib.h's lines and the
   podcasts', the program's own copy: the overlay isn't loaded to show a
   list) */
static const char *const tags[] = { "jellyfin", "podcast" };

int libh_is_line(const char *p)
{
	unsigned i;
	for (i = 0; i < sizeof(tags) / sizeof(tags[0]); i++) {
		size_t n = strlen(tags[i]);
		if (!strncmp(p, tags[i], n) && p[n] == ':' && p[n + 1])
			return 1;
	}
	return 0;
}

/* EPlay's tabs; the Podcasts tab's source is the overlay's, set as it loads */
static ML_TAB tabs[] = {
	{ "Artists", MQ_ARTISTS, 0, 0 },
	{ "Albums", MQ_ALBUMS, 0, 0 },
	{ "Playlists", MQ_PLAYLISTS, 0, 0 },
	{ "Songs", MQ_SONGS, 0, 0 },
	{ "Podcasts", 0, 0, 0 }
};

/* ---- LIBRARY.OVL ---- */

static const ML_WINOPS *ops(char *why, int wn)
{
	long taken;
	const LIBOVL *o = ovl_load_aligned("library.ovl", &taken, why, wn);
	if (!o) {
		snprintf(why, (size_t)wn, "The library needs LIBRARY.OVL beside EPlay.");
		return 0;
	}
	if (o->magic != LIBOVL_MAGIC || o->major != LIBOVL_MAJOR || o->size < (short)sizeof(LIBOVL)) {
		ovl_free((void *)o);
		snprintf(why, (size_t)wn, "LIBRARY.OVL isn't this EPlay's: copy it from its release.");
		return 0;
	}
	ovl_flush();
	tabs[4].src = o->podcasts;
	elog("LIBRARY.OVL %s: %s, %ld bytes at $%lX", o->version, o->what, taken, (unsigned long)o);
	return o->start();
}

/* ---- EPlay's side of the window ---- */

static int h_place(short *x, short *y, short *w, short *h)
{
	return settings_libwindow(x, y, w, h);
}

static int h_play(const char *const *lines, const ML_ITEM *const *items, int n, int how)
{
	int k, added = 0;
	if (how == ML_REPLACE)
		list_clear();
	for (k = 0; k < n; k++) {
		int i = list_add(lines[k]);
		if (i < 0)
			break;
		list_set_tags(i, items[k]->name, items[k]->artist, items[k]->album, items[k]->len_ms);
		added++;
	}
	if (added)
		main_list_changed(how == ML_REPLACE);
	if (added < n) {
		alert(1, "[1][EPlay's list is full.][ OK ]");
		return 0;
	}
	return 1;
}

static void h_log(const char *line)
{
	elog("%s", line);
}

static void h_text(short x, short y, const char *s, long n, short cols, int lt)
{
	short f = (short)(((lt & LT_BOLD) ? TX_BOLD : 0) | ((lt & LT_INVERSE) ? TX_INVERSE : 0) |
			  ((lt & LT_GREY) ? TX_DIM : 0) | ((lt & LT_SMALL) ? TX_SMALL : 0) |
			  ((lt & LT_CONTENT) ? TX_CONTENT : 0));
	text_at(x, y, s, n, cols, f);
	if (f & TX_SMALL)
		text_size_back();	/* (a gallery tile's title: the others take the height as set) */
}

static void font_back(void)
{
	cfont_select(0);		/* (the system font again: the AES's and EPlay's other text) */
}

static ML_GEMDEF def = {
	"EPlay", app_version, tabs, (int)(sizeof(tabs) / sizeof(tabs[0])), " Library ", "EPLAY library window", 0,
	ops, settings_libplat, settings_lib, settings_lib_changed, h_place, settings_set_libwindow, h_play,
	ns_net, play_feed, app_dir, h_log, draw_forget, h_text, font_back, 0, 0, 0, 0, 1
};

/* mlg_init at the first use: the content font and the dither are known by then */
static void begun(void)
{
	static int done;
	if (done)
		return;
	done = 1;
	def.fcw = cf_w;
	def.fch = cf_h;
	def.fsys = cf_id == 1;
	def.soft = art_soft();
	mlg_init(&def);
}

int libh_url(const char *line, long at_ms, char *url, int n, char *err, int en)
{
	if (strncmp(line, "podcast:", 8) && !settings_libplat()) {
		snprintf(err, (size_t)en, "This song is from a library: choose its platform in Settings, Library.");
		return 0;
	}
	begun();
	err[0] = 0;
	if (mlg_stream(line, at_ms, url, n, err, en) < 0) {
		if (!err[0])
			snprintf(err, (size_t)en, "Not signed in to the library: sign in in Settings, Library.");
		return 0;
	}
	return 1;
}

void libh_heard(const char *line, long ms, long rate)
{
	if (!strncmp(line, "podcast:", 8)) {
		begun();
		mlg_heard(line, ms, rate);
	}
}

long libh_heard_at(const char *line, long *rate)
{
	*rate = 0;
	if (strncmp(line, "podcast:", 8))
		return 0;
	begun();
	return mlg_heard_at(line, rate);
}

int libh_picture(const char *line, int px, char *url, int n)
{
	if (!strncmp(line, "podcast:", 8))
		return -1;
	begun();
	return mlg_picture(line, px, url, n);
}

int libh_signin(int plat, ML_ACCOUNT *a, const char *password, char *why, int wn)
{
	begun();
	return mlg_signin(plat, a, password, why, wn);
}

int libh_is_open(void)
{
	return mlg_is_open();
}

int libh_open(void)
{
	begun();
	return mlg_open();
}

void libh_quitting(void)
{
	if (mlg_is_open())
		mlg_quitting();
}

void libh_close(void)
{
	if (mlg_is_open())
		mlg_close();
}

int libh_message(short *msg)
{
	return mlg_is_open() && mlg_message(msg);
}

int libh_key(const AEVENT *ev)
{
	return mlg_is_open() && mlg_key(ev);
}

int libh_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m))
{
	return mlg_is_open() && mlg_button(ev, idle, msg);
}

void libh_step(void)
{
	if (mlg_is_open())
		mlg_step();
}

/* Options > Font...: the rows' new cell, the window laid out and drawn
   again (its rows' height changes) */
void libh_font_changed(void)
{
	def.fcw = cf_w;
	def.fch = cf_h;
	def.fsys = cf_id == 1;
	if (mlg_is_open())
		mlg_font_changed(cf_w, cf_h, cf_id == 1);
}
