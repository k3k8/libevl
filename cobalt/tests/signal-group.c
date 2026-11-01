/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include <cobalt/semaphore.h>
#include <cobalt/time.h>
#include "helpers.h"

struct test_context {
	siginfo_t info;
	sem_t done;
};

static void *sig_waiter(void *arg)
{
	struct test_context *p = arg;
	sigset_t set;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("signal-group-waiter:%d",
					getpid()));

	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &p->info));
	__Texpr_assert(ret == SIGUSR1);
	__Tcall_errno_assert(ret, __EVL(sem_post)(&p->done));

	return NULL;
}

int main(int argc, char *argv[])
{
	union sigval value = { .sival_int = 42 };
	sigset_t set, pending;
	struct test_context c;
	pthread_t waiter;
	siginfo_t info;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("signal-group:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.done, 0, 0));
	new_thread(&waiter, SCHED_FIFO, 1, sig_waiter, &c);

	/*
	 * Nobody waits for SIGUSR2, so it should stay pending for the
	 * process, where any thread may collect it.
	 */
	__Tcall_errno_assert(ret, __EVL(kill)(getpid(), SIGUSR2));
	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigismember(&pending, SIGUSR2) == 1);
	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(ret == SIGUSR2);

	/*
	 * Once the waiter sleeps on SIGUSR1, we expect the core to hand
	 * the signal over to it instead of leaving it pending. Until then,
	 * collect the signal ourselves and retry.
	 */
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	for (;;) {
		__Tcall_errno_assert(ret,
				__EVL(sigqueue)(getpid(), SIGUSR1, value));
		__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
		if (!sigismember(&pending, SIGUSR1))
			break;
		__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
		__Texpr_assert(ret == SIGUSR1);
		__Tcall_errno_assert(ret, __EVL(usleep)(1000));
	}

	__Tcall_errno_assert(ret, __EVL(sem_wait)(&c.done));
	__Texpr_assert(c.info.si_signo == SIGUSR1);
	__Texpr_assert(c.info.si_code == SI_QUEUE);
	__Texpr_assert(c.info.si_value.sival_int == 42);
	__Texpr_assert(c.info.si_pid == getpid());

	pthread_join(waiter, NULL);

	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigisemptyset(&pending));

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.done));

	return 0;
}
