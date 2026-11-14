/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <string.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/signal.h>
#include <cobalt/signal.h>
#include "internal.h"

static inline int fail(int err)
{
	errno = err;

	return -1;
}

static __u64 sigset_mask(const sigset_t *set)
{
	__u64 mask = 0;
	int signo;

	for (signo = 1; signo <= EVL_SIGMAX; signo++) {
		if (sigismember(set, signo) > 0)
			mask |= 1ULL << (signo - 1);
	}

	return mask;
}

static void mask_sigset(__u64 mask, sigset_t *set)
{
	int signo;

	sigemptyset(set);

	for (signo = 1; signo <= EVL_SIGMAX; signo++) {
		if (mask & (1ULL << (signo - 1)))
			sigaddset(set, signo);
	}
}

static void fill_siginfo(const struct evl_siginfo *si, siginfo_t *info)
{
	memset(info, 0, sizeof(*info));
	info->si_signo = si->signo;
	info->si_code = si->code;
	info->si_errno = si->error;

	switch (si->code) {
	case SI_TIMER:
		info->si_timerid = si->tid;
		info->si_overrun = si->overrun;
		memcpy(&info->si_value, &si->value, sizeof(info->si_value));
		break;
	case SI_QUEUE:
	case SI_MESGQ:
		memcpy(&info->si_value, &si->value, sizeof(info->si_value));
		__fallthrough;
	case SI_USER:
		info->si_pid = si->pid;
		info->si_uid = si->uid;
	}
}

static int wait_signal(const sigset_t *set, siginfo_t *info,
		const struct timespec *timeout, int flags)
{
	struct evl_siginfo si;
	int ret;

	ret = evli_sigwait(sigset_mask(set), timeout, flags, &si);
	if (ret < 0)
		return ret;

	if (info)
		fill_siginfo(&si, info);

	return ret;
}

COBALT_IMPL(int, sigwait, (const sigset_t *__restrict set,
			int *__restrict sig))
{
	int ret;

	ret = wait_signal(set, NULL, NULL, 0);
	if (ret < 0)
		return -ret;

	*sig = ret;

	return 0;
}

COBALT_IMPL(int, sigwaitinfo, (const sigset_t *__restrict set,
			siginfo_t *__restrict info))
{
	int ret;

	ret = wait_signal(set, info, NULL, 0);

	return ret < 0 ? fail(-ret) : ret;
}

COBALT_IMPL(int, sigtimedwait, (const sigset_t *__restrict set,
				siginfo_t *__restrict info,
				const struct timespec *__restrict timeout))
{
	int ret = wait_signal(set, info, timeout, EVL_SIGWAIT_RELATIVE);

	return ret < 0 ? fail(-ret) : ret;
}

COBALT_IMPL(int, sigpending, (sigset_t *set))
{
	__u64 mask;
	int ret;

	if (evli_current() == EVL_NO_HANDLE)
		return fail(EPERM);

	ret = evli_sigpending(evli_current(), &mask);
	if (ret)
		return fail(-ret);

	mask_sigset(mask, set);

	return 0;
}

static int send_signal(pid_t pid, int sig, int code, __u64 value)
{
	fundle_t fundle;
	int ret;

	if (pid <= 0)
		return fail(ESRCH);

	fundle = __evl_cobalt_lookup_tid(pid);
	if (fundle == EVL_NO_HANDLE)
		return fail(ESRCH);

	ret = evli_sigsend(fundle, sig, code, value, EVL_SIG_GROUP);

	return ret ? fail(__evl_cobalt_thread_error(ret)) : 0;
}

COBALT_IMPL(int, kill, (pid_t pid, int sig))
{
	return send_signal(pid, sig, SI_USER, 0);
}

COBALT_IMPL(int, sigqueue, (pid_t pid, int sig, const union sigval value))
{
	__u64 v = 0;

	memcpy(&v, &value, sizeof(value));

	return send_signal(pid, sig, SI_QUEUE, v);
}
