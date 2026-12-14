/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * netsrc.h - a web radio station or audio stream as the source of the
 * queue (phase 7): connected with common's conn (STinG or MiNTnet), asked
 * for with "Icy-MetaData: 1", its answer read (redirects followed, a
 * station list's first station taken), then its audio read without
 * waiting, the ICY metadata taken out (src/stream.c).
 */
#ifndef EPLAY_NETSRC_H
#define EPLAY_NETSRC_H

#include "stream.h"

/* connect to url and read the answer's head (waits, Esc stops it: up to
   the connection's 60 s). 1 when audio follows, else 0 with err ("The
   station doesn't answer.", "... sends AAC: ...") */
int ns_open(const char *url, char *err, int n);
/* the next ns_open from byte from (a Range; 0 the whole): once. After the
   open: the byte it begins at (0 if the server sent the whole: a 200) and
   the whole's length (-1 not known) */
void ns_range(long from);
long ns_from(void);
long ns_total(void);
/* the answer a whole file (its length given, no station's titles or name,
   not chunked): a track to go into by Range, not a station */
int ns_whole(void);
int ns_range_refused(void);	/* a range asked, the whole sent (a 200) */

/* the audio come so far, up to max bytes, at buf: > 0 the bytes; 0 none
   yet (wait 1: until some come, or the connection's time runs out); -1
   the connection ended (closed, timed out, stopped) */
long ns_read(void *buf, long max, int wait);
long ns_waiting(void);	/* the bytes come and not yet read */

/* the same station again after the connection ended: 1 when its audio
   follows (it starts where the station is now, not where it stopped) */
int ns_reopen(char *err, int n);

void ns_close(void);
/* the network ready for a request of EPlay's own (Find station): 1, or 0
   with err; ns_tls 1 where https can be asked directly (TLS.OVL) */
int ns_net(char *err, int n);
int ns_tls(void);
int ns_is_open(void);

/* the station's name (icy-name, else the host), its kbit/s (0: not given),
   the stream's title now ("" before the first) and whether it changed
   since the last ns_title */
const char *ns_name(void);
long ns_kbps(void);
const char *ns_title(int *changed);
const char *ns_picture(int *changed);	/* StreamUrl: a picture's address, or "" */
const char *ns_title_peek(void);	/* the title now, its change left for ns_title */
const char *ns_url(void);	/* the station's URL, after any redirect */

/* the URL is the library's own server's (Settings: Library): asked
   directly, the Gateway chosen or not */
int ns_lib_server(const char *url);

#endif
