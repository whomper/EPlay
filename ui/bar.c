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
#include "transport.h"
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

/* the pens (common's transport.c): the bar, its text, the dim text, the
   accent, the track, the list's other rows, the list's header text */
#define p_bar tp_pen[TP_BAR]
#define p_txt tp_pen[TP_TXT]
#define p_dim tp_pen[TP_DIM]
#define p_acc tp_pen[TP_ACC]
#define p_trk tp_pen[TP_TRK]
#define p_alt tp_pen[TP_ALT]
#define p_hdr tp_pen[TP_HDR]
#define mono tp_mono

/* (before each of the controls' texts: the system font, where a GDOS font
   is chosen for the content) */
static void sys_font(void)
{
	if (cf_id != 1)
		cfont_select(0);
}

void bar_colours(void)
{
	tp_colours(0);
	if (!pool) {
		/* (ST RAM at the start, before any file's queue: 0.13's lesson) */
		pool = st_raster((long)POOL_WORDS * 2);	/* (draw.c: its guard, for NVDI's blits) */
	}
	tp_init(pool, POOL_WORDS, sys_font);
}

void bar_colours_back(void)
{
	tp_colours_back();
}

/* ---- the layout ---- */

#define LIST_ROWS 6

static GRECT w_all, w_bar, w_art, w_txt, w_ctl, w_out, w_list;
static short bar_h, row_h;

/* the bar's presses (BH_...) as common's controls (TP_...), and back */
static const unsigned char bh_tp[] = { TP_NONE, TP_NONE, TP_PREV, TP_PLAY, TP_NEXT, TP_NONE, TP_BACK, TP_FWD,
				       TP_POS, TP_VOL, TP_NONE };
static const unsigned char tp_bh[] = { BH_NONE, BH_PREV, BH_BACK10, BH_PLAY, BH_FWD10, BH_NEXT, BH_POS, BH_VOL };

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
	short x, art;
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
	/* the middle: Previous, 10 s back, Play/Pause, 10 s forward, Next,
	   the position under them (Shuffle and Repeat: the Play menu's), and
	   the speaker and the volume under the output: common's transport.c
	   (the 10 s buttons either side of Play/Pause, Previous and Next a
	   button further out: decided 17 Nov 2026) */
	x = w_txt.x + w_txt.w + 6;
	rect(&w_ctl, x, work->y, w_out.x - 8 - x, bar_h);
	tp_layout(&w_ctl, &w_out);
	rect(&w_list, work->x, work->y + bar_h, work->w, work->h - bar_h);
	badge_init(vdi_h, ch >= 16 ? 13 : 6);	/* (the badges' small font: its cell) */
	make_masks();
}

void bar_area(int parts, GRECT *r)
{
	if (parts == BP_TIME)
		tp_area(-TPP_TIME, r);
	else if (parts == BP_PLAY)
		tp_area(TP_PLAY, r);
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
	} else if (parts == BP_NAV)
		tp_area(-TPP_NAV, r);
	else if (parts == BP_VOL)
		tp_area(-TPP_VOL, r);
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
	int h = tp_hit(x, y);
	if (h != TP_NONE)
		return tp_bh[h];
	if (in(&w_list, x, y))
		return BH_LIST;
	return BH_NONE;
}

int bar_pos_at(short x)
{
	return tp_pos_at(x);
}

/* ---- drawing: through common's transport.c, which keeps the VDI's
   fill, line and text attributes as last set ---- */

#define clip_r tp_clip

static void box(short x, short y, short w, short h, short pen, int pat)
{
	tp_box(x, y, w, h, pen, pat);
}

static void gbox(const GRECT *r, short pen)
{
	tp_box(r->x, r->y, r->w, r->h, pen, 0);
}

static void text(short x, short y, const char *s, short cols, short pen)
{
	tp_text(x, y, s, cols, pen, 0);
}

/* text in the content font (Options > Font...), cut to the place cols
   characters of the system font's take, in the content font's cells; fx
   the VDI's effects (2: light, GEM's look for what can't be chosen). With
   the system font, tp_text as before: nothing more a text (the STE's
   start 85 ms slower with a division and a strlen more a row's text). The
   system font set again by the next tp_text, and at the end of each part
   that draws in it */
static void text_c(short x, short y, const char *s, short cols, short pen, short fx)
{
	long n, most;
	if (cf_id == 1) {
		tp_text(x, y, s, cols, pen, fx);
		return;
	}
	n = (long)strlen(s);
	most = (long)cols * cw / cf_w;
	if (n > most)
		n = most;
	if (n <= 0)
		return;
	cfont_select(1);
	tp_text_attr(pen, fx);
	text_n(vdi_h, x, y, s, n);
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
		tp_forget();
		draw_forget();
	}
	return badge_width(s);
}

/* the record, where a file has no picture: discs made for the layout's
   sizes, after the controls' (common's) */
static TP_MASK k_art, k_hole, k_spot;

static void make_masks(void)
{
	tp_mask_disc(&k_art, w_art.w / 2 - 3);
	tp_mask_disc(&k_hole, 6);
	tp_mask_disc(&k_spot, 2);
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
	tp_mask_draw(&k_art, cx - k_art.w / 2, cy - k_art.h / 2, p_bar);
	tp_mask_draw(&k_hole, cx - 6, cy - 6, p_acc);
	tp_mask_draw(&k_spot, cx - 2, cy - 2, p_bar);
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

/* the speaker and the volume (common's), as the volume is now or dragged */
static void draw_vol(void)
{
	TP_STATE st;
	st.vol = bar_vdrag >= 0 ? bar_vdrag : play_volume();
	st.vol_max = VOL_MAX;
	tp_draw(TPP_VOL, &st);
}

int bar_vol_at(short x)
{
	return tp_vol_at(x, VOL_MAX);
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
   server lets EPlay go into is not one); as last drawn: common's
   tp_skip_drawn (-1: not yet) */
static int skip_can_now(void)
{
	return play_is_open() && play_len_ms() > 0 && (!play_is_net() || play_net_seekable());
}

int bar_skip_stale(void)
{
	return tp_skip_drawn != skip_can_now();
}

void bar_btn_area(int hit, GRECT *r)
{
	tp_area(bh_tp[hit], r);
}

/* Play/Pause, Previous, the 10 s buttons and Next (common's), as the
   player is: Previous and Next the list's, dim where there is none */
static void draw_buttons(int parts)
{
	TP_STATE st;
	int tp = 0;
	st.held = bh_tp[bar_held];
	if (parts & BP_PLAY) {
		st.playing = play_state() == PS_PLAYING;
		st.loaded = play_name[0] != 0;
		tp |= TPP_PLAY;
	}
	if (parts & (BP_TEXT | BP_NAV)) {
		st.can_prev = order_has_prev(&list_order, list_cur);
		st.can_next = order_has_next(&list_order, list_cur);
		st.can_skip = skip_can_now();
		tp |= TPP_NAV;
	}
	tp_draw(tp, &st);
}

/* the times and the position (common's): a station's time since it began
   and "Live" */
static void draw_time(void)
{
	TP_STATE st;
	long len = play_len_ms(), at = play_name[0] ? play_ms() : 0;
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
	st.live = play_is_live() && play_name[0];
	st.at_ms = st.live ? play_ms() : at;
	st.len_ms = len;
	tp_draw(TPP_TIME, &st);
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
	bar_row_area(i, &a);
	if (i < list_top || i >= list_top + bar_rows() || !rc_intersect(&a, &r))
		return;
	draw_forget();
	tp_begin(&r);
	draw_row(i);
	tp_end();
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
	draw_forget();
	if (!rc_intersect(&w_all, &r))
		return;
	tp_begin(&r);			/* (the text clipped, transparent over its ground) */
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
	tp_end();
	draw_forget();
}
