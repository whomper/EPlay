/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * bar.c - the window's bar and list (bar.h). Rectangles and lines are the
 * VDI's; a disc or a triangle is a 1-plane mask made once (bar_layout)
 * in a small block of ST RAM taken at the start, and blitted in its pen
 * (vrt_cpyfm, transparent), cut to the redraw's rectangle by hand as a
 * raster copy isn't clipped. Drawn as its rows, one fill each, the window
 * took a stock Falcon 165 ms. Sizes follow the system font's cell (ch 16
 * on VGA: the bar 68 pixels high, the art 56).
 *
 * Colours: in true colour, pens 16 to 22 are set to the bar's (the
 * guidelines' 5.2: put back at the end); in 256 colours each is the
 * nearest of the screen's own 256 (the standard palettes' answers kept,
 * std_pal), the palette left as it is (decided 24 Nov 2026: a desktop
 * picture in pens 16 and up stays right while EPlay runs); in 16 colours the bar is black with white text and the
 * others are the nearest of pens 0 to 15;
 * in mono black and white, the position's fill thicker than its track,
 * the controls that don't work yet in a grey pattern.
 */
#include <string.h>
#include <stdio.h>
#include "bar.h"
#include "play.h"
#include "text.h"
#include "dialog.h"
#include "art.h"
#include "list.h"
#include "badge.h"
#include "xalloc.h"
#include "ui.h"
#include "tos.h"

int bar_held = BH_NONE, bar_drag = -1, bar_vdrag = -1;

#define POOL_WORDS 1536
static unsigned short *pool;		/* ST RAM: the masks (bar_colours takes it) */

/* the pens: the bar, its text, the dim text, the accent, the track, the
   list's other rows, the list's header text */
static short p_bar, p_txt, p_dim, p_acc, p_trk, p_alt, p_hdr;
static int mono, themed;
#define TPENS 7
static short saved[TPENS][3];
static const short theme[TPENS][3] = {
	{ 114, 133, 188 },		/* #1d2230 the bar */
	{ 1000, 1000, 1000 },		/* its text */
	{ 643, 671, 722 },		/* #a4abb8 dim */
	{ 247, 714, 1000 },		/* #3fb6ff the accent */
	{ 290, 318, 380 },		/* #4a5161 the track */
	{ 945, 953, 965 },		/* #f1f3f6 the list's other rows */
	{ 290, 322, 384 },		/* #4a5262 the header */
};

static short (*bar_pal)[3];	/* the screen's 256 pens, while they are searched */

/* the nearest of the screen's 256 pens to a theme colour (pen_nearest's
   weights), not one of the pens in not[0..nn-1] while another is near.
   A pen is left as soon as its sum passes the best (the green and blue
   terms not multiplied for most), and not[] looked at only for a pen
   that is the nearest so far */
static short nearest256(const short *want, const short *not, int nn)
{
	short p, best = 1;
	long bd = 0x7fffffffL;
	int k;
	for (p = 0; p < 256; p++) {
		const short *c = bar_pal[p];
		short dr = (short)(c[0] - want[0]), dg, db;
		long d = 3 * ((long)dr * dr);
		if (d >= bd)
			continue;
		dg = (short)(c[1] - want[1]);
		d += 4 * ((long)dg * dg);
		if (d >= bd)
			continue;
		db = (short)(c[2] - want[2]);
		d += 2 * ((long)db * db);
		if (d >= bd)
			continue;
		for (k = 0; k < nn; k++)
			if (not[k] == p)
				break;
		if (k < nn)
			continue;
		bd = d;
		best = p;
		if (!d)
			break;
	}
	return best;
}

/* the search's answers on the standard palettes, TOS 4's (NVDI's the
   same) and EmuTOS's: the pens it finds there and the colours they hold.
   While a screen's pens still hold those colours, they are taken and the
   256 reads and the search (32 ms on a stock Falcon, at every start) are
   left out; a picture that changes them (or a palette of its own) has
   the 256 searched */
#define NSTD 2
static const struct {
	short pen[TPENS];
	short rgb[TPENS][3];
} std_pal[NSTD] = {
	{ { 255, 0, 253, 80, 254, 250, 254 },
	  { { 102, 102, 102 }, { 1000, 1000, 1000 }, { 702, 702, 702 }, { 200, 800, 1000 },
	    { 302, 302, 302 }, { 949, 949, 949 }, { 302, 302, 302 } } },
	{ { 29, 0, 21, 73, 26, 17, 26 },
	  { { 133, 133, 133 }, { 1000, 1000, 1000 }, { 667, 667, 667 }, { 0, 733, 1000 },
	    { 333, 333, 333 }, { 933, 933, 933 }, { 333, 333, 333 } } },
};

/* 1 if the screen's pens hold standard palette n's colours */
static int std_holds(int n)
{
	short c[3];
	int k, j;
	for (k = 0; k < TPENS; k++) {
		for (j = 0; j < k && std_pal[n].pen[j] != std_pal[n].pen[k]; j++)
			;
		if (j < k)
			continue;	/* (a pen read already) */
		vq_color(vdi_h, std_pal[n].pen[k], c);
		if (c[0] != std_pal[n].rgb[k][0] || c[1] != std_pal[n].rgb[k][1] || c[2] != std_pal[n].rgb[k][2])
			return 0;
	}
	return 1;
}

void bar_colours(void)
{
	int i;
	mono = planes < 2;
	themed = planes > 8;
	if (planes == 8) {
		short not[3];
		for (i = 0; i < NSTD && !std_holds(i); i++)
			;
		if (i < NSTD) {
std:
			p_bar = std_pal[i].pen[0];
			p_txt = std_pal[i].pen[1];
			p_dim = std_pal[i].pen[2];
			p_acc = std_pal[i].pen[3];
			p_trk = std_pal[i].pen[4];
			p_alt = std_pal[i].pen[5];
			p_hdr = std_pal[i].pen[6];
		} else {
			/* (taken for the search alone, not kept: 1.5 KB more program
			   made a stock Falcon's start 20 ms slower, 1.57's gate) */
			bar_pal = x_alloc(256L * sizeof *bar_pal, 3);
			if ((long)bar_pal <= 0) {
				bar_pal = 0;
				i = 0;
				goto std;
			}
			for (i = 0; i < 256; i++)
				vq_color(vdi_h, (short)i, bar_pal[i]);
			p_bar = nearest256(theme[0], 0, 0);
			not[0] = p_bar;
			p_txt = nearest256(theme[1], not, 1);
			not[1] = p_txt;
			p_dim = nearest256(theme[2], not, 2);
			p_acc = nearest256(theme[3], not, 2);
			not[2] = p_acc;
			p_trk = nearest256(theme[4], not, 3);
			p_alt = nearest256(theme[5], not, 1);
			p_hdr = nearest256(theme[6], not + 1, 1);
			Mfree(bar_pal);
			bar_pal = 0;
		}
	}
	if (!pool) {
		/* (ST RAM at the start, before any file's queue: 0.13's lesson) */
		pool = st_raster((long)POOL_WORDS * 2);	/* (draw.c: its guard, for NVDI's blits) */
	}
	if (planes == 8) {
		/* (the pens above) */
	} else if (themed) {
		for (i = 0; i < TPENS; i++) {
			vq_color(vdi_h, 16 + i, saved[i]);
			vs_color(vdi_h, 16 + i, theme[i]);
		}
		p_bar = 16;
		p_txt = 17;
		p_dim = 18;
		p_acc = 19;
		p_trk = 20;
		p_alt = 21;
		p_hdr = 22;
	} else if (mono) {
		p_bar = 1;
		p_txt = p_dim = p_acc = p_trk = 0;
		p_alt = 0;
		p_hdr = 1;
	} else {
		short n = (short)(1 << planes);
		p_bar = 1;
		p_txt = 0;
		p_dim = pen_nearest(vdi_h, n, 643, 671, 722, 0);
		p_acc = pen_nearest(vdi_h, n, 247, 714, 1000, 0);
		p_trk = pen_nearest(vdi_h, n, 290, 318, 380, 0);
		p_alt = 0;
		p_hdr = pen_nearest(vdi_h, n, 290, 322, 384, 1);
		if (p_dim == p_bar)
			p_dim = 0;
		if (p_acc == p_bar)
			p_acc = 0;
		if (p_trk == p_bar || p_trk == p_acc)
			p_trk = p_dim;
	}
}

void bar_colours_back(void)
{
	int i;
	if (themed)
		for (i = 0; i < TPENS; i++)
			vs_color(vdi_h, 16 + i, saved[i]);
}

/* ---- the layout ---- */

#define LIST_ROWS 6

static GRECT w_all, w_bar, w_art, w_txt, w_ctl, w_pos, w_out, w_list;
static GRECT b_btn[BAR_BTNS];	/* by BH_SHUFFLE .. BH_FWD10 */
static GRECT w_track, w_vol;
static short bar_h, row_h, rad;

static void make_masks(void);

int bar_mini;			/* the mini player: the bar alone */

void bar_size(short *w, short *h)
{
	/* (the title and artist lines in the content font, the badges' line
	   and the times in the system font's: as before with the system's) */
	short fh = cf_h > ch ? cf_h : ch, bh = 2 * fh + 2 * ch + 4, rh = fh + 4;
	*w = 56 * cw;		/* (Erez, 3 Nov 2026: 56 columns, one row) */
	*h = bar_mini ? bh : bh + (1 + LIST_ROWS) * rh;
}

static void rect(GRECT *r, short x, short y, short w, short h)
{
	r->x = x;
	r->y = y;
	r->w = w;
	r->h = h;
}


void bar_layout(const GRECT *work)
{
	short x, y, art, mid, bw, gap, sw;
	w_all = *work;
	{
		short fh = cf_h > ch ? cf_h : ch;
		bar_h = 2 * fh + 2 * ch + 4;	/* (4 ch + 4 in the system font) */
		row_h = fh + 4;
	}
	rect(&w_bar, work->x, work->y, work->w, bar_h);
	art = bar_h - 12;
	rect(&w_art, work->x + 6, work->y + 6, art, art);
	/* the title, the artist, and under them the labels: room for both
	   ("320 KBPS", "44.1 KHZ") */
	rect(&w_txt, w_art.x + art + 10, work->y + 6, 19 * cw, bar_h - 12);
	/* the right: the output over the speaker and the volume */
	rect(&w_out, work->x + work->w - 6 - 7 * cw, work->y, 7 * cw, bar_h);
	rect(&w_vol, w_out.x + 18, work->y + bar_h - 6 - ch / 2 - 5, w_out.w - 18, 10);
	/* the middle: Previous, 10 s back, Play/Pause, 10 s forward, Next,
	   the position under them (Shuffle and Repeat: the Play menu's). The
	   10 s buttons either side of Play/Pause, Previous and Next a button
	   further out (decided 17 Nov 2026: a small circle with an arrow back
	   or forward and a 10 inside, either side of Play/Pause) */
	x = w_txt.x + w_txt.w + 6;
	rect(&w_ctl, x, work->y, w_out.x - 8 - x, bar_h);
	rad = (ch * 13 + 8) / 16;		/* the round button's radius: 13 on VGA */
	bw = (ch * 22 + 8) / 16;
	gap = 6;
	mid = w_ctl.x + w_ctl.w / 2;
	y = work->y + 6;
	rect(&b_btn[BH_PLAY - 1], mid - rad, y, 2 * rad, 2 * rad);
	sw = ch >= 16 ? bw : bw + 7;	/* (the 10 s buttons: room for the "10" in a low resolution's flat pixels) */
	rect(&b_btn[BH_BACK10 - 1], mid - rad - gap - sw, y + rad - bw / 2, sw, bw);
	rect(&b_btn[BH_FWD10 - 1], mid + rad + gap, y + rad - bw / 2, sw, bw);
	rect(&b_btn[BH_PREV - 1], mid - rad - 2 * gap - sw - bw, y + rad - bw / 2, bw, bw);
	rect(&b_btn[BH_NEXT - 1], mid + rad + 2 * gap + sw, y + rad - bw / 2, bw, bw);
	rect(&b_btn[BH_SHUFFLE - 1], 0, 0, 0, 0);
	rect(&b_btn[BH_REPEAT - 1], 0, 0, 0, 0);
	/* the times, 5 characters and a gap each side of the track */
	y = w_vol.y + 5 - ch / 2;
	rect(&w_pos, w_ctl.x, y, w_ctl.w, ch);
	rect(&w_track, w_ctl.x + 5 * cw + 4, y + ch / 2 - 2, w_ctl.w - 10 * cw - 8, 4);
	rect(&w_list, work->x, work->y + bar_h, work->w, work->h - bar_h);
	badge_init(vdi_h, ch >= 16 ? 13 : 6);	/* (the badges' small font: its cell) */
	make_masks();
}

void bar_area(int parts, GRECT *r)
{
	if (parts == BP_TIME)
		*r = w_pos;
	else if (parts == BP_PLAY)
		*r = b_btn[BH_PLAY - 1];
	else if (parts == BP_LIST)
		*r = w_list;
	else if (parts == BP_ART)
		*r = w_art;
	else if (parts == BP_TITLE) {
		*r = w_txt;
		r->h = 2 * ch + 2;
	}
	else if (parts == BP_LEFT) {
		*r = w_bar;
		r->w = w_ctl.x - w_bar.x;
		r->h -= 1;
	} else if (parts == BP_RIGHT) {
		*r = w_bar;
		r->x = w_out.x;
		r->w = w_bar.x + w_bar.w - w_out.x;
		r->h -= 1;
	} else if (parts == BP_NAV) {
		*r = b_btn[BH_PREV - 1];
		r->w = b_btn[BH_NEXT - 1].x + b_btn[BH_NEXT - 1].w - r->x;
	} else if (parts == BP_VOL) {
		*r = w_vol;
		r->x -= 18;
		r->w += 18;
	}
	else if (parts == (BP_TIME | BP_PLAY)) {
		*r = w_ctl;
	} else
		*r = w_all;
}

static int in(const GRECT *b, short x, short y)
{
	return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h;
}

int bar_hit(short x, short y)
{
	int i;
	GRECT pos;
	for (i = 0; i < BAR_BTNS; i++)
		if (in(&b_btn[i], x, y))
			return BH_SHUFFLE + i;
	pos = w_track;
	pos.y = w_pos.y - 2;
	pos.h = w_pos.h + 4;
	pos.x -= 4;
	pos.w += 8;
	if (in(&pos, x, y))
		return BH_POS;
	pos = w_vol;			/* (a little taller and wider than it looks) */
	pos.x -= 4;
	pos.w += 8;
	pos.y -= 3;
	pos.h += 6;
	if (in(&pos, x, y))
		return BH_VOL;
	if (in(&w_list, x, y))
		return BH_LIST;
	return BH_NONE;
}

int bar_pos_at(short x)
{
	long p = (long)(x - w_track.x) * 1000 / (w_track.w > 0 ? w_track.w : 1);
	return p < 0 ? 0 : p > 1000 ? 1000 : (int)p;
}

/* ---- drawing ---- */

static short cur_fill = -1, cur_pat = -1, cur_line = -1, cur_tcol = -1, cur_fx = -1;

static void box(short x, short y, short w, short h, short pen, int pat)
{
	short p[4];
	if (w <= 0 || h <= 0)
		return;
	if (cur_pat != pat) {
		vsf_interior(vdi_h, pat ? 2 : 1);
		if (pat)
			vsf_style(vdi_h, 4);
		vsf_perimeter(vdi_h, 0);
		cur_pat = pat;
	}
	if (cur_fill != pen) {
		vsf_color(vdi_h, pen);
		cur_fill = pen;
	}
	p[0] = x;
	p[1] = y;
	p[2] = x + w - 1;
	p[3] = y + h - 1;
	vr_recfl(vdi_h, p);
}

static void gbox(const GRECT *r, short pen)
{
	box(r->x, r->y, r->w, r->h, pen, 0);
}

static void line(short x1, short y1, short x2, short y2, short pen)
{
	short p[4];
	if (cur_line != pen) {
		vsl_color(vdi_h, pen);
		cur_line = pen;
	}
	p[0] = x1;
	p[1] = y1;
	p[2] = x2;
	p[3] = y2;
	v_pline(vdi_h, 2, p);
}

/* text in a pen, transparent, cut to cols characters */
/* fx: the VDI's effects (2: light, GEM's look for what can't be chosen,
   in any number of colours) */
static inline __attribute__((always_inline)) void text_e(short x, short y, const char *s, short cols, short pen,
							  short fx)
{
	long n = (long)strlen(s);
	if (n > cols)
		n = cols;
	if (n <= 0)
		return;
	if (cf_id != 1)
		cfont_select(0);	/* (a GDOS font chosen: the system font for this text) */
	if (!(cw & 7))
		x = (x + 3) & ~7;
	if (cur_tcol != pen) {
		vst_color(vdi_h, pen);
		cur_tcol = pen;
	}
	if (cur_fx != fx) {
		vst_effects(vdi_h, fx);
		cur_fx = fx;
	}
	text_n(vdi_h, x, y, s, n);
}

static void text(short x, short y, const char *s, short cols, short pen)
{
	text_e(x, y, s, cols, pen, 0);
}

/* text in the content font (Options > Font...), cut to the place cols
   characters of the system font's take, in the content font's cells; fx
   as text_e's. With the system font, text_e as before: nothing more a
   text (the STE's start 85 ms slower with a division and a strlen more a
   row's text). The system font set again by the next text_e, and at the
   end of each part that draws in it */
static void text_c(short x, short y, const char *s, short cols, short pen, short fx)
{
	long n, most;
	if (cf_id == 1) {
		text_e(x, y, s, cols, pen, fx);
		return;
	}
	n = (long)strlen(s);
	most = (long)cols * cw / cf_w;
	if (n > most)
		n = most;
	if (n <= 0)
		return;
	cfont_select(1);
	if (cur_tcol != pen) {
		vst_color(vdi_h, pen);
		cur_tcol = pen;
	}
	if (cur_fx != fx) {
		vst_effects(vdi_h, fx);
		cur_fx = fx;
	}
	text_n(vdi_h, x, y, s, n);
}

/* ---- the masks ---- */

typedef struct {
	short w, h, wpl;
	unsigned short *bits;
} MASK;

static long pool_used;
static GRECT clip_r;			/* the redraw's rectangle */

static short isqrt(long v)
{
	short r = 0;
	while ((long)(r + 1) * (r + 1) <= v)
		r++;
	return r;
}

static int mask_new(MASK *m, short w, short h)
{
	long n;
	m->w = w;
	m->h = h;
	m->wpl = (short)((w + 15) / 16);
	n = (long)m->wpl * h;
	m->bits = 0;
	if (!pool || pool_used + n > POOL_WORDS)
		return 0;
	m->bits = pool + pool_used;
	pool_used += n;
	memset(m->bits, 0, (size_t)n * 2);
	return 1;
}

static void mask_run(MASK *m, short y, short x0, short x1)
{
	short x;
	for (x = x0; x < x1; x++)
		m->bits[y * m->wpl + (x >> 4)] |= 0x8000 >> (x & 15);
}

static void mask_disc(MASK *m, short r)
{
	short dy;
	if (!mask_new(m, 2 * r, 2 * r))
		return;
	for (dy = -r; dy < r; dy++) {
		long yy = 2 * dy + 1;
		short dx = isqrt(((long)4 * r * r - yy * yy) / 4);
		mask_run(m, dy + r, r - dx, r + dx);
	}
}

/* pointing right (dir 1) or left (-1), w by h */
static void mask_tri(MASK *m, short w, short h, int dir)
{
	short i;
	if (!mask_new(m, w, h))
		return;
	for (i = 0; i < h; i++) {
		short d = i < h - 1 - i ? i : h - 1 - i;
		short len = (short)(((long)w * (2 * d + 1) + h - 1) / h);
		if (len > w)
			len = w;
		mask_run(m, i, dir > 0 ? 0 : w - len, dir > 0 ? len : w);
	}
}

/* the 10 s buttons' sign (decided 17-18 Nov 2026: clear arrows, a thinner
   ring, no bigger than the other buttons, a smaller 10 centred): a ring a
   pixel wide, its end turned into an arrowhead pointing down and a gap
   after it, a pixel clear of a small "10" (3 by 5) centred in it; drawn
   by hand, a pixel at a time, for the VGA's square pixels (18
   by 13, Previous and Next 11 high) and for a low resolution's flat ones
   (18 by 9). Bit 0 of each row its right-hand pixel */
static const unsigned long skip_big[2][13] = {	/* 18 by 13: back, forward */
	{ 0x00FC0UL, 0x03870UL, 0x06018UL, 0x04008UL, 0x0C5CCUL, 0x3ED44UL,
	  0x1C544UL, 0x08544UL, 0x005CCUL, 0x04008UL, 0x06018UL, 0x03870UL,
	  0x00FC0UL
	},
	{ 0x00FC0UL, 0x03870UL, 0x06018UL, 0x04008UL, 0x0C5CCUL, 0x08D5FUL,
	  0x0854EUL, 0x08544UL, 0x0C5C0UL, 0x04008UL, 0x06018UL, 0x03870UL,
	  0x00FC0UL
	}
};
static const unsigned long skip_small[2][9] = {	/* 18 by 9: back, forward */
	{ 0x01FE0UL, 0x07038UL, 0x0C5CCUL, 0x3ED44UL, 0x1C544UL, 0x00544UL,
	  0x045CCUL, 0x07038UL, 0x01FE0UL
	},
	{ 0x01FE0UL, 0x07038UL, 0x0C5CCUL, 0x08D5FUL, 0x0854EUL, 0x08540UL,
	  0x0C5C8UL, 0x07038UL, 0x01FE0UL
	}
};

static void mask_skip(MASK *m, int big, int fwd)
{
	short w = 18, h = big ? 13 : 9, y;
	const unsigned long *rows = big ? skip_big[fwd] : skip_small[fwd];
	if (!mask_new(m, w, h))
		return;
	/* (a row in one step: its bits to the top of a long, two words; not
	   a pixel at a time, a shift each, 5 ms on an 8 MHz 68000) */
	for (y = 0; y < h; y++) {
		unsigned long v = rows[y] << (32 - w);
		m->bits[y * m->wpl] = (unsigned short)(v >> 16);
		m->bits[y * m->wpl + 1] = (unsigned short)v;
	}
}

static void mask_draw(const MASK *m, short x, short y, short pen)
{
	GRECT r;
	MFDB src, dst;
	short pxy[8], colors[2];
	if (!m->bits)
		return;
	rect(&r, x, y, m->w, m->h);
	if (!rc_intersect(&clip_r, &r))
		return;
	memset(&src, 0, sizeof(src));
	memset(&dst, 0, sizeof(dst));
	src.fd_addr = m->bits;
	src.fd_w = (short)(m->wpl * 16);
	src.fd_h = m->h;
	src.fd_wdwidth = m->wpl;
	src.fd_nplanes = 1;
	pxy[0] = r.x - x;
	pxy[1] = r.y - y;
	pxy[2] = pxy[0] + r.w - 1;
	pxy[3] = pxy[1] + r.h - 1;
	pxy[4] = r.x;
	pxy[5] = r.y;
	pxy[6] = r.x + r.w - 1;
	pxy[7] = r.y + r.h - 1;
	colors[0] = pen;
	colors[1] = 0;
	vrt_cpyfm(vdi_h, 2, pxy, &src, &dst, colors);	/* transparent */
}

/* ---- the badges (the bit rate, the rate, where it plays): common's
   badge.c (AERA-Atari 7a84fd1, from this bar's own of 0.27): the text in
   the system font's small size (6 x 6; decided 5 Nov 2026), in a
   box a pixel clear of it all round, centred in the row of height rh at
   y, made once as it changes into a one-plane form, box and all, and
   drawn with one raster copy */
static BADGE bt[3];

/* the badge's width; draw 0: only measured */
static short badge(int slot, short x, short y, short rh, const char *s, short pen, int draw)
{
	short c[4];
	if (!draw || !*s)
		return badge_width(s);
	c[0] = clip_r.x;
	c[1] = clip_r.y;
	c[2] = clip_r.x + clip_r.w - 1;
	c[3] = clip_r.y + clip_r.h - 1;
	badge_draw(&bt[slot], x, y, rh, s, pen, c);
	if (badge_vdi) {		/* (the VDI's way: its attributes changed) */
		cur_fill = cur_pat = cur_tcol = cur_fx = -1;
		draw_forget();
	}
	return badge_width(s);
}

/* the shapes, made for the layout's sizes */
static MASK k_art, k_hole, k_spot, k_ptri, k_prev, k_next, k_spk, k_back, k_fwd;

static void make_masks(void)
{
	short g = (short)(rad * 14 / 13), h = b_btn[BH_PREV - 1].h / 2;
	pool_used = 0;
	mask_disc(&k_art, w_art.w / 2 - 3);
	mask_disc(&k_hole, 6);
	mask_disc(&k_spot, 2);
	mask_tri(&k_ptri, g * 3 / 4 + 1, g, 1);
	mask_tri(&k_prev, h * 3 / 4 + 1, h, -1);
	mask_tri(&k_next, h * 3 / 4 + 1, h, 1);
	mask_tri(&k_spk, 5, 13, -1);
	mask_skip(&k_back, ch >= 16, 0);
	mask_skip(&k_fwd, ch >= 16, 1);
}

static void fmt_time(char *out, int n, long ms)
{
	long s = ms / 1000;
	snprintf(out, (size_t)n, "%ld:%02ld", s / 60, s % 60);
}

short bar_art_side(void)
{
	return w_art.w;
}

static void draw_art(void)
{
	/* the file's own picture; else EPlay's, a record */
	short cx = w_art.x + w_art.w / 2, cy = w_art.y + w_art.h / 2;
	if (art_ready()) {
		art_draw(w_art.x, w_art.y, &clip_r);
		return;
	}
	gbox(&w_art, p_trk);
	mask_draw(&k_art, cx - k_art.w / 2, cy - k_art.h / 2, p_bar);
	mask_draw(&k_hole, cx - 6, cy - 6, p_acc);
	mask_draw(&k_spot, cx - 2, cy - 2, p_bar);
}

/* ---- the title's and the artist's scroll (decided 11 Nov 2026: a line cut
   on the right scrolls to and fro): a line wider than its place moves a character every
   SCR_STEP ms, and waits SCR_HOLD at each end. A character at a time
   keeps the text on its cells (text_plain's fast way: one line drawn, the
   stock machines' speed rule) */
#define SCR_STEP 250
#define SCR_HOLD 2000
static char scr_txt[2][128];
static short scr_len[2], scr_off[2], scr_cols;
static signed char scr_dir[2];
static unsigned long scr_due[2];

static void bar_lines(const char **title, const char **artist)
{
	*title = play_tags.title[0] ? play_tags.title : play_name[0] ? play_name : "No file";
	*artist = play_tags.artist[0] ? play_tags.artist : play_name[0] ? "" : "File > Open... (^O)";
	if (play_is_live() && play_name[0]) {
		/* a station (Erez, 8 Nov 2026): the song now on top, the
		   station's name under it (the station's alone until its first) */
		const char *song = play_net_title();
		*title = song[0] ? song : play_name;
		*artist = song[0] ? play_name : "";
	}
}

/* line k's text now: from its start again when it changed */
static const char *scr_line(int k, const char *s, short cols)
{
	if (strncmp(s, scr_txt[k], sizeof(scr_txt[k]) - 1) || cols != scr_cols) {
		snprintf(scr_txt[k], sizeof(scr_txt[k]), "%s", s);
		scr_len[k] = (short)strlen(scr_txt[k]);
		scr_off[k] = 0;
		scr_dir[k] = 1;
		scr_due[k] = tos_ms() + SCR_HOLD;
	}
	return scr_len[k] > cols ? scr_txt[k] + scr_off[k] : s;
}

int bar_scroll_step(void)
{
	unsigned long now = tos_ms();
	int k, moved = 0;
	for (k = 0; k < 2; k++) {
		short over = scr_len[k] - scr_cols;
		if (over <= 0 || !scr_cols || (long)(now - scr_due[k]) < 0)
			continue;
		scr_off[k] += scr_dir[k];
		if (scr_off[k] >= over || scr_off[k] <= 0) {
			scr_off[k] = scr_off[k] >= over ? over : 0;
			scr_dir[k] = (signed char)-scr_dir[k];
			scr_due[k] = now + SCR_HOLD;
		} else
			scr_due[k] = now + SCR_STEP;
		moved = 1;
	}
	return moved;
}

long bar_scroll_wait(void)
{
	unsigned long now = tos_ms();
	long w = -1;
	int k;
	for (k = 0; k < 2; k++)
		if (scr_cols && scr_len[k] > scr_cols) {
			long d = (long)(scr_due[k] - now);
			if (d < 0)
				d = 0;
			if (w < 0 || d < w)
				w = d;
		}
	return w;
}

/* the title and the artist (a scroll's step draws these alone) */
static void draw_lines(void)
{
	const char *title, *artist;
	short x = w_txt.x, cols = (short)(w_txt.w / cf_w), fh = cf_h > ch ? cf_h : ch;
	bar_lines(&title, &artist);
	title = scr_line(0, title, cols);
	artist = scr_line(1, artist, cols);
	scr_cols = cols;
	text_c(x, w_txt.y, title, (short)(w_txt.w / cw), p_txt, 0);
	text_c(x, w_txt.y + fh + 2, artist, (short)(w_txt.w / cw), p_dim, 0);
	if (cf_id != 1)
		cfont_select(0);
}

static void draw_text(void)
{
	char t[24];
	short x = w_txt.x;
	draw_lines();
	if (play_name[0]) {
		short y = w_txt.y + 2 * (cf_h > ch ? cf_h : ch) + 6;
		if (play_kbps > 0) {
			snprintf(t, sizeof(t), "%ld KBPS", play_kbps);
			x += badge(0, x, y, ch + 2, t, p_dim, 1) + 4;
		}
		if (play_hz > 0) {
			if (play_hz % 1000)
				snprintf(t, sizeof(t), "%ld.%ld KHZ", play_hz / 1000, play_hz % 1000 / 100);
			else
				snprintf(t, sizeof(t), "%ld KHZ", play_hz / 1000);
			badge(1, x, y, ch + 2, t, p_dim, 1);
		}
	}
}

/* the speaker (its waves as loud as it is) and the volume, drawn as the
   position bar is (Erez, 3 Nov 2026) */
static void draw_vol(void)
{
	short x = w_vol.x - 18, y = w_vol.y + 5;
	int v = bar_vdrag >= 0 ? bar_vdrag : play_volume();
	short fillw = (short)((long)w_vol.w * v / VOL_MAX);
	box(x, w_vol.y, w_vol.x - x, w_vol.h, p_bar, 0);
	box(w_vol.x, w_vol.y, w_vol.w, w_vol.h, p_bar, 0);
	box(x, y - 2, 4, 5, p_txt, 0);
	mask_draw(&k_spk, x + 3, y - 6, p_txt);
	if (v > 0)
		line(x + 10, y - 2, x + 10, y + 2, p_txt);
	if (v > VOL_MAX / 2)
		line(x + 13, y - 4, x + 13, y + 4, p_txt);
	box(w_vol.x, w_vol.y + 4, w_vol.w, 2, p_trk, 0);
	box(w_vol.x, w_vol.y + 3, fillw, 4, p_acc, 0);
}

int bar_vol_at(short x)
{
	long v = ((long)(x - w_vol.x) * VOL_MAX + w_vol.w / 2) / (w_vol.w > 0 ? w_vol.w : 1);
	return v < 0 ? 0 : v > VOL_MAX ? VOL_MAX : (int)v;
}

static void draw_out(void)
{
	short x = w_out.x, y = w_out.y + 8;
	if (play_via && play_via[0]) {
		/* (over the speaker and the volume, in the middle of them) */
		short w = badge(2, 0, 0, 0, play_via, p_acc, 0);
		badge(2, x + (w_out.w - w) / 2, y, ch + 2, play_via, p_acc, 1);
	}
	draw_vol();
}

/* the 10 s buttons: bright where the file can move (open, with a length,
   not a station: a library's song or an episode its
   server lets EPlay go into is not one); as last drawn (-1: not yet) */
static int skip_drawn = -1;

static int skip_can_now(void)
{
	return play_is_open() && play_len_ms() > 0 && (!play_is_net() || play_net_seekable());
}

int bar_skip_stale(void)
{
	return skip_drawn != skip_can_now();
}

void bar_btn_area(int hit, GRECT *r)
{
	*r = b_btn[hit - 1];
}

static void draw_buttons(int parts)
{
	int pressed = bar_held == BH_PLAY;
	GRECT *b = &b_btn[BH_PLAY - 1];
	short cx = b->x + rad, cy = b->y + rad, g = (short)(rad * 14 / 13);
	if (parts & BP_PLAY) {
		/* the bare symbol in the family's accent, as the volume's (Erez's
		   design E, 8 Nov 2026: no disc round it); white while pressed */
		short pen = pressed ? p_txt : play_name[0] ? p_acc : p_trk, w = (short)((g + 2) / 4);
		gbox(b, p_bar);
		if (play_state() == PS_PLAYING) {
			/* Pause's two bars, a bar's width apart */
			box(cx - w - w / 2, cy - g / 2, w, g, pen, 0);
			box(cx + w - w / 2, cy - g / 2, w, g, pen, 0);
		} else
			mask_draw(&k_ptri, cx - g * 3 / 8, cy - g / 2, pen);
	}
	if (parts & (BP_TEXT | BP_NAV)) {
		/* Previous, Next: the list's, dim where there is none */
		int i;
		short pen;
		int can = skip_can_now();
		for (i = 0; i < BAR_BTNS; i++) {
			GRECT *c = &b_btn[i], in = *c;
			short x = c->x + c->w / 2, y = c->y + c->h / 2, h = c->h / 2, ww = h * 3 / 4;
			if (i == BH_PLAY - 1 || !c->w || !rc_intersect(&clip_r, &in))
				continue;	/* (only those in the redraw's rectangle) */
			gbox(c, p_bar);
			switch (i + 1) {
			case BH_PREV:
				pen = bar_held == BH_PREV ? p_acc : order_has_prev(&list_order, list_cur) ? p_txt : p_dim;
				box(x - ww / 2 - 2, y - h / 2, 2, h, pen, 0);
				mask_draw(&k_prev, x - ww / 2, y - h / 2, pen);
				break;
			case BH_NEXT:
				pen = bar_held == BH_NEXT ? p_acc : order_has_next(&list_order, list_cur) ? p_txt : p_dim;
				mask_draw(&k_next, x - ww / 2, y - h / 2, pen);
				box(x + ww / 2 + 1, y - h / 2, 2, h, pen, 0);
				break;
			case BH_BACK10:
			case BH_FWD10:
				/* 10 s back, forward: dim where the file can't go there
				   (none, a station, no length) */
				pen = bar_held == i + 1 ? p_acc : can ? p_txt : p_dim;
				skip_drawn = can;
				{
					const MASK *k = i + 1 == BH_BACK10 ? &k_back : &k_fwd;
					mask_draw(k, c->x + (c->w - k->w) / 2, c->y + (c->h - k->h) / 2, pen);
				}
				break;
			case BH_SHUFFLE:
				line(x - 6, y - 3, x - 3, y - 3, p_dim);
				line(x - 3, y - 3, x + 2, y + 3, p_dim);
				line(x + 2, y + 3, x + 6, y + 3, p_dim);
				line(x - 6, y + 3, x - 3, y + 3, p_dim);
				line(x - 3, y + 3, x + 2, y - 3, p_dim);
				line(x + 2, y - 3, x + 6, y - 3, p_dim);
				break;
			case BH_REPEAT:
				line(x - 6, y + 1, x - 6, y - 3, p_dim);
				line(x - 6, y - 3, x + 4, y - 3, p_dim);
				line(x + 2, y - 5, x + 4, y - 3, p_dim);
				line(x + 6, y - 1, x + 6, y + 3, p_dim);
				line(x + 6, y + 3, x - 4, y + 3, p_dim);
				line(x - 2, y + 5, x - 4, y + 3, p_dim);
				break;
			}
		}
	}
}

static void draw_time(void)
{
	char a[12], b[12];
	long len = play_len_ms(), at = play_name[0] ? play_ms() : 0, fillw;
	gbox(&w_pos, p_bar);
	if (!play_name[0])
		len = 0;
	if (bar_drag >= 0)
		at = len * bar_drag / 1000;
	if (at > len)
		at = len;
	{
		/* (the rigs: a line when the bar turns live or to a length, not each draw) */
		static int said = -1;
		int now = !play_name[0] ? -1 : play_is_live() ? 0 : len > 0 ? 1 : 2;
		if (now != said && now >= 0) {
			nf_debug(now == 0 ? "EPLAY bar: live\n" : now == 1 ? "EPLAY bar: a length\n" : "EPLAY bar: no length\n");
		}
		said = now;
	}
	if (play_is_live() && play_name[0]) {
		/* a station: the time since it started, "Live" for the length,
		   the position bar greyed (nothing to go to) */
		fmt_time(a, sizeof(a), play_ms());
		text(w_track.x - 4 - (short)strlen(a) * cw, w_pos.y, a, 6, p_dim);
		text(w_track.x + w_track.w + 4, w_pos.y, "Live", 6, p_dim);
		box(w_track.x, w_track.y + 1, w_track.w, 2, p_trk, 0);
		return;
	}
	fmt_time(a, sizeof(a), at);
	fmt_time(b, sizeof(b), len);
	text(w_track.x - 4 - (short)strlen(a) * cw, w_pos.y, a, 6, p_dim);
	text(w_track.x + w_track.w + 4, w_pos.y, b, 6, p_dim);
	box(w_track.x, w_track.y + 1, w_track.w, 2, p_trk, 0);
	fillw = len > 0 ? w_track.w * at / len : 0;
	box(w_track.x, w_track.y, (short)fillw, 4, p_acc, 0);
}

/* the row number's column: two digits and a cell after them, in the
   content font's cells where they are wider than the system font's */
static short num_w(void)
{
	return (short)(3 * (cf_w > cw ? cf_w : cw));
}

/* one row of the list: the file i, its ground the playing row's (the
   bar's colours), the selected one's, or every other one's */
static void draw_row(int i)
{
	short x = w_list.x + cw, ry = w_list.y + (short)(i - list_top + 1) * row_h;
	short c_title = x + num_w(), c_time = w_list.x + w_list.w - 6 * cw, c_album = c_time - 13 * cw,
	      c_artist = c_album - 12 * cw, tw = (short)((c_artist - c_title) / cw - 1);
	short fg = 1;
	ENTRY *e = list_at(i);
	char t[12];
	if (i < list_top || ry + row_h > w_list.y + w_list.h)
		return;
	if (e && i == list_cur) {
		box(w_list.x, ry, w_list.w, row_h, p_bar, 0);
		fg = p_acc;
	} else if (e && e->sel && !mono) {
		box(w_list.x, ry, w_list.w, row_h, p_dim, 0);
		fg = p_bar;
	} else
		box(w_list.x, ry, w_list.w, row_h, (i - list_top) & 1 ? p_alt : 0, 0);
	if (!e)
		return;
	if (e->sel && mono && i != list_cur) {	/* (mono: lines over and under) */
		box(w_list.x, ry, w_list.w, 1, 1, 0);
		box(w_list.x, ry + row_h - 1, w_list.w, 1, 1, 0);
	}
	snprintf(t, sizeof(t), "%d", i + 1);
	/* (right-aligned in its column, a cell clear of the title) */
	text_c(cf_id == 1 ? x + (i + 1 < 10 ? cw : 0) : x + num_w() - (short)(strlen(t) + 1) * cf_w, ry + 2, t, 3, fg, 0);
	/* a row it can't play (an MP3 without a DSP, a file it couldn't read):
	   in the dim pen where there is one, else light, as GEM shows what
	   can't be chosen (four colours have no grey; mono, no pen at all) */
	if (e->bad && i != list_cur && (mono || p_dim == 0))
		text_c(c_title, ry + 2, list_name(e), tw, fg, 2);
	else
		text_c(c_title, ry + 2, list_name(e), tw, e->bad && i != list_cur ? p_dim : fg, 0);
	text_c(c_artist, ry + 2, e->artist, 11, fg, 0);
	text_c(c_album, ry + 2, e->album, 12, fg, 0);
	if (e->len_ms > 0) {
		fmt_time(t, sizeof(t), e->len_ms);
		text_c(w_list.x + w_list.w - cw - (short)strlen(t) * cf_w, ry + 2, t, 6, fg, 0);
	}
	if (cf_id != 1)
		cfont_select(0);
}

static void draw_list(void)
{
	short y = w_list.y, x = w_list.x + cw;
	short c_title = x + num_w(), c_time = w_list.x + w_list.w - 6 * cw, c_album = c_time - 13 * cw,
	      c_artist = c_album - 12 * cw;
	int r;
	gbox(&w_list, 0);
	text(x, y + 2, "#", 2, p_hdr);
	text(c_title, y + 2, "Title", 5, p_hdr);
	text(c_artist, y + 2, "Artist", 6, p_hdr);
	text(c_album, y + 2, "Album", 5, p_hdr);
	text(c_time + cw, y + 2, "Time", 4, p_hdr);
	box(w_list.x, y + row_h - 1, w_list.w, 1, mono ? 1 : p_dim, 0);
	if (!list_count()) {
		text(c_title, y + row_h + 2, "File > Open... (^O), or drag files here", 40, mono ? 1 : p_dim);
		return;
	}
	for (r = 0; r < bar_rows(); r++)
		draw_row(list_top + r);
}

int bar_rows(void)
{
	short n = (short)((w_list.h - row_h) / row_h);
	return n > 0 ? n : 0;
}

void bar_row_area(int i, GRECT *r)
{
	r->x = w_list.x;
	r->y = w_list.y + (short)(i - list_top + 1) * row_h;
	r->w = w_list.w;
	r->h = row_h;
}

/* one row drawn again, within clip (the redraw's rectangle) */
void bar_draw_row(const GRECT *clip, int i)
{
	GRECT r = *clip, a;
	short pxy[4];
	bar_row_area(i, &a);
	if (i < list_top || i >= list_top + bar_rows() || !rc_intersect(&a, &r))
		return;
	draw_forget();
	cur_fill = cur_pat = cur_line = cur_tcol = cur_fx = -1;
	clip_r = r;
	pxy[0] = r.x;
	pxy[1] = r.y;
	pxy[2] = r.x + r.w - 1;
	pxy[3] = r.y + r.h - 1;
	text_clip(vdi_h, pxy);
	vswr_mode(vdi_h, 2);
	draw_row(i);
	text_noclip(vdi_h);
	draw_forget();
}

int bar_row_at(short y)
{
	int r;
	if (y < w_list.y + row_h)
		return -1;
	r = (y - w_list.y) / row_h - 1;
	if (r >= bar_rows())
		return -1;
	r += list_top;
	return r < list_count() ? r : -1;
}

short bar_row_h(void)
{
	return row_h;
}

void bar_draw(const GRECT *clip, int parts)
{
	GRECT r = *clip;
	short pxy[4];
	draw_forget();
	cur_fill = cur_pat = cur_line = cur_tcol = cur_fx = -1;
	if (!rc_intersect(&w_all, &r))
		return;
	clip_r = r;
	pxy[0] = r.x;
	pxy[1] = r.y;
	pxy[2] = r.x + r.w - 1;
	pxy[3] = r.y + r.h - 1;
	text_clip(vdi_h, pxy);
	vswr_mode(vdi_h, 2);		/* (text over its ground: transparent) */
	vsl_type(vdi_h, 1);
	if (parts == BP_ART)
		draw_art();
	if (parts == BP_VOL)
		draw_vol();
	if (parts == BP_TITLE) {
		box(w_txt.x, w_txt.y, w_txt.w, 2 * (cf_h > ch ? cf_h : ch) + 2, p_bar, 0);
		draw_lines();
	}
	if (parts == BP_LEFT) {			/* (another file: a piece a turn) */
		box(w_bar.x, w_bar.y, w_ctl.x - w_bar.x, w_bar.h - 1, p_bar, 0);
		draw_art();
		draw_text();
	}
	if (parts == BP_RIGHT) {
		box(w_out.x, w_bar.y, w_bar.x + w_bar.w - w_out.x, w_bar.h - 1, p_bar, 0);
		draw_out();
	}
	if (parts & BP_TEXT) {
		box(w_bar.x, w_bar.y, w_bar.w, w_bar.h - 1, p_bar, 0);
		box(w_bar.x, w_bar.y + w_bar.h - 1, w_bar.w, 1, 1, 0);
		draw_art();
		draw_text();
		draw_out();
	}
	if (parts & (BP_PLAY | BP_TEXT | BP_NAV))
		draw_buttons(parts);
	if (parts & (BP_TIME | BP_TEXT))
		draw_time();
	if (parts & BP_LIST)
		draw_list();
	text_noclip(vdi_h);
	draw_forget();
}
