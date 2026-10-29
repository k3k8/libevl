/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <evl/intrinsics/stdio.h>
#include <cobalt/stdio.h>
#include "internal.h"

static int print_stream(FILE *fp, const char *fmt, va_list ap)
{
	/*
	 * NOTE: output goes straight to the proxy associated to the
	 * stream without transiting via the stdio buffer.
	 */
	ssize_t ret = evli_vprint_stream(fp, fmt, ap);

	if (ret < 0) {
		errno = -ret;
		return -1;
	}

	return (int)ret;
}

COBALT_IMPL(int, vfprintf, (FILE *fp, const char *fmt, va_list ap))
{
	return print_stream(fp, fmt, ap);
}

COBALT_IMPL(int, vprintf, (const char *fmt, va_list ap))
{
	return print_stream(stdout, fmt, ap);
}

COBALT_IMPL(int, fprintf, (FILE *fp, const char *fmt, ...))
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = print_stream(fp, fmt, ap);
	va_end(ap);

	return ret;
}

COBALT_IMPL(int, printf, (const char *fmt, ...))
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = print_stream(stdout, fmt, ap);
	va_end(ap);

	return ret;
}

COBALT_IMPL(int, __vfprintf_chk, (FILE *fp, int flag,
				const char *fmt, va_list ap))
{
	return print_stream(fp, fmt, ap);
}

COBALT_IMPL(int, __vprintf_chk, (int flag, const char *fmt, va_list ap))
{
	return print_stream(stdout, fmt, ap);
}

COBALT_IMPL(int, __fprintf_chk, (FILE *fp, int flag, const char *fmt, ...))
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = print_stream(fp, fmt, ap);
	va_end(ap);

	return ret;
}

COBALT_IMPL(int, __printf_chk, (int flag, const char *fmt, ...))
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = print_stream(stdout, fmt, ap);
	va_end(ap);

	return ret;
}

COBALT_IMPL(int, fputs, (const char *s, FILE *fp))
{
	ssize_t ret = evli_write_stream(fp, s, strlen(s));

	if (ret < 0) {
		errno = -ret;
		return EOF;
	}

	return 1;
}

COBALT_IMPL(int, puts, (const char *s))
{
	ssize_t ret = evli_puts_stream(stdout, s);

	if (ret < 0) {
		errno = -ret;
		return EOF;
	}

	return 1;
}

COBALT_IMPL(int, fputc, (int c, FILE *fp))
{
	unsigned char ch = c;
	ssize_t ret;

	ret = evli_write_stream(fp, &ch, 1);
	if (ret < 0) {
		errno = -ret;
		return EOF;
	}

	return ch;
}

COBALT_IMPL(int, putchar, (int c))
{
	return __COBALT(fputc)(c, stdout);
}

COBALT_IMPL(size_t, fwrite, (const void *ptr, size_t size,
			size_t nmemb, FILE *fp))
{
	ssize_t ret;

	if (size == 0 || nmemb == 0)
		return 0;

	ret = evli_write_stream(fp, ptr, size * nmemb);
	if (ret < 0) {
		errno = -ret;
		return 0;
	}

	return ret / size;
}

COBALT_IMPL(int, fclose, (FILE *fp))
{
	evli_detach_stream(fp);

	return fclose(fp);
}
