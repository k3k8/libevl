/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2018 Philippe Gerum  <rpm@xenomai.org>
 */

#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <memory.h>
#include <valgrind/valgrind.h>
#include <evl/sys.h>
#include <evl/version.h>
#include <evl/net/device.h>
#include <evl/signal-abi.h>
#include <evl/intrinsics/sys.h>
#include <sys/types.h>
#include <asm/evl/vdso.h>
#include "parse_vdso.h"
#include "internal.h"

static pthread_once_t init_once = PTHREAD_ONCE_INIT;

static pthread_once_t atfork_once = PTHREAD_ONCE_INIT;

static int init_status;

static void atfork_reinit(void)
{
	__evl_detach_clocks();
	init_once = PTHREAD_ONCE_INIT;
}

static void do_atfork_once(void)
{
	pthread_atfork(NULL, NULL, atfork_reinit);
}

static void resolve_vdso_calls(void)
{
	/*
	 * We have no vDSO if running on Valgrind, always use fallback
	 * calls.
	 */
	if (RUNNING_ON_VALGRIND)
		return;

	evl_init_vdso();

	__evl_clock_gettime = evl_request_vdso(__EVL_VDSO_KVERSION,
					__EVL_VDSO_GETTIME);
}

static int do_init(void)
{
	int ret;

	resolve_vdso_calls();

	ret = evli_init();
	if (ret)
		return ret;

	ret = __evl_attach_clocks();
	if (ret)
		return ret;

	pthread_once(&atfork_once, do_atfork_once);
	__evl_setup_proxies();

	return 0;
}

static void do_init_once(void)
{
	init_status = do_init();
}

#define raw_write_out(__msg)					\
	do {							\
		int __ret;					\
		__ret = write(1, __msg , strlen(__msg));	\
		(void)__ret;					\
	} while (0)

static const char *sigdebug_msg[] = {
	[EVL_HMDIAG_SIGDEMOTE] = "switched inband (signal)\n",
	[EVL_HMDIAG_SYSDEMOTE] = "switched inband (syscall)\n",
	[EVL_HMDIAG_EXDEMOTE] = "switched inband (fault)\n",
	[EVL_HMDIAG_LKDEPEND] = "switched inband while holding mutex\n",
	[EVL_HMDIAG_WATCHDOG] = "watchdog triggered\n",
	[EVL_HMDIAG_LKIMBALANCE] = "mutex lock/unlock imbalance\n",
	[EVL_HMDIAG_LKSLEEP] = "attempt to sleep while holding a mutex\n",
	[EVL_HMDIAG_STAGEX] = "locked out from out-of-band stage (stax)\n",
};

/* A basic SIGDEBUG handler which only prints out the cause. */

void evl_sigdebug_handler(int sig, siginfo_t *si, void *ctxt)
{
	if (sigdebug_marked(si)) {
		switch (sigdebug_cause(si)) {
		case EVL_HMDIAG_SIGDEMOTE:
		case EVL_HMDIAG_SYSDEMOTE:
		case EVL_HMDIAG_EXDEMOTE:
		case EVL_HMDIAG_LKDEPEND:
		case EVL_HMDIAG_WATCHDOG:
		case EVL_HMDIAG_LKIMBALANCE:
		case EVL_HMDIAG_LKSLEEP:
		case EVL_HMDIAG_STAGEX:
			raw_write_out(sigdebug_msg[sigdebug_cause(si)]);
			break;
		}
	}
}

int evl_init(void)
{
	pthread_once(&init_once, do_init_once);

	return init_status;
}

unsigned int evl_detect_fpu(void)
{
	if (evl_init())
		return 0;

	return evli_detect_fpu();
}

int evl_create_element(const char *type, const char *name,
		void *attrs, int clone_flags,
		struct evl_element_ids *eids)
{
	return evli_create_element(type, name, attrs, clone_flags, eids);
}

int evl_open_element_vargs(const char *type,
		const char *fmt, va_list ap)
{
	return evli_open_element_vargs(type, O_RDWR, fmt, ap);
}

int evl_open_element(const char *type, const char *fmt, ...)
{
	va_list ap;
	int efd;

	va_start(ap, fmt);
	efd = evl_open_element_vargs(type, fmt, ap);
	va_end(ap);

	return efd;
}

int evl_open_raw(const char *type)
{
	return evli_open_raw(type);
}
