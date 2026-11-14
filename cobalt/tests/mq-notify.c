/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include <cobalt/time.h>
#include <cobalt/mqueue.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 1 };
	struct sigevent sev;
	struct mq_attr attr;
	siginfo_t info;
	char name[64];
	int tfd, ret;
	sigset_t set;
	ssize_t len;
	mqd_t mqd;

	__Tcall_assert(tfd, evl_attach_self("mq-notify:%d", getpid()));

	snprintf(name, sizeof(name), "/mq-notify:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = 4;
	attr.mq_msgsize = sizeof(int);
	attr.mq_curmsgs = 0;
	__Tcall_errno_assert(mqd,
			__EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL|O_NONBLOCK,
				0600, &attr));
	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));

	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	sev.sigev_notify = SIGEV_THREAD_ID;
	sev.sigev_signo = SIGUSR1;
	sev.sigev_value.sival_int = 42;
	sev.sigev_notify_thread_id = gettid();
	__Tcall_errno_assert(ret, __EVL(mq_notify)(mqd, &sev));
	/* Only one registration should be allowed at a time. */
	__Fcall_assert(ret, __EVL(mq_notify)(mqd, &sev));
	__Texpr_assert(errno == EBUSY);

	/*
	 * We expect the core to signal us when a message reaches the
	 * empty queue.
	 */
	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, (char *)&tfd,
						sizeof(tfd), 0));
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_code == SI_MESGQ);
	__Texpr_assert(info.si_value.sival_int == 42);
	__Texpr_assert(info.si_pid == getpid());

	/*
	 * The core should have dropped the registration after
	 * notifying us, so we may register again. Since the queue is
	 * not empty, we should not be notified of the next incoming
	 * message though.
	 */
	__Tcall_errno_assert(ret, __EVL(mq_notify)(mqd, &sev));
	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, (char *)&tfd,
						sizeof(tfd), 0));
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	/* Check that removing the registration stops the notifications. */
	__Tcall_errno_assert(len, __EVL(mq_receive)(mqd, (char *)&ret,
						sizeof(ret), NULL));
	__Tcall_errno_assert(len, __EVL(mq_receive)(mqd, (char *)&ret,
						sizeof(ret), NULL));
	/* Make sure to empty the queue, then disable notifications. */
	__Tcall_errno_assert(ret, __EVL(mq_notify)(mqd, NULL));
	/* We should not receive any signal for the sending above. */
	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, (char *)&tfd,
						sizeof(tfd), 0));
	timeout.tv_sec = 0;
	timeout.tv_nsec = 10000000;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	/* SIGEV_THREAD should not be accepted (unsupported). */
	sev.sigev_notify = SIGEV_THREAD;
	__Fcall_assert(ret, __EVL(mq_notify)(mqd, &sev));
	__Texpr_assert(errno == EINVAL);

	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));

	return 0;
}
