/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * libwin.c - the library window's logic (libovl.h), in LIBRARY.OVL: no C
 * library, everything the program does through the LIBHOST it is given.
 *
 * The window, top to bottom (Erez's design, 28 Nov 2026): the tabs
 * (Artists, Albums, Playlists, Songs) and Find; the path ("Artists  »
 * Test Card  »  all 3", with << Back once it is deeper than a tab); the
 * rows, each a picture and two lines; the buttons Open, Play, Add, Close.
 * A double click or Return does a row's default: it opens an artist, an
 * album, a playlist or a podcast (its rows listed; Play plays it, EPlay's
 * list replaced by it) and plays a song or an episode, as Play does.
 *
 * The rows come from the server a page at a time (LW_CACHE around the
 * rows shown), fetched in step(), never inside a redraw: a row not yet
 * there is drawn empty and step() asks for it.
 */
#include <string.h>
#include "libovl.h"
#include "libtext.h"
#include "json.h"
#include "rss.h"
#include "pod.h"

#define LW_CACHE 48			/* items held, around the rows shown */
#define LW_DEPTH 3			/* tab, artist, album */
#define LW_FIND 40
#define LW_PAGE 50			/* songs asked for at a time to fill EPlay's list */
#define LW_ROWS 7			/* rows in a new window */
#define LW_COLS 76			/* its width, in characters (76: room for Find beside the Gallery button) */
#define LW_ANSWER (256L * 1024)		/* the largest answer read */

static const LIBHOST *H;
static short ww, wh;			/* the work area */
static int open_;
static void pic_keep(const char *line, const LIB_ITEM *it);

typedef struct {
	int what;			/* LQ_* */
	char parent[LIB_ID];		/* LQ_IN */
	int parent_kind;
	char name[LIB_NAME];		/* for the path */
	long total;			/* -1 not asked yet */
	long top;			/* the first row shown */
	long pick;			/* the row picked, -1 none */
} LEVEL;

static LEVEL lv[LW_DEPTH];
static int depth;			/* lv[depth] is shown */
static int tab = LQ_ARTISTS;
static char find[LW_FIND], asked[LW_FIND];	/* typed, and what lv[0] was asked with */

static LIB_ITEM *cache;			/* LW_CACHE items, from base */
static long base, have;			/* cache[0] is row base; have rows held */
static int want;			/* step() has rows to fetch */
static char msg[160];			/* shown over the rows: an error, or "Not signed in" */

/* ---- the little the C library would have given ---- */

/* the platform in Settings, 0 none */
static const LIB_PLATFORM *plat(void)
{
	int n = H ? H->platform() : 0;
	return n > 0 ? lib_platform(n - 1) : 0;
}

static int slen(const char *s)
{
	int n = 0;
	while (s[n])
		n++;
	return n;
}

static void scpy(char *d, const char *s, int n)
{
	int i = 0;
	while (s[i] && i < n - 1) {
		d[i] = s[i];
		i++;
	}
	d[i] = 0;
}

static int seq(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

/* m:ss, or h:mm:ss */
static int put_time(char *o, int k, int n, long ms)
{
	long s = ms / 1000;
	if (s >= 3600) {
		k = lt_n(o, k, n, s / 3600);
		k = lt_s(o, k, n, ":");
		if ((s / 60) % 60 < 10)
			k = lt_s(o, k, n, "0");
		k = lt_n(o, k, n, (s / 60) % 60);
	} else
		k = lt_n(o, k, n, s / 60);
	k = lt_s(o, k, n, ":");
	if (s % 60 < 10)
		k = lt_s(o, k, n, "0");
	return lt_n(o, k, n, s % 60);
}

#define DOT " \xFA "			/* the Atari font's middle dot */

/* ---- the layout, in pixels from the work area's top left ---- */

static const char *const tab_name[] = { "Artists", "Albums", "Playlists", "Songs", "Podcasts" };
#define NTABS 5
#define TAB_POD 9			/* the Podcasts tab (not a platform's LQ_) */
static int tab_of(int i) { return i < 4 ? LQ_ARTISTS + i : TAB_POD; }
static int index_of(int t) { return t == TAB_POD ? 4 : t - LQ_ARTISTS; }
static const char *const but_name[] = { "Open", "Play", "Add", "Played", "Close" };
enum { B_OPEN, B_PLAY, B_ADD, B_PLAYED, B_CLOSE, NBUTS };
/* (Played on the Podcasts tab only: the other tabs' four buttons from the
   right as they were) */
static int buts(void) { return tab == TAB_POD ? NBUTS : NBUTS - 1; }
static int but_of(int i) { return buts() == NBUTS || i < B_PLAYED ? i : i + 1; }

static short gap(void) { return H->cw; }
/* the content font's cell (the rows' text), the system font's where the
   host gives none */
static short fcw(void) { return H->fcw > 0 ? H->fcw : H->cw; }
static short fch(void) { return H->fch > 0 ? H->fch : H->ch; }
static short fline(void) { return fch() > H->ch ? fch() : H->ch; }	/* a row's line */
static int fsys(void) { return H->fcw <= 0 || H->fsys; }
static short bar_h(void) { return (short)(H->ch + 6); }
static short tabs_y(void) { return (short)(H->ch / 2); }
static short path_y(void) { return (short)(tabs_y() + bar_h() + H->ch / 2); }
static short rows_y(void) { return (short)(path_y() + bar_h() + 2); }
static short row_h(void) { return (short)(2 * fline() + 4); }
static short buts_y(void) { return (short)(wh - bar_h() - H->ch / 2); }

/* ---- the gallery (Erez, 1 Dec 2026): the rows as tiles, a 64-pixel
   picture each and its title under it in the small font, one line; a
   Gallery button beside Find, each tab keeping its own choice (the
   account's views, EPLAY.INF's LIBVIEW). The rows' logic counts items:
   per() of them to a line, lines() lines shown ---- */
#define TILE 64
static int gal(void) { return (H->account()->views >> index_of(tab)) & 1; }
static short tile_w(void) { return (short)(TILE + 2 * H->cw); }
/* a title in the small system font, or in the content font where one is
   chosen (Options > Font...) */
static short title_h(void) { return fsys() ? LT_SMALL_H : fch(); }
static short title_w(void) { return fsys() ? LT_SMALL_W : fcw(); }
static short tile_h(void) { return (short)(TILE + title_h() + 8); }
static short line_h(void) { return gal() ? tile_h() : row_h(); }

static int per(void)
{
	int c;
	if (!gal())
		return 1;
	c = (ww - gap()) / tile_w();
	return c < 1 ? 1 : c > LW_CACHE ? LW_CACHE : c;
}

static int lines(void)
{
	int n = (buts_y() - H->ch / 2 - rows_y()) / line_h();
	if (n < 1)
		n = 1;
	while (n > 1 && n * per() > LW_CACHE)
		n--;			/* (no more than the rows held) */
	return n;
}

/* items shown */
static int rows_shown(void) { return lines() * per(); }
static long nlines(long total) { return (total + per() - 1) / per(); }
/* the top that shows item i at the bottom line */
static long top_for(long i) { return (i / per() - lines() + 1) * per(); }

static short tab_x(int i)
{
	short x = gap();
	int k;
	for (k = 0; k < i; k++)
		x = (short)(x + (slen(tab_name[k]) + 2) * H->cw + H->cw / 2);
	return x;
}

static short tab_w(int i) { return (short)((slen(tab_name[i]) + 2) * H->cw); }

static short find_x(void) { return (short)(tab_x(NTABS) + H->cw); }
static short find_box_x(void) { return (short)(find_x() + 6 * H->cw); }
static short view_w(void) { return (short)(9 * H->cw); }
static short view_x(void) { return (short)(ww - gap() - view_w()); }
static short find_box_w(void)
{
	short w = (short)(view_x() - H->cw - find_box_x());
	return w < 4 * H->cw ? (short)(4 * H->cw) : w;
}

static short but_w(void) { return (short)(8 * H->cw); }
static short but_x(int i) { return (short)(ww - gap() - (buts() - i) * (but_w() + H->cw) + H->cw); }

static short back_w(void) { return (short)(9 * H->cw); }

static int in(short x, short y, short bx, short by, short bw, short bh)
{
	return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

/* ---- the rows ---- */

static LEVEL *cur(void) { return &lv[depth]; }

static LIB_ITEM *row(long i)
{
	return cache && i >= base && i < base + have ? &cache[i - base] : 0;
}

static void forget(void)
{
	base = have = 0;
	want = 1;
}

static void ask(int what, const char *parent, int kind, const char *name)
{
	LEVEL *l = cur();
	l->what = what;
	scpy(l->parent, parent ? parent : "", LIB_ID);
	l->parent_kind = kind;
	scpy(l->name, name ? name : "", LIB_NAME);
	l->total = -1;
	l->top = 0;
	l->pick = -1;
	msg[0] = 0;
	forget();
}

static void again(void)
{
	if (open_)
		H->redraw(0, 0, ww, wh);
}

static void slider(void)
{
	LEVEL *l = cur();
	H->slider(l->top / per(), lines(), l->total < 0 ? 0 : nlines(l->total));
}

static void say(const char *a, const char *b)
{
	int k = lt_s(msg, 0, sizeof(msg), a);
	if (b)
		lt_s(msg, k, sizeof(msg), b);
}

/* a request out and its answer back: the body (H->alloc'ed), or 0 with
   msg set */
static char *fetch(LIB_REQ *r, long *len)
{
	char why[96], *d = 0;
	int status = 0;
	LIB_ACCOUNT *a = H->account();
	H->busy(1);
	if (!H->http(a->server, r, LW_ANSWER, &d, len, &status, why, sizeof(why))) {
		H->busy(0);
		say("The server didn't answer: ", why);
		return 0;
	}
	H->busy(0);
	if (status == 401 || status == 403) {
		H->release(d);
		say("The server turned the sign-in down: sign in again in Settings, Library.", 0);
		return 0;
	}
	if (status != 200) {
		char t[16];
		lt_n(t, 0, sizeof(t), status);
		H->release(d);
		say("The server answered with an error ", t);
		return 0;
	}
	return d;
}

static int signed_in(void)
{
	LIB_ACCOUNT *a = H->account();
	return plat() && a->token[0] && a->server[0];
}

/* rows from..from+n of query q into it; the number read, -1 on an error */
static int get_rows(const LIB_QUERY *q, LIB_ITEM *it, int max, long *total)
{
	const LIB_PLATFORM *p = plat();
	LIB_REQ r;
	long len = 0;
	char *d;
	int n;
	if (p->list(H->account(), q, H->version, &r) < 0) {
		say("The request is too long for EPlay.", 0);
		return -1;
	}
	if (!(d = fetch(&r, &len)))
		return -1;
	n = p->items(d, len, it, max, total);
	H->release(d);
	if (n < 0) {
		say("The server's answer isn't one EPlay reads.", 0);
		return -1;
	}
	return n;
}

static void query_of(const LEVEL *l, LIB_QUERY *q, long start, int count)
{
	q->what = l->what;
	q->parent = l->parent;
	q->parent_kind = l->parent_kind;
	q->find = depth == 0 ? asked : "";
	q->start = start;
	q->count = count;
}

/* ---- the Podcasts tab (Erez, 28 Nov 2026: a tab as the others, one
   list: the podcasts, a podcast's episodes; Find subscribes to an address
   or searches for a name; Del unsubscribes) ---- */

#define POD_SEARCH "https://gpodder.net/search.json?q="	/* (open, no key) */
#define POD_FEED_MAX (4L * 1024 * 1024)	/* a feed read no further (its newest come first) */

static POD *pod;			/* PODCASTS.TXT, PODHEARD.TXT; 0 until wanted */
static RSS_EP *eps;			/* the rows' episodes or podcasts found (LW_CACHE) */
static char showname[RSS_TEXT];		/* the podcast opened */

static int starts(const char *s, const char *p)
{
	while (*p && *s == *p)
		s++, p++;
	return !*p;
}

static int pod_get(void)
{
	char *a = 0, *b = 0;
	long an, bn;
	if (pod)
		return 1;
	if (!(pod = H->alloc((long)sizeof(POD)))) {
		say("There isn't the memory for the podcasts.", 0);
		return 0;
	}
	an = H->load("PODCASTS.TXT", &a);
	bn = H->load("PODHEARD.TXT", &b);
	pod_read(pod, a, an < 0 ? 0 : an, b, bn < 0 ? 0 : bn);
	H->release(a);
	H->release(b);
	return 1;
}

static void pod_save(void)
{
	long cap = 64L * 1024, n;
	char *t;
	if (!pod || !(pod->dirty_shows || pod->dirty_heard) || !(t = H->alloc(cap)))
		return;
	if (pod->dirty_shows && (n = pod_write_shows(pod, t, cap)) >= 0 && H->save("PODCASTS.TXT", t, n))
		pod->dirty_shows = 0;
	if (pod->dirty_heard && (n = pod_write_heard(pod, t, cap)) >= 0 && H->save("PODHEARD.TXT", t, n))
		pod->dirty_heard = 0;
	H->release(t);
}

/* days since 1 Jan 1970 as "27 Nov 2026" */
static int put_day(char *o, int k, int n, long days)
{
	static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	long z = days + 719468, era = z / 146097, doe = z - era * 146097;
	long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	long doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
	long d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, y = yoe + era * 400 + (m <= 2);
	char mo[4];
	mo[0] = months[3 * (m - 1)], mo[1] = months[3 * (m - 1) + 1], mo[2] = months[3 * (m - 1) + 2], mo[3] = 0;
	k = lt_n(o, k, n, d);
	k = lt_s(o, k, n, " ");
	k = lt_s(o, k, n, mo);
	k = lt_s(o, k, n, " ");
	return lt_n(o, k, n, y);
}

static void item_clear(LIB_ITEM *it)
{
	char *c = (char *)it;
	long i;
	for (i = 0; i < (long)sizeof(*it); i++)
		c[i] = 0;
}

/* a feed's episodes, as they come */
typedef struct {
	RSS rss;
	int n;
	long seen, newest;
} FEEDREAD;

static int on_episode(void *ud, const RSS_EP *ep)
{
	FEEDREAD *f = ud;
	if (!ep->mp3)
		return 1;		/* (AAC and video: not EPlay's) */
	eps[f->n] = *ep;
	if (ep->date > f->newest)
		f->newest = ep->date;
	return ++f->n < LW_CACHE;
}

static int on_piece(void *ud, const char *p, long n)
{
	return rss_feed(&((FEEDREAD *)ud)->rss, p, n);
}

/* a search's answer, collected whole (some KB) */
typedef struct {
	char *b;
	long n, cap;
} TEXTREAD;

static int on_text(void *ud, const char *p, long n)
{
	TEXTREAD *t = ud;
	long k;
	for (k = 0; k < n && t->n < t->cap - 1; k++)
		t->b[t->n++] = p[k];
	t->b[t->n] = 0;
	return t->n < t->cap - 1;
}

static void pod_search(void)
{
	char url[RSS_URL], why[96], key[16];
	TEXTREAD t;
	JS j;
	int k = lt_s(url, 0, sizeof(url), POD_SEARCH), n = 0;
	k = lib_enc(url, k, sizeof(url), asked);
	t.cap = 128L * 1024;
	t.n = 0;
	if (k < 0 || !(t.b = H->alloc(t.cap))) {
		say("The search is too long.", 0);
		return;
	}
	t.b[0] = 0;
	if (!H->fetch(url, t.cap, on_text, &t, why, sizeof(why))) {
		H->release(t.b);
		say("The podcasts' directory didn't answer: ", why);
		return;
	}
	js_init(&j, t.b, t.n);
	if (js_arr(&j))
		while (js_item(&j) && n < LW_CACHE) {
			RSS_EP *e = &eps[n];
			item_clear(&cache[n]);
			e->title[0] = e->url[0] = 0;
			if (!js_obj(&j))
				break;
			while (js_key(&j, key, sizeof(key)))
				if (seq(key, "title"))
					js_text(&j, e->title, RSS_TEXT);
				else if (seq(key, "url"))
					js_str(&j, e->url, RSS_URL);
				else
					js_skip(&j);
			if (j.bad)
				break;
			if (starts(e->url, "http") && e->title[0]) {
				cache[n].kind = LK_FOUND;
				scpy(cache[n].name, e->title, LIB_NAME);
				scpy(cache[n].album, e->url, LIB_SUB);
				n++;
			}
		}
	H->release(t.b);
	have = n;
}

/* the rows of the Podcasts tab: the podcasts, those found, or one's
   episodes (all held: no more than LW_CACHE) */
static void pod_rows(void)
{
	LEVEL *l = cur();
	int i;
	if (!pod_get())
		return;
	if (!cache && !(cache = H->alloc((long)LW_CACHE * (long)sizeof(LIB_ITEM)))) {
		say("There isn't the memory for the library's rows.", 0);
		return;
	}
	if (!eps && !(eps = H->alloc((long)LW_CACHE * (long)sizeof(RSS_EP)))) {
		say("There isn't the memory for the episodes.", 0);
		return;
	}
	base = 0;
	have = 0;
	if (!depth && asked[0])
		pod_search();
	else if (!depth) {
		for (i = 0; i < pod->nshow && i < LW_CACHE; i++) {
			LIB_ITEM *it = &cache[i];
			item_clear(it);
			it->kind = LK_PODCAST;
			it->track = i;		/* (its place in pod) */
			it->count = pod->show[i].fresh;
			scpy(it->name, pod->show[i].title[0] ? pod->show[i].title : pod->show[i].url, LIB_NAME);
		}
		have = i;
		if (!have)
			say("No podcasts yet: type a podcast's name or its feed's address in Find, then Return.", 0);
	} else {
		/* a podcast opened: its feed read as far as its newest LW_CACHE */
		POD_SHOW *sh;
		FEEDREAD *f;
		char why[96];
		int si = 0, k;
		for (k = 0; l->parent[k]; k++)
			si = si * 10 + (l->parent[k] - '0');
		if (si < 0 || si >= pod->nshow)
			return;
		sh = &pod->show[si];
		if (!(f = H->alloc((long)sizeof(FEEDREAD)))) {
			say("There isn't the memory to read the feed.", 0);
			return;
		}
		rss_init(&f->rss, on_episode, f);
		f->n = 0;
		f->seen = sh->seen;
		f->newest = 0;
		if (!H->fetch(sh->url, POD_FEED_MAX, on_piece, f, why, sizeof(why)) && !f->n) {
			H->release(f);
			say("The podcast's feed didn't come: ", why);
			l->total = 0;
			return;
		}
		scpy(showname, f->rss.show.title[0] ? f->rss.show.title : sh->title, RSS_TEXT);
		for (i = 0; i < f->n; i++) {
			LIB_ITEM *it = &cache[i];
			item_clear(it);
			it->kind = LK_EPISODE;
			it->count = pod_state(pod, &eps[i], sh->seen);
			it->year = (int)eps[i].date;	/* (days, for put_day) */
			it->len_ms = eps[i].len_ms;
			scpy(it->name, eps[i].title, LIB_NAME);
			scpy(it->artist, showname, LIB_SUB);
		}
		have = f->n;
		{
			int fresh = 0;
			for (i = 0; i < f->n; i++)
				fresh += cache[i].count == PE_NEW;
			if (f->rss.show.title[0] && !seq(sh->title, f->rss.show.title)) {
				scpy(sh->title, f->rss.show.title, RSS_TEXT);
				pod->dirty_shows = 1;
			}
			if (f->newest > sh->seen) {
				sh->seen = f->newest;	/* (new until it was looked at) */
				pod->dirty_shows = 1;
			}
			sh->fresh = fresh;
		}
		H->release(f);
		pod_save();
		if (!have)
			say("No episodes EPlay plays (MP3) in this feed.", 0);
	}
	l->total = have;
	if (l->top >= l->total)
		l->top = l->total > 0 ? l->total - 1 : 0;
	slider();
}

/* an episode to EPlay's list ("podcast:<its address>"); replace: played
   at once */
static void episode(const LIB_ITEM *it, int replace)
{
	char line[RSS_URL + 16];
	const char *lp[1];
	const LIB_ITEM *ip[1];
	long i = it - cache;
	if (!eps || i < 0 || i >= have)
		return;
	lt_s(line, lt_s(line, 0, sizeof(line), "podcast:"), sizeof(line), eps[i].url);
	lp[0] = line;
	ip[0] = it;
	H->list_set(lp, ip, 1, replace);
}

static void played(LIB_ITEM *it)
{
	long i = it - cache;
	if (!pod || !eps || i < 0 || i >= have)
		return;
	pod_set(pod, eps[i].url, -1, 0);
	it->count = PE_PLAYED;
	pod_save();
	again();
}

static void subscribe(const LIB_ITEM *it)
{
	long i = it - cache;
	if (!pod_get() || !eps || i < 0 || i >= have)
		return;
	if (pod_add(pod, eps[i].url, eps[i].title) < 0)
		H->alert("No more podcasts: remove one first.");
	pod_save();
	find[0] = asked[0] = 0;	/* (back to the podcasts, the new one with them) */
	depth = 0;
	ask(tab, 0, 0, 0);
	slider();
	again();
}

/* the cache filled around the rows shown */
static void load(void)
{
	LEVEL *l = cur();
	LIB_QUERY q;
	long from = l->top - (LW_CACHE - rows_shown()) / 2, total = -1;
	int n;
	want = 0;
	if (tab == TAB_POD) {
		pod_rows();
		return;
	}
	if (!plat()) {
		say("Choose the library's platform in Settings, Library (the Podcasts tab needs none).", 0);
		return;
	}
	if (!signed_in()) {
		say("Not signed in: choose a server and sign in in Settings, Library.", 0);
		return;
	}
	if (!cache && !(cache = H->alloc((long)LW_CACHE * (long)sizeof(LIB_ITEM)))) {
		say("There isn't the memory for the library's rows.", 0);
		return;
	}
	if (l->total >= 0 && from > l->total - LW_CACHE)
		from = l->total - LW_CACHE;
	if (from < 0)
		from = 0;
	query_of(l, &q, from, LW_CACHE);
	n = get_rows(&q, cache, LW_CACHE, &total);
	if (n < 0) {
		have = 0;
		return;
	}
	base = from;
	have = n;
	l->total = total >= 0 ? total : from + n;
	if (l->top >= l->total)
		l->top = l->total > 0 ? l->total - 1 : 0;
	slider();
}

/* ---- what the rows do ---- */

/* every song in an album or a playlist to EPlay's list, a page at a time;
   replace: the list replaced and the first played */
static void songs_of(const LIB_ITEM *it, int replace)
{
	LEVEL l;
	LIB_QUERY q;
	LIB_ITEM *page = H->alloc((long)LW_PAGE * (long)sizeof(LIB_ITEM));
	char (*line)[LIB_ID + 16];
	const char *lp[LW_PAGE];
	const LIB_ITEM *ip[LW_PAGE];
	long start = 0, total = -1;
	int n, i, d = depth;
	line = H->alloc((long)LW_PAGE * (long)sizeof(*line));
	if (!page || !line) {
		H->release(page);
		H->release(line);
		H->alert("There isn't the memory for the album's songs.");
		return;
	}
	l.what = LQ_IN;
	scpy(l.parent, it->id, LIB_ID);
	l.parent_kind = it->kind;
	depth = 1;			/* (query_of: no find text inside one) */
	do {
		query_of(&l, &q, start, LW_PAGE);
		n = get_rows(&q, page, LW_PAGE, &total);
		if (n <= 0)
			break;
		for (i = 0; i < n; i++) {
			lib_line(plat(), page[i].id, line[i], LIB_ID + 16);
			lp[i] = line[i];
			ip[i] = &page[i];
			pic_keep(line[i], &page[i]);
		}
		if (!H->list_set(lp, ip, n, replace && start == 0))
			break;
		start += n;
	} while (total < 0 ? n == LW_PAGE : start < total);
	depth = d;
	if (n < 0 && msg[0]) {
		H->alert(msg);
		msg[0] = 0;
	}
	H->release(line);
	H->release(page);
}

/* the pictures of the songs handed to EPlay's list this session (a
   song's is its album's: the row's), for the bar as one plays; the oldest
   given up for a new one */
#define LW_PICS 256
static struct {
	char line[LIB_ID + 16];
	char pic[LIB_ID];
} pics[LW_PICS];
static int pics_next;

static void pic_keep(const char *line, const LIB_ITEM *it)
{
	int i;
	if (!it->pic[0])
		return;
	for (i = 0; i < LW_PICS; i++)
		if (seq(pics[i].line, line)) {
			scpy(pics[i].pic, it->pic, LIB_ID);
			return;
		}
	scpy(pics[pics_next].line, line, LIB_ID + 16);
	scpy(pics[pics_next].pic, it->pic, LIB_ID);
	pics_next = (pics_next + 1) % LW_PICS;
}

static void song(const LIB_ITEM *it, int replace)
{
	char line[LIB_ID + 16];
	const char *lp[1];
	const LIB_ITEM *ip[1];
	lib_line(plat(), it->id, line, sizeof(line));
	lp[0] = line;
	ip[0] = it;
	pic_keep(line, it);
	H->list_set(lp, ip, 1, replace);
}

static void open_item(const LIB_ITEM *it)
{
	if (it->kind == LK_SONG || it->kind == LK_EPISODE || depth >= LW_DEPTH - 1)
		return;
	depth++;
	if (it->kind == LK_PODCAST) {
		char ix[8];
		lt_n(ix, 0, sizeof(ix), it->track);
		ask(LQ_IN, ix, it->kind, it->name);
	} else
		ask(LQ_IN, it->id, it->kind, it->name);
	slider();
	again();
}

static void back(void)
{
	if (!depth)
		return;
	depth--;
	msg[0] = 0;
	forget();
	slider();
	again();
}

static int can(int b, const LIB_ITEM *it)
{
	if (b == B_CLOSE)
		return 1;
	if (!it)
		return 0;
	if (b == B_PLAYED)
		return it->kind == LK_EPISODE && it->count != PE_PLAYED;
	if (it->kind == LK_PODCAST || it->kind == LK_FOUND)
		return b == B_OPEN;	/* (a podcast opened; one found subscribed to) */
	if (b == B_OPEN)
		return it->kind != LK_SONG && it->kind != LK_EPISODE && depth < LW_DEPTH - 1;
	return it->kind != LK_ARTIST;	/* an artist is opened, not played */
}

static void button(int b)
{
	LIB_ITEM *it = row(cur()->pick);
	if (!can(b, it))
		return;
	if (b == B_CLOSE) {
		H->shut();
		return;
	}
	if (b == B_PLAYED)
		played(it);
	else if (it->kind == LK_FOUND)
		subscribe(it);
	else if (b == B_OPEN)
		open_item(it);
	else if (it->kind == LK_EPISODE)
		episode(it, b == B_PLAY);
	else if (it->kind == LK_SONG)
		song(it, b == B_PLAY);
	else
		songs_of(it, b == B_PLAY);
}

/* the double click and Return (Erez's): each row's own action, its
   default button's: an artist, an album, a playlist or a podcast opened,
   its rows listed (Erez, 29 Nov 2026; Play plays the album); a song or
   an episode played (Erez, 30 Nov 2026: any row's default) */
static void twice(const LIB_ITEM *it)
{
	if (it->kind == LK_FOUND)
		subscribe(it);
	else if (it->kind == LK_EPISODE)
		episode(it, 1);
	else if (it->kind == LK_ARTIST || it->kind == LK_PODCAST)
		open_item(it);
	else if (it->kind == LK_SONG)
		song(it, 1);
	else
		open_item(it);
}

/* ---- drawing ---- */

static void sub_line(const LIB_ITEM *it, char *o, int n)
{
	int k = 0;
	o[0] = 0;
	switch (it->kind) {
	case LK_PODCAST:
		if (it->count > 0)
			k = lt_n(o, k, n, it->count), lt_s(o, k, n, " new");
		break;
	case LK_FOUND:
		lt_s(o, k, n, it->album);	/* (its feed's address) */
		break;
	case LK_EPISODE:
		k = lt_s(o, k, n, it->count == PE_NEW ? "new" : it->count == PE_PART ? "part played" :
				  it->count == PE_PLAYED ? "played" : "");
		if (it->year)
			k = lt_s(o, k, n, k ? DOT : ""), k = put_day(o, k, n, it->year);
		if (it->len_ms)
			k = lt_s(o, k, n, k > 0 ? DOT : ""), put_time(o, k, n, it->len_ms);
		break;
	case LK_ARTIST:
		if (it->count)
			k = lt_n(o, k, n, it->count), lt_s(o, k, n, it->count == 1 ? " album" : " albums");
		break;
	case LK_ALBUM:
		k = lt_s(o, k, n, it->artist);
		if (it->year)
			k = lt_s(o, k, n, k ? DOT : ""), lt_n(o, k, n, it->year);
		break;
	case LK_PLAYLIST:
		if (it->count)
			k = lt_n(o, k, n, it->count), k = lt_s(o, k, n, it->count == 1 ? " song" : " songs");
		if (it->len_ms)
			k = lt_s(o, k, n, k > 0 ? DOT : ""), put_time(o, k, n, it->len_ms);
		break;
	default:
		k = lt_s(o, k, n, it->artist);
		if (it->album[0] && (depth == 0 || cur()->parent_kind != LK_ALBUM))
			k = lt_s(o, k, n, k ? DOT : ""), k = lt_s(o, k, n, it->album);
		if (it->len_ms)
			k = lt_s(o, k, n, k > 0 ? DOT : ""), put_time(o, k, n, it->len_ms);
		break;
	}
}

static void draw_bar(short x, short y, short w, const char *s, int on, int grey)
{
	short h = bar_h();
	H->fill(x, y, w, h, on);
	H->frame(x, y, w, h);
	H->text((short)(x + (w - slen(s) * H->cw) / 2), (short)(y + 3), s, 0,
		(on ? LT_INVERSE : 0) | (grey ? LT_GREY : 0));
}

static void draw_tabs(void)
{
	int i;
	for (i = 0; i < NTABS; i++)
		draw_bar(tab_x(i), tabs_y(), tab_w(i), tab_name[i], tab == tab_of(i), 0);
	H->text(find_x(), (short)(tabs_y() + 3), "Find:", 0, 0);
	H->fill(find_box_x(), tabs_y(), find_box_w(), bar_h(), 0);
	H->frame(find_box_x(), tabs_y(), find_box_w(), bar_h());
	{
		short most = (short)(find_box_w() / H->cw - 2);
		int n = slen(find);
		const char *s = n > most ? find + n - most : find;
		H->text((short)(find_box_x() + H->cw / 2), (short)(tabs_y() + 3), s, most, 0);
		H->fill((short)(find_box_x() + H->cw / 2 + slen(s) * H->cw), (short)(tabs_y() + 3), 2, H->ch, 1);
	}
	draw_bar(view_x(), tabs_y(), view_w(), "Gallery", gal(), 0);
}

static void draw_path(void)
{
	char p[200];
	int k = 0, i;
	short x = gap();
	LEVEL *l = cur();
	if (depth) {
		draw_bar(x, path_y(), back_w(), "\xAE Back", 0, 0);
		x = (short)(x + back_w() + H->cw);
	}
	k = lt_s(p, k, sizeof(p), tab_name[index_of(tab)]);
	for (i = 1; i <= depth; i++)
		k = lt_s(p, k, sizeof(p), "  \xAF  "), k = lt_s(p, k, sizeof(p), lv[i].name);
	if (l->total >= 0) {
		k = lt_s(p, k, sizeof(p), "  \xAF  ");
		k = lt_s(p, k, sizeof(p), depth == 0 && asked[0] ? "found " : "all ");
		k = lt_n(p, k, sizeof(p), l->total);
	}
	{
		/* too long: its start left out, so the count and where it is show */
		int most = (ww - x - gap()) / H->cw, n = k < 0 ? slen(p) : k;
		const char *s = p;
		if (n > most && most > 3) {
			s = p + n - (most - 3);
			H->text(x, (short)(path_y() + 3), "...", 0, 0);
			x = (short)(x + 3 * H->cw);
			most -= 3;
		}
		H->text(x, (short)(path_y() + 3), s, (short)most, 0);
	}
}

static void draw_row(long i, short y)
{
	LIB_ITEM *it = row(i);
	short px = (short)(2 * fline()), x = gap(), tx, most;
	int on = i == cur()->pick;
	char sub[160];
	H->fill(0, y, ww, row_h(), on);
	if (!it)
		return;
	tx = (short)(x + px + H->cw);
	most = (short)((ww - tx - gap()) / fcw());
	{
		char url[400];
		if (!it->pic[0] || plat()->picture(H->account(), it->pic, px, url, sizeof(url)) < 0 ||
		    !H->picture(url, x, (short)(y + 2), px))
			H->frame(x, (short)(y + 2), px, px);
	}
	H->text(tx, (short)(y + 2), it->name, most, LT_CONTENT | (on ? LT_INVERSE : 0));
	sub_line(it, sub, sizeof(sub));
	H->text(tx, (short)(y + 2 + fline()), sub, most, LT_CONTENT | (on ? LT_INVERSE : 0));
}

/* (whether a part meets the area asked to be drawn) */
static short da_y, da_h;
static int meets(short y, short h)
{
	return y < da_y + da_h && da_y < y + h;
}

/* item i's tile at x, y: its picture (a frame where it has none) and its
   title centred under it, cut to the tile; the one picked framed twice
   and its title white on black */
static void draw_tile(long i, short x, short y)
{
	LIB_ITEM *it = row(i);
	short w = tile_w(), h = tile_h(), px = (short)(x + H->cw), ty = (short)(y + TILE + 4);
	int on = i == cur()->pick, most = (w - 4) / title_w(), n;
	H->fill(x, y, w, h, 0);
	if (!it)
		return;
	{
		char url[400];
		if (!it->pic[0] || plat()->picture(H->account(), it->pic, TILE, url, sizeof(url)) < 0 ||
		    !H->picture(url, px, (short)(y + 2), TILE))
			H->frame(px, (short)(y + 2), TILE, TILE);
	}
	if (on) {
		H->frame((short)(px - 2), y, (short)(TILE + 4), (short)(TILE + 4));
		H->frame((short)(px - 3), (short)(y - 1), (short)(TILE + 6), (short)(TILE + 6));
	}
	n = slen(it->name);
	if (n > most)
		n = most;
	if (on)
		H->fill((short)(x + 1), (short)(ty - 1), (short)(w - 2), (short)(title_h() + 1), 1);
	H->text((short)(x + (w - n * title_w()) / 2), ty, it->name, (short)most,
		(fsys() ? LT_SMALL : LT_CONTENT) | (on ? LT_INVERSE : 0));
}

/* the gallery's tiles, and the ground right of and below them */
static void draw_tiles(void)
{
	LEVEL *l = cur();
	int k, n = rows_shown(), pp = per();
	short y0 = rows_y(), right = (short)(gap() + pp * tile_w());
	if (meets(y0, (short)(lines() * tile_h()))) {
		H->fill(0, y0, gap(), (short)(lines() * tile_h()), 0);
		if (right < ww)
			H->fill(right, y0, (short)(ww - right), (short)(lines() * tile_h()), 0);
	}
	for (k = 0; k < n; k++) {
		short x = (short)(gap() + (k % pp) * tile_w()), y = (short)(y0 + (k / pp) * tile_h());
		if (!meets(y, tile_h()))
			continue;
		if (l->total < 0 || l->top + k < l->total)
			draw_tile(l->top + k, x, y);
		else
			H->fill(x, y, tile_w(), tile_h(), 0);
	}
}

static void draw_rows(void)
{
	LEVEL *l = cur();
	int n = rows_shown(), k;
	short y = rows_y();
	if (meets((short)(y - 2), 1))
		H->line(0, (short)(y - 2), ww, (short)(y - 2));
	if (msg[0]) {
		H->fill(0, y, ww, (short)(lines() * line_h()), 0);
		H->text(gap(), (short)(y + H->ch), msg, (short)((ww - 2 * gap()) / H->cw), 0);
		return;
	}
	if (gal())
		draw_tiles();
	else
	for (k = 0; k < n; k++, y = (short)(y + row_h()))
		if (!meets(y, row_h()))
			;			/* (a row the area leaves out: not drawn) */
		else if (l->total < 0 || l->top + k < l->total)
			draw_row(l->top + k, y);
		else
			H->fill(0, y, ww, row_h(), 0);
	if (l->total == 0)
		H->text(gap(), (short)(rows_y() + H->ch), depth == 0 && asked[0] ? "Nothing has that name." : "None.",
			0, 0);
}

static void draw_buttons(void)
{
	LIB_ITEM *it = row(cur()->pick);
	int b;
	H->line(0, (short)(buts_y() - H->ch / 2), ww, (short)(buts_y() - H->ch / 2));
	for (b = 0; b < buts(); b++)
		draw_bar(but_x(b), buts_y(), but_w(), but_name[but_of(b)], 0, !can(but_of(b), it));
}

static void lw_draw(short x, short y, short w, short h)
{
	/* only the parts the area meets (the host clips to it): a row picked
	   draws its two rows and the buttons, not the window; the rows fill
	   their own ground, so an area within them is not cleared first (it
	   flickered: Erez, 29 Nov 2026) */
	short ry = rows_y(), rh = (short)(lines() * line_h());
	(void)x, (void)w;
	if (!open_)
		return;
	da_y = y;
	da_h = h;
	if (msg[0] || y < ry || y + h > ry + rh)
		H->fill(x, y, w, h, 0);
	if (meets(tabs_y(), bar_h()))
		draw_tabs();
	if (meets(path_y(), bar_h()))
		draw_path();
	if (meets((short)(ry - 2), (short)(rh + 2)))
		draw_rows();
	if (meets((short)(buts_y() - H->ch / 2), (short)(bar_h() + H->ch / 2)))
		draw_buttons();
}

/* ---- the host's calls ---- */

static void lw_close(void)
{
	open_ = 0;
	pod_save();
	if (pod)
		H->release(pod);	/* (read again at the next open, its feeds looked at again) */
	pod = 0;
	if (eps)
		H->release(eps);
	eps = 0;
	if (cache)
		H->release(cache);
	cache = 0;
	have = 0;
}

static int lw_init(const LIBHOST *h)
{
	if (!h || h->major != LIBOVL_MAJOR || h->size < (short)sizeof(LIBHOST))
		return 0;
	H = h;
	return 1;
}

static void lw_open(short *w, short *h_)
{
	if (!open_) {
		ww = (short)(LW_COLS * H->cw);
		wh = 0;
		wh = (short)(rows_y() + LW_ROWS * row_h() + H->ch + bar_h() + H->ch / 2 + 2);
		depth = 0;
		if (!plat())
			tab = TAB_POD;	/* (no platform: what the window has without one) */
		ask(tab, 0, 0, 0);
	}
	open_ = 1;
	H->title(" Library ");
	*w = ww;
	*h_ = wh;
	slider();
}

/* the smallest it is laid out for (the host clips what is past the work
   area) */
static void least(void)
{
	short w = (short)((tab_x(NTABS) / H->cw + 12) * H->cw + view_w() + H->cw),
	      h = (short)(rows_y() + line_h() + H->ch + bar_h() + H->ch);
	if (ww < w)
		ww = w;
	if (wh < h)
		wh = h;
}

static void lw_sized(short w, short h)
{
	ww = w;
	wh = h;
	least();
	cur()->top -= cur()->top % per();	/* (a line's first: the columns may have changed) */
	if (cur()->pick >= 0 && cur()->pick >= cur()->top + rows_shown())
		cur()->top = top_for(cur()->pick);
	if ((cur()->top < base || cur()->top + rows_shown() > base + have) && base + have < cur()->total)
		want = 1;
	slider();
	again();
}

/* the top row moved to t, the cache asked for if it no longer holds it */
static void to_top(long t)
{
	LEVEL *l = cur();
	long most = (nlines(l->total) - lines()) * per();
	t -= t % per();
	if (t > most)
		t = most;
	if (t < 0)
		t = 0;
	if (t == l->top)
		return;
	l->top = t;
	if (t < base || t + rows_shown() > base + have)
		want = base + have < l->total || t < base;
	slider();
	again();
}

/* the Find box drawn again */
static void again_find(void)
{
	if (open_)
		H->redraw(find_box_x(), tabs_y(), find_box_w(), bar_h());
}

/* row i drawn again, if it shows */
static void again_row(long i)
{
	LEVEL *l = cur();
	if (open_ && i >= l->top && i < l->top + rows_shown()) {
		long k = i - l->top;
		if (gal())
			H->redraw((short)(gap() + (k % per()) * tile_w()), (short)(rows_y() + (k / per()) * tile_h()),
				  tile_w(), tile_h());
		else
			H->redraw(0, (short)(rows_y() + k * row_h()), ww, row_h());
	}
}

static void pick(long i)
{
	LEVEL *l = cur();
	long was = l->pick, top = l->top;
	if (l->total <= 0)
		return;
	if (i < 0)
		i = 0;
	if (i >= l->total)
		i = l->total - 1;
	l->pick = i;
	if (i < l->top)
		to_top(i);
	else if (i >= l->top + rows_shown())
		to_top(top_for(i));
	if (l->top != top)
		return;			/* (to_top drew the rows) */
	if (i == was)
		return;
	/* (the two rows and the buttons, which grey by the row picked) */
	again_row(was);
	again_row(i);
	if (open_)
		H->redraw(0, (short)(buts_y() - H->ch / 2), ww, (short)(bar_h() + H->ch / 2));
}

/* the tab's view: the gallery (on) or the list, kept in EPLAY.INF */
static void set_view(int on)
{
	LIB_ACCOUNT *a = H->account();
	int bit = 1 << index_of(tab);
	if (on == gal())
		return;
	a->views = on ? a->views | bit : a->views & ~bit;
	H->account_saved();
	cur()->top -= cur()->top % per();
	if (cur()->pick >= cur()->top + rows_shown())
		cur()->top = top_for(cur()->pick);
	if (cur()->top < base || cur()->top + rows_shown() > base + have)
		want = 1;
	slider();
	again();
}

static void set_tab(int t)
{
	if (t == tab && !depth)
		return;
	tab = t;
	depth = 0;
	ask(tab, 0, 0, 0);
	slider();
	again();
}

static void lw_click(short x, short y, short clicks, short kstate)
{
	int i;
	(void)kstate;
	if (!open_ || (clicks >= 2 && (y < rows_y() || msg[0])))
		return;		/* (a second press: a row's alone; the first did the rest) */
	if (y >= tabs_y() && y < tabs_y() + bar_h()) {
		if (in(x, y, view_x(), tabs_y(), view_w(), bar_h())) {
			set_view(!gal());
			return;
		}
		for (i = 0; i < NTABS; i++)
			if (in(x, y, tab_x(i), tabs_y(), tab_w(i), bar_h()))
				set_tab(tab_of(i));
		return;
	}
	if (depth && in(x, y, gap(), path_y(), back_w(), bar_h())) {
		back();
		return;
	}
	if (y >= buts_y() && y < buts_y() + bar_h()) {
		for (i = 0; i < buts(); i++)
			if (in(x, y, but_x(i), buts_y(), but_w(), bar_h()))
				button(but_of(i));
		return;
	}
	if (y >= rows_y() && !msg[0]) {
		int k = (y - rows_y()) / line_h();
		LEVEL *l = cur();
		LIB_ITEM *it;
		if (gal()) {
			int c = x < gap() ? -1 : (x - gap()) / tile_w();
			if (c < 0 || c >= per())
				return;
			k = k * per() + c;
		}
		if (k >= rows_shown() || l->top + k >= l->total)
			return;
		if (clicks < 2)
			pick(l->top + k);
		else if ((it = row(l->pick)) != 0 && l->pick == l->top + k)
			twice(it);
	}
}

static void search(void)
{
	if (tab == TAB_POD && (starts(find, "http://") || starts(find, "https://"))) {
		/* an address: subscribed to at once (its title when it is opened) */
		if (pod_get() && pod_add(pod, find, "") < 0)
			H->alert("No more podcasts: remove one first.");
		pod_save();
		find[0] = asked[0] = 0;
		depth = 0;
		ask(tab, 0, 0, 0);
		slider();
		again();
		return;
	}
	if (seq(find, asked) && !depth)
		return;
	scpy(asked, find, LW_FIND);
	depth = 0;
	ask(tab, 0, 0, 0);
	slider();
	again();
}

static int lw_key(short ascii, short scan, short kstate)
{
	LEVEL *l = cur();
	LIB_ITEM *it;
	int n = slen(find);
	if (!open_)
		return 0;
	switch (scan) {
	case 0x48:
		pick(l->pick < 0 ? l->top : l->pick - per());
		return 1;
	case 0x50:
		pick(l->pick < 0 ? l->top : l->pick + per());
		return 1;
	case 0x4b:			/* (Left and Right: the gallery's; in the list, EPlay's 10 s) */
	case 0x4d:
		if (!gal() || (kstate & 3))
			return 0;
		pick(l->pick < 0 ? l->top : l->pick + (scan == 0x4b ? -1 : 1));
		return 1;
	case 0x47:
		pick(0);
		return 1;
	case 0x53:			/* Del: a podcast no longer subscribed to */
		if (tab == TAB_POD && !depth && !asked[0] && (it = row(l->pick)) != 0 && it->kind == LK_PODCAST &&
		    pod_get()) {
			pod_remove(pod, it->track);
			pod_save();
			ask(tab, 0, 0, 0);
			slider();
			again();
		}
		return 1;
	}
	if (ascii == 13) {
		if (!seq(find, asked))
			search();
		else if ((it = row(l->pick)) != 0)
			twice(it);
		return 1;
	}
	if (ascii == 27) {			/* Esc: the find text cleared, else back */
		if (find[0]) {
			find[0] = 0;
			search();
		} else
			back();
		again();
		return 1;
	}
	/* (a letter typed or taken back: the Find box alone drawn again) */
	if (ascii == 8) {
		if (n)
			find[n - 1] = 0;
		again_find();
		return 1;
	}
	if ((unsigned char)ascii >= 32 && ascii != 127 && n < LW_FIND - 1) {
		find[n] = (char)ascii;
		find[n + 1] = 0;
		again_find();
		return 1;
	}
	return 0;
}

static void lw_scroll(int how, long to)
{
	LEVEL *l = cur();
	int n = rows_shown();
	long nl = nlines(l->total);
	switch (how) {
	case LS_UP: to_top(l->top - per()); break;
	case LS_DOWN: to_top(l->top + per()); break;
	case LS_PAGEUP: to_top(l->top - n); break;
	case LS_PAGEDOWN: to_top(l->top + n); break;
	default:
		if (nl > lines())
			to_top((nl - lines()) * to / 1000 * per());
		break;
	}
}

/* a podcast's feed looked at for its new episodes (the Podcasts tab's
   count), as far as its newest LW_CACHE */
typedef struct {
	RSS rss;
	long seen, newest;
	int fresh, n;
} FRESHREAD;

static int on_fresh(void *ud, const RSS_EP *ep)
{
	FRESHREAD *f = ud;
	if (!ep->mp3)
		return 1;
	if (ep->date > f->newest)
		f->newest = ep->date;
	f->fresh += ep->date > f->seen;
	return ++f->n < LW_CACHE;
}

static int on_fresh_piece(void *ud, const char *p, long n)
{
	return rss_feed(&((FRESHREAD *)ud)->rss, p, n);
}

/* the next podcast not looked at yet this time (fresh -1): its feed read
   and its count of new episodes set (a podcast never opened has none:
   all of it is new when it is). Each open of the window, once a turn,
   while the Podcasts tab's list of podcasts is shown: 1 while more are
   left */
static int fresh_step(void)
{
	FRESHREAD *f;
	POD_SHOW *sh;
	char why[96];
	int i;
	if (tab != TAB_POD || depth || asked[0] || !pod)
		return 0;
	for (i = 0; i < pod->nshow && pod->show[i].fresh >= 0; i++)
		;
	if (i == pod->nshow)
		return 0;
	sh = &pod->show[i];
	sh->fresh = 0;			/* (looked at, whatever comes: not again this time) */
	if (!(f = H->alloc((long)sizeof(FRESHREAD))))
		return 0;
	rss_init(&f->rss, on_fresh, f);
	f->seen = sh->seen;
	f->newest = 0;
	f->fresh = f->n = 0;
	H->busy(1);
	H->fetch(sh->url, POD_FEED_MAX, on_fresh_piece, f, why, sizeof(why));
	H->busy(0);
	if (sh->seen)
		sh->fresh = f->fresh;	/* (never opened yet: no count, all of it new inside) */
	H->release(f);
	if (i < have && cache && cache[i].kind == LK_PODCAST && cache[i].track == i) {
		cache[i].count = sh->fresh;
		again();
	}
	pod_save();
	return 1;
}

static int lw_step(void)
{
	if (!open_)
		return 0;
	if (want) {
		load();
		again();
		return 1;
	}
	return fresh_step();
}

/* a song line played: its address now (the key and the server in
   Settings, never in the list) */
static int lw_stream(const char *line, long at_ms, char *url, int n)
{
	char id[LIB_ID];
	const LIB_PLATFORM *p;
	if (line[0] == 'p' && line[1] == 'o' && line[2] == 'd' && line[3] == 'c' && line[4] == 'a' && line[5] == 's' &&
	    line[6] == 't' && line[7] == ':') {
		/* a podcast's episode: its audio's own address (at_ms: from
		   where it stopped, later) */
		(void)at_ms;
		return lt_s(url, 0, n, line + 8);
	}
	p = lib_line_id(line, id);
	if (!p || !H || p != plat())
		return -1;
	return p->stream(H->account(), id, at_ms, url, n);
}

static int lw_picture(const char *line, int px, char *url, int n)
{
	char id[LIB_ID];
	const LIB_PLATFORM *p = lib_line_id(line, id);
	const char *pic = id;
	int i;
	if (!p || !H || p != plat())
		return -1;
	for (i = 0; i < LW_PICS; i++)
		if (pics[i].line[0] && seq(pics[i].line, line)) {
			pic = pics[i].pic;
			break;
		}
	return p->picture(H->account(), pic, px, url, n);
}

static int lw_signin(int pn, LIB_ACCOUNT *a, const char *password, char *why, int wn)
{
	const LIB_PLATFORM *p = pn > 0 ? lib_platform(pn - 1) : 0;
	LIB_REQ r;
	char *d = 0;
	long len = 0;
	int status = 0, ok, i;
	if (!H || !p) {
		lt_s(why, 0, wn, "no platform chosen");
		return 0;
	}
	if (!a->server[0] || !a->user[0]) {
		lt_s(why, 0, wn, "give the server and the user");
		return 0;
	}
	a->token[0] = a->uid[0] = 0;
	if (p->signin(a, password, H->version, &r) < 0) {
		lt_s(why, 0, wn, "the name or password is too long");
		return 0;
	}
	H->busy(1);
	ok = H->http(a->server, &r, 16384, &d, &len, &status, why, wn);
	H->busy(0);
	for (i = 0; i < (int)sizeof(r.body); i++)
		r.body[i] = 0;			/* (the password not left in memory) */
	if (!ok)
		return 0;
	if (status == 401 || status == 403)
		lt_s(why, 0, wn, "the name or password is wrong");
	else if (status != 200) {
		int k = lt_s(why, 0, wn, "the server answered ");
		lt_n(why, k, wn, status);
	} else if (!p->signed_in(a, d, len))
		lt_s(why, 0, wn, "the server's answer isn't one EPlay reads");
	H->release(d);
	if (!a->token[0])
		return 0;
	if (open_) {
		depth = 0;
		ask(tab, 0, 0, 0);
		slider();
		again();
	}
	return 1;
}

/* at the start of LIBRARY.OVL's text (libovl/ovl.ld), where the program
   looks for it */
/* an episode in EPlay's list ("podcast:<its audio's address>") heard to ms
   (-1: to its end), its bytes a second (0 not known): PODHEARD.TXT, and its
   row if it is shown */
static void lw_heard(const char *line, long ms, long rate)
{
	const char *u = line + 8;
	long i;
	if (!starts(line, "podcast:") || !pod_get())
		return;
	pod_set(pod, u, ms, rate);
	pod_save();
	if (eps && tab == TAB_POD && cache)
		for (i = 0; i < have; i++)
			if (!strcmp(eps[i].url, u)) {
				cache[i].count = ms < 0 ? PE_PLAYED : ms > 0 ? PE_PART : PE_UNHEARD;
				again();
			}
}

/* where an episode in EPlay's list stopped (0 none), *rate its bytes a
   second (0 not known) */
static long lw_heard_at(const char *line, long *rate)
{
	*rate = 0;
	if (!starts(line, "podcast:") || !pod_get())
		return 0;
	return pod_heard_at(pod, line + 8, rate);
}

__attribute__((section(".libovl"), used))
const LIBOVL libwin_table = {
	LIBOVL_MAGIC, LIBOVL_MAJOR, sizeof(LIBOVL),
#ifdef LIBOVL_VERSION
	LIBOVL_VERSION,
#else
	"0.0",
#endif
	"Jellyfin",
	lw_init, lw_open, lw_close, lw_sized, lw_draw, lw_click, lw_key, lw_scroll, lw_step, lw_stream, lw_signin,
	lw_heard, lw_heard_at, lw_picture
};

