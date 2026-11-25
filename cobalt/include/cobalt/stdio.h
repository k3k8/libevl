/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_STDIO_H
#define _EVL_COBALT_STDIO_H

#include <stdio.h>
#include <stdarg.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, printf, (const char *fmt, ...));

COBALT_DECL(int, fprintf, (FILE *fp, const char *fmt, ...));

COBALT_DECL(int, vprintf, (const char *fmt, va_list ap));

COBALT_DECL(int, vfprintf, (FILE *fp, const char *fmt, va_list ap));

COBALT_DECL(int, puts, (const char *s));

COBALT_DECL(int, fputs, (const char *s, FILE *fp));

COBALT_DECL(int, putchar, (int c));

COBALT_DECL(int, fputc, (int c, FILE *fp));

COBALT_DECL(size_t, fwrite,
	(const void *ptr, size_t size, size_t nmemb, FILE *fp));

COBALT_DECL(int, fclose, (FILE *fp));

COBALT_DECL(int, __printf_chk, (int flag, const char *fmt, ...));

COBALT_DECL(int, __fprintf_chk, (FILE *fp, int flag, const char *fmt, ...));

COBALT_DECL(int, __vprintf_chk, (int flag, const char *fmt, va_list ap));

COBALT_DECL(int, __vfprintf_chk,
	(FILE *fp, int flag, const char *fmt, va_list ap));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_STDIO_H */
