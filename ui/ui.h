/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * ui.h - EPlay's GEM side (0.1: one small window, the system font). What
 * common's drawing blocks (gemui.h) take from it is here too.
 */
#ifndef UI_H
#define UI_H

#include "tos.h"
#include "gem.h"

typedef struct { short x, y, w, h; } GRECT;

#define TX_BOLD    1
#define TX_INVERSE 2
#define TX_LTR     4
#define TX_DIM     8
#define TX_SMALL   16	/* the system font's small size (6 x 6): the library's gallery titles */
#define TX_CONTENT 32	/* the content font (Options > Font...): the lists' rows, the bar's title lines */

/* the content font (draw.c; Erez, 1 Dec 2026): its VDI id (1 the system
   font) and points, and its cell; cfont_select(1) sets it for the VDI's
   text, cfont_select(0) the system font again, each only when it changes */
extern short cf_id, cf_pt, cf_w, cf_h;
void cfont_set(short id, short pt);	/* taken and measured (id 1: the system font) */
void cfont_select(int content);
void cfont_reset(void);			/* (the system font again, whatever is set: after the Font dialog) */

#define KEY_SCAN(k)  (((k) >> 8) & 0xff)
#define KEY_ASCII(k) ((k) & 0xff)

extern short vdi_h, cw, ch, scr_w, scr_h, desk_x, desk_y, desk_w, desk_h, planes;
extern short gl_wchar, gl_hchar, ap_id;

void fill(GRECT *r, short color);
void frame(GRECT *r, short color);
void hline(short x1, short x2, short y);
void line_col(short x1, short y1, short x2, short y2, short color);
void text_at(short x, short y, const char *s, long n, short cols, short flags);
void text_size_back(void);	/* (after TX_SMALL text: the window's height again) */
void clip_on(GRECT *r);
void clip_off(void);
void draw_forget(void);	/* the VDI's attributes not as draw.c left them (the About box) */
void font_sys_push(void);
void font_sys_pop(void);
void *st_ram(long n);
/* ST RAM for a raster the VDI copies from, 16 bytes of guard each side (draw.c) */
void *st_raster(long n);
int rc_intersect(const GRECT *a, GRECT *b);

void dlg_about(void);
/* the iconified window drawn: the icon and a word under it (about.c) */
void about_icon_redraw(short h, const GRECT *area, const char *status);

#endif
