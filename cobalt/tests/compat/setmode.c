/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/syscall.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <unistd.h>
#include <evl/thread.h>
#include <evl/signal-abi.h>
#include <cobalt/compat/pthread.h>
#include "helpers.h"

static volatile int sigdebug_cause_seen;

static void sigdebug_handler(int sig, siginfo_t *si, void *context)
{
	sigdebug_cause_seen = sigdebug_cause(si);
}

static bool warnsw_enabled(int tfd)
{
	struct evl_thread_state statebuf;
	int ret;

	__Tcall_assert(ret, evl_get_state(tfd, &statebuf));

	return !!(statebuf.state & EVL_T_WOSS);
}

int main(int argc, char *argv[])
{
	struct sched_param param;
	struct sigaction sa;
	int tfd, ret, mode;

	/* Invalid since the caller is not attached to the core. */
	__Texpr_assert(pthread_setmode_np(0, PTHREAD_WARNSW, NULL) == EPERM);

	/* A weak thread would not be warned about switching in-band. */
	param.sched_priority = 1;
	__Texpr_assert(pthread_setschedparam(pthread_self(),
					SCHED_FIFO, &param) == 0);

	__Tcall_assert(tfd, evl_attach_self("compat-setmode:%d", getpid()));

	sigemptyset(&sa.sa_mask);
	sa.sa_sigaction = sigdebug_handler;
	sa.sa_flags = SA_SIGINFO;
	__Tcall_errno_assert(ret, sigaction(SIGDEBUG, &sa, NULL));

	__Texpr_assert(pthread_setmode_np(0, PTHREAD_WARNSW, &mode) == 0);
	__Texpr_assert(mode == 0);
	__Texpr_assert(warnsw_enabled(tfd));

	/* Leaving the out-of-band stage should raise SIGDEBUG now. */
	__Tcall_assert(ret, evl_switch_oob());
	syscall(SYS_gettid);
	__Texpr_assert(sigdebug_cause_seen == EVL_HMDIAG_SYSDEMOTE);

	__Texpr_assert(pthread_setmode_np(PTHREAD_WARNSW, 0, &mode) == 0);
	__Texpr_assert(mode == PTHREAD_WARNSW);
	__Texpr_assert(!warnsw_enabled(tfd));

	/* There is no ugly scheduler lock (unsupported). */
	ret = pthread_setmode_np(0, PTHREAD_LOCK_SCHED, NULL);
	__Texpr_assert(ret == ENOTSUP);
	__Texpr_assert(pthread_setmode_np(0, 0x1, NULL) == EINVAL);
	/* Empty masks yield nop, only reporting the current mode. */
	__Texpr_assert(pthread_setmode_np(0, 0, &mode) == 0);
	__Texpr_assert(mode == 0);

	return 0;
}
