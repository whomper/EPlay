/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * list.c - the files in EPlay's list (list.h).
 */
#include <string.h>
#include <stdio.h>
#include "tos.h"
#include "stream.h"
#include "libhost.h"
#include "list.h"
#include "snd.h"
#include "tags.h"
#include "probe.h"
#include "vgmfile.h"
#include "vgmplay.h"
#include "midiplay.h"
#include "cmp3.h"
#include "xalloc.h"

ORDER list_order;		/* which plays next: kept in step with the list here */

#define PER 64				/* records a block */
#define POOL 8192			/* bytes a block of names and tags */

static ENTRY *blk[LIST_MAX / PER];	/* the records' blocks, taken as needed */
static char *pool[64];			/* the names' and tags' blocks */
static int npool;
static long pool_left;			/* bytes left in the last of them */
static int n;
int list_cur = -1, list_sel = -1, list_top, list_nsel;

/* memory for the list: TT RAM where there is some; ST RAM only while its
   largest free block keeps LIST_RESERVE after it (a stock Falcon under
   NVDI with four accessories had 48 KB at the start, and TOS's AES needs
   room to drop a menu: the hub, 4 Nov 2026) */
int list_full;			/* a file not added for that: the window says so */

static void *take(long size)
{
	void *p = x_alloc(size, 1);	/* TT RAM alone */
	long st;
	if ((long)p > 0)
		return p;
	st = (long)x_alloc(-1L, 0);
	if (st - size < LIST_RESERVE) {
		list_full = 1;
		return 0;
	}
	p = x_alloc(size, 0);
	return (long)p > 0 ? p : 0;
}

/* a copy of s in the pool: "" (no memory) if it can't be made */
static const char *keep(const char *s)
{
	long k = (long)strlen(s) + 1;
	char *p;
	if (k == 1)
		return "";
	if (k > pool_left) {
		if (npool >= (int)(sizeof(pool) / sizeof(pool[0])) || !(pool[npool] = take(POOL)))
			return "";
		npool++;
		pool_left = POOL;
	}
	p = pool[npool - 1] + (POOL - pool_left);
	memcpy(p, s, (size_t)k);
	pool_left -= k;
	return p;
}

int list_count(void)
{
	return n;
}

ENTRY *list_at(int i)
{
	return i >= 0 && i < n ? &blk[i / PER][i % PER] : 0;
}

static int same(const char *a, const char *b)
{
	/* (TOS's names: the case doesn't matter) */
	for (; *a && *b; a++, b++) {
		char x = *a, y = *b;
		if (x >= 'a' && x <= 'z')
			x -= 32;
		if (y >= 'a' && y <= 'z')
			y -= 32;
		if (x != y)
			return 0;
	}
	return *a == *b;
}

int list_find(const char *path)
{
	int i;
	for (i = 0; i < n; i++)
		if (same(list_at(i)->path, path))
			return i;
	return -1;
}

int list_add(const char *path)
{
	int i = list_find(path);
	ENTRY *e;
	const char *p;
	if (i >= 0)
		return i;
	if (n >= LIST_MAX)
		return -1;
	if (!blk[n / PER] && !(blk[n / PER] = take((long)PER * sizeof(ENTRY))))
		return -1;
	p = keep(path);
	if (!*p)
		return -1;
	e = &blk[n / PER][n % PER];
	memset(e, 0, sizeof(*e));
	e->path = p;
	e->title = e->artist = e->album = "";
	/* an MP3 where there's no DSP (a TT, an STE): shown dim, passed over
	   (decided 7 Nov 2026, with its alert's words); known from its name
	   at once, before its tags are read, for files given at the start */
	{
		const char *d = strrchr(p, '.');
		static int dsp = -1;	/* _SND bit 3: the DSP (asked once: a Supexec) */
		/* (a station, phase 7: its MP3 the DSP's too) */
		if (surl_is(p) || libh_is_line(p) || (d && (d[1] | 0x20) == 'm' && (d[2] | 0x20) == 'p' && d[3] == '3' && !d[4])) {
#ifdef EPLAY_FB
			/* (the FireBee: its ColdFire decodes it, cmp3fb.c, a
			   station's too: task 83) */
			(void)dsp;
#else
			/* (1 the DSP; 2 none, but a 68060 or a 68080 decodes it,
			   cmp3.c: a Milan's with the XBIOS's sound, phase 11 step 4,
			   a Vampire's, a TT's or an STE's with a 68060 board) */
			if (dsp < 0)
				dsp = (get_cookie(0x5F534E44L) & 8) && !SND_XB ? 1 : cmp3_can() ? 2 : 0;
			if (!dsp)
				e->bad = 1;
#endif
		}
	}
	order_size(&list_order, n + 1);
	return n++;
}

/* a row's title (a station's name, once it answered: phase 7) */
void list_set_title(int i, const char *t)
{
	ENTRY *e = list_at(i);
	if (e && t[0])
		e->title = keep(t);
}

void list_set_tags(int i, const char *title, const char *artist, const char *album, long len_ms)
{
	ENTRY *e = list_at(i);
	if (!e)
		return;
	e->title = keep(title);
	e->artist = keep(artist);
	e->album = keep(album);
	e->len_ms = len_ms;
	e->read = 1;
}

void list_remove(int i)
{
	int k;
	if (i < 0 || i >= n)
		return;
	if (list_at(i)->sel)
		list_nsel--;
	for (k = i; k + 1 < n; k++)
		*list_at(k) = *list_at(k + 1);
	n--;
	order_removed(&list_order, i);
	if (list_cur == i)
		list_cur = -1;
	else if (list_cur > i)
		list_cur--;
	if (list_sel >= n)
		list_sel = n - 1;
	if (list_top > 0 && list_top >= n)
		list_top = n - 1;
}

/* the selected rows out, the rest closed up in one pass (a long list
   at a time on an 8 MHz ST): the first row taken out, -1 none */
int list_remove_selected(void)
{
	int k, j, first = -1;
	for (k = n - 1; k >= 0; k--)
		if (list_at(k)->sel) {
			order_removed(&list_order, k);	/* (from the end: the indices stay) */
			if (list_cur == k)
				list_cur = -1;
			else if (list_cur > k)
				list_cur--;
			first = k;
		}
	if (first < 0)
		return -1;
	for (k = j = first; k < n; k++) {
		ENTRY *e = list_at(k);
		if (e->sel)
			continue;
		if (j != k)
			*list_at(j) = *e;
		j++;
	}
	n = j;
	list_nsel = 0;
	if (list_sel >= n)
		list_sel = n - 1;
	if (list_top > 0 && list_top >= n)
		list_top = n > 0 ? n - 1 : 0;
	return first;
}

void list_move(int from, int to)
{
	ENTRY e;
	int k;
	if (from < 0 || from >= n || to < 0 || to >= n || from == to)
		return;
	e = *list_at(from);
	if (from < to)
		for (k = from; k < to; k++)
			*list_at(k) = *list_at(k + 1);
	else
		for (k = from; k > to; k--)
			*list_at(k) = *list_at(k - 1);
	*list_at(to) = e;
	order_moved(&list_order, from, to);
	if (list_cur >= 0)
		list_cur = order_moved_index(list_cur, from, to);
	if (list_sel >= 0)
		list_sel = order_moved_index(list_sel, from, to);
}

/* everything given back: an empty list takes no memory */
static void give_back(void)
{
	int k;
	for (k = 0; k < npool; k++)
		Mfree(pool[k]);
	npool = 0;
	pool_left = 0;
	for (k = 0; k < (int)(sizeof(blk) / sizeof(blk[0])); k++)
		if (blk[k]) {
			Mfree(blk[k]);
			blk[k] = 0;
		}
	n = 0;
	list_nsel = 0;
	order_size(&list_order, 0);
}

void list_select(int i, int on)
{
	ENTRY *e = list_at(i);
	if (!e || e->sel == (on != 0))
		return;
	e->sel = on != 0;
	list_nsel += on ? 1 : -1;
}

void list_select_none(void)
{
	int k;
	for (k = 0; k < n && list_nsel; k++)
		list_select(k, 0);
	list_nsel = 0;
}

void list_select_all(void)
{
	int k;
	for (k = 0; k < n; k++)
		list_select(k, 1);
}

void list_clear(void)
{
	give_back();
	list_full = 0;
	list_cur = list_sel = -1;
	list_top = 0;
}

void list_keep_only(int i)
{
	char path[200], title[64], artist[64], album[64];
	ENTRY *e = list_at(i), was;
	int j;
	if (!e) {
		list_clear();
		return;
	}
	was = *e;
	snprintf(path, sizeof(path), "%s", e->path);
	snprintf(title, sizeof(title), "%s", e->title);
	snprintf(artist, sizeof(artist), "%s", e->artist);
	snprintf(album, sizeof(album), "%s", e->album);
	list_clear();
	j = list_add(path);
	if (j < 0)
		return;
	e = list_at(j);
	e->title = keep(title);
	e->artist = keep(artist);
	e->album = keep(album);
	e->len_ms = was.len_ms;
	e->read = was.read;
	e->bad = was.bad;
	list_cur = list_sel = j;
	list_select(j, 1);
}

const char *list_name(const ENTRY *e)
{
	const char *s;
	if (e->title[0])
		return e->title;
	s = strrchr(e->path, '\\');
	return s ? s + 1 : e->path;
}

long list_memory(void)
{
	long k = (long)npool * POOL;
	int b;
	for (b = 0; b < (int)(sizeof(blk) / sizeof(blk[0])); b++)
		if (blk[b])
			k += (long)PER * sizeof(ENTRY);
	return k;
}

static long fh_ = -1;
static long rd(void *u, long at, unsigned char *buf, long k)
{
	(void)u;
	if (Fseek(at, (short)fh_, 0) != at)
		return 0;
	return Fread((short)fh_, k, buf);
}

static void *vtake(long n)
{
	void *p = x_alloc(n, 3);
	return (long)p > 0 ? p : 0;
}

static void vgive(void *p)
{
	Mfree(p);
}

int list_step(int *row)
{
	static unsigned char buf[PROBE_BUF];
	static TAGS t;
	ENTRY *e = 0;
	long size;
	int i;
	for (i = 0; i < n && (e = list_at(i))->read; i++)
		;
	if (i >= n)
		return 0;
	e->read = 1;
	*row = i;
	if (surl_is(e->path) || libh_is_line(e->path))
		return 1;		/* (a station: no tags nor length to read; it plays as it comes;
					   a library's song: its tags came with it, list_set_tags) */
	fh_ = Fopen(e->path, 0);
	if (fh_ < 0) {
		e->bad = 1;
		return 1;
	}
	size = Fseek(0, (short)fh_, 2);
	{
		/* a VGM or VGZ (phase 9): its GD3 tag and its length */
		unsigned char m[64];
		if (rd(0, 0, m, 4) == 4 && vgm_magic(m, 4)) {
			/* (the one playing, unpacked already: not unpacked again, which
			   took a stock Falcon seconds of GEM's time as it began) */
			const char *base = strrchr(e->path, '\\');
			base = base ? base + 1 : e->path;
			if (!(rd(0, 0, m, 64) == 64 && vp_probe(base, size, m, &t, &e->len_ms)))
				e->len_ms = vgm_probe(rd, 0, size, &t, vtake, vgive);
			t.title[39] = t.artist[39] = t.album[39] = 0;
			e->title = keep(t.title);
			e->artist = keep(t.artist);
			e->album = keep(t.album);
			if (e->len_ms < 0) {
				e->bad = 1;
				e->len_ms = 0;
			}
			Fclose((short)fh_);
			fh_ = -1;
			return 1;
		}
	}
	{
		/* a MIDI file (decided 25 Nov 2026): its first track's name and
		   its length, MIDI.OVL's */
		unsigned char m[4];
		if (rd(0, 0, m, 4) == 4 && mp_magic(m, 4)) {
			tags_clear(&t);
			e->len_ms = mp_probe(fh_, size, &t);
			t.title[39] = 0;
			e->title = keep(t.title);
			if (e->len_ms < 0) {
				e->bad = 1;
				e->len_ms = 0;
			}
			Fclose((short)fh_);
			fh_ = -1;
			return 1;
		}
	}
	tags_read(&t, rd, 0, size);
	/* (the list's columns are 20, 11 and 12 characters: 39 bytes kept at most) */
	t.title[39] = t.artist[39] = t.album[39] = 0;
	e->title = keep(t.title);
	e->artist = keep(t.artist);
	e->album = keep(t.album);
	e->len_ms = probe_len_ms(rd, 0, size, t.id3_len, buf);
	if (e->len_ms < 0) {
		e->bad = 1;
		e->len_ms = 0;
	}
	Fclose((short)fh_);
	fh_ = -1;
	return 1;
}
