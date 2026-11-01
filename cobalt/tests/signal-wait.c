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
#include "helpers.h"

struct test_context {
	sem_t ready;
	pid_t tid;
};

static void *sig_receiver(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd, sig;
	siginfo_t info;
	sigset_t set;

	__Tcall_assert(tfd, evl_attach_self("signal-wait-receiver:%d",
					getpid()));
	p->tid = gettid();
	__Tcall_errno_assert(ret, __EVL(sem_post)(&p->ready));

	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_signo == SIGUSR1);
	__Texpr_assert(info.si_code == SI_QUEUE);
	__Texpr_assert(info.si_value.sival_int == 42);
	__Texpr_assert(info.si_pid == getpid());
	__Texpr_assert(info.si_uid == getuid());

	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(ret == SIGUSR2);
	__Texpr_assert(info.si_signo == SIGUSR2);
	__Texpr_assert(info.si_code == SI_USER);
	__Texpr_assert(info.si_pid == getpid());
	__Texpr_assert(info.si_uid == getuid());

	sigemptyset(&set);
	sigaddset(&set, SIGRTMIN);
	sig = 0;
	ret = __EVL(sigwait)(&set, &sig);
	__Texpr_assert(ret == 0);
	__Texpr_assert(sig == SIGRTMIN);

	return NULL;
}

int main(int argc, char *argv[])
{
	union sigval value = { .sival_int = 42 };
	struct test_context c;
	pthread_t receiver;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("signal-wait:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.ready, 0, 0));
	new_thread(&receiver, SCHED_FIFO, 1, sig_receiver, &c);
	__Tcall_errno_assert(ret, __EVL(sem_wait)(&c.ready));

	/*
	 * Unlike with the in-band kill(), a signal sent to a tid should
	 * be directed to that very thread.
	 */
	__Tcall_errno_assert(ret, __EVL(kill)(c.tid, 0));
	__Tcall_errno_assert(ret, __EVL(sigqueue)(c.tid, SIGUSR1, value));
	__Tcall_errno_assert(ret, __EVL(kill)(c.tid, SIGUSR2));
	value.sival_int = 7;
	__Tcall_errno_assert(ret, __EVL(sigqueue)(c.tid, SIGRTMIN, value));

	pthread_join(receiver, NULL);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.ready));

	return 0;
}
