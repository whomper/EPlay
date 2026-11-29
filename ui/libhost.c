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
#include "netsrc.h"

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
static int h_http(const char *server, const LIB_REQ *r, long max, char **data, long *len, int *status, char *why,
		  int wn)
{
	SURL s;
	SHEAD hd;
	CHUNKS ck;
	CONN *c;
	static char head[4096];
	static char req[1600];
	char url[SURL_HOST + 16 + 8];
	long got = 0, h = 0, n, cap;
	unsigned char *b;
	int k;
	*data = 0;
	*len = 0;
	*status = 0;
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
	k = snprintf(req, sizeof(req),
		     "%s %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: EPlay/%s (Atari)\r\nAccept: application/json\r\n"
		     "Authorization: %s\r\n",
		     r->post ? "POST" : "GET", r->path, s.host, app_version, r->auth);
	if (r->post && k > 0 && k < (int)sizeof(req))
		k += snprintf(req + k, sizeof(req) - (size_t)k,
			      "Content-Type: application/json\r\nContent-Length: %d\r\n", (int)strlen(r->body));
	if (k > 0 && k < (int)sizeof(req))
		k += snprintf(req + k, sizeof(req) - (size_t)k, "Connection: close\r\n\r\n%s", r->post ? r->body : "");
	if (k <= 0 || k >= (int)sizeof(req)) {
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
	memset(req, 0, sizeof(req));	/* (the key not left in memory) */
	while (!h) {
		long rr = conn_read(c, head + got, (long)sizeof(head) - got);
		if (rr <= 0 || (got += rr) >= (long)sizeof(head)) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "no answer");
			conn_close(c);
			return 0;
		}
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

static void h_redraw(short x, short y, short w, short h)
{
	short m[8];
	if (lw <= 0)
		return;
	m[0] = WM_REDRAW;
	m[1] = ap_id;
	m[2] = 0;
	m[3] = lw;
	m[4] = (short)(work.x + x);
	m[5] = (short)(work.y + y);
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
			  ((style & LT_GREY) ? TX_DIM : 0));
	text_at((short)(work.x + x), (short)(work.y + y), s, n, most > 0 ? most : (short)n, f);
}

static int h_picture(const char *url, short x, short y, short px)
{
	(void)url, (void)x, (void)y, (void)px;
	return 0;			/* (the pictures come later: a frame for now) */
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
	static char head[4096], body[4096];
	char req[SURL_PATH + SURL_HOST + 160];
	long got = 0, h = 0, n, total = 0;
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
		long r = conn_read(c, head + got, (long)sizeof(head) - got);
		if (r <= 0 || (got += r) >= (long)sizeof(head)) {
			snprintf(why, (size_t)wn, "%s", conn_stop ? "stopped" : "no answer");
			conn_close(c);
			return 0;
		}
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
		n = conn_read(c, body, (long)sizeof(body));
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
			h_list_set, h_shut, h_load, h_save, h_fetch, h_alert, h_busy };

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
	L->sized(work.w, work.h);
	return 1;
}

void libh_close(void)
{
	if (lw > 0) {
		wind_close(lw);
		wind_delete(lw);
	}
	lw = -1;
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
			L->draw((short)(c.x - work.x), (short)(c.y - work.y), c.w, c.h);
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

int libh_button(const AEVENT *ev)
{
	if (lw <= 0 || wind_find(ev->mx, ev->my) != lw)
		return 0;
	if (!on_top()) {
		wind_set(lw, WF_TOP, 0, 0, 0, 0);
		return 1;
	}
	if (ev->mx >= work.x && ev->my >= work.y && ev->mx < work.x + work.w && ev->my < work.y + work.h)
		L->click((short)(ev->mx - work.x), (short)(ev->my - work.y), ev->breturn, ev->kstate);
	return 1;
}

void libh_step(void)
{
	if (lw > 0 && L)
		L->step();
}
