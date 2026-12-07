/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * perfwin.h - the Performance window (View > Performance): the
 * processor's and the DSP's share of the time the music takes, and the music ready ahead.
 */
#ifndef PERFWIN_H
#define PERFWIN_H

int loadw_open(void);		/* opened, or topped when open: 0 when no window is left */
void loadw_close(void);
int loadw_is_open(void);
int loadw_message(short *msg);	/* 1 when the message was its own */
void loadw_step(void);		/* GEM's turn: its look each second */
void loadw_quitting(void);	/* its place kept, open, for EPLAY.INF */
/* 1: a click of its own (let go over it: one line or the whole window) */
int loadw_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m));

#endif
