/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * loadwin.c - the Performance window (View > Performance; 3 Dec 2026 as
 * the Load window, named again 4 Dec 2026): how much of the
 * processor (68030, 68000 or ColdFire) and of the Falcon's DSP the music
 * takes, each a meter of 25 segments (4 % each: green to 60 %, yellow to
 * 84 %, red above) and the figure, the most in the last 10 s a segment
 * held lit; then the music ready ahead, a cyan bar, on a scale of 1, 2, 5,
 * 10, 20, 30 s and on over the most seen this play (4 Dec 2026: the
 * queue's whole size, some 500 s of a station, left the bar a sliver).
 * One line a row but the DSP's, which says what it does. From play_load
 * once a second; only the segments and figures that changed are drawn
 * again. A click in it makes it one line (the owner's choice, 4 Dec 2026):
 * the processor's, the DSP's and the music ready side by side, meters of
 * 10 segments, no scales; a click again, the whole window. EPLAY.INF keeps
 * which (LOADWINDOW=x,y,open,line).
 * Fewer than 16 colours (an ST's high) give patterns in place of the
 * colours: half, three quarters, solid.
 */
#include <stdio.h>
#include <string.h>
#include "tos.h"
#include "gem.h"
#include "ui.h"
#include "prefs.h"
#include "play.h"
#include "alert.h"
#include "loadwin.h"
#include "text.h"
#include "click.h"

#define LKIND (NAME | CLOSER | MOVER)
#define SEGS_FULL 25
#define SEGS_LINE 10
#define PEAK_S 10		/* seconds the most is held */

static short lw = -1;
static GRECT work;
static unsigned long next_at;	/* (200 Hz: the next look) */

/* a meter's state as last drawn: lit segments, the held one (-1 none),
   its figure; and the last PEAK_S looks */
typedef struct {
	int lit, peak, pc, most;
	int hist[PEAK_S], hn;
} METER;
static METER m_cpu, m_dsp;
static long ldw_ms, ldw_most;	/* (set at the open: BSS, the 68030's pads) */
static long ldw_cap, ldw_seen;	/* the queue's whole, the most ahead seen in it */
static int ldw_px;
static char sub_dsp[32], foot[64];
static int has_dsp;		/* a Falcon: the DSP's row */
static int line;		/* one line (a click switches) */

/* the layout, from the system font's cell (set at the open) */
static short mx, lab_w, seg_w, seg_h, foot_y, win_w, win_h, row_y[3];
static short segs, lead_w, tdy;	/* a meter's segments, the music ready's bar, its text above the meters */
static short lab_x[3], met_x[3], fig_x[3], fig_c[3];	/* each row's label, meter and figure (fig_c characters) */

static int colour(void)
{
	return planes >= 4;
}

/* the VDI's standard pens */
#define C_WHITE 0
#define C_BLACK 1
#define C_RED 2
#define C_GREEN 3
#define C_CYAN 5
#define C_YELLOW 6
#define C_DGREY 9

static int zone(int k)
{
	int pc = (k + 1) * 100 / segs;
	return pc <= 60 ? 0 : pc <= 84 ? 1 : 2;
}

/* the second lines (what the DSP does, the footer): the dark grey pen
   where there is one, not the VDI's light effect (the owner, 4 Dec 2026:
   a proper grey, not greyed out); black on a mono or four-colour screen */
static void grey_text(short x, short y, const char *s, short cols)
{
	long n = (long)strlen(s);
	if (n > cols)
		n = cols;
	if (n <= 0)
		return;
	if (!colour()) {
		text_at(x, y, s, n, cols, 0);
		return;
	}
	font_sys_push();
	text_size_back();
	vswr_mode(vdi_h, 2);
	vst_effects(vdi_h, 0);
	vst_color(vdi_h, C_DGREY);
	text_n(vdi_h, x, y, s, n);
	draw_forget();			/* (draw.c's pen and mode as they aren't known) */
}

static void pat_fill(GRECT *r, int density)
{
	/* (two colours or four: half, three quarters, solid; the VDI's
	   pattern fills, its attributes put back for draw.c after) */
	short p[4];
	if (r->w <= 0 || r->h <= 0)
		return;
	p[0] = r->x;
	p[1] = r->y;
	p[2] = (short)(r->x + r->w - 1);
	p[3] = (short)(r->y + r->h - 1);
	vswr_mode(vdi_h, 1);
	vsf_color(vdi_h, C_BLACK);
	vsf_perimeter(vdi_h, 0);
	if (density >= 3)
		vsf_interior(vdi_h, 1);
	else {
		vsf_interior(vdi_h, 2);
		vsf_style(vdi_h, density == 1 ? 4 : 6);	/* (the sparser ones too near an unlit segment's dot: an STE) */
	}
	vr_recfl(vdi_h, p);
	draw_forget();
}

static short meter_y(int row)
{
	return (short)(work.y + row_y[row]);
}

static void seg_rect(int row, int k, GRECT *r)
{
	r->x = (short)(work.x + met_x[row] + k * seg_w + 1);
	r->y = (short)(meter_y(row) + 1);
	r->w = (short)(seg_w - 2);
	r->h = (short)(seg_h - 2);
}

static void draw_seg(int row, int k, int on)
{
	GRECT r;
	seg_rect(row, k, &r);
	if (colour()) {
		static const short lit_c[3] = { C_GREEN, C_YELLOW, C_RED };
		fill(&r, on ? lit_c[zone(k)] : C_DGREY);	/* (the darker pens too near the lit ones: Hatari's Falcon) */
	} else if (on) {
		pat_fill(&r, 1 + zone(k));
	} else {
		fill(&r, C_WHITE);
		r.x = (short)(r.x + r.w / 2);
		r.y = (short)(r.y + r.h / 2);
		r.w = r.h = 1;
		fill(&r, C_BLACK);
	}
}

static void meter_box(int row)
{
	GRECT r;
	r.x = (short)(work.x + met_x[row] - 1);
	r.y = (short)(meter_y(row) - 1);
	r.w = (short)(segs * seg_w + 2);
	r.h = (short)(seg_h + 2);
	frame(&r, C_BLACK);
	r.x++;
	r.y++;
	r.w = (short)(r.w - 2);
	r.h = (short)(r.h - 2);
	fill(&r, colour() ? C_BLACK : C_WHITE);
}

static void scale(int row, int pc_marks)
{
	short y = (short)(meter_y(row) + seg_h + 1), x0 = (short)(work.x + met_x[row]), w = (short)(segs * seg_w);
	int t;
	for (t = 0; t <= 4; t++) {
		short x = (short)(x0 + t * w / 4 - (t == 4));
		line_col(x, y, x, (short)(y + 2), C_BLACK);
	}
	if (pc_marks) {
		text_at(x0, (short)(y + 3), "0", 1, 1, TX_SMALL);
		text_at((short)(x0 + w / 2 - 6), (short)(y + 3), "50", 2, 2, TX_SMALL);
		text_at((short)(x0 + w - 18), (short)(y + 3), "100", 3, 3, TX_SMALL);
		text_size_back();
	}
}

static void figure(int row, const METER *m)
{
	char b[16];
	GRECT r;
	r.x = (short)(work.x + fig_x[row]);
	r.y = (short)(meter_y(row) - tdy);
	r.w = (short)(fig_c[row] * cw);
	r.h = ch;
	fill(&r, C_WHITE);
	if (m->pc < 0) {
		text_at(r.x, r.y, "  -", 3, 3, TX_BOLD);
		return;
	}
	snprintf(b, sizeof(b), line ? "%3d%%" : "%3d %%", m->pc);
	text_at(r.x, r.y, b, (long)strlen(b), fig_c[row], TX_BOLD);
}

static void label(int row, const char *l, const char *sub)
{
	GRECT r;
	r.x = (short)(work.x + lab_x[row]);
	r.y = (short)(meter_y(row) - tdy);
	r.w = (short)(line ? (short)strlen(l) * cw : lab_w - cw);
	r.h = (short)(sub && !line ? 2 * ch : ch);
	fill(&r, C_WHITE);
	text_at(r.x, r.y, l, (long)strlen(l), (short)(r.w / cw), TX_BOLD);
	if (sub && !line)
		grey_text(r.x, (short)(r.y + ch), sub, (short)(r.w / cw));
}

static const char *cpu_name(void)
{
#ifdef EPLAY_FB
	return "ColdFire";
#elif defined(EPLAY_ST)
	return "68000";
#else
	long c = get_cookie(0x5F435055L);	/* '_CPU' */
	return c >= 60 ? "68060" : c >= 40 ? "68040" : c >= 30 ? "68030" : c >= 20 ? "68020" : "68000";
#endif
}

/* the music ready's scale: 1, 2, 5, 10, 20, 30 s, then minutes, at or
   over the most seen, and no more than the queue holds */
static long lead_scale(long seen, long cap)
{
	static const long steps[] = { 1000, 2000, 5000, 10000, 20000, 30000, 60000, 120000, 300000, 600000 };
	long s = 0;
	int i;
	if (cap <= 0)
		return cap;
	for (i = 0; i < (int)(sizeof(steps) / sizeof(steps[0])); i++)
		if (steps[i] >= seen) {
			s = steps[i];
			break;
		}
	if (!s)
		s = (seen + 599999) / 600000 * 600000;
	return s < cap ? s : cap;
}

static void lead_bar(int row)
{
	GRECT r;
	short w = lead_w;
	int px = ldw_most > 0 && ldw_ms > 0 ? (int)((ldw_ms > ldw_most ? ldw_most : ldw_ms) * w / ldw_most) : 0;
	r.x = (short)(work.x + met_x[row] - 1);
	r.y = (short)(meter_y(row) - 1);
	r.w = (short)(w + 2);
	r.h = (short)(seg_h + 2);
	frame(&r, C_BLACK);
	r.x++;
	r.y++;
	r.h = (short)(seg_h);
	r.w = (short)px;
	if (colour())
		fill(&r, C_CYAN);
	else
		pat_fill(&r, 2);
	r.x = (short)(r.x + px);
	r.w = (short)(w - px);
	fill(&r, C_WHITE);
	ldw_px = px;
}

static void lead_text(int row)
{
	char b[16];
	GRECT r;
	r.x = (short)(work.x + fig_x[row]);
	r.y = (short)(meter_y(row) - tdy);
	r.w = (short)(fig_c[row] * cw);
	r.h = ch;
	fill(&r, C_WHITE);
	if (ldw_ms < 0)
		snprintf(b, sizeof(b), "  -");
	else
		snprintf(b, sizeof(b), line ? "%ld.%lds" : "%2ld.%ld s", ldw_ms / 1000, ldw_ms % 1000 / 100);
	text_at(r.x, r.y, b, (long)strlen(b), fig_c[row], TX_BOLD);
	if (ldw_most > 0 && !line) {
		short y = (short)(meter_y(row) + seg_h + 4), x0 = (short)(work.x + met_x[row]);
		char m[12];
		GRECT s;
		if (ldw_most >= 60000 && !(ldw_most % 60000))
			snprintf(m, sizeof(m), "%ld min", ldw_most / 60000);
		else
			snprintf(m, sizeof(m), "%ld s", (ldw_most + 500) / 1000);
		s.x = (short)(x0 + lead_w - 6 * 6);
		s.y = y;
		s.w = 6 * 6;
		s.h = 8;
		fill(&s, C_WHITE);
		text_at((short)(x0 + lead_w - 6 * (short)strlen(m)), y, m, (long)strlen(m), 6, TX_SMALL);
		text_at(x0, y, "0", 1, 1, TX_SMALL);
		text_size_back();
	}
}

static void footer(void)
{
	GRECT r;
	r.x = (short)(work.x + 1);
	r.y = (short)(work.y + foot_y);
	r.w = (short)(work.w - 2);
	r.h = ch;
	fill(&r, C_WHITE);
	grey_text((short)(work.x + mx), r.y, foot, (short)((work.w - 2 * mx) / cw));
}

static int lead_row(void)
{
	return has_dsp ? 2 : 1;
}

/* everything, within the clip */
static void draw_all(void)
{
	int k;
	fill(&work, C_WHITE);
	label(0, cpu_name(), 0);
	meter_box(0);
	for (k = 0; k < segs; k++)
		draw_seg(0, k, k < m_cpu.lit || k == m_cpu.peak);
	if (!line)
		scale(0, 1);
	figure(0, &m_cpu);
	if (has_dsp) {
		label(1, "DSP", sub_dsp);
		meter_box(1);
		for (k = 0; k < segs; k++)
			draw_seg(1, k, k < m_dsp.lit || k == m_dsp.peak);
		if (!line)
			scale(1, 1);
		figure(1, &m_dsp);
	}
	label(lead_row(), line ? "Ready" : "Music ready", 0);
	lead_bar(lead_row());
	lead_text(lead_row());
	if (line)
		return;
	scale(lead_row(), 0);
	line_col((short)(work.x + 1), (short)(work.y + foot_y - 4), (short)(work.x + work.w - 2), (short)(work.y + foot_y - 4),
		 C_DGREY);
	footer();
}

/* the drawing fn once for each of the window's rectangles over area */
static void each(const GRECT *area, void (*fn)(void *), void *arg)
{
	GRECT r;
	if (lw <= 0)
		return;
	wind_update(BEG_UPDATE);
	graf_mouse(M_OFF, 0);
	draw_forget();
	wind_get(lw, WF_FIRSTXYWH, &r.x, &r.y, &r.w, &r.h);
	while (r.w && r.h) {
		GRECT c = r;
		if (rc_intersect(area, &c) && rc_intersect(&work, &c)) {
			clip_on(&c);
			fn(arg);
		}
		wind_get(lw, WF_NEXTXYWH, &r.x, &r.y, &r.w, &r.h);
	}
	clip_off();
	draw_forget();
	graf_mouse(M_ON, 0);
	wind_update(END_UPDATE);
}

static void draw_all_fn(void *a)
{
	(void)a;
	draw_all();
}

/* a meter's changes: the segments that differ, its figure */
typedef struct {
	int row, lo, hi, opk, npk;
	const METER *m;
} SEGCHG;

static void seg_fn(void *a)
{
	const SEGCHG *c = a;
	int k;
	for (k = c->lo; k < c->hi; k++)
		draw_seg(c->row, k, k < c->m->lit || k == c->m->peak);
	if (c->opk >= 0 && (c->opk < c->lo || c->opk >= c->hi))
		draw_seg(c->row, c->opk, c->opk < c->m->lit || c->opk == c->m->peak);
	if (c->npk >= 0 && (c->npk < c->lo || c->npk >= c->hi))
		draw_seg(c->row, c->npk, 1);
	figure(c->row, c->m);
}

/* its segments lit and held, from its figure and its most */
static void meter_segs(METER *m)
{
	int pc = m->pc, lit, pk;
	lit = pc > 0 ? (pc * segs + 50) / 100 : 0;
	if (pc > 0 && !lit)
		lit = 1;		/* (some load: a segment) */
	pk = pc >= 0 && m->most > pc ? (m->most * segs + 50) / 100 - 1 : -1;
	if (pk >= segs)
		pk = segs - 1;
	if (pk >= 0 && pk < lit)
		pk = -1;
	m->lit = lit;
	m->peak = pk;
}

static void meter_set(METER *m, int row, int pc)
{
	int lit, pk, i, most = 0, olit = m->lit, opk = m->peak, opc = m->pc, omost = m->most;
	if (pc >= 0) {
		m->hist[m->hn++ % PEAK_S] = pc;
		for (i = 0; i < PEAK_S && i < m->hn; i++)
			if (m->hist[i] > most)
				most = m->hist[i];
	} else
		m->hn = 0;
	m->pc = pc;
	m->most = most;
	meter_segs(m);
	lit = m->lit;
	pk = m->peak;
	if (lw > 0 && (lit != olit || pk != opk || pc != opc || most != omost)) {
		SEGCHG c;
		GRECT a;
		c.row = row;
		c.lo = olit < lit ? olit : lit;
		c.hi = olit < lit ? lit : olit;
		c.opk = opk;
		c.npk = pk;
		c.m = m;
		a.x = work.x;
		a.y = (short)(meter_y(row) - tdy);
		a.w = work.w;
		a.h = (short)((ch > seg_h ? ch : seg_h) + tdy);	/* (the figure's line too: ch 16, seg_h 14) */
		each(&a, seg_fn, &c);
	}
}

static void lead_fn(void *a)
{
	(void)a;
	lead_bar(lead_row());
	lead_text(lead_row());
}

static void text_fn(void *a)
{
	if (a)
		label(1, "DSP", sub_dsp);
	else
		footer();
}

static void look(void)
{
	PLAYLOAD l;
	char s[32], f[64];
	long old_ms = ldw_ms, old_most = ldw_most;
	play_load(&l);
	{
		char d[96];
		snprintf(d, sizeof(d), "EPLAY load cpu %d dsp %d (%s) lead %ld of %ld\n", l.cpu, l.dsp, l.dsp_what, l.lead_ms,
			 l.lead_most);
		nf_debug(d);		/* (the rigs': nothing without NatFeats) */
	}
	meter_set(&m_cpu, 0, l.cpu);
	if (has_dsp) {
		if (l.voices > 0)
			snprintf(s, sizeof(s), "synth: %d of %d voices", l.voices, l.of);
		else if (l.dsp_what[0])
			snprintf(s, sizeof(s), "%s", l.dsp_what);
		else
			snprintf(s, sizeof(s), "%s", l.cpu < 0 ? "" : "not in use");
		if (strcmp(s, sub_dsp) && !line) {
			GRECT a;
			snprintf(sub_dsp, sizeof(sub_dsp), "%s", s);
			a.x = work.x;
			a.y = meter_y(1);
			a.w = lab_w;
			a.h = (short)(2 * ch);
			each(&a, text_fn, (void *)1);
		}
		meter_set(&m_dsp, 1, l.dsp);
	}
	ldw_ms = l.lead_ms >= 0 ? l.lead_ms / 100 * 100 : -1;	/* (tenths of a second: drawn when they change) */
	if (l.lead_most != ldw_cap || l.lead_ms < 0) {	/* (another play, or none) */
		ldw_cap = l.lead_most;
		ldw_seen = 0;
	}
	if (l.lead_ms > ldw_seen)
		ldw_seen = l.lead_ms;
	ldw_most = lead_scale(ldw_seen, ldw_cap);
	{
		char d[48];
		snprintf(d, sizeof(d), "EPLAY load scale %ld\n", ldw_most);
		nf_debug(d);
	}
	if (ldw_ms != old_ms || ldw_most != old_most) {
		GRECT a;
		a.x = work.x;
		a.y = (short)(meter_y(lead_row()) - 1 - tdy);
		a.w = work.w;
		a.h = (short)(seg_h + 12 + tdy);	/* (the bar and its scale's figures; one line, its figure) */
		each(&a, lead_fn, 0);
	}
	if (l.cpu < 0)
		snprintf(f, sizeof(f), "Nothing plays.");
	else if (l.voices > 0 && l.voices < l.of)
		snprintf(f, sizeof(f), "Fewer voices for now: the oldest give way.");
	else
		snprintf(f, sizeof(f), "Click for one line.");
	if (strcmp(f, foot) && !line) {
		GRECT a;
		snprintf(foot, sizeof(foot), "%s", f);
		a.x = work.x;
		a.y = (short)(work.y + foot_y);
		a.w = work.w;
		a.h = ch;
		each(&a, text_fn, 0);
	}
	{
		/* (the rigs: the text height the window leaves for the others,
		   which take it as set; 4 Dec 2026, the list's rows in the
		   small size after the scale's figures) */
		short at[10];
		char d[48];
		vqt_attributes(vdi_h, at);
		snprintf(d, sizeof(d), "EPLAY load height %d of %d\n", at[7], ch >= 16 ? 13 : 6);
		nf_debug(d);
	}
}

static void layout(void)
{
	short rows = has_dsp ? 3 : 2, y, r, h, x;
	mx = cw;
	if (line) {
		/* side by side: the label, a meter of 10 segments 6 wide, the
		   figure; the music ready's bar 40 wide */
		static const char *const lab[3] = { 0, "DSP", "Ready" };
		segs = SEGS_LINE;
		seg_w = 6;
		seg_h = ch >= 14 ? (short)(ch - 3) : 8;
		tdy = (short)((ch - seg_h) / 2);
		lead_w = 40;
		x = mx;
		for (r = 0; r < rows; r++) {
			int lr = r == rows - 1 ? 2 : r;
			const char *l = lr ? lab[lr] : cpu_name();
			row_y[r] = (short)(4 + tdy);
			lab_x[r] = x;
			x = (short)(x + ((short)strlen(l) + 1) * cw);
			met_x[r] = x;
			x = (short)(x + (lr == 2 ? lead_w : segs * seg_w) + 6);
			fig_x[r] = x;
			fig_c[r] = (short)(lr == 2 ? 6 : 4);	/* ("123.4s", "100%") */
			x = (short)(x + fig_c[r] * cw + 2 * cw);
		}
		win_w = (short)(x - cw);
		win_h = (short)(ch + 8);
		foot_y = win_h;
		return;
	}
	segs = SEGS_FULL;
	tdy = 0;
	lab_w = (short)((has_dsp ? 23 : 13) * cw);	/* ("synth: 16 of 16 voices"; "Music ready") */
	seg_w = 8;
	seg_h = ch >= 14 ? (short)(ch - 2) : 10;
	lead_w = (short)(segs * seg_w);
	y = (short)(ch / 2 + 4);
	for (r = 0; r < rows; r++) {
		/* a meter, its scale's ticks and figures under it; the DSP's
		   row two lines of text, the other rows one */
		row_y[r] = y;
		lab_x[r] = mx;
		met_x[r] = (short)(mx + lab_w);
		fig_x[r] = (short)(mx + lab_w + segs * seg_w + 2 * cw);
		fig_c[r] = 7;		/* ("100 %", "123.4 s") */
		h = (short)(seg_h + 11);
		if (has_dsp && r == 1 && h < 2 * ch)
			h = (short)(2 * ch);
		y = (short)(y + h + ch / 2 + 2);
	}
	foot_y = (short)(y + 2);
	win_w = (short)(fig_x[0] + fig_c[0] * cw + mx);
	win_h = (short)(foot_y + ch + 4);
}

int loadw_is_open(void)
{
	return lw > 0;
}

int loadw_open(void)
{
	short x, y, bw, bh;
	if (lw > 0) {
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		return 1;
	}
#if defined(EPLAY_ST) || defined(EPLAY_FB)
	has_dsp = 0;
#else
	has_dsp = (get_cookie(0x5F4D4348L) >> 16) == 3;	/* '_MCH': a Falcon */
#endif
	line = settings_loadwindow_line();
	layout();
	wind_calc(0, LKIND, 0, 0, win_w, win_h, &x, &y, &bw, &bh);
	x = (short)(desk_x + (desk_w - bw) / 2);
	y = (short)(desk_y + desk_h - bh);
	{
		short sx, sy;
		if (settings_loadwindow(&sx, &sy) && sx >= desk_x && sy >= desk_y && sx + bw <= desk_x + desk_w &&
		    sy + bh <= desk_y + desk_h) {
			x = sx;
			y = sy;
		}
	}
	lw = wind_create(LKIND, desk_x, desk_y, desk_w, desk_h);	/* (the most: the desk, for either form) */
	if (lw <= 0) {
		lw = -1;
		alert(1, "[3][No window is left for the Performance|window: close one, then try again.][ OK ]");
		return 0;
	}
	wind_set_str(lw, WF_NAME, " Performance ");
	x = wind_x8(LKIND, x, y, bw, bh);
	wind_open(lw, x, y, bw, bh);
	wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
	memset(&m_cpu, 0, sizeof(m_cpu));
	memset(&m_dsp, 0, sizeof(m_dsp));
	m_cpu.pc = m_dsp.pc = -1;
	m_cpu.peak = m_dsp.peak = -1;
	ldw_ms = ldw_most = ldw_cap = -1;
	ldw_seen = 0;
	sub_dsp[0] = 0;
	snprintf(foot, sizeof(foot), "Nothing plays.");
	play_load_watch(1);
	next_at = 0;
	settings_set_loadwindow(x, y, 1);
	{
		char l[64];
		snprintf(l, sizeof(l), "EPLAY load window %d %d %d %d %s\n", x, y, bw, bh, line ? "line" : "full");
		nf_debug(l);		/* (the rigs') */
	}
	return 1;
}

/* the other form: its place kept (inside the desk), drawn whole */
static void set_line(int l)
{
	short x, y, w, h, bw, bh, d;
	line = l;
	layout();
	meter_segs(&m_cpu);
	meter_segs(&m_dsp);
	wind_get(lw, WF_CURRXYWH, &x, &y, &w, &h);
	wind_calc(0, LKIND, 0, 0, win_w, win_h, &d, &d, &bw, &bh);
	if (x + bw > desk_x + desk_w)
		x = (short)(desk_x + desk_w - bw);
	if (y + bh > desk_y + desk_h)
		y = (short)(desk_y + desk_h - bh);
	if (x < desk_x)
		x = desk_x;
	if (y < desk_y)
		y = desk_y;
	x = wind_x8(LKIND, x, y, bw, bh);
	wind_set(lw, WF_CURRXYWH, x, y, bw, bh);
	wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
	settings_set_loadwindow(x, y, 1);
	settings_set_loadwindow_line(line);
	each(&work, draw_all_fn, 0);
	{
		char t[64];
		snprintf(t, sizeof(t), "EPLAY load window %d %d %d %d %s\n", x, y, bw, bh, line ? "line" : "full");
		nf_debug(t);
	}
}

/* a click in it: let go over it, the other form */
int loadw_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m))
{
	short dx, dy;
	GRECT r;
	if (lw <= 0 || wind_find(ev->mx, ev->my) != lw)
		return 0;
	if (!(ev->mbutton & 1) || ev->mx < work.x || ev->my < work.y || ev->mx >= work.x + work.w ||
	    ev->my >= work.y + work.h)
		return 1;
	r = work;
	if (press_track(&r, ev->mx, ev->my, idle, msg, &dx, &dy) == PRESS_IN && lw > 0)
		set_line(!line);
	return 1;
}

static void keep_place(int open)
{
	short x, y, w, h;
	if (lw <= 0)
		return;
	wind_get(lw, WF_CURRXYWH, &x, &y, &w, &h);
	settings_set_loadwindow(x, y, open);
}

void loadw_quitting(void)
{
	keep_place(1);
}

void loadw_close(void)
{
	keep_place(0);
	if (lw > 0) {
		wind_close(lw);
		wind_delete(lw);
	}
	lw = -1;
	play_load_watch(0);
}

int loadw_message(short *msg)
{
	if (lw <= 0 || msg[3] != lw)
		return 0;
	switch (msg[0]) {
	case WM_REDRAW: {
		GRECT a;
		a.x = msg[4];
		a.y = msg[5];
		a.w = msg[6];
		a.h = msg[7];
		each(&a, draw_all_fn, 0);
		break;
	}
	case WM_TOPPED:
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		break;
	case WM_BOTTOMED:
		wind_set(lw, WF_BOTTOM, 0, 0, 0, 0);
		break;
	case WM_CLOSED:
		loadw_close();
		break;
	case WM_MOVED:
		msg[4] = wind_x8(LKIND, msg[4], msg[5], msg[6], msg[7]);
		wind_set(lw, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
		wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
		break;
	default:
		return 0;
	}
	return 1;
}

/* GEM's turn: a look each second while the window is open */
void loadw_step(void)
{
	unsigned long now;
	if (lw <= 0)
		return;
	now = tos_hz200();
	if (next_at && (long)(now - next_at) < 0)
		return;
	next_at = now + 200;
	look();
}
