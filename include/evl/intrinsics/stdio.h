/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_STDIO_H
#define _EVL_INTRINSINCS_STDIO_H

#include <stdarg.h>
#include <stdio.h>
#include <sys/types.h>
#include <evl/compiler.h>

#ifdef __cplusplus
extern "C" {
#endif

int evli_attach_stream(FILE *fp);

int evli_detach_stream(FILE *fp);

int evli_stream_fd(FILE *fp);

ssize_t evli_write_stream(FILE *fp,
			const void *buf, size_t count);

ssize_t evli_puts_stream(FILE *fp, const char *s);

ssize_t evli_vprint_stream(FILE *fp,
			const char *fmt, va_list ap);

ssize_t evli_print_stream(FILE *fp,
			const char *fmt, ...) __check_printf(2, 3);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_STDIO_H */
