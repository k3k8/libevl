/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SYSLOG_H
#define _EVL_COBALT_SYSLOG_H

#include <syslog.h>
#include <stdarg.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(void, openlog, (const char *ident, int option, int facility));

COBALT_DECL(void, closelog, (void));

COBALT_DECL(int, setlogmask, (int mask));

COBALT_DECL(void, syslog, (int priority, const char *fmt, ...));

COBALT_DECL(void, vsyslog, (int priority, const char *fmt, va_list ap));

COBALT_DECL(void, __syslog_chk, (int priority, int flag, const char *fmt, ...));

COBALT_DECL(void, __vsyslog_chk,
	(int priority, int flag, const char *fmt, va_list ap));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SYSLOG_H */
