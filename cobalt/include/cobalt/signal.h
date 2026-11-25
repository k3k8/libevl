/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SIGNAL_H
#define _EVL_COBALT_SIGNAL_H

#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, sigwait, (const sigset_t *__restrict set, int *__restrict sig));

COBALT_DECL(int, sigwaitinfo,
	(const sigset_t *__restrict set, siginfo_t *__restrict info));

COBALT_DECL(int, sigtimedwait,
	(const sigset_t *__restrict set, siginfo_t *__restrict info,
		const struct timespec *__restrict timeout));

COBALT_DECL(int, sigpending, (sigset_t *set));

COBALT_DECL(int, kill, (pid_t pid, int sig));

COBALT_DECL(int, sigqueue, (pid_t pid, int sig, const union sigval value));

COBALT_DECL(int, pthread_kill, (pthread_t ptid, int sig));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SIGNAL_H */
