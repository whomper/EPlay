/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * draw.c - EPlay's drawing, the system font only (0.1): what common's
 * About box takes (gemui.h), from EUpdate's. Common's fast paths where
 * they are faster (the guidelines' Speed, AERA-Atari 482f184): plain
 * text by text_plain and bold by text_fx where they go into the screen
 * (TOS's VDI), else the VDI's text as before; the clip through
 * text_clip, which text_n and text_plain go by; the VDI's attributes set
 * only when they change. scr_fill isn't used: a Falcon's VDI fills as
 * fast (scr_cpu_wins, b3fafbe).
 */
#include <string.h>
#include "ui.h"
#include "text.h"
#include "xalloc.h"

static short cur_mode = -1, cur_fill = -1, cur_line = -1, cur_tcol = -1, cur_fx = -1, cur_h = -1, fill_set;

/* ---- the content font (Erez, 1 Dec 2026: fonts as in the other AERA
   programs; the guidelines' 5.3): the lists' rows and the bar's title
   and artist lines in it, all else in the system font. cur_font: which
   is set on vdi_h now (-1 not known) ---- */
short cf_id = 1, cf_pt, cf_w, cf_h;
static short cur_font = -1;

void cfont_select(int content)
{
	int want = content && cf_id != 1;
	/* (the system font alone, as nearly always: nothing ever sets another,
	   so nothing to set; the badges' draw_forget comes many times a draw,
	   and vst_font and vst_height again after each were 80 ms more for a
	   play's start on the STE) */
	if (cf_id == 1 && cur_font != 1)
		return;
	if (cur_font == want)
		return;
	if (want) {
		short a, b;
		vst_font(vdi_h, cf_id);
		vst_point(vdi_h, cf_pt, &a, &b);
		cur_h = -1;
	} else {
		/* (the system font at its own height: the bar's text, the
		   badges and common's dialogs take it as set) */
		short a, b;
		vst_font(vdi_h, 1);
		vst_height(vdi_h, ch >= 16 ? 13 : 6, &a, &b);
		cur_h = ch;
	}
	cur_font = (short)want;
}

void cfont_set(short id, short pt)
{
	short a, h;
	cfont_select(0);		/* (the old one's off the VDI first) */
	cf_id = id > 1 ? id : 1;
	cf_pt = pt;
	cf_w = cw;
	cf_h = ch;
	if (cf_id == 1)
		return;
	vst_font(vdi_h, cf_id);
	vst_point(vdi_h, cf_pt, &a, &h);
	cur_font = 1;			/* (it is set now: measured) */
	cf_w = vqt_width(vdi_h, 'M');
	cf_h = h;
	if (cf_w < 4 || cf_h < 6) {		/* (not a font that draws: the system font's) */
		cfont_select(0);
		cf_id = 1;
		cf_w = cw;
		cf_h = ch;
		return;
	}
	cfont_select(0);
}

static void mode(short m)
{
	if (cur_mode != m) {
		vswr_mode(vdi_h, m);
		cur_mode = m;
	}
}

/* the attributes as they are not known (another's drawing: the About box) */
void draw_forget(void)
{
	cur_mode = cur_fill = cur_line = cur_tcol = cur_fx = cur_h = -1;	/* (not cur_font: only cfont_* change it) */
	fill_set = 0;
}

void clip_on(GRECT *r)
{
	short pxy[4];
	pxy[0] = r->x;
	pxy[1] = r->y;
	pxy[2] = r->x + r->w - 1;
	pxy[3] = r->y + r->h - 1;
	text_clip(vdi_h, pxy);
}

void clip_off(void)
{
	text_noclip(vdi_h);
}

/* ST RAM for a raster the VDI copies from (vro_cpyfm, vrt_cpyfm), with 16
   bytes of EPlay's own before it and after it: a blit shifted by some
   pixels reads the word before a line's first (NVDI's: a long from the word
   before), and under MiNT's memory protection a block starts on a page
   whose page before is another process's, or the kernel's. A tester's CT60
   under FreeMiNT, XaAES and NVDI: a MEMORY VIOLATION (type SUPER) as an MP3
   was loaded, 15 Nov 2026; the rig (common's tests/xaaes, a 68040 with its
   MMU) found it at the bar's disc, its mask pool's first, NVDI reading
   $45FFE for a pool at $46000, the page before a private one's */
void *st_raster(long n)
{
	char *p = x_alloc(n + 32, 0);
	return (long)p > 0 ? (void *)(p + 16) : 0;
}

/* bitmaps the VDI copies must be in ST RAM: one small block */
static unsigned short st_fallback[256];
static unsigned short *st_buf;
void *st_ram(long n)
{
	if (!st_buf) {
		void *p = st_raster(sizeof(st_fallback));
		st_buf = p ? p : st_fallback;
	}
	return n <= (long)sizeof(st_fallback) ? st_buf : 0;
}

void fill(GRECT *r, short color)
{
	short pxy[4];
	if (r->w <= 0 || r->h <= 0)
		return;
	pxy[0] = r->x;
	pxy[1] = r->y;
	pxy[2] = r->x + r->w - 1;
	pxy[3] = r->y + r->h - 1;
	if (!fill_set) {
		vsf_interior(vdi_h, 1);
		vsf_perimeter(vdi_h, 0);
		fill_set = 1;
	}
	if (cur_fill != color) {
		vsf_color(vdi_h, color);
		cur_fill = color;
	}
	mode(1);
	vr_recfl(vdi_h, pxy);
}

void line_col(short x1, short y1, short x2, short y2, short color)
{
	short p[4];
	p[0] = x1;
	p[1] = y1;
	p[2] = x2;
	p[3] = y2;
	mode(1);
	if (cur_line != color) {
		vsl_color(vdi_h, color);
		cur_line = color;
	}
	v_pline(vdi_h, 2, p);
}

void hline(short x1, short x2, short y)
{
	line_col(x1, y, x2, y, 1);
}

void frame(GRECT *r, short color)
{
	short p[10];
	p[0] = p[6] = p[8] = r->x;
	p[1] = p[3] = p[9] = r->y;
	p[2] = p[4] = r->x + r->w - 1;
	p[5] = p[7] = r->y + r->h - 1;
	mode(1);
	if (cur_line != color) {
		vsl_color(vdi_h, color);
		cur_line = color;
	}
	v_pline(vdi_h, 5, p);
}

void text_at(short x, short y, const char *s, long n, short cols, short flags)
{
	if (n > cols)
		n = cols;
	if (n <= 0)
		return;
	if (!(cw & 7))
		x = (x + 3) & ~7;		/* text on a byte: the VDI's fast way */
	/* plain or bold, black on the white ground: common's fast ways,
	   where they go into the screen (TOS's VDI: text_plain_state 0
	   before the first check, 1 after), in MD_REPLACE as they want it */
	if ((flags & TX_CONTENT) && cf_id == 1)
		flags &= ~TX_CONTENT;	/* (the system font: its fast ways) */
	if (!(flags & (TX_INVERSE | TX_DIM | TX_SMALL | TX_CONTENT)) && text_plain_state() >= 0 &&
	    (!(flags & TX_BOLD) || text_fx_fast(1, 1))) {
		short fx;
		mode(1);
		if (cur_tcol != 1) {
			vst_color(vdi_h, 1);
			cur_tcol = 1;
		}
		if (cur_fx != 0) {
			vst_effects(vdi_h, 0);
			cur_fx = 0;
		}
		fx = (flags & TX_BOLD) ? 1 : 0;
		text_plain(vdi_h, x, y, s, n);
		if (fx)
			text_fx(vdi_h, x, y, s, n, fx, 1);	/* (bold on the plain text) */
		return;
	}
	/* else as before: the VDI's text, transparent (text_n: v_gtext_n,
	   clipped the fast way on TOS's VDI, as it is under NVDI), at the
	   system font's own height, set here: Erez's Falcon drew Add files'
	   names in the 8 x 8 font (7 Nov 2026), the height as something else
	   left it, which neither EmuTOS nor his TOS and NVDI in Hatari do */
	mode(2);
	cfont_select((flags & TX_CONTENT) != 0);
	if (flags & TX_CONTENT)
		;			/* (its points set with it) */
	else if (flags & TX_SMALL) {
		/* (the small size, height 4, as common's badges have it; the
		   next text sets the window's own again) */
		short a, b;
		if (cur_h != 4)
			vst_height(vdi_h, 4, &a, &b);
		cur_h = 4;
	} else if (cur_h != ch) {
		short a, b;
		vst_height(vdi_h, ch >= 16 ? 13 : 6, &a, &b);
		cur_h = ch;
	}
	if (cur_tcol != ((flags & TX_INVERSE) ? 0 : 1)) {
		cur_tcol = (flags & TX_INVERSE) ? 0 : 1;
		vst_color(vdi_h, cur_tcol);
	}
	{
		short fx = (flags & TX_BOLD) ? 1 : (flags & TX_DIM) ? 2 : 0;
		if (cur_fx != fx) {
			vst_effects(vdi_h, fx);
			cur_fx = fx;
		}
	}
	text_n(vdi_h, x, y, s, n);
}

/* the window's text height again after text in the small size (TX_SMALL):
   text that takes the height as set (the fast way's first text, text_plain
   falling back to the VDI's, the bar, common's dialogs) came out small
   after the Load window's scales (4 Dec 2026). A function of its own, so
   text_at stays as it was: grown, it cost a Falcon's start with 8 files
   10 ms (its place in the 68030's cache) */
void text_size_back(void)
{
	if (cur_h != ch) {
		short a, b;
		vst_height(vdi_h, ch >= 16 ? 13 : 6, &a, &b);
		cur_h = ch;
	}
}

void font_sys_push(void)
{
	cfont_select(0);	/* (a dialog's: the system font, as common's take it) */
}

void font_sys_pop(void)
{
}

/* the system font set again whatever is set, and known to be (after the
   Font dialog, which draws its samples in other fonts) */
void cfont_reset(void)
{
	short a, b;
	vst_font(vdi_h, 1);
	vst_height(vdi_h, ch >= 16 ? 13 : 6, &a, &b);
	cur_font = 0;
	cur_h = ch;
}

int rc_intersect(const GRECT *a, GRECT *b)
{
	short x1 = a->x > b->x ? a->x : b->x, y1 = a->y > b->y ? a->y : b->y;
	short x2 = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w;
	short y2 = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;
	b->x = x1;
	b->y = y1;
	b->w = x2 - x1;
	b->h = y2 - y1;
	return b->w > 0 && b->h > 0;
}
