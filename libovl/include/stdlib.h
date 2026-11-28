/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* stdlib.h for LIBRARY.OVL: declared for common's charset.c, whose calls
   to them are in functions the link leaves out (--gc-sections); the link
   fails if one is ever kept */
#ifndef LIBOVL_STDLIB_H
#define LIBOVL_STDLIB_H
#include <stddef.h>
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
#endif
