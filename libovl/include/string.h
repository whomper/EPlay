/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* string.h for LIBRARY.OVL, which links no C library: what its sources
   call, from libovl/str.c */
#ifndef LIBOVL_STRING_H
#define LIBOVL_STRING_H
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char *strcpy(char *d, const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strstr(const char *h, const char *n);
char *strdup(const char *s);	/* (never kept: see stdlib.h) */
char *strncpy(char *d, const char *s, size_t n);
int strcasecmp(const char *a, const char *b);	/* (never kept) */
#endif
