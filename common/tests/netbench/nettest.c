/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * NETTEST.TOS: how fast a NetUSBee (or an EtherNEC: an RTL8019AS on the
 * cartridge port) can move data, with no STinG and no MiNTnet: a network
 * stack of its own, just enough for the test (ARP, IPv4, ICMP echo, UDP),
 * talking to netbench.py on the Pi (UDP port 8799). Boot without STinG
 * (or anything else that drives the card), then run it from the desktop.
 *
 * The card: its chip's registers read at $FA0000 + reg * 512, and written
 * by a read at $FB0000 + reg * 512 + value * 2 (the cartridge port can't
 * be written: the byte goes on the address lines). Eight bits a transfer,
 * the chip's 8 KB of buffer (NE1000's layout): two transmit buffers of 1.5
 * KB and a receive ring of 5 KB. No interrupt reaches the cartridge port:
 * the chip is polled.
 *
 * What it measures, each on the 200 Hz clock, and writes to the screen and
 * to NETTEST.LOG in its folder:
 *   1 the card alone: its buffer written and read through the port (the
 *     bytes checked), by a loop in C and by the unrolled assembly the test
 *     uses: the ceiling of the port itself, no network;
 *   2 ARP and 50 pings to the Pi (the Pi's own kernel answers);
 *   3 the Falcon sending 4 s of UDP to the Pi: 1472 bytes a datagram with
 *     no UDP checksum, the same with it, and 512 bytes: what the Falcon put
 *     out and what the Pi counted;
 *   4 the Pi sending 3 s at each of a row of rates: what arrived, what was
 *     lost, how often the card's ring was full: the fastest rate with no
 *     loss is what the Falcon can take;
 *   5 echo: a datagram there and back, as fast as they go.
 *
 * Addresses: NETTEST.INF in its folder (FALCON=, PI=), asked for at the
 * start with what it holds as the default. The host build (make host,
 * -DHOST) runs the same code against a model of the chip (model.c) for
 * make test.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef HOST
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#include "model.h"
#define RD(r)		model_rd(r)
#define WR(r, v)	model_wr((r), (u8)(v))
#define ne_in(d, n)	model_in((d), (n))
#define ne_out(s, n)	model_out((s), (n))
#define ne_in_c(d, n)	model_in((d), (n))
#define ne_out_c(s, n)	model_out((s), (n))
static u32 hz(void) { return model_hz(); }
static void out(const char *s) { fputs(s, stdout); fflush(stdout); }
static void cache_off(void) {}
static void cache_back(void) {}
static char inf_path[] = "build/NETTEST.INF";
static char log_path[] = "build/NETTEST.LOG";
#else
#include "tos.h"
#pragma GCC diagnostic ignored "-Warray-bounds"	/* (the 200 Hz counter's fixed address) */
long nf_on = 0;
#define RD(r)		(*(volatile u8 *)(0xFA0000L + ((long)(r) << 9)))
#define WR(r, v)	((void)*(volatile u8 *)(0xFB0000L + ((long)(r) << 9) + ((long)(u8)(v) << 1)))
void ne_in(u8 *dst, long n);		/* netcopy.S: n bytes from the data port */
void ne_out(const u8 *src, long n);	/* netcopy.S: n bytes to the data port */
#define HZ200 (*(volatile u32 *)0x4baL)
static u32 hz(void) { return HZ200; }
static void out(const char *s) { Cconws(s); }
#define Super(s) trap1_wl(0x20, (long)(s))

/* the C loops, for the comparison with the assembly */
static void ne_in_c(u8 *d, long n)
{
	volatile u8 *p = (volatile u8 *)(0xFA0000L + (0x10L << 9));
	while (n--)
		*d++ = *p;
}

static void ne_out_c(const u8 *s, long n)
{
	volatile u8 *p = (volatile u8 *)(0xFB0000L + (0x10L << 9));
	while (n--)
		(void)p[(long)*s++ << 1];
}

/* a 68030's data cache off while the card is read (a byte read from the
   same address twice must reach the card twice), and back after */
static long cacr_was = -1;
static long cpu;
static void cache_off(void)
{
	cpu = get_cookie(0x5F435055L) / 10;	/* '_CPU': 0, 1, 2, 3, 4, 6 */
	if (cpu == 3) {
		long c;
		__asm__ volatile(".long 0x4e7a0002\n\tmove.l %%d0,%0" : "=d"(c) : : "d0");	/* movec cacr,d0 */
		cacr_was = c;
		c = (c & ~0x100L) | 0x800L;		/* data cache off, cleared */
		__asm__ volatile("move.l %0,%%d0\n\t.long 0x4e7b0002" : : "d"(c) : "d0");	/* movec d0,cacr */
	}
}

static void cache_back(void)
{
	if (cacr_was >= 0) {
		long c = cacr_was | 0x800L;
		__asm__ volatile("move.l %0,%%d0\n\t.long 0x4e7b0002" : : "d"(c) : "d0");
	}
}
static char inf_path[] = "NETTEST.INF";
static char log_path[] = "NETTEST.LOG";
#endif

/* ---- the log: everything said, written at the end of each part */
static char logbuf[16384];
static int loglen, logfile_made;
static char line[260];

static void say(const char *s)
{
	int n = (int)strlen(s);
	out(s);
	if (loglen + n < (int)sizeof(logbuf)) {
		memcpy(logbuf + loglen, s, (size_t)n);
		loglen += n;
	}
}

static void log_flush(void)
{
#ifdef HOST
	FILE *f = fopen(log_path, logfile_made ? "ab" : "wb");
	if (f) {
		fwrite(logbuf, 1, (size_t)loglen, f);
		fclose(f);
	}
#else
	long h = logfile_made ? Fopen(log_path, 1) : Fcreate(log_path, 0);
	if (h >= 0) {
		if (logfile_made)
			trap1_wlww(0x42, 0, (short)h, 2);	/* Fseek to the end */
		Fwrite((short)h, loglen, logbuf);
		Fclose((short)h);
	}
#endif
	logfile_made = 1;
	loglen = 0;
}

/* KB a second from bytes in ticks of the 200 Hz clock, as "123.4" */
static void kbs(char *b, int n, u32 bytes, u32 ticks)
{
	u32 tenths;
	if (!ticks)
		ticks = 1;
	tenths = (bytes / 64) * 2000 / 16 / ticks;	/* bytes / 1024 * 200 / ticks, in tenths */
	snprintf(b, (size_t)n, "%lu.%lu", (unsigned long)(tenths / 10), (unsigned long)(tenths % 10));
}

/* ---- the chip (DP8390's registers, page 0 unless said) */
#define CR	0x00
#define PSTART	0x01
#define PSTOP	0x02
#define BNRY	0x03
#define TPSR	0x04
#define TBCR0	0x05
#define TBCR1	0x06
#define ISR	0x07
#define RSAR0	0x08
#define RSAR1	0x09
#define RBCR0	0x0a
#define RBCR1	0x0b
#define RCR	0x0c
#define TCR	0x0d
#define DCR	0x0e
#define IMR	0x0f
#define DATA	0x10
#define RESET	0x1f
#define P1_CURR	0x07

#define TX0	0x40		/* two transmit buffers of 6 pages */
#define TX1	0x46
#define RXSTART	0x4c		/* the receive ring: 20 pages */
#define RXSTOP	0x60

static u8 my_mac[6], pi_mac[6], bcast[6] = { 255, 255, 255, 255, 255, 255 };
static u8 my_ip[4], pi_ip[4];
static int have_pi_mac;
static u32 overruns, bad_frames;

static int wait_isr(u8 bit, u32 ticks)
{
	u32 t0 = hz();
	while (!(RD(ISR) & bit))
		if (hz() - t0 > ticks)
			return 0;
	return 1;
}

static void rd_mem(u16 addr, u8 *dst, u16 n)
{
	WR(RBCR0, n & 0xff);
	WR(RBCR1, n >> 8);
	WR(RSAR0, addr & 0xff);
	WR(RSAR1, addr >> 8);
	WR(CR, 0x0a);			/* remote read, page 0, started */
	ne_in(dst, n);
	WR(ISR, 0x40);
}

static void wr_mem(u16 addr, const u8 *src, u16 n)
{
	WR(ISR, 0x40);
	WR(RBCR0, n & 0xff);
	WR(RBCR1, n >> 8);
	WR(RSAR0, addr & 0xff);
	WR(RSAR1, addr >> 8);
	WR(CR, 0x12);			/* remote write */
	ne_out(src, n);
	wait_isr(0x40, 2);
	WR(ISR, 0x40);
}

static int nic_find(char *what, int n)
{
	u8 v = RD(RESET);
	u8 prom[32];
	int i, ff = 1;
	WR(RESET, v);
	if (!wait_isr(0x80, 20)) {
		snprintf(what, (size_t)n, "no NetUSBee or EtherNEC answers on the cartridge port");
		return 0;
	}
	WR(ISR, 0xff);
	WR(CR, 0x21);			/* stopped, page 0, no DMA */
	WR(DCR, 0x48);			/* bytes, FIFO 8 */
	WR(RBCR0, 0);
	WR(RBCR1, 0);
	WR(RCR, 0x20);			/* monitor */
	WR(TCR, 0x02);			/* internal loopback */
	WR(IMR, 0);
	WR(CR, 0x22);
	rd_mem(0, prom, 32);
	for (i = 0; i < 6; i++) {
		my_mac[i] = prom[i * 2];
		ff &= my_mac[i] == 0xff;
	}
	if (ff) {
		snprintf(what, (size_t)n, "the chip's address reads FF:FF:FF:FF:FF:FF");
		return 0;
	}
	WR(CR, 0x21);
	snprintf(what, (size_t)n, "%s, address %02X:%02X:%02X:%02X:%02X:%02X",
		 RD(0x0a) == 0x50 && RD(0x0b) == 0x70 ? "RTL8019AS" : "an NE2000-type chip",
		 my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);
	return 1;
}

static void nic_start(void)
{
	int i;
	WR(CR, 0x21);
	WR(DCR, 0x48);
	WR(RBCR0, 0);
	WR(RBCR1, 0);
	WR(RCR, 0x20);
	WR(TCR, 0x02);
	WR(TPSR, TX0);
	WR(PSTART, RXSTART);
	WR(PSTOP, RXSTOP);
	WR(BNRY, RXSTART);
	WR(ISR, 0xff);
	WR(IMR, 0);
	WR(CR, 0x61);			/* page 1 */
	for (i = 0; i < 6; i++)
		WR(1 + i, my_mac[i]);
	for (i = 0; i < 8; i++)
		WR(8 + i, 0);
	WR(P1_CURR, RXSTART + 1);
	WR(CR, 0x22);			/* page 0, started */
	WR(ISR, 0xff);
	WR(TCR, 0x00);
	WR(RCR, 0x04);			/* ours and broadcasts */
}

/* the ring full: stopped, emptied, started again (the frames in it lost) */
static void nic_overrun(void)
{
	u32 t0 = hz();
	overruns++;
	WR(CR, 0x21);
	while (hz() - t0 < 2)
		;
	WR(RBCR0, 0);
	WR(RBCR1, 0);
	WR(TCR, 0x02);
	WR(BNRY, RXSTART);
	WR(CR, 0x61);
	WR(P1_CURR, RXSTART + 1);
	WR(CR, 0x22);
	WR(ISR, 0x10);
	WR(TCR, 0x00);
}

/* ---- sending: two buffers, one filled while the other goes */
static int tx_next;
static u32 tx_frames;

static void nic_send(const u8 *f, int n)
{
	u8 page = tx_next ? TX1 : TX0;
	u32 t0;
	if (n < 60)
		n = 60;
	wr_mem((u16)(page << 8), f, (u16)n);
	t0 = hz();
	while (RD(CR) & 0x04)		/* the one before still going */
		if (hz() - t0 > 4)
			break;
	WR(ISR, 0x0a);
	WR(TPSR, page);
	WR(TBCR0, n & 0xff);
	WR(TBCR1, n >> 8);
	WR(CR, 0x26);			/* transmit */
	tx_next ^= 1;
	tx_frames++;
}

/* ---- receiving: the next frame from the ring, its length; 0 if none */
static u8 rx[1600];

static int nic_recv(void)
{
	u8 hdr[4], next, cur;
	u16 len, addr, first;
	if (RD(ISR) & 0x10) {
		nic_overrun();
		return 0;
	}
	WR(CR, 0x62);
	cur = RD(P1_CURR);
	WR(CR, 0x22);
	next = RD(BNRY) + 1;
	if (next >= RXSTOP)
		next = RXSTART;
	if (next == cur)
		return 0;
	rd_mem((u16)(next << 8), hdr, 4);
	len = (u16)(hdr[2] | hdr[3] << 8);
	if (hdr[1] < RXSTART || hdr[1] >= RXSTOP || len < 64 || len > 1522) {
		bad_frames++;
		nic_overrun();		/* (the ring can't be trusted: emptied) */
		overruns--;
		return 0;
	}
	len -= 4;
	addr = (u16)((next << 8) + 4);
	first = len;
	if (addr + len > (RXSTOP << 8))
		first = (u16)((RXSTOP << 8) - addr);
	rd_mem(addr, rx, first);
	if (first < len)
		rd_mem((u16)(RXSTART << 8), rx + first, (u16)(len - first));
	next = hdr[1] == RXSTART ? RXSTOP - 1 : hdr[1] - 1;
	WR(BNRY, next);
	return len;
}

/* ---- IP */
static u16 csum(const u8 *p, int n, u32 sum)
{
	while (n > 1) {
		sum += (u32)(p[0] << 8 | p[1]);
		p += 2;
		n -= 2;
	}
	if (n)
		sum += (u32)(p[0] << 8);
	while (sum >> 16)
		sum = (sum & 0xffff) + (sum >> 16);
	return (u16)~sum;
}

static void put16(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static u16 get16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u32 get32(const u8 *p) { return (u32)get16(p) << 16 | get16(p + 2); }

static u8 tx[1600];
static u16 ip_id;

/* an Ethernet and IP header to the Pi (proto 1 or 17) for n bytes after it */
static void ip_head(u8 *f, int proto, int n)
{
	memcpy(f, pi_mac, 6);
	memcpy(f + 6, my_mac, 6);
	f[12] = 0x08;
	f[13] = 0x00;
	f[14] = 0x45;
	f[15] = 0;
	put16(f + 16, (u16)(20 + n));
	put16(f + 18, ip_id++);
	put16(f + 20, 0x4000);		/* don't fragment */
	f[22] = 64;
	f[23] = (u8)proto;
	put16(f + 24, 0);
	memcpy(f + 26, my_ip, 4);
	memcpy(f + 30, pi_ip, 4);
	put16(f + 24, csum(f + 14, 20, 0));
}

#define PORT 8799

static void udp_send(const u8 *data, int n, int with_csum)
{
	u8 *u = tx + 34;
	ip_head(tx, 17, 8 + n);
	put16(u, PORT);
	put16(u + 2, PORT);
	put16(u + 4, (u16)(8 + n));
	put16(u + 6, 0);
	if (data != u + 8)
		memcpy(u + 8, data, (size_t)n);
	if (with_csum) {
		u32 s = (u32)get16(my_ip) + get16(my_ip + 2) + get16(pi_ip) + get16(pi_ip + 2) + 17 + 8 + n;
		u16 c = csum(u, 8 + n, s);
		put16(u + 6, c ? c : 0xffff);
	}
	nic_send(tx, 42 + n);
}

static void udp_say(const char *s)
{
	udp_send((const u8 *)s, (int)strlen(s), 0);
}

static void arp_send(int op, const u8 *to_mac, const u8 *to_ip)
{
	u8 f[60];
	memset(f, 0, sizeof(f));
	memcpy(f, op == 1 ? bcast : to_mac, 6);
	memcpy(f + 6, my_mac, 6);
	f[12] = 0x08;
	f[13] = 0x06;
	put16(f + 14, 1);
	put16(f + 16, 0x0800);
	f[18] = 6;
	f[19] = 4;
	put16(f + 20, (u16)op);
	memcpy(f + 22, my_mac, 6);
	memcpy(f + 28, my_ip, 4);
	if (op == 2)
		memcpy(f + 32, to_mac, 6);
	memcpy(f + 38, to_ip, 4);
	nic_send(f, 60);
}

/* what came in, for the test in hand */
static u8 *udp_data;
static int udp_len;
static int ping_back;
static u16 ping_seq_back;

/* one frame handled, if any: 1 for a UDP datagram from the Pi's port
   (udp_data, udp_len), 2 for anything else, 0 for none */
static int poll_net(void)
{
	int n = nic_recv(), hl;
	u8 *ip;
	if (!n)
		return 0;
	if (rx[12] == 0x08 && rx[13] == 0x06 && n >= 42) {		/* ARP */
		u16 op = get16(rx + 20);
		if (op == 1 && !memcmp(rx + 38, my_ip, 4))
			arp_send(2, rx + 22, rx + 28);
		if (op == 2 && !memcmp(rx + 28, pi_ip, 4)) {
			memcpy(pi_mac, rx + 22, 6);
			have_pi_mac = 1;
		}
		return 2;
	}
	if (rx[12] != 0x08 || rx[13] != 0x00 || n < 34)
		return 2;
	ip = rx + 14;
	hl = (ip[0] & 15) * 4;
	if ((ip[0] >> 4) != 4 || memcmp(ip + 16, my_ip, 4) || hl < 20)
		return 2;
	if (ip[9] == 1) {					/* ICMP */
		u8 *ic = ip + hl;
		int il = get16(ip + 2) - hl;
		if (ic[0] == 0) {
			ping_back = 1;
			ping_seq_back = get16(ic + 6);
		} else if (ic[0] == 8 && il <= 1400) {		/* a ping from the Pi: answered */
			memcpy(tx + 34, ic, (size_t)il);
			tx[34] = 0;
			put16(tx + 36, 0);
			put16(tx + 36, csum(tx + 34, il, 0));
			memcpy(pi_mac, rx + 6, 6);
			ip_head(tx, 1, il);
			memcpy(tx + 30, ip + 12, 4);
			put16(tx + 24, 0);
			put16(tx + 24, csum(tx + 14, 20, 0));
			nic_send(tx, 34 + il);
		}
		return 2;
	}
	if (ip[9] == 17 && !memcmp(ip + 12, pi_ip, 4)) {
		u8 *u = ip + hl;
		if (get16(u) != PORT)
			return 2;
		udp_data = u + 8;
		udp_len = get16(u + 4) - 8;
		if (udp_len < 0 || udp_len > n - 14 - hl - 8)
			return 2;
		return 1;
	}
	return 2;
}

/* a text answer from the Pi beginning with want, within ticks (the
   datagrams in between dropped); 1 if it came, in line */
static char answer[200];

static int wait_answer(const char *want, u32 ticks)
{
	u32 t0 = hz();
	size_t wl = strlen(want);
	while (hz() - t0 < ticks) {
		if (poll_net() == 1 && udp_len >= (int)wl && !memcmp(udp_data, want, wl)) {
			int n = udp_len < (int)sizeof(answer) - 1 ? udp_len : (int)sizeof(answer) - 1;
			memcpy(answer, udp_data, (size_t)n);
			answer[n] = 0;
			return 1;
		}
	}
	return 0;
}

/* a command to the Pi, again until it answers (5 times, 0.5 s each) */
static int ask(const char *cmd, const char *want)
{
	int i;
	for (i = 0; i < 5; i++) {
		udp_say(cmd);
		if (wait_answer(want, 100))
			return 1;
	}
	return 0;
}

/* the numbers in s after its first word, into v (n at most): how many */
static int nums(const char *s, unsigned long *v, int n)
{
	int k = 0;
	while (*s && *s != ' ')
		s++;
	while (*s && k < n) {
		char *e;
		while (*s == ' ')
			s++;
		v[k] = (unsigned long)strtol(s, &e, 10);
		if (e == s)
			break;
		k++;
		s = e;
	}
	return k;
}

/* an address's characters after key in b, into v (16) */
static void inf_val(const char *b, const char *key, char *v)
{
	const char *p = strstr(b, key);
	int n = 0;
	if (!p)
		return;
	p += strlen(key);
	while (n < 15 && ((*p >= '0' && *p <= '9') || *p == '.'))
		v[n++] = *p++;
	v[n] = 0;
}

/* ---- the parts */
static u8 buf[6144], chk[6144];

static void part_card(void)
{
	static const char *how[2] = { "C loop", "assembly" };
	int k;
	u32 i, t0, t, bytes;
	char a[16];
	say("\r\n1. The card alone (its 6 KB buffer through the cartridge port)\r\n");
	for (i = 0; i < sizeof(buf); i++)
		buf[i] = (u8)(i * 7 + (i >> 8));
	WR(CR, 0x21);
	WR(TCR, 0x02);
	for (k = 0; k < 2; k++) {
		/* writes */
		bytes = 0;
		t0 = hz();
		do {
			WR(ISR, 0x40);
			WR(RBCR0, 0);
			WR(RBCR1, sizeof(buf) >> 8);
			WR(RSAR0, 0);
			WR(RSAR1, TX0);
			WR(CR, 0x12);
			if (k)
				ne_out(buf, sizeof(buf));
			else
				ne_out_c(buf, sizeof(buf));
			wait_isr(0x40, 2);
			bytes += sizeof(buf);
		} while ((t = hz() - t0) < 400);
		kbs(a, sizeof(a), bytes, t);
		snprintf(line, sizeof(line), "   write, %-8s %8s KB/s\r\n", how[k], a);
		say(line);
		/* reads */
		bytes = 0;
		t0 = hz();
		do {
			WR(RBCR0, 0);
			WR(RBCR1, sizeof(chk) >> 8);
			WR(RSAR0, 0);
			WR(RSAR1, TX0);
			WR(CR, 0x0a);
			if (k)
				ne_in(chk, sizeof(chk));
			else
				ne_in_c(chk, sizeof(chk));
			WR(ISR, 0x40);
			bytes += sizeof(chk);
		} while ((t = hz() - t0) < 400);
		kbs(a, sizeof(a), bytes, t);
		snprintf(line, sizeof(line), "   read,  %-8s %8s KB/s, %s\r\n", how[k], a,
			 memcmp(buf, chk, sizeof(buf)) ? "the bytes read back DIFFER" : "the bytes read back the same");
		say(line);
	}
}

static int part_arp_ping(void)
{
	u32 t0, t, n = 0, lost = 0, i;
	u8 f[42 + 64];
	say("\r\n2. ARP and ping\r\n");
	for (i = 0; i < 10 && !have_pi_mac; i++) {
		arp_send(1, bcast, pi_ip);
		t0 = hz();
		while (!have_pi_mac && hz() - t0 < 50)
			poll_net();
	}
	if (!have_pi_mac) {
		say("   the Pi doesn't answer ARP: check the addresses and the cable\r\n");
		return 0;
	}
	snprintf(line, sizeof(line), "   the Pi is %02X:%02X:%02X:%02X:%02X:%02X\r\n", pi_mac[0], pi_mac[1], pi_mac[2],
		 pi_mac[3], pi_mac[4], pi_mac[5]);
	say(line);
	t0 = hz();
	for (i = 0; i < 50; i++) {
		u8 *ic = f + 34;
		u32 tp = hz();
		ip_head(f, 1, 8 + 56);
		memset(ic, 0, 64);
		ic[0] = 8;
		put16(ic + 4, 0xae7a);
		put16(ic + 6, (u16)i);
		put16(ic + 2, csum(ic, 64, 0));
		ping_back = 0;
		nic_send(f, 34 + 64);
		while (!(ping_back && ping_seq_back == i) && hz() - tp < 100)
			poll_net();
		if (ping_back && ping_seq_back == i)
			n++;
		else
			lost++;
	}
	t = hz() - t0;
	snprintf(line, sizeof(line), "   50 pings: %lu answered, %lu lost, %lu.%lu ms a round trip on average\r\n",
		 (unsigned long)n, (unsigned long)lost, (unsigned long)(t / 10),
		 (unsigned long)(t % 10));
	say(line);
	return 1;
}

static void part_send(void)
{
	static const struct { int size, cs; const char *what; } c[3] = {
		{ 1472, 0, "1472 bytes, no UDP checksum" },
		{ 1472, 1, "1472 bytes, UDP checksum   " },
		{ 512, 0, "512 bytes, no UDP checksum " },
	};
	int k;
	say("\r\n3. The Falcon sends, the Pi counts (4 s each)\r\n");
	for (k = 0; k < 3; k++) {
		u32 seq = 0, t0, t, sent = 0;
		u8 *d = tx + 42;
		char a[16], b[16];
		if (!ask("SINK", "SINKING")) {
			say("   the Pi's netbench.py doesn't answer (is it running?)\r\n");
			return;
		}
		memset(d, 0x5a, (size_t)c[k].size);
		d[0] = 'D';
		t0 = hz();
		do {
			d[1] = (u8)(seq >> 24);
			d[2] = (u8)(seq >> 16);
			d[3] = (u8)(seq >> 8);
			d[4] = (u8)seq;
			seq++;
			udp_send(d, c[k].size, c[k].cs);
			sent += (u32)c[k].size;
			if (RD(ISR) & 0x01)		/* (an ARP from the Pi answered on the way) */
				poll_net();
		} while ((t = hz() - t0) < 800);
		kbs(a, sizeof(a), sent, t);
		if (ask("SINKEND", "SINKSTAT")) {
			unsigned long v[3] = { 0, 0, 1 }, pb, pn, pms;
			nums(answer, v, 3);
			pb = v[0];
			pn = v[1];
			pms = v[2];
			kbs(b, sizeof(b), (u32)pb, (u32)(pms / 5 ? pms / 5 : 1));
			snprintf(line, sizeof(line), "   %s: sent %s KB/s (%lu datagrams); the Pi got %lu (%lu lost), %s KB/s\r\n",
				 c[k].what, a, (unsigned long)seq, pn, (unsigned long)seq - pn, b);
		} else
			snprintf(line, sizeof(line), "   %s: sent %s KB/s; no count from the Pi\r\n", c[k].what, a);
		say(line);
		log_flush();
	}
}

static u32 best_rx;

static void part_receive(void)
{
	static const int rates[] = { 50, 100, 150, 200, 300, 400, 500, 600, 800, 1000, 1200 };
	unsigned k;
	int bad = 0;
	say("\r\n4. The Pi sends, the Falcon counts (3 s at each rate, 1472 bytes)\r\n");
	for (k = 0; k < sizeof(rates) / sizeof(rates[0]) && bad < 2; k++) {
		char cmd[60], a[16];
		u32 got = 0, n = 0, t0 = 0, t1 = 0, ov0 = overruns, last = 0, gaps = 0, first = 1;
		unsigned long sent = 0, sms = 0;
		(void)sms;
		int r;
		snprintf(cmd, sizeof(cmd), "SOURCE %d 3000 1472", rates[k]);
		if (!ask(cmd, "SOURCING")) {
			say("   the Pi's netbench.py doesn't answer\r\n");
			return;
		}
		t0 = hz();
		for (;;) {
			r = poll_net();
			if (r == 1 && udp_len > 5 && udp_data[0] == 'D') {
				u32 s = get32(udp_data + 1);
				if (first) {
					t0 = hz();
					first = 0;
				} else if (s != last + 1)
					gaps += s - last - 1;
				last = s;
				got += (u32)udp_len;
				n++;
				t1 = hz();
			} else if (r == 1 && udp_len >= 9 && !memcmp(udp_data, "SOURCEEND", 9)) {
				memcpy(answer, udp_data, (size_t)(udp_len < 199 ? udp_len : 199));
				answer[udp_len < 199 ? udp_len : 199] = 0;
				{
					unsigned long v[2] = { 0, 0 };
					nums(answer, v, 2);
					sent = v[0];
					sms = v[1];
				}
				break;
			}
			if (hz() - t0 > 1400)
				break;
		}
		kbs(a, sizeof(a), got, t1 > t0 ? t1 - t0 : 1);
		{
			u32 lost = sent > n ? (u32)sent - n : 0;
			u32 pct = sent ? lost * 1000 / (u32)sent : 0;
			snprintf(line, sizeof(line), "   %4d KB/s asked: %s KB/s arrived, %lu of %lu lost (%lu.%lu%%), the ring full %lu times\r\n",
				 rates[k], a, (unsigned long)lost, sent, (unsigned long)(pct / 10), (unsigned long)(pct % 10),
				 (unsigned long)(overruns - ov0));
			say(line);
			if (sent && lost == 0) {
				u32 r = got / 1024 * 200 / (t1 > t0 ? t1 - t0 : 1);
				if (r > best_rx)
					best_rx = r;
			}
			if (pct > 200)
				bad++;
		}
		(void)gaps;
		log_flush();
	}
}

static void part_echo(void)
{
	u32 t0, t, n = 0, lost = 0, seq = 0;
	u8 *d = tx + 42;
	char a[16];
	say("\r\n5. Echo: 1472 bytes there and back (3 s)\r\n");
	if (!ask("ECHO", "ECHOING")) {
		say("   the Pi's netbench.py doesn't answer\r\n");
		return;
	}
	memset(d, 0x33, 1472);
	t0 = hz();
	do {
		u32 tp;
		int ok = 0;
		d[0] = 'E';
		d[1] = (u8)(seq >> 24);
		d[2] = (u8)(seq >> 16);
		d[3] = (u8)(seq >> 8);
		d[4] = (u8)seq;
		udp_send(d, 1472, 0);
		tp = hz();
		while (hz() - tp < 40) {
			if (poll_net() == 1 && udp_len == 1472 && udp_data[0] == 'E' && get32(udp_data + 1) == seq) {
				ok = 1;
				break;
			}
		}
		if (ok)
			n++;
		else
			lost++;
		seq++;
	} while ((t = hz() - t0) < 600);
	ask("ECHOEND", "ECHOSTOP");
	kbs(a, sizeof(a), n * 1472, t);
	snprintf(line, sizeof(line), "   %lu round trips (%lu lost), %lu a second: %s KB/s each way\r\n", (unsigned long)n,
		 (unsigned long)lost, (unsigned long)(n * 200 / (t ? t : 1)), a);
	say(line);
}

/* ---- addresses */
static int parse_ip(const char *s, u8 *ip)
{
	unsigned long v[4];
	char *e;
	int i;
	for (i = 0; i < 4; i++) {
		v[i] = strtol(s, &e, 10);
		if (e == s || v[i] > 255 || (i < 3 && *e != '.'))
			return 0;
		s = e + 1;
	}
	for (i = 0; i < 4; i++)
		ip[i] = (u8)v[i];
	return 1;
}

static void inf_read(char *fal, char *pi)
{
	char b[200];
	long n;
#ifdef HOST
	FILE *f = fopen(inf_path, "rb");
	n = f ? (long)fread(b, 1, sizeof(b) - 1, f) : -1;
	if (f)
		fclose(f);
#else
	long h = Fopen(inf_path, 0);
	n = h >= 0 ? Fread((short)h, sizeof(b) - 1, b) : -1;
	if (h >= 0)
		Fclose((short)h);
#endif
	if (n <= 0)
		return;
	b[n] = 0;
	inf_val(b, "FALCON=", fal);
	inf_val(b, "PI=", pi);
}

static void inf_write(const char *fal, const char *pi)
{
	char b[100];
	int n = snprintf(b, sizeof(b), "FALCON=%s\r\nPI=%s\r\n", fal, pi);
#ifdef HOST
	FILE *f = fopen(inf_path, "wb");
	if (f) {
		fwrite(b, 1, (size_t)n, f);
		fclose(f);
	}
#else
	long h = Fcreate(inf_path, 0);
	if (h >= 0) {
		Fwrite((short)h, n, b);
		Fclose((short)h);
	}
#endif
}

#ifndef HOST
/* a line typed, the default shown and kept on Return */
static void ask_line(const char *prompt, char *v, int max)
{
	int n = (int)strlen(v);
	out(prompt);
	out(v);
	for (;;) {
		long k = Bconin(2);
		int c = (int)(k & 0xff);
		if (c == '\r')
			break;
		if (c == 8 && n > 0) {
			v[--n] = 0;
			out("\b \b");
		} else if (((c >= '0' && c <= '9') || c == '.') && n < max - 1) {
			char s[2] = { (char)c, 0 };
			v[n++] = (char)c;
			v[n] = 0;
			out(s);
		}
	}
	out("\r\n");
}
#endif

int main(int argc, char **argv)
{
	char fal[16] = "", pi[16] = "", what[100];
#ifndef HOST
	long ssp;
	(void)argc;
	(void)argv;
	if (get_cookie(0x5354694BL)) {		/* 'STiK': STinG is there */
		out("NETTEST: STinG is loaded and drives the card. Boot without it, then run NETTEST again.\r\n");
		out("Press a key.\r\n");
		Bconin(2);
		return 1;
	}
#endif
	say("NETTEST 1: the NetUSBee without STinG\r\n");
	inf_read(fal, pi);
#ifdef HOST
	if (argc > 2) {
		strncpy(fal, argv[1], 15);
		strncpy(pi, argv[2], 15);
	}
#else
	for (;;) {
		ask_line("This Falcon's address: ", fal, 16);
		ask_line("The Pi's address:      ", pi, 16);
		if (parse_ip(fal, my_ip) && parse_ip(pi, pi_ip))
			break;
		out("Not an address such as 192.168.1.20: again.\r\n");
	}
	ssp = Super(0);
#endif
	if (!parse_ip(fal, my_ip) || !parse_ip(pi, pi_ip)) {
		say("no addresses\r\n");
		return 1;
	}
	inf_write(fal, pi);
	cache_off();
	if (!nic_find(what, sizeof(what))) {
		snprintf(line, sizeof(line), "The card: %s.\r\n", what);
		say(line);
	} else {
		snprintf(line, sizeof(line), "The card: %s\r\n", what);
		say(line);
		part_card();
		log_flush();
		nic_start();
		if (part_arp_ping()) {
			log_flush();
			if (ask("HELLO", "HELLO")) {
				snprintf(line, sizeof(line), "   the Pi: %s\r\n", answer);
				say(line);
				part_send();
				part_receive();
				part_echo();
				snprintf(line, sizeof(line), "\r\nThe fastest the Pi's sending arrived with nothing lost: %lu KB/s.\r\n",
					 (unsigned long)best_rx);
				say(line);
			} else
				say("\r\nThe Pi's netbench.py doesn't answer on port 8799: start it on the Pi, then run NETTEST again.\r\n");
		}
		WR(CR, 0x21);			/* the card stopped */
		snprintf(line, sizeof(line), "(%lu frames sent, %lu times the receive ring was full, %lu bad frames)\r\n",
			 (unsigned long)tx_frames, (unsigned long)overruns, (unsigned long)bad_frames);
		say(line);
	}
	cache_back();
	say("Done: the results are in NETTEST.LOG.\r\n");
	log_flush();
#ifndef HOST
	Super(ssp);
	out("Press a key.\r\n");
	Bconin(2);
#endif
	return 0;
}
