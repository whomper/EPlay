/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libhost.c - the library window in EPlay (libhost.h). LIBRARY.OVL is
 * loaded the first time File > Library... is chosen or a library song
 * plays, and stays; this side is what is GEM's, the network's and the
 * list's (src/libovl.h's LIBHOST): the window, its redraws, clicks, keys
 * and slider; a request to the server and its answer; EPlay's list.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "tos.h"
#include "gem.h"
#include "ui.h"
#include "ovl.h"
#include "conn.h"
#include "stream.h"
#include "busy.h"
#include "alert.h"
#include "elog.h"
#include "prefs.h"
#include "list.h"
#include "libovl.h"
#include "libhost.h"
#include "pic.h"
#include "art.h"
#include "netsrc.h"
#include "click.h"
#include "play.h"
#include "plat.h"

extern const char app_version[];

static const LIBOVL *L;			/* LIBRARY.OVL, once loaded */
static short lw = -1;			/* its window */
static GRECT work;			/* its work area */
#define LKIND (NAME | CLOSER | MOVER | SIZER | UPARROW | DNARROW | VSLIDE)

/* the platforms' tags, as a song line starts (lib.c's, the program's own
   copy: the overlay isn't loaded to show a list) */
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

/* ---- the host's calls ---- */

static void *h_alloc(long n)
{
	return n > 0 ? malloc((size_t)n) : 0;
}

static void h_release(void *p)
{
	free(p);
}

static int h_platform(void)
{
	return settings_libplat();
}

static LIB_ACCOUNT *h_account(void)
{
	return settings_lib();
}

static void h_saved(void)
{
	settings_lib_changed();
}

/* the request to server, its answer read whole (redirects aren't
   followed: a library's server answers where it is) */
/* the requests' buffers, taken at the first request (not EPlay's BSS:
   its start pays nothing for a library never opened) */
#define LB_HEAD 4096
#define LB_REQ 1600
static char *lb;

static int lb_get(void)
{
	if (!lb)
		lb = malloc((size_t)(3 * LB_HEAD + LB_REQ));
	return lb != 0;
}

static int h_http(const char *server, const LIB_REQ *r, long max, char **data, long *len, int *status, char *why,
		  int wn)
{
	SURL s;
	SHEAD hd;
	CHUNKS ck;
	CONN *c;
	char *head, *req;
	char url[SURL_HOST + 16 + 8];
	long got = 0, h = 0, n, cap;
	unsigned char *b;
	int k;
	*data = 0;
	*len = 0;
	*status = 0;
	if (!lb_get()) {
		snprintf(why, (size_t)wn, "there isn't the memory for it");
		return 0;
	}
	head = lb;
	req = lb + LB_HEAD;
	snprintf(url, sizeof(url), "%s/", server);
	if (!surl_parse(url, &s)) {
		snprintf(why, (size_t)wn, "the server's address isn't one EPlay opens");
		return 0;
	}
	if (!ns_net(why, wn))		/* STinG or MiNTnet found (the first request may come before any station) */
		return 0;
	c = conn_open("LIB", s.host, s.port, 0, s.tls ? SEC_TLS : SEC_PLAIN, why, wn);
	if (!c)
		return 0;
	c->timeout_ms = 15000;
	k = snprintf(req, LB_REQ,
		     "%s %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: EPlay/%s (Atari)\r\nAccept: application/json\r\n"
		     "Authorization: %s\r\n",
		     r->post ? "POST" : "GET", r->path, s.host, app_version, r->auth);
	if (r->post && k > 0 && k < (int)LB_REQ)
		k += snprintf(req + k, LB_REQ - (size_t)k,
			      "Content-Type: application/json\r\nContent-Length: %d\r\n", (int)strlen(r->body));
	if (k > 0 && k < (int)LB_REQ)
		k += snprintf(req + k, LB_REQ - (size_t)k, "Connection: close\r\n\r\n%s", r->post ? r->body : "");
	if (k <= 0 || k >= (int)LB_REQ) {
		snprintf(why, (size_t)wn, "the request too long");
		conn_close(c);
		return 0;
	}
	/* (conn_write logs nothing it sends: the key and a sign-in's password
	   stay out of EPLAY.LOG) */
	if (!conn_write(c, req, (long)k)) {
		snprintf(why, (size_t)wn, "the request not sent");
		conn_close(c);
		return 0;
	}
	memset(req, 0, LB_REQ);	/* (the key not left in memory) */
	/* (the head read until it is whole: a read that fills the buffer
	   with the head and the body's start is a whole head, not "no
	   answer": a real Jellyfin's long answers on a LAN, 29 Nov 2026) */
	while (!h) {
		long rr;
		if (got >= (long)LB_HEAD) {
			snprintf(why, (size_t)wn, "an answer whose head is over %d KB", (int)(LB_HEAD / 1024));
			conn_close(c);
			return 0;
		}
		rr = conn_read(c, head + got, (long)LB_HEAD - got);
		if (rr <= 0) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "no answer");
			conn_close(c);
			return 0;
		}
		got += rr;
		h = shead_parse(head, got, &hd);
		if (h < 0) {
			snprintf(why, (size_t)wn, "an answer EPlay doesn't read");
			conn_close(c);
			return 0;
		}
	}
	*status = hd.status;
	chunks_init(&ck);
	cap = 16384;
	if (!(b = malloc((size_t)cap + 1))) {
		snprintf(why, (size_t)wn, "no memory");
		conn_close(c);
		return 0;
	}
	n = got - h;
	memcpy(b, head + h, (size_t)n);
	if (hd.chunked && (n = chunks_feed(&ck, b, n)) < 0)
		goto bad;
	for (;;) {
		long rr;
		if (n + 4096 > cap) {
			unsigned char *nb;
			if (cap >= max) {
				snprintf(why, (size_t)wn, "an answer over %ld KB", max / 1024);
				goto out;
			}
			if (!(nb = realloc(b, (size_t)cap * 2 + 1))) {
				snprintf(why, (size_t)wn, "no memory");
				goto out;
			}
			b = nb;
			cap *= 2;
		}
		rr = conn_read(c, (char *)b + n, 4096);
		if (rr == 0)
			break;
		if (rr < 0) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "the server stopped sending");
			goto out;
		}
		if (hd.chunked && (rr = chunks_feed(&ck, b + n, rr)) < 0)
			goto bad;
		n += rr;
		if (hd.chunked && ck.done)
			break;
	}
	conn_close(c);
	b[n] = 0;
	*data = (char *)b;
	*len = n;
	return 1;
bad:
	snprintf(why, (size_t)wn, "an answer EPlay doesn't read");
out:
	free(b);
	conn_close(c);
	return 0;
}

static void h_title(const char *s)
{
	if (lw > 0)
		wind_set_str(lw, WF_NAME, s);
}

static void h_slider(long top, long shown, long total)
{
	short size = total > shown ? (short)(shown * 1000 / total) : 1000;
	short pos = total > shown ? (short)(top * 1000 / (total - shown)) : 0;
	if (lw <= 0)
		return;
	wind_set(lw, WF_VSLSIZE, size, 0, 0, 0);
	wind_set(lw, WF_VSLIDE, pos, 0, 0, 0);
}

/* the parts asked to be drawn again since the last WM_REDRAW to itself,
   as one area: several asks in one turn draw once (each had drawn the
   window: it flickered, Erez 29 Nov 2026) */
static GRECT pend;
static int pending;

static void h_redraw(short x, short y, short w, short h)
{
	short m[8];
	GRECT a;
	if (lw <= 0 || w <= 0 || h <= 0)
		return;
	a.x = (short)(work.x + x);
	a.y = (short)(work.y + y);
	a.w = w;
	a.h = h;
	if (pending) {
		short x2 = (short)(pend.x + pend.w), y2 = (short)(pend.y + pend.h);
		if (a.x + a.w > x2)
			x2 = (short)(a.x + a.w);
		if (a.y + a.h > y2)
			y2 = (short)(a.y + a.h);
		if (a.x < pend.x)
			pend.x = a.x;
		if (a.y < pend.y)
			pend.y = a.y;
		pend.w = (short)(x2 - pend.x);
		pend.h = (short)(y2 - pend.y);
		return;
	}
	pend = a;
	pending = 1;
	m[0] = WM_REDRAW;
	m[1] = ap_id;
	m[2] = 0;
	m[3] = lw;
	m[4] = a.x;
	m[5] = a.y;
	m[6] = w;
	m[7] = h;
	appl_write(ap_id, 16, m);
}

static void h_fill(short x, short y, short w, short h, int black)
{
	GRECT r;
	r.x = (short)(work.x + x);
	r.y = (short)(work.y + y);
	r.w = w;
	r.h = h;
	if (w > 0 && h > 0)
		fill(&r, black ? 1 : 0);
}

static void h_frame(short x, short y, short w, short h)
{
	GRECT r;
	r.x = (short)(work.x + x);
	r.y = (short)(work.y + y);
	r.w = w;
	r.h = h;
	if (w > 1 && h > 1)
		frame(&r, 1);
}

static void h_line(short x1, short y1, short x2, short y2)
{
	line_col((short)(work.x + x1), (short)(work.y + y1), (short)(work.x + x2), (short)(work.y + y2), 1);
}

static void h_text(short x, short y, const char *s, short most, int style)
{
	long n = (long)strlen(s);
	short f = (short)(((style & LT_BOLD) ? TX_BOLD : 0) | ((style & LT_INVERSE) ? TX_INVERSE : 0) |
			  ((style & LT_GREY) ? TX_DIM : 0) | ((style & LT_SMALL) ? TX_SMALL : 0) | ((style & LT_CONTENT) ? TX_CONTENT : 0));
	text_at((short)(work.x + x), (short)(work.y + y), s, n, most > 0 ? most : (short)n, f);
	if (f & TX_SMALL)
		text_size_back();	/* (a gallery tile's title: the others take the height as set) */
}

/* ---- the rows' pictures: fetched one a turn (libh_step), made once into
   the screen's own form (the album art's way: 16-bit as it is, else
   dithered to the screen's pens and blitted a pen at a time), kept while
   the window is open; asked for again as rows are drawn ---- */

#define LP_N 64			/* pictures kept (the oldest drawn goes) */
#define LP_MAX (64L * 1024)	/* a picture's file, at most */

enum { LP_FREE, LP_WANT, LP_READY, LP_FAILED };
typedef struct {
	unsigned long key, used;	/* its address's hash; the turn it was last drawn */
	short st, side, wpl;
	short x, y;			/* where it was last asked for (redrawn there when it comes) */
	void *form;
	char url[400];
} LPIC;
static LPIC *lp;
static unsigned long lp_turn;
static GRECT lp_clip;			/* the rectangle being drawn (redraw's) */

static unsigned long lp_key(const char *s)
{
	unsigned long h = 2166136261UL;
	for (; *s; s++)
		h = (h ^ (unsigned char)*s) * 16777619UL;
	return h;
}

static void lp_drop(LPIC *e)
{
	free(e->form);
	memset(e, 0, sizeof(*e));
}

static void lp_free_all(void)
{
	int i;
	if (!lp)
		return;
	for (i = 0; i < LP_N; i++)
		lp_drop(&lp[i]);
	free(lp);
	lp = 0;
}

static LPIC *lp_find(const char *url, int make)
{
	unsigned long k = lp_key(url);
	int i, old = 0;
	if (!lp && (!make || !(lp = calloc(LP_N, sizeof(LPIC)))))
		return 0;
	for (i = 0; i < LP_N; i++)
		if (lp[i].st != LP_FREE && lp[i].key == k && !strcmp(lp[i].url, url))
			return &lp[i];
	if (!make)
		return 0;
	for (i = 0; i < LP_N; i++) {
		if (lp[i].st == LP_FREE) {
			old = i;
			break;
		}
		if (lp[i].used < lp[old].used)
			old = i;
	}
	lp_drop(&lp[old]);
	lp[old].key = k;
	snprintf(lp[old].url, sizeof(lp[old].url), "%s", url);
	return &lp[old];
}

typedef struct {
	unsigned char *b;
	long n;
} LPREAD;

static int lp_piece(void *ud, const char *p, long n)
{
	LPREAD *r = ud;
	if (r->n + n > LP_MAX)
		return 0;
	memcpy(r->b + r->n, p, (size_t)n);
	r->n += n;
	return 1;
}

static int h_fetch(const char *url, long max, int (*piece)(void *ud, const char *p, long n), void *ud, char *why,
		   int wn);

/* (while a picture is fetched, unpacked and made: a station's queue topped
   up every 30 ms, as sart.c's fetch does; the music otherwise waited for
   the whole picture, and a station stuttered as the library's pictures
   came in: Erez, 1 Dec 2026) */
static unsigned long lp_fed;
static int lp_feeding;
static void lp_feed(void)
{
	if (lp_feeding || pf_ms() - lp_fed < 30)
		return;
	lp_feeding = 1;
	play_feed();
	lp_feeding = 0;
	lp_fed = pf_ms();
}

static void lp_idle(void)
{
	lp_feed();
	busy_idle();
}

static int lp_poll(void)
{
	lp_feed();
	return 1;
}

/* the picture's pixels into its form, the screen's own: in true colour
   each pixel in its format (scrfmt.h); else dithered to the screen's pens
   (the palette as it is) and blitted a pen at a time (art.c's blit_pen),
   each pen's mask made from its own pixels alone */
static int lp_make(LPIC *e, const PIC *p)
{
	short side = e->side, wpl = e->wpl;
	long n = (long)wpl * 2 * side * art_form_bits(), i;
	if (planes > 8 && !art_scrfmt())
		return 0;
	if (!(e->form = calloc(1, (size_t)n)))
		return 0;
	if (planes > 8) {
		const SCRFMT *f = art_scrfmt();
		short y;
		for (y = 0; y < side; y++)
			scrfmt_row(f, p->px + (long)y * side, side,
				   (unsigned char *)e->form + (long)y * wpl * 16 * f->bytes);
		return 1;
	}
	{
		long total = (long)side * side;
		unsigned char *pens = malloc((size_t)total);
		unsigned short *m = calloc(1, (size_t)wpl * 2 * side), *at = malloc((size_t)total * 2);
		long start[257];
		int pen, ok = pens && m && at && pic_dither(p, (PIC_PAL *)art_palette(), pens);
		if (ok) {
			/* (the pixels sorted by pen once: a pen's mask from its own,
			   not a pass over the whole picture for each of up to 256) */
			memset(start, 0, sizeof(start));
			for (i = 0; i < total; i++)
				start[pens[i] + 1]++;
			for (pen = 0; pen < 256; pen++)
				start[pen + 1] += start[pen];
			{
				long fill[256];
				memcpy(fill, start, sizeof(fill));
				for (i = 0; i < total; i++)
					at[fill[pens[i]]++] = (unsigned short)i;
			}
		}
		for (pen = 0; ok && pen < 256; pen++) {
			MFDB src, dst;
			short pxy[8], colors[2];
			long k;
			if (start[pen] == start[pen + 1])
				continue;
			memset(m, 0, (size_t)wpl * 2 * side);
			for (k = start[pen]; k < start[pen + 1]; k++) {
				short y = (short)(at[k] / side), x = (short)(at[k] % side);
				m[y * wpl + (x >> 4)] |= (unsigned short)(0x8000 >> (x & 15));
			}
			memset(&src, 0, sizeof(src));
			memset(&dst, 0, sizeof(dst));
			src.fd_addr = m;
			src.fd_w = dst.fd_w = (short)(wpl * 16);
			src.fd_h = dst.fd_h = side;
			src.fd_wdwidth = dst.fd_wdwidth = wpl;
			src.fd_nplanes = 1;
			dst.fd_addr = e->form;
			dst.fd_nplanes = planes;
			pxy[0] = pxy[1] = pxy[4] = pxy[5] = 0;
			pxy[2] = pxy[3] = pxy[6] = pxy[7] = (short)(side - 1);
			colors[0] = (short)pen;
			colors[1] = 0;
			vrt_cpyfm(vdi_h, 2, pxy, &src, &dst, colors);	/* (transparent: that pen's pixels) */
			lp_feed();
		}
		free(pens);
		free(m);
		free(at);
		return ok;
	}
}

/* the next picture wanted: fetched, unpacked to its size and made; its
   place in the window drawn again. 1 when one was done */
static int lp_step(void)
{
	LPIC *e = 0;
	LPREAD r;
	PIC *p;
	char why[96];
	int i, w;
	if (!lp || lw <= 0)
		return 0;
	for (i = 0; i < LP_N; i++)
		if (lp[i].st == LP_WANT && (!e || lp[i].used > e->used))
			e = &lp[i];	/* (the one drawn last: what is shown now) */
	if (!e)
		return 0;
	e->st = LP_FAILED;		/* (whatever comes: not asked again) */
	if (!(r.b = malloc((size_t)LP_MAX)))
		return 1;
	r.n = 0;
	{
		/* (the station fed through the fetch's waits and the unpacking;
		   the 68030 unpacks it, the DSP left to the music, whatever an
		   album art's unpacking left set) */
		void (*was_idle)(void) = pf_idle;
		int (*was_poll)(void) = pic_poll, was_rows = pic_scale_poll_rows;
		const PIC_DSP *was_dsp = pic_dsp;
		lp_fed = pf_ms();
		pf_idle = lp_idle;
		busy_bee(1);
		h_fetch(e->url, LP_MAX, lp_piece, &r, why, (int)sizeof(why));
		busy_bee(0);
		pf_idle = was_idle;
		pic_poll = lp_poll;
		pic_scale_poll_rows = 1;
		pic_dsp = 0;
		p = r.n > 0 ? pic_decode(r.b, r.n, e->side, e->side, 4000000L, &w) : 0;
		free(r.b);
		if (p) {
			if (lp_make(e, p))
				e->st = LP_READY;
			pic_free(p);
		}
		pic_poll = was_poll;
		pic_scale_poll_rows = was_rows;
		pic_dsp = was_dsp;
	}
	if (e->st == LP_READY)
		h_redraw(e->x, e->y, e->side, e->side);
	else
		elog("the library's picture %.60s...: %s", e->url, r.n > 0 ? "not one EPlay shows" : why);
	return 1;
}

static int h_picture(const char *url, short x, short y, short px)
{
	LPIC *e = lp_find(url, 1);
	GRECT a;
	MFDB src, dst;
	short pxy[8];
	if (!e)
		return 0;
	e->used = ++lp_turn;
	e->x = x;
	e->y = y;
	if (e->st == LP_FREE || e->side != px) {
		if (e->st == LP_READY) {
			free(e->form);
			e->form = 0;
		}
		e->st = LP_WANT;
		e->side = px;
		e->wpl = (short)((px + 15) / 16);
		return 0;
	}
	if (e->st != LP_READY)
		return 0;
	a.x = (short)(work.x + x);
	a.y = (short)(work.y + y);
	a.w = a.h = px;
	if (!rc_intersect(&lp_clip, &a))
		return 1;
	memset(&src, 0, sizeof(src));
	memset(&dst, 0, sizeof(dst));
	src.fd_addr = e->form;
	src.fd_w = (short)(e->wpl * 16);
	src.fd_h = px;
	src.fd_wdwidth = e->wpl;
	src.fd_nplanes = planes;
	pxy[0] = (short)(a.x - work.x - x);
	pxy[1] = (short)(a.y - work.y - y);
	pxy[2] = (short)(pxy[0] + a.w - 1);
	pxy[3] = (short)(pxy[1] + a.h - 1);
	pxy[4] = a.x;
	pxy[5] = a.y;
	pxy[6] = (short)(a.x + a.w - 1);
	pxy[7] = (short)(a.y + a.h - 1);
	vro_cpyfm(vdi_h, 3, pxy, &src, &dst);	/* S_ONLY */
	return 1;
}

static int h_list_set(const char *const *lines, const LIB_ITEM *const *items, int n, int replace)
{
	int k, added = 0;
	if (replace)
		list_clear();
	for (k = 0; k < n; k++) {
		int i = list_add(lines[k]);
		if (i < 0)
			break;
		list_set_tags(i, items[k]->name, items[k]->artist, items[k]->album, items[k]->len_ms);
		added++;
	}
	if (added)
		main_list_changed(replace);
	if (added < n) {
		alert(1, "[1][EPlay's list is full.][ OK ]");
		return 0;
	}
	return 1;
}

static void h_shut(void)
{
	libh_close();
}

static long h_load(const char *name, char **data)
{
	char path[200];
	long h, n;
	char *b;
	*data = 0;
	snprintf(path, sizeof(path), "%s%s", app_dir(), name);
	if ((h = Fopen(path, 0)) < 0)
		return -1;
	n = Fseek(0, (short)h, 2);
	Fseek(0, (short)h, 0);
	if (n < 0 || n > 512L * 1024 || !(b = malloc((size_t)n + 1))) {
		Fclose((short)h);
		return -1;
	}
	if (Fread((short)h, n, b) != n) {
		free(b);
		Fclose((short)h);
		return -1;
	}
	Fclose((short)h);
	b[n] = 0;
	*data = b;
	return n;
}

static int h_save(const char *name, const char *data, long n)
{
	char path[200];
	long h;
	int ok;
	snprintf(path, sizeof(path), "%s%s", app_dir(), name);
	if ((h = Fcreate(path, 0)) < 0) {
		elog("%s not written (%ld)", name, h);
		return 0;
	}
	ok = Fwrite((short)h, n, data) == n;
	Fclose((short)h);
	if (!ok)
		elog("%s not written whole", name);
	return ok;
}

/* one GET of u: 2 with u the address it was sent to, 1 read, 0 with why */
static int get_once(char *u, long max, int (*piece)(void *ud, const char *p, long n), void *ud, char *why,
		    int wn)
{
	SURL s;
	SHEAD hd;
	CHUNKS ck;
	CONN *c;
	char *head, *body;
	char req[SURL_PATH + SURL_HOST + 160];
	long got = 0, h = 0, n, total = 0;
	if (!lb_get()) {
		snprintf(why, (size_t)wn, "there isn't the memory for it");
		return 0;
	}
	head = lb + LB_HEAD + LB_REQ;	/* (its own: a feed's fetch never inside a request) */
	body = head + LB_HEAD;
	if (!surl_parse(u, &s)) {
		snprintf(why, (size_t)wn, "not an address EPlay opens");
		return 0;
	}
	if (!ns_net(why, wn))		/* STinG or MiNTnet found (the first request may come before any station) */
		return 0;
	c = conn_open("LIB", s.host, s.port, 0, s.tls ? SEC_TLS : SEC_PLAIN, why, wn);
	if (!c)
		return 0;
	c->timeout_ms = 15000;
	snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: EPlay/%s (Atari)\r\nAccept: */*\r\n"
		 "Connection: close\r\n\r\n", s.path, s.host, app_version);
	if (!conn_write(c, req, (long)strlen(req))) {
		snprintf(why, (size_t)wn, "the request not sent");
		conn_close(c);
		return 0;
	}
	while (!h) {
		long r;
		if (got >= (long)LB_HEAD) {	/* (as h_http: a full buffer may hold a whole head) */
			snprintf(why, (size_t)wn, "an answer whose head is over %d KB", (int)(LB_HEAD / 1024));
			conn_close(c);
			return 0;
		}
		r = conn_read(c, head + got, (long)LB_HEAD - got);
		if (r <= 0) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "no answer");
			conn_close(c);
			return 0;
		}
		got += r;
		if ((h = shead_parse(head, got, &hd)) < 0) {
			snprintf(why, (size_t)wn, "an answer EPlay doesn't read");
			conn_close(c);
			return 0;
		}
	}
	if (hd.status >= 300 && hd.status < 400 && hd.location[0]) {
		conn_close(c);
		if (surl_is(hd.location))
			snprintf(u, ICY_URL + 256, "%s", hd.location);
		else if (hd.location[0] == '/')
			snprintf(u, ICY_URL + 256, "%s://%s:%u%s", s.tls ? "https" : "http", s.host, s.port, hd.location);
		else {
			snprintf(why, (size_t)wn, "sent to an address EPlay doesn't open");
			return 0;
		}
		return 2;
	}
	if (hd.status != 200) {
		snprintf(why, (size_t)wn, "answered %d", hd.status);
		conn_close(c);
		return 0;
	}
	chunks_init(&ck);
	n = got - h;
	memcpy(body, head + h, (size_t)n);
	for (;;) {
		if (hd.chunked && (n = chunks_feed(&ck, (unsigned char *)body, n)) < 0) {
			snprintf(why, (size_t)wn, "an answer EPlay doesn't read");
			conn_close(c);
			return 0;
		}
		if (n > 0) {
			total += n;
			if (!piece(ud, body, n) || total >= max)
				break;		/* (enough: not an error) */
		}
		if (hd.chunked && ck.done)
			break;
		n = conn_read(c, body, (long)LB_HEAD);
		if (n == 0)
			break;
		if (n < 0) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "the server stopped sending");
			conn_close(c);
			return 0;
		}
	}
	conn_close(c);
	return 1;
}

static int h_fetch(const char *url, long max, int (*piece)(void *ud, const char *p, long n), void *ud, char *why,
		   int wn)
{
	char u[ICY_URL + 256];
	int hops, r;
	snprintf(u, sizeof(u), "%s", url);
	busy_bee(1);
	for (hops = 0; hops < 6; hops++)
		if ((r = get_once(u, max, piece, ud, why, wn)) != 2) {
			busy_bee(0);
			return r;
		}
	busy_bee(0);
	snprintf(why, (size_t)wn, "sent from one address to another too often");
	return 0;
}

static void h_alert(const char *t)
{
	alert(1, "[1][%s][ OK ]", t);
}

static void h_busy(int on)
{
	busy_bee(on);
}

static LIBHOST host = { LIBOVL_MAJOR, sizeof(LIBHOST), 0, 0, 0, h_alloc, h_release, h_platform, h_account,
			h_saved, h_http, h_title, h_slider, h_redraw, h_fill, h_frame, h_line, h_text, h_picture,
			h_list_set, h_shut, h_load, h_save, h_fetch, h_alert, h_busy, 0, 0, 1 };

/* ---- LIBRARY.OVL ---- */

static int load(char *err, int en)
{
	long taken;
	const LIBOVL *o;
	if (L)
		return 1;
	o = ovl_load_aligned("library.ovl", &taken, err, en);
	if (!o) {
		snprintf(err, (size_t)en, "The library needs LIBRARY.OVL beside EPlay.");
		return 0;
	}
	if (o->magic != LIBOVL_MAGIC || o->major != LIBOVL_MAJOR || o->size < (short)sizeof(LIBOVL)) {
		ovl_free((void *)o);
		snprintf(err, (size_t)en, "LIBRARY.OVL isn't this EPlay's: copy it from its release.");
		return 0;
	}
	ovl_flush();
	host.cw = cw;
	host.ch = ch;
	host.fcw = cf_w;
	host.fch = cf_h;
	host.fsys = cf_id == 1;
	host.version = app_version;
	if (!o->init(&host)) {
		ovl_free((void *)o);
		snprintf(err, (size_t)en, "LIBRARY.OVL isn't this EPlay's: copy it from its release.");
		return 0;
	}
	elog("LIBRARY.OVL %s: %s, %ld bytes at $%lX", o->version, o->what, taken, (unsigned long)o);
	L = o;
	return 1;
}

int libh_url(const char *line, long at_ms, char *url, int n, char *err, int en)
{
	if (strncmp(line, "podcast:", 8) && !settings_libplat()) {
		snprintf(err, (size_t)en, "This song is from a library: choose its platform in Settings, Library.");
		return 0;
	}
	if (!load(err, en))
		return 0;
	if (L->stream(line, at_ms, url, n) < 0) {
		snprintf(err, (size_t)en, "Not signed in to the library: sign in in Settings, Library.");
		return 0;
	}
	return 1;
}

void libh_heard(const char *line, long ms, long rate)
{
	if (L && !strncmp(line, "podcast:", 8))
		L->heard(line, ms, rate);
}

long libh_heard_at(const char *line, long *rate)
{
	char err[100];
	*rate = 0;
	if (strncmp(line, "podcast:", 8) || !load(err, (int)sizeof(err)))
		return 0;
	return L->heard_at(line, rate);
}

int libh_picture(const char *line, int px, char *url, int n)
{
	char err[100];
	if (!strncmp(line, "podcast:", 8) || !load(err, (int)sizeof(err)))
		return -1;
	return L->picture(line, px, url, n);
}

int libh_signin(int plat, LIB_ACCOUNT *a, const char *password, char *why, int wn)
{
	if (!a->device[0]) {
		/* this Atari's name to the server, made once: the server lists
		   its devices by it */
		snprintf(a->device, sizeof(a->device), "atari-%08lx",
			 (unsigned long)tos_ms() * 2654435761UL ^ (unsigned long)a ^ (unsigned long)desk_w << 20);
	}
	if (!load(why, wn))
		return 0;
	return L->signin(plat, a, password, why, wn);
}

int libh_is_open(void)
{
	return lw > 0;
}

int libh_open(void)
{
	char err[120];
	short w, h, x, y, bw, bh;
	if (!load(err, sizeof(err))) {
		alert(1, "[3][%s][ OK ]", err);
		return 0;
	}
	if (lw > 0) {
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		return 1;
	}
	L->open(&w, &h);
	wind_calc(0, LKIND, 0, 0, w, h, &x, &y, &bw, &bh);
	if (bw > desk_w)
		bw = desk_w;
	if (bh > desk_h)
		bh = desk_h;
	x = (short)(desk_x + desk_w - bw);	/* (beside EPlay: the desk's right) */
	y = desk_y;
	{
		/* (where it was last, its size too, if that is still on the
		   desk: Erez, 30 Nov 2026) */
		short sx, sy, sw, sh;
		if (settings_libwindow(&sx, &sy, &sw, &sh) && sw <= desk_w && sh <= desk_h && sx >= desk_x &&
		    sy >= desk_y && sx + sw <= desk_x + desk_w && sy + sh <= desk_y + desk_h) {
			x = sx;
			y = sy;
			bw = sw;
			bh = sh;
		}
	}
	pending = 0;
	lw = wind_create(LKIND, desk_x, desk_y, desk_w, desk_h);
	if (lw <= 0) {
		lw = -1;
		alert(1, "[3][No window is left for the library:|close one, then try again.][ OK ]");
		return 0;
	}
	wind_set_str(lw, WF_NAME, " Library ");
	x = wind_x8(LKIND, x, y, bw, bh);
	wind_open(lw, x, y, bw, bh);
	wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
	{
		char l[64];
		snprintf(l, sizeof(l), "EPLAY library window %d %d %d %d\n", x, y, bw, bh);
		nf_debug(l);		/* (the rigs') */
	}
	L->sized(work.w, work.h);
	return 1;
}

/* the window's place kept for EPLAY.INF, and whether it is open: at a
   close (closed) and as EPlay quits (open still) */
static void keep_place(int open)
{
	short x, y, w, h;
	if (lw <= 0)
		return;
	wind_get(lw, WF_CURRXYWH, &x, &y, &w, &h);
	settings_set_libwindow(x, y, w, h, open);
}

void libh_quitting(void)
{
	keep_place(1);
}

void libh_close(void)
{
	keep_place(0);
	if (lw > 0) {
		wind_close(lw);
		wind_delete(lw);
	}
	lw = -1;
	lp_free_all();			/* (the rows' pictures: asked again at the next open) */
	if (L)
		L->close();
}

static void redraw(const GRECT *area)
{
	GRECT r;
	wind_update(BEG_UPDATE);
	graf_mouse(M_OFF, 0);
	draw_forget();
	wind_get(lw, WF_FIRSTXYWH, &r.x, &r.y, &r.w, &r.h);
	while (r.w && r.h) {
		GRECT c = r;
		if (rc_intersect(area, &c) && rc_intersect(&work, &c)) {
			clip_on(&c);
			lp_clip = c;
			L->draw((short)(c.x - work.x), (short)(c.y - work.y), c.w, c.h);
			cfont_select(0);	/* (the system font again: the AES's and EPlay's other text) */
		}
		wind_get(lw, WF_NEXTXYWH, &r.x, &r.y, &r.w, &r.h);
	}
	clip_off();
	draw_forget();
	graf_mouse(M_ON, 0);
	wind_update(END_UPDATE);
}

int libh_message(short *msg)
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
		if (pending) {
			/* (the area gathered since its own was sent: one
			   redraw of both) */
			short x2 = (short)(a.x + a.w), y2 = (short)(a.y + a.h);
			pending = 0;
			if (pend.x + pend.w > x2)
				x2 = (short)(pend.x + pend.w);
			if (pend.y + pend.h > y2)
				y2 = (short)(pend.y + pend.h);
			if (pend.x < a.x)
				a.x = pend.x;
			if (pend.y < a.y)
				a.y = pend.y;
			a.w = (short)(x2 - a.x);
			a.h = (short)(y2 - a.y);
		}
		redraw(&a);
		break;
	}
	case WM_TOPPED:
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		break;
	case WM_BOTTOMED:
		wind_set(lw, WF_BOTTOM, 0, 0, 0, 0);
		break;
	case WM_CLOSED:
		libh_close();
		break;
	case WM_MOVED:
		msg[4] = wind_x8(LKIND, msg[4], msg[5], msg[6], msg[7]);
		wind_set(lw, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
		wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
		break;
	case WM_SIZED:
		wind_set(lw, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
		wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
		L->sized(work.w, work.h);
		break;
	case WM_ARROWED:
		L->scroll(msg[4] == WA_UPPAGE ? LS_PAGEUP : msg[4] == WA_DNPAGE ? LS_PAGEDOWN :
			  msg[4] == WA_UPLINE ? LS_UP : LS_DOWN, 0);
		break;
	case WM_VSLID:
		L->scroll(LS_TO, msg[4]);
		break;
	default:
		return 0;
	}
	return 1;
}

static int on_top(void)
{
	short t, d;
	wind_get(0, WF_TOP, &t, &d, &d, &d);
	return lw > 0 && t == lw;
}

int libh_key(const AEVENT *ev)
{
	/* (no window: no AES call, EPlay's keys as they were; Control:
	   EPlay's own shortcuts) */
	if (lw <= 0 || (ev->kstate & 4) || !on_top())
		return 0;
	return L->key((short)(ev->kreturn & 0xff), (short)((ev->kreturn >> 8) & 0xff), ev->kstate);
}

/* a press in the window: done on the press as before (a row picked, a
   button, a tab); then its release waited for, and a second press timed
   as click.c does for the list (30 Nov 2026: EPlay asks the AES for one
   click, so under TOS a double click came as two presses of one each, and
   the window's double click did nothing): the row's own action */
#define LW_PRESS 0x4c57			/* (click.c's id for the window's presses) */

int libh_button(const AEVENT *ev, void (*idle)(void), void (*msg)(short *m))
{
	short x, y, dx, dy;
	int dbl;
	GRECT r;
	if (lw <= 0 || wind_find(ev->mx, ev->my) != lw)
		return 0;
	if (!on_top()) {
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		return 1;
	}
	if (ev->mx < work.x || ev->my < work.y || ev->mx >= work.x + work.w || ev->my >= work.y + work.h)
		return 1;
	x = (short)(ev->mx - work.x);
	y = (short)(ev->my - work.y);
	dbl = (ev->mbutton & 1) && press_double(LW_PRESS, ev->mx, ev->my);
	L->click(x, y, 1, ev->kstate);
	if (!(ev->mbutton & 1) || lw <= 0)
		return 1;
	r = work;
	if (press_track(&r, ev->mx, ev->my, idle, msg, &dx, &dy) == PRESS_IN && dbl && lw > 0)
		L->click(x, y, 2, ev->kstate);	/* (the window's: only a row takes a second press) */
	return 1;
}

void libh_step(void)
{
	if (lw > 0 && L && !L->step())
		lp_step();		/* (the rows first, then their pictures) */
}

/* Options > Font...: the rows' new cell, the window laid out and drawn
   again (its rows' height changes) */
void libh_font_changed(void)
{
	host.fcw = cf_w;
	host.fch = cf_h;
	host.fsys = cf_id == 1;
	if (L && lw > 0) {
		wind_get(lw, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
		L->sized(work.w, work.h);
	}
}
