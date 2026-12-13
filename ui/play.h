/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * play.h - a file played: WAV and AIFF converted, MP3 decoded on the DSP,
 * into the sound ring (atari/snd.c) by the tick (atari/feed.c), from a
 * queue the GEM loop's steps read the file into.
 */
#ifndef PLAY_H
#define PLAY_H

enum { PS_IDLE, PS_PLAYING };

/* the file opened and the sound made ready, nothing played yet: 0 and
   why in err if it can't be played */
int play_open(const char *path, char *err, int n);
void play_start(void);
/* the file open again from ms on (its first whole MP3 frame there), playing
   on if it played: 0 and why in err if it can't be */
int play_seek(long ms, char *err, int n);
void play_open_at(long ms);	/* the next file's play_open from there (0: its start) */
/* Pause: the sound stopped where it is and the DSP given back (the DSP
   rule); play_resume takes it up there (an MP3 at the frame that played).
   play_paused: 1 between the two */
void play_pause(void);
int play_resume(char *err, int n);
int play_paused(void);
extern int play_note_new;	/* (main: what plays changed by itself; the bar and info line to draw again) */
void play_stop(void);		/* and the file closed, the DSP given back */
/* work for the GEM loop, at most about ms milliseconds (the file read
   into the queue; the sound itself is fed by the tick): 1 when something
   shown changed (the time, the state) */
int play_step(int ms);
/* (main: the turn had a message, a key or a click, or took 30 ms: a VGZ's
   unpacking waits for a quiet turn, unless the music needs it) */
extern int play_busy_turn;
extern int play_tags_late;	/* the file's tags came late (a big VGZ's): its row again */
const char *play_path(void);	/* the file playing (its path) */
int play_wait_ms(void);		/* the GEM loop's timer until the next step */
int play_state(void);
int play_is_open(void);
int play_net_low(void);		/* a station's queue under 2 s: read it whatever the turn drew */
int play_is_net(void);		/* a station or stream plays or is paused (phase 7) */
int play_is_live(void);		/* a station: no length, nothing to go to (a library's song or an episode isn't) */
const char *play_net_title(void);	/* its song now, "" before the first */
const char *play_net_picture(int *changed);	/* its picture's address (StreamUrl), "" none */
void play_feed(void);
void play_net_by_bytes(void);	/* (a library's song sent as its file: seeks by Range at once) */
/* gapless (phase 8a): play_wants_next is 1 once, as this file's last bytes
   go into the queue; play_chain(path) has the next follow on (1) when its
   sound is the same; play_chained is 1 once, when it is heard */
int play_wants_next(void);
int play_chain(const char *path);
int play_chained(void);		/* a station's queue topped up (sart.c's waits) */
/* n bytes of the open file from at (the album art), its place for the
   queue kept: how many, or -1 */
long play_read_at(long at, void *buf, long n);		/* opened and not stopped: Play goes on from where it is */

extern char play_name[64];	/* the file's name */
#include "tags.h"
extern TAGS play_tags;		/* what it says it is: title, artist, album, album art */
extern char play_info[80];	/* "MP3  128 kbit/s  44.1 kHz  stereo" */
extern int play_nosig;		/* play_out says the FDI's input has no signal */
extern char play_out[80];	/* "FDI  44.1 kHz" */
extern long play_kbps, play_hz;	/* the file's bit rate (a VBR file's average), its rate */
extern const char *play_via;	/* "FDI", "DSP" or "DMA": where it plays */
long play_ms(void);		/* how far it has played */
/* the Load window's: the processor's share of the time the sound takes
   (the tick, GEM's turns for it), the DSP's (-1: not measured; 0: not in
   use) and what runs there, the music ready ahead and the most it holds
   (-1: none kept), each over the time since the last call (once a
   second); all -1 when nothing plays. play_load_watch(1) as the window
   opens (GEM's turns timed only then) */
typedef struct {
	int cpu, dsp;
	const char *dsp_what;
	int voices, of;		/* the synth on the DSP: voices at most now, of its start's */
	long lead_ms, lead_most;
} PLAYLOAD;
void play_load(PLAYLOAD *l);
void play_load_watch(int on);
long play_tick_share(void);		/* the tick's share of the 68030, % (the log) */
const char *play_keep_up(void);	/* the first underrun and the least lead, for the log */
const char *play_stream_note(void);	/* the tick's longest gap, the stream's first troubles, for the log */
const char *play_disk_note(void);	/* how fast the file was read, the queue's least lead, for the log */
void play_log_stop(void);	/* "stopped at" and how it kept up, into the log, if it plays */
long play_len_ms(void);
/* the stream just opened is a library's song of ms (0 not known): its end
   is the song's end, not a lost connection */
/* the stream just opened is a library's song of ms (0 not known), from at
   ms in it; url gives its address from another place (0: none, it can't be
   gone into) */
void play_net_song(long ms, long at, int (*url)(long at_ms, char *u, int n, char *err, int en));
int play_net_seekable(void);	/* a library's song plays or is paused that can be gone into */
/* the volume: 0 silent to VOL_MAX (0 dB), on what plays now and what plays
   next. Logarithmic (Erez, 17 Nov 2026: 24 steps, fine at the top): 1.5 dB
   steps to 18 dB down, 3 dB to 39, 6 dB to 60 dB down at 1, then off */
#define VOL_MAX 24
int play_vol_att(int v);	/* the bar's v as 1.5 dB steps down (0 to 40) */
void play_set_volume(int v);
/* ReplayGain's mode (Settings) or Shuffle changed: the gain again, gliding */
void play_rgain_changed(void);
/* the turn's end: the sound system given back while nothing plays */
void play_idle_give(void);
void play_give_soon(void);	/* (Pause, Stop: play_idle_give gives the sound system back at the next turn) */
int play_volume(void);		/* how long it is (an MP3's: from its Xing or VBRI frame, else its first frame's bit rate) */

#endif
