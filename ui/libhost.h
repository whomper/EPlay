/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libhost.h - the library window in EPlay (libhost.c): common's libgem.c
 * given EPlay's settings, list and drawing, with the window's logic in
 * LIBRARY.OVL (src/libovl.h), loaded the first time it is wanted.
 */
#ifndef EPLAY_LIBHOST_H
#define EPLAY_LIBHOST_H

#include "gem.h"

/* the list's line of a library song ("jellyfin:<id>"): 1 if p is one */
int libh_is_line(const char *p);
/* File > Library...: the window opened, or brought to the top; 0 with the
   alert shown when it can't be (no platform chosen, no LIBRARY.OVL) */
int libh_open(void);
void libh_close(void);
int libh_is_open(void);
/* from the main loop: 1 when the message, the key or the click was the
   library window's (handled) */
int libh_message(short *msg);
int libh_key(const AEVENT *ev);
void libh_quitting(void);	/* (EPlay quits: the window's place kept, open) */
int libh_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m));
/* a turn's background work: the rows it waits for fetched */
void libh_step(void);
void libh_font_changed(void);	/* (Options > Font...: the rows' new cell) */
/* a library song's address to play from (at_ms on): 1 with it in url,
   0 with err (LIBRARY.OVL loaded for it if it wasn't) */
int libh_url(const char *line, long at_ms, char *url, int n, char *err, int en);
/* a podcast's episode (its line) heard to ms (-1 to its end), its bytes a
   second (0 not known), kept by LIBRARY.OVL; and where it stopped last (0
   none), *rate its bytes a second then */
void libh_heard(const char *line, long ms, long rate);
long libh_heard_at(const char *line, long *rate);
/* a library song line's picture's address, px square (its album's): its
   length, -1 none (not the library's, or an episode) */
int libh_picture(const char *line, int px, char *url, int n);

/* Settings' Sign in (LIBRARY.OVL loaded for it): 1 with a's uid and key
   set, 0 with why; a's device named first if it has none */
#include "medialib.h"
int libh_signin(int plat, ML_ACCOUNT *a, const char *password, char *why, int wn);

/* main.c's, for the window: the list replaced or added to (played from
   its first row when replaced) */
void main_list_changed(int replaced);

#endif
