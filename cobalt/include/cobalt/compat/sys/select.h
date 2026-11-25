/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_SYS_SELECT_H
#define _EVL_COBALT_COMPAT_SYS_SELECT_H

#include <sys/select.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, select,
	(int nfds, fd_set *__restrict readfds,
		fd_set *__restrict writefds,
		fd_set *__restrict exceptfds,
		struct timeval *__restrict timeout));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_SYS_SELECT_H */
