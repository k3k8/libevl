/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_SYSLOG_H
#define _EVL_INTRINSINCS_SYSLOG_H

#include <stdarg.h>
#include <sys/types.h>
#include <evl/compiler.h>

#ifdef __cplusplus
extern "C" {
#endif

int evli_openlog(const char *ident, int option, int facility);

int evli_closelog(void);

int evli_setlogmask(int mask);

ssize_t evli_vsyslog(int priority,
		const char *fmt, va_list ap);

ssize_t evli_syslog(int priority,
		const char *fmt, ...) __check_printf(2, 3);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_SYSLOG_H */
