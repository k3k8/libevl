/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_SYS_IOCTL_H
#define _EVL_COBALT_COMPAT_SYS_IOCTL_H

#include <sys/ioctl.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, ioctl, (int fd, unsigned long request, ...));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_SYS_IOCTL_H */
