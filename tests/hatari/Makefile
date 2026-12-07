# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
# The rig's launcher (launch.c): make, then python3 play_test.py WORK.
# PCMTEST.PRG (pcmtest.c): src/pcm.c's 68030 loops against its C, on
# Hatari's 68030 (python3 pcm_test.py WORK)
CROSS   ?= m68k-linux-gnu-
CC      := $(CROSS)gcc
GCCINC  := $(shell $(CC) -print-file-name=include 2>/dev/null)
A       := ../../common/atari
CFLAGS  := -m68000 -Os -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-store-merging -fdisable-tree-bswap -fno-asynchronous-unwind-tables \
           -Wall -nostdinc -isystem $(GCCINC) -I$(A)/include -I$(A)
LDFLAGS := -m68000 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
           -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments
B       := build

all: $(B)/LAUNCH.PRG $(B)/PCMTEST.PRG $(B)/LOCKCHK.PRG $(B)/FAKEWEB.PRG
.PHONY: mp3cpu
mp3cpu: $(B)/MP3CPU.PRG
$(B)/%.PRG: $(B)/%.elf ../../common/tools/elf2tos.py
	python3 ../../common/tools/elf2tos.py $< $@
$(B)/LAUNCH.elf: $(B)/crt0.o $(B)/launch.o $(B)/gem.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc
# (EWeb's stand-in for the back case: its command line said, then it ends)
$(B)/FAKEWEB.elf: $(B)/crt0.o $(B)/fakeweb.o $(B)/gem.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc
# (the crash case under FreeMiNT: the sound's and the DSP's locks after EPlay crashed)
$(B)/LOCKCHK.elf: $(B)/crt0.o $(B)/lockchk.o $(B)/gem.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc
# (as EPlay builds it: the 68030, -O2)
P030    := -m68030 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -Wextra -Werror \
           -nostdinc -isystem $(GCCINC) -I$(A)/include -I$(A) -I../../src
$(B)/PCMTEST.elf: $(B)/crt0.o $(B)/pcmtest.o $(B)/pcm.o $(B)/pcmtest_c.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc
$(B)/pcmtest.o: pcmtest.c ../../src/pcm.h | $(B)
	$(CC) $(P030) -c -o $@ $<
$(B)/pcmtest_c.o: pcmtest_c.c ../../src/pcm.c ../../src/pcm.h | $(B)
	$(CC) $(P030) -c -o $@ $<
$(B)/pcm.o: ../../src/pcm.c ../../src/pcm.h | $(B)
	$(CC) $(P030) -c -o $@ $<
# MP3CPU.PRG (mp3cpu.c): the C model of the DSP's MP3 decoder timed on the
# CPU it is built for, the 68060 (python3 mp3cpu.py WORK FILE.MP3)
P060    := -m68060 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall \
           -nostdinc -isystem $(GCCINC) -I$(A)/include -I$(A) -I../../src/mp3 -I../../build
$(B)/MP3CPU.elf: $(B)/crt0.o $(B)/mp3cpu.o $(B)/mul060.o $(B)/mp3frame.o $(B)/mp3dsp.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68060 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/mp3cpu.o: mp3cpu.c | $(B)
	$(CC) $(P060) -c -o $@ $<
$(B)/mp3frame.o: ../../src/mp3/mp3frame.c | $(B)
	$(CC) $(P060) -c -o $@ $<
$(B)/mp3dsp.o: ../../src/mp3/mp3dsp.c ../../build/mp3tab.h | $(B)
	$(CC) $(P060) -c -o $@ $<
$(B)/%.o: %.c | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: $(A)/%.c | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/crt0.o: $(A)/crt0.S | $(B)
	$(CC) -m68000 -DSTACK_SIZE=4096 -c -o $@ $<
$(B)/nf.o: $(A)/nf.S | $(B)
	$(CC) -m68000 -c -o $@ $<
$(B):
	mkdir -p $@
clean:
	rm -rf $(B)
.PHONY: all clean
$(B)/mul060.o: mul060.c | $(B)
	$(CC) $(P060) -c -o $@ $<
# MP3MINI.PRG (mp3mini.c): minimp3 built for the 68060's FPU, timed the same
# way (python3 mp3cpu.py WORK FILE.MP3 6 MP3MINI.PRG)
.PHONY: mp3mini
mp3mini: $(B)/MP3MINI.PRG
P060F   := $(subst -I../../build,-I../../third_party/minimp3,$(P060)) -ffast-math
$(B)/MP3MINI.elf: $(B)/crt0_64k.o $(B)/mp3mini.o $(B)/mul060.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68060 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/mp3mini.o: mp3mini.c ../../third_party/minimp3/minimp3.h | $(B)
	$(CC) $(P060F) -c -o $@ $<
# (minimp3 keeps some 16 KB of scratch on the stack: crt0's 4 KB overran)
$(B)/crt0_64k.o: $(A)/crt0.S | $(B)
	$(CC) -m68000 -DSTACK_SIZE=65536 -c -o $@ $<
# OPNCPU.PRG (opncpu.c): the YM2612's C model built for the 68060, timed
# (python3 mp3cpu.py WORK ANY.MP3 6 OPNCPU.PRG)
.PHONY: opncpu
opncpu: $(B)/OPNCPU.PRG
P060O   := $(P060) -Iinc060 -I../../src -I../../common/src
$(B)/OPNCPU.elf: $(B)/crt0_64k.o $(B)/opncpu.o $(B)/opnfast60.o $(B)/opncpuc60.o $(B)/opnd60.o $(B)/egmath60.o $(B)/sncmd60.o $(B)/div6460.o \
		$(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68060 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/opncpu.o: opncpu.c ../../build/opntab.h | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/opnfast60.o: ../../src/opnfast.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/opncpuc60.o: ../../src/opncpu.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/opnd60.o: ../../src/opnd.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/egmath60.o: ../../src/egmath.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/sncmd60.o: ../../src/sncmd.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
# OPLCPU.PRG (oplcpu.c): the YM3812's and the YMF262's C model on the CPU
# (src/oplcpu.c) built for the 68060, timed
# (python3 mp3cpu.py WORK ANY.MP3 6 OPLCPU.PRG)
.PHONY: oplcpu
oplcpu: $(B)/OPLCPU.PRG
$(B)/OPLCPU.elf: $(B)/crt0_64k.o $(B)/oplcpu.o $(B)/oplcpuc60.o $(B)/opld60.o $(B)/egmath60.o $(B)/div6460.o \
		$(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68060 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/oplcpu.o: oplcpu.c ../../build/opltab.h | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/oplcpuc60.o: ../../src/oplcpu.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
$(B)/opld60.o: ../../src/opld.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
# (EPlay's own 64-bit helpers, the 68060's path: libgcc's use its 64-bit divu.l)
$(B)/div6460.o: ../../atari/div64.c | $(B)
	$(CC) $(P060O) -c -o $@ $<
# GMSCPU.PRG (gmscpu.c): the internal synth's engine (src/gmsynth.c) as
# EPLAY.PRG builds it (68020-60), timed with 1 to 16 voices
# (python3 gmscpu.py WORK [CPULEVEL MHZ])
.PHONY: gmscpu
gmscpu: $(B)/GMSCPU.PRG
P2060   := $(subst -m68060,-m68020-60,$(P060)) -I../../src
$(B)/GMSCPU.elf: $(B)/crt0_64k.o $(B)/gmscpu.o $(B)/gmsynth20.o $(B)/gmset20.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68020-60 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/gmscpu.o: gmscpu.c ../../src/gmsynth.h | $(B)
	$(CC) $(P2060) -c -o $@ $<
$(B)/gmsynth20.o: ../../src/gmsynth.c ../../src/gmsynth.h | $(B)
	$(CC) $(P2060) -c -o $@ $<
$(B)/gmset20.o: ../../src/gmset.c ../../src/gmset.h | $(B)
	$(CC) $(P2060) -c -o $@ $<
# GSDCPU.PRG (gsdcpu.c): the synth on the DSP's 68030 side (src/gmsdsp.c's
# gmsd_write, as SYNTH.OVL builds it) timed on a dense piece's 16 voices
# (python3 gmscpu.py WORK 3 32 128 GSDCPU.PRG)
.PHONY: gsdcpu
gsdcpu: $(B)/GSDCPU.PRG
$(B)/GSDCPU.elf: $(B)/crt0_64k.o $(B)/gsdcpu.o $(B)/gmsdsp20.o $(B)/gmsynth20.o $(B)/gmset20.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68020-60 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/gsdcpu.o: gsdcpu.c ../gmsynth/gmsdref.c ../../src/gmsdsp.h ../../src/gmsynth.h | $(B)
	$(CC) $(P2060) -c -o $@ $<
$(B)/gmsdsp20.o: ../../src/gmsdsp.c ../../src/gmsdsp.h ../../src/gmsynth.h | $(B)
	$(CC) $(P2060) -DSYNTHOVL_VERSION=\"bench\" -c -o $@ $<
# RINGCPY.PRG (ringcpy.c): the DSP synth's 68030 side, its copying timed
# (python3 gmscpu.py WORK 3 16 0 RINGCPY.PRG)
.PHONY: ringcpy
ringcpy: $(B)/RINGCPY.PRG
$(B)/RINGCPY.elf: $(B)/crt0_64k.o $(B)/ringcpy.o $(B)/tos.o $(B)/libc.o $(B)/nf.o
	$(CC) -m68020-60 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld \
	    -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments -o $@ $^ -lgcc
$(B)/ringcpy.o: ringcpy.c | $(B)
	$(CC) $(P2060) -c -o $@ $<
