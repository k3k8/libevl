/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <time.h>
#include <evl/clock.h>
#include <evl/thread.h>
#include <evl/thread-abi.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/compat/sys/cobalt.h>
#include "internal.h"

static int to_xnstatus(__u32 state)
{
	int status = 0;

	if (state & EVL_T_INBAND)
		status |= XNRELAX;
	if (state & EVL_T_WEAK)
		status |= XNWEAK;
	if (state & EVL_T_WOSS)
		status |= XNWARN;

	return status;
}

int cobalt_thread_stat(pid_t pid, struct cobalt_threadstat *stat)
{
	struct evl_thread_state statebuf;
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_tid(pid);
	if (fundle == EVL_NO_HANDLE)
		return -ESRCH;

	ret = evli_get_thread_state(fundle, &statebuf);
	if (ret)
		return ret == -ESTALE ? -ESRCH : ret;

	memset(stat, 0, sizeof(*stat));
	stat->xtime = statebuf.xtime;
	stat->msw = statebuf.isw;
	stat->csw = statebuf.csw;
	stat->xsc = statebuf.sc;
	stat->status = to_xnstatus(statebuf.state);
	stat->cpu = statebuf.cpu;
	stat->cprio = statebuf.eattrs.sched_priority;

	return 0;
}

void cobalt_thread_harden(void)
{
	evl_switch_oob();
}

void cobalt_thread_relax(void)
{
	evl_switch_inband();
}

int cobalt_thread_mode(void)
{
	return to_xnstatus(evli_current_mode());
}

unsigned long long cobalt_read_ns(void)
{
	struct timespec ts;

	evl_read_clock(EVL_CLOCK_MONOTONIC, &ts);

	return ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}
