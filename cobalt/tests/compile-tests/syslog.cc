/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cstdarg>
#include <cobalt/syslog.h>

static void vlog(int priority, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	__EVL(vsyslog)(priority, fmt, ap);
	va_end(ap);
	va_start(ap, fmt);
	__EVL(__vsyslog_chk)(priority, 1, fmt, ap);
	va_end(ap);
}

int main(int argc, char *argv[])
{
	int mask;

	__EVL(openlog)(argv[0], LOG_PID|LOG_PERROR, LOG_USER);
	mask = __EVL(setlogmask)(LOG_UPTO(LOG_INFO));
	__EVL(syslog)(LOG_INFO, "%d args", argc);
	__EVL(__syslog_chk)(LOG_INFO, 1, "%d args", argc);
	vlog(LOG_DEBUG, "%d args", argc);
	__EVL(closelog)();

	return mask;
}
