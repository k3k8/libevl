/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2024 Philippe Gerum  <rpm@xenomai.org>
 */

#include <evl/sys.h>
#include "internal.h"

/*
 * Serializes the lazy creation of statically initialized objects.
 * Creating the core element requires in-band syscalls anyway, so
 * blocking on a regular lock there costs nothing more. We can't spin
 * on some magic word from the out-of-band stage: an oob spinner would
 * starve the in-band creator on the same CPU.
 */
pthread_mutex_t __evl_cobalt_lazy_init_lock = PTHREAD_MUTEX_INITIALIZER;

int __evl_cobalt_init(void)
{
	return evl_init();
}
