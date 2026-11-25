/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_UNISTD_H
#define _EVL_COBALT_COMPAT_UNISTD_H

#include <unistd.h>
#include <sys/types.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(ssize_t, read, (int fd, void *buf, size_t count));

COBALT_DECL(ssize_t, write, (int fd, const void *buf, size_t count));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_UNISTD_H */
