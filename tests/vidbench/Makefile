# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
# VIDBENCH.TTP: video a Pi has made ready (videnc.py's .VID) shown on an
# Atari as fast as it goes (vidbench.c, vidcopy.S's copy), 68000 code for
# every machine:
#   make; python3 run.py WORK MACHINE [FORMAT...]
# The clips (build/src) and the .VIDs (build/vid) stay in build/, which
# git leaves out (common/tests/*/build/).
CROSS   ?= m68k-linux-gnu-
CC      := $(CROSS)gcc
GCCINC  := $(shell $(CC) -print-file-name=include 2>/dev/null)
A       := ../../atari
CFLAGS  := -m68000 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-store-merging -fdisable-tree-bswap -fno-asynchronous-unwind-tables \
           -ffunction-sections -fdata-sections -Wall -nostdinc -isystem $(GCCINC) -I$(A)/include -I$(A)
LDFLAGS := -m68000 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,$(A)/link.ld -Wl,--gc-sections \
           -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments
B       := build
RT      := $(B)/crt0.o $(B)/tos.o $(B)/libc.o $(B)/nf.o

all: $(B)/VIDBENCH.TTP
$(B)/VIDBENCH.TTP: $(B)/vidbench.elf ../../tools/elf2tos.py
	python3 ../../tools/elf2tos.py $< $@
$(B)/vidbench.elf: $(RT) $(B)/vidbench.o $(B)/vidcopy.o
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc
$(B)/vidbench.o: vidbench.c | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/vidcopy.o: $(A)/vidcopy.S | $(B)
	$(CC) -m68000 -c -o $@ $<
$(B)/%.o: $(A)/%.c | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/crt0.o: $(A)/crt0.S | $(B)
	$(CC) -m68000 -DSTACK_SIZE=8192 -c -o $@ $<
$(B)/nf.o: $(A)/nf.S | $(B)
	$(CC) -m68000 -c -o $@ $<
$(B):
	mkdir -p $@
clean:
	rm -rf $(B)/*.o $(B)/*.elf $(B)/*.TTP
.PHONY: all clean
