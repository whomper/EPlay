# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
# EPlay.
#   make            binary/eplay.prg (68030 code: the Falcon, the TT) and
#                   binary/eplayst.prg (68000: the STE), binary/eplayfb.prg (the
#                   FireBee's ColdFire: make fb), with a stock m68k ELF cross
#                   compiler (apt install gcc-m68k-linux-gnu) and a56 for its
#                   DSP program: freestanding on common/'s runtime, the
#                   header written by common/tools/elf2tos.py
#   make test       the MP3 decoder's model against minimp3 on files made
#                   with sox and lame; WAV and AIFF against sox
#   make dsptest    dsp/mp3.a56 against the model, bit for bit, on Hatari's
#                   DSP core, with its cycles; dsp/sn.a56; dsp/opn.a56 (the
#                   YM2612) against src/opnfast.c and dsp/opl.a56 (the OPL2)
#                   against src/oplfast.c, bit for bit, their worst cases'
#                   cycles
#   make prof       build/prof/eplay.prg for the speed rig (tests/hatari)
#   make rig        the Hatari rigs: playing (tests/hatari/play_test.py), the
#                   speed rig (tests/hatari/speed.py) and each program's
#                   alert on a machine it isn't for (tests/hatari/cpu_test.py)
#   make dist       dist/eplay-x.y.zip and dist/eplay-x.y-firebee.zip, as on
#                   the Releases page
# Every file is built with -ffunction-sections and linked with
# --gc-sections, so of common/ only what EPlay calls goes in.
CROSS   ?= m68k-linux-gnu-
CC      := $(CROSS)gcc
GCCINC  := $(shell $(CC) -print-file-name=include 2>/dev/null)
B       := build
OBJDIR  := build/atari
INC     := -I$(B) -Isrc -Isrc/mp3 -Iatari -Icommon/src -Icommon/atari -Iui -Icommon/ui \
           -Icommon/third_party/tjpgd -Icommon/third_party/nsgif/include -Iatari/include -DPIC_NO_GIF \
           -DPIC_TJPGD_DSP -DDLG_CLICK
# CPU: 68030 (EPLAY.PRG), or 68000 for the STE's EPLAYST.PRG (make st, with
# the family's 68000 rules: no bswap or store merging, oddaccess.py after)
# 68020-60 for EPLAY.PRG: code that runs on every CPU from the 68020 to the
# 68060, with none of the 64-bit mulu.l/divu.l the 68060 lacks (a CT60
# trapped on them: a tester, 9 Nov 2026); atari/div64.c gives libgcc's
# 64-bit helpers without them
# CPU=5475: the FireBee's ColdFire (EPLAYFB.PRG, make fb: EPLAY_FB)
CPU     ?= 68020-60
MCPU    := $(if $(filter 5475,$(CPU)),-mcpu=5475,-m$(CPU))
ifeq ($(CPU),68000)
STFLAGS := -fdisable-tree-bswap -fno-store-merging -DEPLAY_ST -DSND_68000
endif
ifeq ($(CPU),5475)
STFLAGS := -DEPLAY_FB -DEPLAY_EMAC -DSND_XB_ONLY
endif
CFLAGS  := $(MCPU) $(STFLAGS) -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables \
           -ffunction-sections -fdata-sections -Wall -Wno-pointer-sign \
           -nostdinc -isystem $(GCCINC) -Icommon/atari/include $(INC)
OWNWARN := -Wextra -Wno-unused-parameter -Werror
# (--sort-section=name: the code in its sections' names' order, the ticks'
# own first: src/tickcode.h's TICK_CODE, .text.0hot.*, at a place no other
# code moves. A stock Falcon's 68030 caches 256 bytes: with the VGM tick's
# objects merely linked first, 1.33, the MP3 tick in play.c still moved;
# Erez, 13 Nov 2026)
LDFLAGS := $(MCPU) -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,common/atari/link.ld \
           -Wl,--sort-section=name \
           -Wl,--gc-sections -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments

OWN     := main bar art sart draw about play cmp3 prefs libhost perfwin snd snddsp feed hostirq term termapp sndvol div64 stsearch finddlg vgm vgmfile vgmplay midiplay ym dspsn dspgms sncmd sncpu vgmcpu opncpu oplcpu aycpu sndxb feedxb dspopn opnd egmath dspopl opld dspmp3 elog pcm mp3frame inf tags rgain probe list order m3u netsrc urldlg \
           stream plat_tos
# (util, conn, net_tos, sting: phase 7's streams; ovl and tls_ovl: https on a
# Direct connection through TLS.OVL, beside the program with CACERT.PEM)
CSRC    := bidi charset pic png inflate jpegdc dirlist util futil conn ovl scrfmt http medialib urlhist resamp
CTP     := tjpgd
CATARI  := libc tos gem crash dspjpeg net_tos sting tls_ovl dirread
CUI     := mbar iconify fsel fontsel aboutbox aboutline alert dialog av cpucheck text offdraw click dd popup help filepick badge transport busy field clip settings dlgbuild tooltip libgem picpens loadwin urlrows
ifeq ($(CPU),68000)
# the STE: no DSP, so its programs and their tables not carried (dspstub.c
# answers for them, as on a Falcon whose DSP is missing)
OWN     := $(filter-out dspmp3 dspsn dspgms dspopn dspopl sncpu vgmcpu opncpu oplcpu aycpu sndxb feedxb,$(OWN)) dspstub
endif
ifeq ($(CPU),5475)
# the FireBee: no DSP, no Falcon sound hardware, no YM2149 (fbstub.c answers
# for them), the sound through the XBIOS (sndfb.c), the tick from GEM's
# turns with no interrupt (feedfb.c), the 64-bit helpers common's (ll64.c)
OWN     := $(filter-out snd feed hostirq div64 dspmp3 dspsn dspgms dspopn dspopl ym cmp3 sndxb feedxb,$(OWN)) sndfb feedfb fbstub dspstub cmp3fb mp3dsp
CATARI  += ll64
CUI     := $(filter-out cpucheck,$(CUI))
OBJS    := $(OBJDIR)/crt0.o $(OBJDIR)/nf.o $(OBJDIR)/crash_s.o $(OBJDIR)/inflate_fast_s.o \
           $(OBJDIR)/cpucheck_cf.o \
           $(OBJDIR)/sting_s.o $(addprefix $(OBJDIR)/,$(addsuffix .o,$(OWN) $(CSRC) $(CTP) $(CATARI) $(CUI))) \
           $(OBJDIR)/gem_emu.o
else
OBJS    := $(OBJDIR)/crt0.o $(OBJDIR)/nf.o $(OBJDIR)/crash_s.o $(OBJDIR)/feed_s.o $(OBJDIR)/hostirq_s.o \
	   $(OBJDIR)/inflate_fast_s.o \
           $(OBJDIR)/sting_s.o \
           $(addprefix $(OBJDIR)/,$(addsuffix .o,$(OWN) $(CSRC) $(CTP) $(CATARI) $(CUI))) \
           $(OBJDIR)/gem_emu.o
endif
# (gem_emu.o last, as common's README says: EmuTOS's and TOS's repeats of a
# click on an arrow or track dropped, one click one step; gem.o's code
# unchanged)
# (the 68030's build alone: tools/mkpad.py's pads, each function, table and
# variable at the place 1.42 had it (its code at 1.41's) modulo the 68030's
# 256-byte caches; the map beside the
# program to recheck them with, PADS=no to link without them for that. Not
# the STE's 68000, which has no cache, nor the FireBee's ColdFire)
# The profiling build (make prof, the speed rig's) has pads of its own,
# atari/padprof.S, putting each of its sections at build/atari's place mod
# 256, so that the rig times the layout that ships (the hub, 17 Nov 2026);
# make padprof makes them, and make prof fails where they don't hold
# (tools/padcheck.py)
comma   := ,
PADSRC  := $(if $(PROF),atari/padprof.S,atari/pad.S)
ifeq ($(filter 68000 5475,$(CPU))$(PADS),)
OBJS    += $(OBJDIR)/pad_s.o
PADLD   := $(addprefix -Wl$(comma)-u$(comma),$(shell sed -n 's/^\(ep_pad_[0-9]*\):.*/\1/p' $(PADSRC)))
endif
ifeq ($(filter 68000 5475,$(CPU)),)
PADLD   += -Wl,-Map,$(OBJDIR)/eplay.map
endif
# the start's paths at a place of their own, straight after the ticks'
# (tools/pinobj.py: their sections .text.1st.*): the list's tags and
# lengths, inflate (common's, its object renamed here), the DSP's loaders
# (the Falcon's and the TT's: the STE's 68000 has no cache, and its start
# was within a tick of 1.35's unpinned, a tick slower pinned)
PIN     := $(if $(filter 68000,$(CPU)),,tags probe list inflate dspopn dspopl dspsn)
PINOBJ   = $(if $(filter $*,$(PIN)),python3 tools/pinobj.py $(CROSS)objcopy $(CROSS)objdump $@ $*)
HDRS    := $(wildcard src/*.h src/mp3/*.h atari/*.h ui/*.h common/src/*.h common/atari/*.h \
           common/atari/include/*.h common/ui/*.h) $(B)/mp3tab.h $(B)/mp3_prog.h $(B)/sn_prog.h $(B)/gms_prog.h \
           $(B)/opn_prog.h $(B)/opntab.h $(B)/opl_prog.h $(B)/opltab.h

all: binary/eplay.prg binary/eplayst.prg binary/eplayfb.prg binary/mp3fpu.ovl binary/mp3int.ovl binary/midi.ovl binary/library.ovl binary/libraryfb.ovl \
     binary/midifb.ovl binary/synth.ovl binary/synthfb.ovl binary/synth.dat

# the internal synth's sound set (DESIGN.md, "The synth"): Sonivox's, a
# separate work under the Apache License (NOTICES.TXT), 16-bit samples;
# beside EPLAY.PRG in both packages (not the STE's edition's: it has no synth)
binary/synth.dat: tools/mkgmset.py third_party/sonivox/wt_22khz.c | binary
	python3 tools/mkgmset.py third_party/sonivox/wt_22khz.c $@ --bits 16

# the STE's: the same sources for the 68000, in build/st
st: binary/eplayst.prg
binary/eplayst.prg: FORCE $(B)/mp3tab.h $(B)/mp3_prog.h $(B)/opn_prog.h $(B)/opntab.h $(B)/opl_prog.h $(B)/opltab.h | binary
	$(MAKE) --no-print-directory CPU=68000 OBJDIR=build/st build/st/eplay.elf
	python3 common/tools/oddaccess.py build/st/eplay.elf
	PRGFLAGS=0x10 python3 common/tools/elf2tos.py build/st/eplay.elf $@
.PHONY: st

# the FireBee's: the same sources for its ColdFire, in build/fb (EPLAY_FB:
# the sound through FireTOS's XBIOS, no DSP), EPLAYFB.PRG
fb: binary/eplayfb.prg
binary/eplayfb.prg: FORCE $(B)/mp3tab.h $(B)/mp3_prog.h $(B)/opn_prog.h $(B)/opntab.h $(B)/opl_prog.h $(B)/opltab.h | binary
	$(MAKE) --no-print-directory CPU=5475 OBJDIR=build/fb build/fb/eplay.elf
	python3 tools/emaccheck.py build/fb/eplay.elf
	PRGFLAGS=0x17 python3 common/tools/elf2tos.py build/fb/eplay.elf $@
.PHONY: fb

# FBPROBE.PRG, for the FireBee's tester (the hub, 10 Nov 2026): plain
# 68000 code that only reads (tools/fbprobe), built with the STE's objects
fbprobe: binary/fbprobe.prg
binary/fbprobe.prg: FORCE | binary
	$(MAKE) --no-print-directory CPU=68000 OBJDIR=build/st build/st/fbprobe.elf
	PRGFLAGS=0 python3 common/tools/elf2tos.py build/st/fbprobe.elf $@
build/st/fbprobe.o: tools/fbprobe/fbprobe.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
build/st/fbpeek.o: tools/fbprobe/peek.S | $(OBJDIR)
	$(CC) -m68000 -c -o $@ $<
build/st/fbprobe.elf: build/st/crt0.o build/st/fbprobe.o build/st/fbpeek.o build/st/libc.o build/st/tos.o common/atari/link.ld
	$(CC) $(LDFLAGS) -o $@ build/st/crt0.o build/st/fbprobe.o build/st/fbpeek.o build/st/libc.o build/st/tos.o -lgcc
.PHONY: fbprobe

# PRGFLAGS 0x17: fast load, the program and its memory in TT RAM, and
# under MiNT's memory protection Global: the sound's interrupts (the tick,
# the host port's) run while other programs' are current, and reach
# EPlay's code, data and buffers then (a tester on MiNT, 9 Nov 2026: with
# 7, private, the Falcon halted as the music began)
binary/eplay.prg: $(OBJDIR)/eplay.elf common/tools/elf2tos.py | binary
	PRGFLAGS=0x17 python3 common/tools/elf2tos.py $< $@

VERSION_STR := $(shell cat VERSION)
$(OBJDIR)/version.c: FORCE | $(OBJDIR)
	@printf '/* written by the Makefile: do not edit */\nconst char app_version[] = "%s";\n' "$(VERSION_STR)" > $@.new
	@if cmp -s $@.new $@; then rm $@.new; else mv $@.new $@; fi
FORCE:
.PHONY: FORCE
$(OBJDIR)/version.o: $(OBJDIR)/version.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/eplay.elf: $(OBJS) $(OBJDIR)/version.o common/atari/link.ld
	$(CC) $(LDFLAGS) $(PADLD) -o $@ $(OBJS) $(OBJDIR)/version.o -lgcc

# the tables and the DSP program (as C arrays), made here, never committed
$(B)/mp3tab.h: tools/mkmp3tab.py data/mp3huff.txt data/mp3window.txt | $(B)
	python3 tools/mkmp3tab.py data $@
$(B)/sn_prog.h: dsp/sn.a56 common/dsp/mkh.py | $(B)
	mkdir -p $(B)/sn && cd $(B)/sn && a56 ../../dsp/sn.a56 > sn.lst && ! grep -q 'warning:\|error:' sn.lst && \
		python3 ../../common/dsp/mkh.py a56.out ../sn_prog.h dsp_sn_prog sn.a56
$(B)/gms_prog.h: dsp/gms.a56 common/dsp/mkh.py | $(B)
	mkdir -p $(B)/gms && cd $(B)/gms && a56 ../../dsp/gms.a56 > gms.lst && ! grep -q 'warning:\|error:' gms.lst && \
		python3 ../../common/dsp/mkh.py a56.out ../gms_prog.h dsp_gms_prog gms.a56
$(B)/opn_prog.h: dsp/opn.a56 common/dsp/mkh.py | $(B)
	mkdir -p $(B)/opn && cd $(B)/opn && a56 ../../dsp/opn.a56 > opn.lst && ! grep -q 'warning:\|error:' opn.lst && \
		python3 ../../common/dsp/mkh.py a56.out ../opn_prog.h dsp_opn_prog opn.a56
$(B)/opl_prog.h: dsp/opl.a56 common/dsp/mkh.py | $(B)
	mkdir -p $(B)/opl && cd $(B)/opl && a56 ../../dsp/opl.a56 > opl.lst && ! grep -q 'warning:\|error:' opl.lst && \
		python3 ../../common/dsp/mkh.py a56.out ../opl_prog.h dsp_opl_prog opl.a56
# (the YM3812's tables: the model's, made on the build machine)
$(B)/opltab.h: tools/mkopltab.c src/oplfast.c src/oplfast.h src/oplexp.h src/opld.h | $(B)
	cc -O2 -Wall -Wextra -Werror -Isrc -o $(B)/mkopltab tools/mkopltab.c src/oplfast.c -lm
	$(B)/mkopltab $@
# (the YM2612's tables: the model's, made on the build machine)
$(B)/opntab.h: tools/mkopntab.c src/opnfast.c src/opnfast.h src/opnd.h | $(B)
	cc -O2 -Wall -Wextra -Werror -Isrc -o $(B)/mkopntab tools/mkopntab.c src/opnfast.c -lm
	$(B)/mkopntab $@
$(B)/mp3_prog.h: dsp/mp3.a56 $(B)/mp3tab.h common/dsp/mkh.py
	cd $(B) && a56 ../dsp/mp3.a56 > mp3.lst && ! grep -q 'warning:\|error:' mp3.lst && \
		python3 ../common/dsp/mkh.py a56.out mp3_prog.h dsp_mp3_prog mp3.a56

$(OBJDIR)/%.o: ui/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
	$(PINOBJ)
# (phase 11, step 4) the FireBee's XBIOS sound in EPLAY.PRG too, for a
# machine with no Atari sound of its own: common's sndfb.c again, its calls
# snd_xb_* (and feedfb.c's feed_xb_*)
$(OBJDIR)/sndxb.o: common/atari/sndfb.c common/atari/sndxb.h $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -DSND_XB_IN -c -o $@ $<
$(OBJDIR)/feedxb.o: common/atari/feedfb.c common/atari/feedxb.h $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -DFEED_XB_IN -c -o $@ $<
# the sound (common's, from EPlay's: snd.c, feed.c, ym.c, sndfb.c, feedfb.c)
# with EPlay's own warnings
SNDCOMMON := snd sndvol feed ym sndfb feedfb
$(addprefix $(OBJDIR)/,$(addsuffix .o,$(SNDCOMMON))): $(OBJDIR)/%.o: common/atari/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
$(OBJDIR)/%.o: atari/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
	$(PINOBJ)
$(OBJDIR)/%.o: src/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
	$(PINOBJ)
$(OBJDIR)/%.o: src/mp3/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) $(OWNWARN) -c -o $@ $<
# the first code, built for the 68000: on an ST it says EPlay needs a
# Falcon, before anything of the 68030's runs (common's cpucheck.c)
$(OBJDIR)/cpucheck.o: common/atari/cpucheck.c | $(OBJDIR)
	$(CC) $(subst -m$(CPU),-m68000,$(CFLAGS)) -c -o $@ $<
$(OBJDIR)/%.o: common/src/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
	$(PINOBJ)
# the album art's JPEGs (common's pic.c; GIF left out: an album's art
# never is one)
$(OBJDIR)/tjpgd.o: common/third_party/tjpgd/tjpgd.c $(wildcard common/third_party/tjpgd/*.h) | $(OBJDIR)
	$(CC) $(CFLAGS) -Icommon/third_party/tjpgd -c -o $@ $<
$(OBJDIR)/%.o: common/atari/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: common/ui/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
# (the FireBee's 64 KB: minimp3's scratch on it, cmp3fb.c)
$(OBJDIR)/crt0.o: common/atari/crt0.S Makefile | $(OBJDIR)
	$(CC) $(MCPU) -DSTACK_SIZE=$(if $(filter 5475,$(CPU)),65536,16384) -c -o $@ $<
$(OBJDIR)/cmp3fb.o: CFLAGS += -Ithird_party/minimp3 -Isrc/mp3 -ffast-math
$(OBJDIR)/crash_s.o: common/atari/crash.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/nf.o: common/atari/nf.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/feed_s.o: common/atari/feed.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/cpucheck_cf.o: common/atari/cpucheck_cf.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/hostirq_s.o: atari/hostirq.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/pad_s.o: $(PADSRC) | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
# common's inflate_piece with its hot loop in 68000 assembly (a VGZ:
# inflate_read unpacked 200 KB/s on a 32 MHz Falcon, Erez's 33 MB VGZ took
# two minutes)
$(OBJDIR)/inflate_fast_s.o: common/atari/inflate_fast.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<
$(OBJDIR)/inflate.o: CFLAGS += -DINFLATE_ASM
# a PNG's data unpacked in pieces (inflate_piece, the loop above), its
# rows then unfiltered and scaled on the DSP where it is free (common
# fc57725f, 15 Dec 2026)
$(OBJDIR)/png.o: CFLAGS += -DPNG_PIECE
# common's popup.c and filepick.c each have a static run(): two sections
# .text.run, which the pads can't tell apart (tools/mkpad.py); popup's
# named apart here until common renames it (15 Dec 2026)
$(OBJDIR)/popup.o: CFLAGS += -Drun=popup_run
$(OBJDIR)/sting_s.o: common/atari/sting.S | $(OBJDIR)
	$(CC) $(MCPU) -c -o $@ $<

binary:
	mkdir -p $@

# the speed rig's build (tests/hatari/speed.py): each stretch between
# event calls of 20 ms or more on the emulator's console (-DAES_PROFILE,
# common/atari/gem.c), in build/prof/eplay.prg
ifdef PROF
CFLAGS += -DAES_PROFILE=$(PROF)
endif
prof: $(B)/mp3tab.h $(B)/mp3_prog.h build/atari/eplay.elf
	$(MAKE) OBJDIR=build/prof PROF=20 build/prof/eplay.prg
	python3 tools/padcheck.py build/atari/eplay.map build/prof/eplay.map build/atari/eplay.elf build/prof/eplay.elf \
	    $(foreach o,main gem version,build/atari/$(o).o build/prof/$(o).o)
# atari/padprof.S made again from build/atari's map (after atari/pad.S changes)
padprof: $(B)/mp3tab.h $(B)/mp3_prog.h build/atari/eplay.elf
	rm -rf build/npprof
	$(MAKE) OBJDIR=build/npprof PROF=20 PADS=no build/npprof/eplay.elf
	python3 tools/mkpad.py build/atari/eplay.map build/npprof/eplay.map \
	    "this commit's build/atari/eplay.map (the profiling build at the shipped layout)" > atari/padprof.S
.PHONY: padprof
# the STE's, for the speed rig on an STE (speed.py takes it there)
profst: $(B)/mp3tab.h $(B)/mp3_prog.h
	$(MAKE) --no-print-directory CPU=68000 OBJDIR=build/profst PROF=20 build/profst/eplay.elf
	PRGFLAGS=0x10 python3 common/tools/elf2tos.py build/profst/eplay.elf build/profst/eplay.prg
.PHONY: profst
build/prof/eplay.prg: build/prof/eplay.elf common/tools/elf2tos.py
	PRGFLAGS=0x17 python3 common/tools/elf2tos.py $< $@

HOSTCC  := cc
HCFLAGS := -O2 -Wall -Wextra -DDSP_COUNT_LIMIT -I$(B) -Isrc/mp3 -Itests/mp3 -Ithird_party/minimp3
MP3SRC  := src/mp3/mp3frame.c src/mp3/mp3dsp.c
MP3HDRS := $(wildcard src/mp3/*.h) $(B)/mp3tab.h

$(B)/test_mp3: tests/mp3/test_mp3.c $(MP3SRC) $(MP3HDRS)
	$(HOSTCC) $(HCFLAGS) -o $@ tests/mp3/test_mp3.c $(MP3SRC) -lm
$(B)/mp3files/.made: tests/mp3/mkfiles.sh
	rm -rf $(B)/mp3files
	sh tests/mp3/mkfiles.sh $(B)/mp3files
	touch $@
$(B)/test_info: tests/mp3/test_info.c src/mp3/mp3frame.c src/mp3/mp3frame.h
	$(HOSTCC) $(HCFLAGS) -o $@ tests/mp3/test_info.c src/mp3/mp3frame.c
$(B)/test_inf: tests/inf/test_inf.c src/inf.c src/inf.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/inf/test_inf.c src/inf.c
$(B)/test_tags: tests/tags/test_tags.c src/tags.c src/tags.h src/rgain.c src/rgain.h common/src/charset.c common/src/bidi.c
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -Icommon/src -o $@ tests/tags/test_tags.c src/tags.c src/rgain.c \
		common/src/charset.c common/src/bidi.c
$(B)/test_route: common/tests/snd/test_route.c common/atari/sndroute.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Icommon/atari -o $@ common/tests/snd/test_route.c
$(B)/test_gain: tests/pcm/test_gain.c src/pcm.c src/pcm.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/pcm/test_gain.c src/pcm.c
$(B)/test_probe: tests/probe/test_probe.c src/probe.c src/probe.h src/tags.c src/rgain.c src/pcm.c src/mp3/mp3frame.c \
		common/src/charset.c common/src/bidi.c
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -Isrc/mp3 -Icommon/src -o $@ tests/probe/test_probe.c \
		src/probe.c src/tags.c src/rgain.c src/pcm.c src/mp3/mp3frame.c common/src/charset.c common/src/bidi.c
$(B)/test_gmset: tests/gmset/test_gmset.c src/gmset.c src/gmset.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/gmset/test_gmset.c src/gmset.c
$(B)/test_gmsynth: tests/gmsynth/test_gmsynth.c src/gmsynth.c src/gmsynth.h src/gmset.c src/gmset.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/gmsynth/test_gmsynth.c src/gmsynth.c src/gmset.c -lm
$(B)/test_gmsdsp: tests/gmsynth/test_gmsdsp.c tests/gmsynth/gmsdref.c src/gmsdsp.c src/gmsdsp.h src/gmsynth.c src/gmsynth.h src/gmset.c src/gmset.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/gmsynth/test_gmsdsp.c src/gmsdsp.c src/gmsynth.c src/gmset.c -lm
$(B)/gm8.dat: tools/mkgmset.py third_party/sonivox/wt_22khz.c | $(B)
	python3 tools/mkgmset.py third_party/sonivox/wt_22khz.c $@
$(B)/gm16.dat: tools/mkgmset.py third_party/sonivox/wt_22khz.c | $(B)
	python3 tools/mkgmset.py third_party/sonivox/wt_22khz.c $@ --bits 16
$(B)/test_smf: tests/smf/test_smf.c src/smf.c src/smf.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/smf/test_smf.c src/smf.c
$(B)/test_m3u: tests/m3u/test_m3u.c src/m3u.c src/m3u.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/m3u/test_m3u.c src/m3u.c
$(B)/test_order: tests/m3u/test_order.c src/order.c src/order.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/m3u/test_order.c src/order.c
$(B)/test_pcm: tests/pcm/test_pcm.c src/pcm.c src/pcm.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/pcm/test_pcm.c src/pcm.c
$(B)/test_stsearch: tests/stsearch/test_stsearch.c src/stsearch.c src/stsearch.h common/src/charset.c common/src/bidi.c
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -Icommon/src -o $@ tests/stsearch/test_stsearch.c \
		src/stsearch.c common/src/charset.c common/src/bidi.c
# the library's (common's since 1.72: its own tests, run here against the
# sources EPlay builds): the window's logic, the podcasts, the feeds, the
# adapters, the GEM side and its HTTP client, the screen's pixel formats
CT      := common/tests
LIBCF   := $(HCFLAGS) -fsanitize=address,undefined -Icommon/src -Icommon/ui
LIBW    := common/ui/libwin.c common/ui/libpod.c common/src/medialib.c common/src/libjf.c common/src/json.c \
           common/src/pod.c common/src/rss.c common/src/charset.c common/src/bidi.c
LIBWH   := $(wildcard common/ui/lib*.h) common/src/medialib.h common/src/libjf.h common/src/json.h \
           common/src/pod.h common/src/rss.h common/src/http.h
$(B)/test_libwin: $(CT)/libwin/test_libwin.c $(LIBW) $(LIBWH) | $(B)
	$(HOSTCC) $(LIBCF) -o $@ $< $(LIBW)
$(B)/test_pod: $(CT)/libwin/test_pod.c $(LIBW) $(LIBWH) | $(B)
	$(HOSTCC) $(LIBCF) -o $@ $< common/src/pod.c common/src/medialib.c common/src/charset.c common/src/bidi.c
$(B)/test_rss: $(CT)/libwin/test_rss.c $(LIBW) $(LIBWH) | $(B)
	$(HOSTCC) $(LIBCF) -o $@ $< common/src/rss.c common/src/charset.c common/src/bidi.c
$(B)/test_medialib: $(CT)/medialib/test_medialib.c $(LIBW) $(LIBWH) | $(B)
	$(HOSTCC) $(LIBCF) -o $@ $< common/src/medialib.c common/src/libjf.c common/src/json.c \
		common/src/charset.c common/src/bidi.c
HTTPSRC := common/src/http.c common/src/conn.c common/src/tls_none.c common/src/util.c common/src/inflate.c
$(B)/test_http: $(CT)/http/test_http.c $(CT)/http/hello_gz.h $(HTTPSRC) common/src/http.h | $(B)
	$(HOSTCC) $(HCFLAGS) -Wno-unused-parameter -fsanitize=address,undefined -I$(CT)/connslice/stub -Icommon/src \
		-I$(CT)/http -o $@ $< $(HTTPSRC)
$(B)/test_libgem: $(CT)/libgem/test_libgem.c common/ui/libgem.c common/ui/libgem.h $(HTTPSRC) $(LIBWH) | $(B)
	$(HOSTCC) $(HCFLAGS) -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=all \
		-I$(CT)/libgem/stub -I$(CT)/connslice/stub -Icommon/ui -Icommon/atari -Icommon/src -o $@ $< \
		common/ui/libgem.c $(HTTPSRC) common/src/scrfmt.c common/src/medialib.c common/src/charset.c
$(B)/test_scrfmt: $(CT)/scrfmt/test_scrfmt.c common/src/scrfmt.c common/src/scrfmt.h | $(B)
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Icommon/src -o $@ $< common/src/scrfmt.c
$(B)/test_vgm: tests/vgm/test_vgm.c src/vgm.c src/vgm.h src/vgmfile.c src/vgmfile.h src/tags.c src/rgain.c \
		src/vgmcpu.c src/vgmcpu.h src/sncmd.c src/sncpu.c src/opnd.c src/egmath.c src/opnfast.c src/opncpu.c \
		src/opld.c src/oplcpu.c src/oplcpu.h src/aycpu.c src/aycpu.h $(B)/opltab.h \
		common/src/charset.c common/src/bidi.c common/src/inflate.c common/src/util.c
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -I$(B) -Icommon/src -o $@ tests/vgm/test_vgm.c \
		src/vgm.c src/vgmfile.c src/tags.c src/rgain.c src/vgmcpu.c src/sncmd.c src/sncpu.c \
		src/opnd.c src/egmath.c src/opnfast.c src/opncpu.c src/opld.c src/oplcpu.c src/aycpu.c \
		common/src/charset.c common/src/bidi.c \
		common/src/inflate.c common/src/util.c -lm
$(B)/test_stream: tests/stream/test_stream.c src/stream.c src/stream.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/stream/test_stream.c src/stream.c
# the stream parser's fuzz target (the guidelines, 7.1): make fuzz runs
# libFuzzer for FUZZ_S seconds; make test replays tests/fuzz/found and the
# seeds with the build machine's compiler
FUZZ_S ?= 60
$(B)/fuzz_replay: tests/fuzz/fuzz_stream.c tests/fuzz/replay.c src/stream.c src/stream.h
	$(HOSTCC) $(HCFLAGS) -fsanitize=address,undefined -Isrc -o $@ tests/fuzz/fuzz_stream.c tests/fuzz/replay.c src/stream.c
fuzz: tests/fuzz/fuzz_stream.c src/stream.c src/stream.h | $(B)
	clang -O1 -g -fsanitize=fuzzer,address,undefined -Isrc -o $(B)/fuzz_stream tests/fuzz/fuzz_stream.c src/stream.c
	mkdir -p $(B)/fuzzcorpus
	./$(B)/fuzz_stream -max_total_time=$(FUZZ_S) -artifact_prefix=tests/fuzz/found/ $(B)/fuzzcorpus tests/fuzz/seeds
# MP3INT.OVL's decoder on the host (its arithmetic plain C: the 68060's);
# libmad's own files as they are, so without warnings asked of them
HMADF   := -O2 -Imp3ovl/libmad -Ithird_party/libmad -Isrc -Ithird_party/minimp3 -DHAVE_CONFIG_H -DNDEBUG -DFPM_68060 -DOPT_SPEED
# (libmad's files, MP3INT.OVL's and its host test's: set before either uses it)
MADC    := bit fixed frame huffman layer12 layer3 stream synth timer
HMADO   := $(addprefix $(B)/hmad_,$(addsuffix .o,$(MADC)))
$(B)/hmad_%.o: third_party/libmad/%.c $(wildcard third_party/libmad/*.h third_party/libmad/*.dat) mp3ovl/libmad/config.h
	@mkdir -p $(dir $@)
	$(HOSTCC) $(HMADF) -w -c -o $@ $<
$(B)/test_mp3int: tests/mp3/test_mp3int.c mp3ovl/madhead.c $(HMADO)
	$(HOSTCC) $(HMADF) -Wall -Wextra -Wno-unused-function -o $@ tests/mp3/test_mp3int.c $(HMADO) -lm
test: $(B)/test_mp3 $(B)/mp3files/.made $(B)/test_mp3int $(B)/test_pcm $(B)/test_info $(B)/test_inf $(B)/test_tags $(B)/test_gain \
		$(B)/test_probe $(B)/test_m3u $(B)/test_order $(B)/test_stream $(B)/test_stsearch $(B)/test_medialib $(B)/test_libwin $(B)/test_scrfmt $(B)/test_rss $(B)/test_pod \
		$(B)/test_http $(B)/test_libgem $(B)/test_vgm $(B)/fuzz_replay $(B)/test_smf \
		$(B)/test_gmset $(B)/gm8.dat $(B)/gm16.dat $(B)/test_gmsynth $(B)/test_gmsdsp $(B)/test_route
	./$(B)/test_inf
	./$(B)/test_route
	$(MAKE) basereg
	python3 common/tests/snd/route.py --plays 2 common/atari/snd.c atari/snddsp.c
	python3 tests/alertlen.py ui/main.c
	mkdir -p $(B)/vgmfiles && ./$(B)/test_vgm $(B)/vgmfiles
	./$(B)/test_stream
	./$(B)/test_stsearch
	./$(B)/test_medialib
	./$(B)/test_libwin
	./$(B)/test_scrfmt
	./$(B)/test_rss
	./$(B)/test_pod
	./$(B)/test_http
	./$(B)/test_libgem
	./$(B)/fuzz_replay tests/fuzz/seeds/* tests/fuzz/found/*
	./$(B)/test_gain
	./$(B)/test_m3u
	python3 tests/smf/run.py $(B)/test_smf $(B)/smffiles
	./$(B)/test_gmset $(B)/gm8.dat $(B)/gm16.dat
	./$(B)/test_gmsynth $(B)/gm16.dat
	./$(B)/test_gmsdsp $(B)/gm16.dat
	./$(B)/test_order
	./$(B)/test_tags
	TEST=$(B)/test_tags D=$(B)/tagfiles sh tests/tags/run.sh
	./$(B)/test_mp3 $(B)/mp3files/*.mp3
	./$(B)/test_mp3int $(B)/mp3files/*.mp3 $(B)/tagfiles/*.mp3
	./$(B)/test_info $(B)/mp3files/*.mp3
	TEST=$(B)/test_pcm sh tests/pcm/run.sh
	TEST=$(B)/test_probe D=$(B)/probefiles sh tests/probe/run.sh

# every program's and overlay's code checked for an access at An+An*k, GCC's
# wrong code (common/tools/basereg.py; EWeb's bus error, 6 Dec 2026), each
# for its own CPU
BASEREG := $(OBJDIR)/eplay.elf:68030 $(B)/st/eplay.elf:68000 $(B)/fb/eplay.elf:cfv4e \
           $(B)/mp3ovl/mp3fpu.elf:68060 $(B)/mp3ovl/mp3int.elf:68060 $(B)/midiovl/midi.elf:68000 \
           $(B)/midiovl/midifb.elf:cfv4e $(B)/libovl/library.elf:68000 $(B)/libovl/libraryfb.elf:cfv4e \
           $(B)/synthovl/synth.elf:68030 $(B)/synthovl/synthfb.elf:cfv4e
basereg: all
	python3 common/tools/basereg.py $(BASEREG)
.PHONY: basereg

$(B) $(OBJDIR):
	mkdir -p $@
clean:
	rm -rf $(B) binary dist
dsptest: $(B)/mp3files/.made $(B)/gm16.dat
	$(MAKE) -C tests/dspmp3
	$(MAKE) -C tests/dspsn
	$(MAKE) -C tests/dspopn
	$(MAKE) -C tests/dspopl
	$(MAKE) -C tests/dspgms

# the FireBee's edition's decoders on the ColdFire (qemu-m68k -cpu cfv4e,
# the cross compiler): its MP3 (minimp3) within a step of the host's, its
# VGM chips (Erez, 21 Nov 2026) bit for bit the host's
fbtest: $(B)/mp3files/.made $(B)/opntab.h $(B)/opltab.h $(B)/gm16.dat binary/eplayfb.prg binary/eplay.prg
	$(MAKE) -C tests/fb
	@# (the FireBee's package has TLS.OVL's ColdFire build as tls.ovl, the
	@# guidelines 7.4: its EPLAY.PRG asks for tls.ovl as named, with no swap to
	@# tlsfb.ovl, and the 68030's EPLAY.PRG still swaps on a ColdFire, for the
	@# installs made before the two packages)
	@if grep -q tlsfb.ovl build/fb/tls_ovl.o; then echo "FAIL the FireBee's tls_ovl.o still swaps to tlsfb.ovl"; exit 1; fi
	@if grep -qa '%sTLSFB.OVL' binary/eplayfb.prg || ! grep -qa '%sTLS.OVL' binary/eplayfb.prg; then echo "FAIL the FireBee's EPLAY.PRG doesn't ask for TLS.OVL in its folder (its package's name)"; exit 1; fi
	@grep -q tlsfb.ovl $(B)/atari/tls_ovl.o || { echo "FAIL the 68030's tls_ovl.o has no tlsfb.ovl swap"; exit 1; }
	@echo "ok   tls.ovl as named in the FireBee's EPLAY.PRG; the 68030's swaps to tlsfb.ovl on a ColdFire"

# eplay.hyp from docs/GUIDE.md with the family's front page (docs/front.json,
# common/tools/helpfront.py), and eplay.ref, its pages' names for ST-Guide's
# index (the guidelines, 4.3)
HCP     ?= hcp
help: binary/eplay.hyp
binary/eplay.hyp: docs/GUIDE.md common/tools/mkhelp.py VERSION docs/front.json docs/help/WINDOW.IMG \
                  common/help/EPLAY.IMG common/tools/helpfront.py common/tools/gemimg.py | binary
	mkdir -p $(B)/help
	python3 common/tools/mkhelp.py docs/GUIDE.md VERSION $(B)/help/EPLAY.STG --database "EPlay - music on the Falcon" --subject Sound
	python3 common/tools/helpfront.py page docs/front.json $(B)/help/EPLAY.STG $(B)/help/EPLAY.STG
	$(HCP) -q -o $@ $(B)/help/EPLAY.STG >/dev/null
	test -s binary/eplay.ref

# MP3FPU.OVL (mp3ovl/, src/mp3ovl.h): minimp3 for a 68060 with its FPU, the
# MP3 decoder where there is no Falcon DSP free (DESIGN.md, MP3 on the CPU),
# loaded by EPlay only then; 68060 code, linked at 0 like TLS.OVL
OVLCF   := -m68060 -O2 -ffast-math -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -nostdinc \
           -isystem $(GCCINC) -Icommon/atari/include -Isrc -Ithird_party/minimp3 -DMP3OVL_VERSION=\"$(VERSION_STR)\"
binary/mp3fpu.ovl: $(B)/mp3ovl/mp3fpu.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
$(B)/mp3ovl/mp3fpu.elf: $(B)/mp3ovl/head.o $(B)/mp3ovl/stack.o mp3ovl/ovl.ld
	$(CC) -m68060 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,mp3ovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(B)/mp3ovl/head.o $(B)/mp3ovl/stack.o -lgcc
$(B)/mp3ovl/head.o: mp3ovl/head.c src/mp3ovl.h third_party/minimp3/minimp3.h VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVLCF) -c -o $@ $<
$(B)/mp3ovl/stack.o: mp3ovl/stack.S
	@mkdir -p $(dir $@)
	$(CC) -m68060 -c -o $@ $<

# MP3INT.OVL (mp3ovl/madhead.c): libmad (third_party/libmad, GPL-2.0 or
# later) in integers, for a 68060 or a 68080 without its FPU: fixed.h's
# FPM_68060 (products from 16-bit pieces) with libmad's OPT_SPEED; built
# with no FPU instruction (-msoft-float, and libmad has no floating point)
OVLIF   := -m68060 -msoft-float -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -nostdinc \
           -isystem $(GCCINC) -Icommon/atari/include -Isrc -Imp3ovl/libmad -Ithird_party/libmad \
           -DHAVE_CONFIG_H -DNDEBUG -DFPM_68060 -DOPT_SPEED -DMP3OVL_VERSION=\"$(VERSION_STR)\"
MADO    := $(B)/mp3ovl/madhead.o $(B)/mp3ovl/stack.o $(addprefix $(B)/mp3ovl/mad_,$(addsuffix .o,$(MADC)))
binary/mp3int.ovl: $(B)/mp3ovl/mp3int.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
$(B)/mp3ovl/mp3int.elf: $(MADO) mp3ovl/ovl.ld
	$(CC) -m68060 -msoft-float -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,mp3ovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(MADO) -lgcc
	@! m68k-linux-gnu-objdump -d $@ | grep -qP ':\t[0-9a-f ]+\tf(move|add|sub|mul|div|cmp|tst|int|abs|neg|sqrt|b[a-z]+|s[a-z]+|save|restore)(\.[bwlsxdp])?\s' || \
	    { echo "mp3int.elf: an FPU instruction"; rm -f $@; exit 1; }
$(B)/mp3ovl/madhead.o: mp3ovl/madhead.c src/mp3ovl.h $(wildcard third_party/libmad/*.h) mp3ovl/libmad/config.h VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVLIF) -Wall -c -o $@ $<
$(B)/mp3ovl/mad_%.o: third_party/libmad/%.c $(wildcard third_party/libmad/*.h third_party/libmad/*.dat) mp3ovl/libmad/config.h
	@mkdir -p $(dir $@)
	$(CC) $(OVLIF) -w -c -o $@ $<

# MIDI.OVL (midiovl/, src/midiovl.h, src/smf.c): a MIDI file made into the
# MIDI port's timed bytes, loaded only when one is played or read (decided
# 25 Nov 2026); 68000 code for the standard package (the STE's edition
# too), the ColdFire's for the FireBee's (midifb.ovl, as midi.ovl there)
OVLMID  := -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -Wextra -nostdinc \
           -isystem $(GCCINC) -Isrc -DMIDIOVL_VERSION=\"$(VERSION_STR)\"
binary/midi.ovl: $(B)/midiovl/midi.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
binary/midifb.ovl: $(B)/midiovl/midifb.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
$(B)/midiovl/midi.elf: $(B)/midiovl/head.o $(B)/midiovl/smf.o $(B)/midiovl/lib000.o midiovl/ovl.ld
	$(CC) -m68000 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,midiovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(B)/midiovl/head.o $(B)/midiovl/smf.o \
	    $(B)/midiovl/lib000.o
	@! m68k-linux-gnu-objdump -d $@ | grep -qE '\s(bsrl|jbsr|bral|divul|divsl|mulul|mulsl|extbl)\s|\s61ff\s' || \
	    { echo "midi.elf: a 68020 instruction in the 68000's overlay"; rm -f $@; exit 1; }
$(B)/midiovl/midifb.elf: $(B)/midiovl/headfb.o $(B)/midiovl/smffb.o midiovl/ovl.ld
	$(CC) -mcpu=5475 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,midiovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(B)/midiovl/headfb.o $(B)/midiovl/smffb.o -lgcc
# (the 68000's: no byte reads merged into a word or a long, which faults
# at an odd address there, as EPLAYST.PRG's build)
OVL000  := -m68000 -fdisable-tree-bswap -fno-store-merging
$(B)/midiovl/head.o: midiovl/head.c src/midiovl.h src/smf.h VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLMID) -c -o $@ $<
$(B)/midiovl/smf.o: src/smf.c src/smf.h
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLMID) -c -o $@ $<
$(B)/midiovl/lib000.o: midiovl/lib000.c
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLMID) -c -o $@ $<
$(B)/midiovl/headfb.o: midiovl/head.c src/midiovl.h src/smf.h VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLMID) -c -o $@ $<
$(B)/midiovl/smffb.o: src/smf.c src/smf.h
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLMID) -c -o $@ $<

# LIBRARY.OVL (libovl/, src/libovl.h): the library window's logic and its
# adapters, common's (ui/libwin.c, libpod.c; src/medialib.c, libjf.c,
# json.c, pod.c, rss.c, charset.c and bidi.c for the text; 1.72, decided 6
# Dec 2026), with libovl/head.c's table first, loaded the first time File >
# Library... is chosen (decided 28 Nov 2026). No C library: libovl/include's
# few headers and libovl/str.c; what charset.c holds that the library doesn't
# call is left out by --gc-sections, and the link fails if anything kept needs
# more. 68000 code for the standard package, the ColdFire's for the
# FireBee's (libraryfb.ovl, as library.ovl there)
LIBSRC  := libovl/head.c common/ui/libwin.c common/ui/libpod.c common/src/medialib.c common/src/libjf.c \
           common/src/json.c common/src/rss.c common/src/pod.c common/src/charset.c common/src/bidi.c libovl/str.c
LIBHDR  := src/libovl.h $(wildcard common/ui/lib*.h) common/src/medialib.h common/src/libjf.h \
           common/src/json.h common/src/rss.h common/src/pod.h common/src/charset.h $(wildcard libovl/include/*.h)
OVLLIB  := -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -Wextra -nostdinc \
           -isystem $(GCCINC) -Ilibovl/include -Isrc -Icommon/src -Icommon/ui -ffunction-sections -fdata-sections \
           -DLIBOVL_VERSION=\"$(VERSION_STR)\"
LIBLD   := -nostdlib -static -no-pie -Wl,--gc-sections -Wl,--emit-relocs -Wl,-T,libovl/ovl.ld -Wl,--build-id=none \
           -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments
binary/library.ovl: $(B)/libovl/library.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
binary/libraryfb.ovl: $(B)/libovl/libraryfb.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
$(B)/libovl/library.elf: $(patsubst %.c,$(B)/libovl/%.o,$(notdir $(LIBSRC))) $(B)/midiovl/lib000.o libovl/ovl.ld
	$(CC) -m68000 $(LIBLD) -o $@ $(filter %.o,$^)
	@! m68k-linux-gnu-objdump -d $@ | grep -qE '\s(bsrl|jbsr|bral|divul|divsl|mulul|mulsl|extbl)\s|\s61ff\s' || \
	    { echo "library.elf: a 68020 instruction in the 68000's overlay"; rm -f $@; exit 1; }
$(B)/libovl/libraryfb.elf: $(patsubst %.c,$(B)/libovl/fb_%.o,$(notdir $(LIBSRC))) libovl/ovl.ld
	$(CC) -mcpu=5475 $(LIBLD) -o $@ $(filter %.o,$^) -lgcc
$(B)/libovl/%.o: src/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLLIB) -c -o $@ $<
$(B)/libovl/%.o: common/src/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLLIB) -c -o $@ $<
$(B)/libovl/%.o: libovl/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLLIB) -c -o $@ $<
$(B)/libovl/%.o: common/ui/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) $(OVL000) $(OVLLIB) -c -o $@ $<
$(B)/libovl/fb_%.o: src/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLLIB) -c -o $@ $<
$(B)/libovl/fb_%.o: common/src/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLLIB) -c -o $@ $<
$(B)/libovl/fb_%.o: common/ui/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLLIB) -c -o $@ $<
$(B)/libovl/fb_%.o: libovl/%.c $(LIBHDR) VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLLIB) -c -o $@ $<

# SYNTH.OVL (synthovl/, src/synthovl.h, src/gmsynth.c, src/gmset.c,
# src/gmsdsp.c: the DSP's blocks): the
# internal synth's engine, loaded only when a MIDI file plays on it (26 Nov
# 2026: in the program, a WAV's start under NVDI came out 20 ms slower);
# 68020-60 code for EPLAY.PRG (no 64-bit multiply or divide: the 68060's
# rule), the ColdFire's for the FireBee's (synthfb.ovl, as synth.ovl there)
OVLSYN  := -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -Wextra -nostdinc \
           -isystem $(GCCINC) -Icommon/atari/include -Isrc -DSYNTHOVL_VERSION=\"$(VERSION_STR)\"
SYNO    := head gmsynth gmset gmsdsp
binary/synth.ovl: $(B)/synthovl/synth.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
binary/synthfb.ovl: $(B)/synthovl/synthfb.elf common/tools/elf2tos.py | binary
	python3 common/tools/elf2tos.py $< $@
$(B)/synthovl/synth.elf: $(addprefix $(B)/synthovl/,$(addsuffix .o,$(SYNO))) synthovl/ovl.ld
	$(CC) -m68020-60 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,synthovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(addprefix $(B)/synthovl/,$(addsuffix .o,$(SYNO))) -lgcc
	@! m68k-linux-gnu-objdump -d $@ | grep -qP '\t(mulu|muls|divu|divs)\.l\s+[^,]+,%d[0-7]:%d[0-7]' || \
	    { echo "synth.elf: a 64-bit multiply or divide (the 68060 traps on them)"; rm -f $@; exit 1; }
$(B)/synthovl/synthfb.elf: $(addprefix $(B)/synthovl/,$(addsuffix fb.o,$(SYNO))) synthovl/ovl.ld
	$(CC) -mcpu=5475 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,synthovl/ovl.ld -Wl,--build-id=none \
	    -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $(addprefix $(B)/synthovl/,$(addsuffix fb.o,$(SYNO))) -lgcc
$(B)/synthovl/head.o: synthovl/head.c src/synthovl.h src/gmsynth.h src/gmset.h VERSION
	@mkdir -p $(dir $@)
	$(CC) -m68020-60 $(OVLSYN) -c -o $@ $<
$(B)/synthovl/%.o: src/%.c src/gmsynth.h src/gmset.h
	@mkdir -p $(dir $@)
	$(CC) -m68020-60 $(OVLSYN) -c -o $@ $<
$(B)/synthovl/headfb.o: synthovl/head.c src/synthovl.h src/gmsynth.h src/gmset.h VERSION
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLSYN) -c -o $@ $<
$(B)/synthovl/%fb.o: src/%.c src/gmsynth.h src/gmset.h
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 $(OVLSYN) -c -o $@ $<

# a release's files, for the release workflow: two packages and nothing
# else (the guidelines 7.4, decided 22 Nov 2026: no loose files, one zip
# for each platform), every name in
# lowercase (6.6), the icons in icons/:
# - dist/eplay-x.y.zip, the standard package (Falcon, TT, STE), with
#   TLS.OVL's 68060 build as tls060.ovl beside tls.ovl (the guidelines 7.4,
#   decided 8 Dec 2026: tls_ovl.c loads it on a CT60/CT63);
# - dist/eplay-x.y-firebee.zip, the FireBee's: the same names built for its
#   ColdFire (binary/eplayfb.prg as eplay.prg; its MP3 is in the program, so
#   no mp3*.ovl), and fbprobe.prg for its testers.
DIST    := binary/eplay.prg binary/eplayst.prg binary/eplay.hyp binary/eplay.ref \
           common/tlsovl/tls.ovl common/tlsovl/tls060.ovl binary/mp3fpu.ovl binary/mp3int.ovl binary/midi.ovl binary/library.ovl binary/synth.ovl binary/synth.dat
DISTFB  := binary/fbprobe.prg binary/eplay.hyp binary/eplay.ref binary/synth.dat
ICONS   := icons/eplay.rsc icons/eplaynv.rsc icons/eplay.icn icons/eplaymk.icn
dist: all fbprobe help
	rm -rf dist
	mkdir -p dist/zip/icons dist/zipfb/icons
	cp $(DIST) dist/zip/
	cp binary/eplayfb.prg dist/zipfb/eplay.prg
	cp common/tlsovl/tlsfb.ovl dist/zipfb/tls.ovl
	cp binary/midifb.ovl dist/zipfb/midi.ovl
	cp binary/libraryfb.ovl dist/zipfb/library.ovl
	cp binary/synthfb.ovl dist/zipfb/synth.ovl
	cp $(DISTFB) dist/zipfb/
	for z in zip zipfb; do \
		cp NOTICES.TXT dist/$$z/notices.txt && \
		cp common/certs/CACERT.PEM dist/$$z/cacert.pem && \
		cp $(ICONS) dist/$$z/icons/ || exit 1; \
	done
	cd dist/zip && zip -q -9 -r ../eplay-$(VERSION_STR).zip .
	cd dist/zipfb && zip -q -9 -r ../eplay-$(VERSION_STR)-firebee.zip .
	rm -rf dist/zip dist/zipfb
	@# (each package's TLS.OVLs: the standard one tls.ovl and tls060.ovl, the
	@# FireBee's its ColdFire tls.ovl alone)
	@python3 -c 'import sys,zipfile as z; s=set(z.ZipFile(sys.argv[1]).namelist()); f=set(z.ZipFile(sys.argv[2]).namelist()); \
	  ok={"tls.ovl","tls060.ovl"}<=s and "tls.ovl" in f and "tls060.ovl" not in f; \
	  print("ok   the packages: tls.ovl and tls060.ovl in the standard, tls.ovl alone in the FireBee'"'"'s" if ok else "FAIL the packages'"'"' TLS.OVLs: %s / %s" % (sorted(n for n in s if "tls" in n), sorted(n for n in f if "tls" in n))); sys.exit(not ok)' \
	  dist/eplay-$(VERSION_STR).zip dist/eplay-$(VERSION_STR)-firebee.zip

rig: all prof
	$(MAKE) -C tests/hatari
	python3 tests/hatari/play_test.py $(B)/rig/play
	python3 tests/hatari/speed.py $(B)/rig/speed
	python3 tests/hatari/cpu_test.py $(B)/rig/cpu

.PHONY: all test dsptest fbtest prof rig dist clean icons help

# the desktop icon and its headers, from common/icons/EPLAY.txt (committed)
icons:
	python3 common/tools/appicon.py EPLAY --rsc icons/eplay.rsc --rscnv icons/eplaynv.rsc \
		--icn icons/eplay.icn --mask icons/eplaymk.icn --headers ui --docs docs

# the real-world cases (guidelines 1.7): freely licensed recordings fetched into build/corpus and
# checked, the WAV, AIFF and playlists made from them (docs/CORPUS.md); nothing committed
.PHONY: corpus
corpus:
	python3 tools/fetch-corpus.py build/corpus

# the README's showcase picture (guidelines 1.5): the reference configuration (Falcon-4:256, TOS 4.04,
# NVDI), an album playing with its cover, the whole screen as a palette PNG; docs/SHOWCASE.md says
# what is in it. Needs Erez's TOS images and NVDI on this computer, and make first.
.PHONY: shots
shots: all
	$(MAKE) -C tests/hatari
	python3 tests/hatari/docs_shots.py build/shots --showcase --update
