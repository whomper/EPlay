/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * head.c - LIBRARY.OVL's side of src/libovl.h: the LIBOVL table at the
 * start of its text (ovl.ld), its adapters registered once.
 */
#include "libovl.h"
#include "libpod.h"
#include "libjf.h"

#ifndef LIBOVL_VERSION
#define LIBOVL_VERSION "0.0"
#endif

static const ML_WINOPS *start(void)
{
	static int done;
	if (!done) {
		done = 1;
		ml_register(&ml_jellyfin);
	}
	return &ml_winops;
}

__attribute__((section(".libovl"), used))
const LIBOVL libovl_head = {
	LIBOVL_MAGIC, LIBOVL_MAJOR, sizeof(LIBOVL), LIBOVL_VERSION, "Jellyfin", start, &ml_podcasts
};
