/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_UNISTD_H
#define _EVL_COBALT_UNISTD_H

#include <unistd.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(unsigned int, sleep, (unsigned int seconds));

COBALT_DECL(int, usleep, (useconds_t usec));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_UNISTD_H */
