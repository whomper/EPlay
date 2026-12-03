/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * loadwin.h - the Load window (View > Load): the processor's and the
 * DSP's share of the time the music takes, and the music ready ahead.
 */
#ifndef LOADWIN_H
#define LOADWIN_H

int loadw_open(void);		/* opened, or topped when open: 0 when no window is left */
void loadw_close(void);
int loadw_is_open(void);
int loadw_message(short *msg);	/* 1 when the message was its own */
void loadw_step(void);		/* GEM's turn: its look each second */
void loadw_quitting(void);	/* its place kept, open, for EPLAY.INF */

#endif
