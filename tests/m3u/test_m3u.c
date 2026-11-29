/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * test_m3u.c - src/m3u.c: playlists read (whole, drive-relative and
 * relative paths, '/' and '\', ..\, notes, URLs, CR/LF, LF, a BOM) and
 * written (#EXTINF, paths relative to the playlist's folder).
 */
#include <stdio.h>
#include <string.h>
#include "m3u.h"

static int bad;
static void check(int ok, const char *what)
{
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	bad += !ok;
}

static char got[2000], names[2000];
static void add(const char *path, void *ctx)
{
	(void)ctx;
	if (got[0])
		strcat(got, "|");
	strcat(got, path);
	strcat(names, "[");
	strcat(names, m3u_extinf);
	sprintf(names + strlen(names), ":%ld", m3u_extinf_secs);
	if (m3u_extimg[0])
		strcat(names, "^"), strcat(names, m3u_extimg);
	strcat(names, "]");
}

static const char *read(const char *t, const char *dir)
{
	got[0] = names[0] = 0;
	m3u_read(t, (long)strlen(t), dir, add, 0);
	return got;
}

int main(void)
{
	char out[400], rel[300];
	long n;
	check(!strcmp(read("#EXTM3U\r\n#EXTINF:123,Erez - Night\r\n01_NIGHT.MP3\r\nLIVE\\02.WAV\r\n", "C:\\MUSIC\\"),
		      "C:\\MUSIC\\01_NIGHT.MP3|C:\\MUSIC\\LIVE\\02.WAV"),
	      "relative to the playlist's folder; notes passed over (CR/LF)");
	check(!strcmp(read("D:\\OTHER\\A.AIF\n\\TOP\\B.MP3\n", "C:\\MUSIC\\"), "D:\\OTHER\\A.AIF|C:\\TOP\\B.MP3"),
	      "whole paths, and \\ on the playlist's drive (LF)");
	check(!strcmp(read("../SHARED/C.MP3\n./D.MP3\nLIVE/E.MP3\n", "C:\\MUSIC\\LISTS\\"),
		      "C:\\MUSIC\\SHARED\\C.MP3|C:\\MUSIC\\LISTS\\D.MP3|C:\\MUSIC\\LISTS\\LIVE\\E.MP3"),
	      "'/' as '\\', ..\\ and .\\");
	check(!strcmp(read("..\\..\\..\\F.MP3\n", "C:\\A\\"), "C:\\F.MP3"), "..\\ past the root stays at the root");
	check(!strcmp(read("\xef\xbb\xbf  G.MP3  \r\n\r\n\r\nftp://radio.example/s.mp3\r\n# a note\r\nH.WAV", "C:\\M\\"),
		      "C:\\M\\G.MP3|C:\\M\\H.WAV"),
	      "a BOM, spaces, empty lines, a URL not a station's passed over, the last line without an end");
	/* stations (Erez, 9 Nov 2026: Open... of an .M3U of stations added none) */
	check(!strcmp(read("#EXTM3U\r\n#EXTINF:-1,Radio One\r\nhttp://radio.example:8000/s.mp3\r\n"
			   "HTTPS://Secure.example/live\r\nA.MP3\r\n#EXTINF:12,Tone\r\nB.MP3\r\n", "C:\\M\\"),
		      "http://radio.example:8000/s.mp3|HTTPS://Secure.example/live|C:\\M\\A.MP3|C:\\M\\B.MP3"),
	      "a station's address taken as it is");
	check(!strcmp(names, "[Radio One:-1][:-1][:-1][Tone:12]"), "its #EXTINF name and seconds with it, none where there is none");
	/* a library's songs (28 Nov 2026): their lines as they are, a drive's
	   path still a path */
	check(!strcmp(read("jellyfin:0123456789abcdef0123456789abcdef\r\nc:\\A.MP3\r\n"
			   "jellyfin:4f1c\r\n", "C:\\M\\"),
		      "jellyfin:0123456789abcdef0123456789abcdef|c:\\A.MP3|jellyfin:4f1c"),
	      "a library's song taken as it is");
	/* its #EXTINF's seconds too (the song's length: the position bar) */
	read("#EXTM3U\r\n#EXTINF:245,Test Card - Song 1\r\njellyfin:4f1c\r\njellyfin:5e2d\r\n"
	     "#EXTINF:-1,Live\r\nhttp://radio.test/a\r\n#EXTINF:,x\r\nB.MP3\r\n", "C:\\");
	check(!strcmp(names, "[Test Card - Song 1:245][:-1][Live:-1][x:-1]"), "#EXTINF's seconds, -1 none or not known");
	/* #EXTIMG: the next entry's picture (EWeb's web tracks, 29 Nov 2026), that entry's alone */
	read("#EXTM3U\r\n#EXTINF:187,Test Card - Track 1\r\n#EXTIMG:https://img.test/a1.jpg\r\nhttps://cdn.test/t1.mp3\r\n"
	     "#EXTINF:203,Test Card - Track 2\r\nhttps://cdn.test/t2.mp3\r\n", "C:\\");
	check(!strcmp(got, "https://cdn.test/t1.mp3|https://cdn.test/t2.mp3") &&
	      !strcmp(names, "[Test Card - Track 1:187^https://img.test/a1.jpg][Test Card - Track 2:203]"),
	      "#EXTIMG's picture with its entry, not the next");
	/* EWeb 1.32 writes #EXTIMG before #EXTINF (and -1 seconds where it
	   doesn't know): either order, both the next address's */
	read("#EXTM3U\r\n#EXTIMG:https://img.test/a2.jpg\r\n#EXTINF:-1,Test Card - Track 3\r\nhttps://cdn.test/t3.mp3\r\n"
	     "#EXTINF:95,Track 4\r\nhttps://cdn.test/t4.mp3\r\n", "C:\\");
	check(!strcmp(names, "[Test Card - Track 3:-1^https://img.test/a2.jpg][Track 4:95]"),
	      "#EXTIMG before #EXTINF (EWeb's order) as after");
	m3u_rel("C:\\MUSIC\\LIVE\\A.MP3", "c:\\music\\", rel, sizeof(rel));
	check(!strcmp(rel, "LIVE\\A.MP3"), "written relative where in the folder (the case aside)");
	m3u_rel("D:\\X\\B.MP3", "C:\\MUSIC\\", rel, sizeof(rel));
	check(!strcmp(rel, "D:\\X\\B.MP3"), "else whole");
	n = m3u_entry(out, sizeof(out), "C:\\MUSIC\\01.MP3", "C:\\MUSIC\\", 245, "Artist", "Night");
	check(n > 0 && !strcmp(out, "#EXTINF:245,Artist - Night\r\n01.MP3\r\n"), "an entry: #EXTINF, artist - title");
	m3u_entry(out, sizeof(out), "C:\\MUSIC\\02.WAV", "C:\\MUSIC\\", -1, "", "");
	check(!strcmp(out, "#EXTINF:-1,02.WAV\r\n02.WAV\r\n"), "no tags, no length: the file's name, -1");
	check(m3u_entry(out, 10, "C:\\MUSIC\\01.MP3", "C:\\MUSIC\\", 1, "", "") < 0, "too long for out: -1");
	{
		/* written, then read back */
		char pl[600] = M3U_HEAD;
		m3u_entry(out, sizeof(out), "C:\\MUSIC\\01.MP3", "C:\\MUSIC\\", 1, "", "T");
		strcat(pl, out);
		m3u_entry(out, sizeof(out), "D:\\X\\02.WAV", "C:\\MUSIC\\", 2, "", "");
		strcat(pl, out);
		check(!strcmp(read(pl, "C:\\MUSIC\\"), "C:\\MUSIC\\01.MP3|D:\\X\\02.WAV"), "written and read back");
	}
	return bad != 0;
}
