/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include "helpers.h"

static int tidpipe[2], waitpipe[2];

static void *plain_thread(void *arg)
{
	struct timespec timeout = { .tv_nsec = 10000000 };
	sigset_t set, pending;
	siginfo_t info;
	pid_t tid;
	int ret;
	char c;

	/*
	 * We are not attached to the core, so the following requests
	 * should fail.
	 */
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	__Fcall_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EPERM);

	tid = gettid();
	__Tcall_errno_assert(ret, write(tidpipe[1], &tid, sizeof(tid)));
	__Tcall_errno_assert(ret, read(waitpipe[0], &c, 1));

	return NULL;
}

int main(int argc, char *argv[])
{
	union sigval value = { .sival_int = 42 };
	struct timespec timeout;
	sigset_t set, pending;
	int tfd, ret, sig;
	pthread_t plain;
	siginfo_t info;
	ssize_t len;
	char c = 0;
	pid_t tid;

	__Tcall_assert(tfd, evl_attach_self("signal-errors:%d", getpid()));

	__Tcall_errno_assert(ret, pipe(tidpipe));
	__Tcall_errno_assert(ret, pipe(waitpipe));
	new_thread(&plain, SCHED_OTHER, 0, plain_thread, NULL);
	__Tcall_errno_assert(len, read(tidpipe[0], &tid, sizeof(tid)));
	__Texpr_assert(len == sizeof(tid));

	/*
	 * The core is not supposed to know the plain thread as a
	 * possible signal target.
	 */
	__Fcall_assert(ret, __EVL(kill)(tid, SIGUSR1));
	__Texpr_assert(errno == ESRCH);
	__Fcall_assert(ret, __EVL(kill)(tid, 0));
	__Texpr_assert(errno == ESRCH);
	__Fcall_assert(ret, __EVL(sigqueue)(tid, SIGUSR1, value));
	__Texpr_assert(errno == ESRCH);

	__Tcall_errno_assert(len, write(waitpipe[1], &c, 1));
	pthread_join(plain, NULL);

	/*
	 * Signals should be delivered to a single thread. Processes
	 * cannot be targeted.
	 */
	__Fcall_assert(ret, __EVL(kill)(0, SIGUSR1));
	__Texpr_assert(errno == ESRCH);
	__Fcall_assert(ret, __EVL(kill)(-1, SIGUSR1));
	__Texpr_assert(errno == ESRCH);
	__Fcall_assert(ret, __EVL(kill)(-getpid(), SIGUSR1));
	__Texpr_assert(errno == ESRCH);

	__Tcall_errno_assert(ret, __EVL(kill)(getpid(), 0));
	__Fcall_assert(ret, __EVL(kill)(getpid(), -1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, __EVL(kill)(getpid(), SIGRTMAX + 1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, __EVL(sigqueue)(getpid(), SIGRTMAX + 1, value));
	__Texpr_assert(errno == EINVAL);

	/* Waiting on an empty set should be denied (not block indefinitly). */
	sigemptyset(&set);
	ret = __EVL(sigwait)(&set, &sig);
	__Texpr_assert(ret == EINVAL);
	__Fcall_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(errno == EINVAL);

	sigaddset(&set, SIGUSR1);
	timeout.tv_sec = 0;
	timeout.tv_nsec = 1000000000;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EINVAL);
	timeout.tv_nsec = -1;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EINVAL);

	/* No signal should be left pending at this point. */
	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigisemptyset(&pending));

	return 0;
}
