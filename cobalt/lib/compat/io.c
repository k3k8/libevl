/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <evl/syscall.h>
#include <cobalt/compat/unistd.h>
#include <cobalt/compat/sys/ioctl.h>
#include "internal.h"

COBALT_IMPL(ssize_t, read, (int fd, void *buf, size_t count))
{
	ssize_t ret;

	ret = oob_read(fd, buf, count);
	if (ret < 0 && errno == EBADF)
		return read(fd, buf, count);

	return ret;
}

COBALT_IMPL(ssize_t, write, (int fd, const void *buf, size_t count))
{
	ssize_t ret;

	ret = oob_write(fd, buf, count);
	if (ret < 0 && errno == EBADF)
		return write(fd, buf, count);

	return ret;
}

COBALT_IMPL(int, ioctl, (int fd, unsigned long request, ...))
{
	va_list ap;
	long arg;
	int ret;

	va_start(ap, request);
	arg = va_arg(ap, long);
	va_end(ap);

	ret = oob_ioctl(fd, request, arg);
	if (ret < 0 && errno == EBADF)
		return ioctl(fd, request, arg);

	return ret;
}
