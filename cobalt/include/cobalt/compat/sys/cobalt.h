/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_SYS_COBALT_H
#define _EVL_COBALT_COMPAT_SYS_COBALT_H

#include <sys/types.h>
#include <linux/types.h>

#define XNRELAX		0x00000080
#define XNWARN		0x00004000
#define XNWEAK		0x00020000

#define XNOBJECT_NAME_LEN	32

struct cobalt_threadstat {
	__u64 xtime;
	__u64 timeout;
	__u64 msw;
	__u64 csw;
	__u64 xsc;
	__u32 status;
	__u32 pf;
	__s32 cpu;
	__s32 cprio;
	char name[XNOBJECT_NAME_LEN];
	char personality[XNOBJECT_NAME_LEN];
};

#ifdef __cplusplus
extern "C" {
#endif

int cobalt_thread_stat(pid_t pid, struct cobalt_threadstat *stat);

void cobalt_thread_harden(void);

void cobalt_thread_relax(void);

int cobalt_thread_mode(void);

unsigned long long cobalt_read_ns(void);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_SYS_COBALT_H */
