/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <stdarg.h>
#include <evl/intrinsics/syslog.h>
#include <cobalt/syslog.h>
#include "internal.h"

COBALT_IMPL(void, openlog, (const char *ident, int option, int facility))
{
	evli_openlog(ident, option, facility);
}

COBALT_IMPL(void, closelog, (void))
{
	evli_closelog();
}

COBALT_IMPL(int, setlogmask, (int mask))
{
	return evli_setlogmask(mask);
}

COBALT_IMPL(void, vsyslog, (int priority, const char *fmt, va_list ap))
{
	evli_vsyslog(priority, fmt, ap);
}

COBALT_IMPL(void, syslog, (int priority, const char *fmt, ...))
{
	va_list ap;

	va_start(ap, fmt);
	evli_vsyslog(priority, fmt, ap);
	va_end(ap);
}

COBALT_IMPL(void, __vsyslog_chk, (int priority, int flag,
				const char *fmt, va_list ap))
{
	evli_vsyslog(priority, fmt, ap);
}

COBALT_IMPL(void, __syslog_chk, (int priority, int flag,
				const char *fmt, ...))
{
	va_list ap;

	va_start(ap, fmt);
	evli_vsyslog(priority, fmt, ap);
	va_end(ap);
}
