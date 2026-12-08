# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
# ui/tcyuv.c: YUV 4:2:0 made each true-colour screen's form against BT.601 (ASan and UBSan), and
# the file built for the 68000 and the ColdFire with no warning: make test
CFLAGS := -O1 -g -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined -I../../ui
CROSS  ?= m68k-linux-gnu-
GCCINC := $(shell $(CROSS)gcc -print-file-name=include 2>/dev/null)
M68K   := -O2 -ffreestanding -fno-builtin -nostdinc -isystem $(GCCINC) -I../../atari/include -I../../ui -Wall -Wextra -Werror
B      := build

$(B)/test_tcyuv: test_tcyuv.c ../../ui/tcyuv.c ../../ui/tcyuv.h ../../ui/tcpix.c ../../ui/tcpix.h
	@mkdir -p $(B)
	cc $(CFLAGS) -o $@ test_tcyuv.c ../../ui/tcyuv.c ../../ui/tcpix.c
$(B)/m68k: ../../ui/tcyuv.c ../../ui/tcyuv.h
	@mkdir -p $(B)
	$(CROSS)gcc -m68000 $(M68K) -c ../../ui/tcyuv.c -o $(B)/tcyuv68000.o
	$(CROSS)gcc -mcpu=5475 $(M68K) -c ../../ui/tcyuv.c -o $(B)/tcyuvcf.o
	$(CROSS)gcc -m68000 $(M68K) -DTC_NO_DEEP -c ../../ui/tcyuv.c -o $(B)/tcyuvst.o
	touch $@
test: $(B)/test_tcyuv $(B)/m68k
	./$(B)/test_tcyuv
clean:
	rm -rf $(B)
.PHONY: test clean
