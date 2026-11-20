/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <cobalt/pthread.h>
#include <cobalt/semaphore.h>
#include <cobalt/mqueue.h>
#include <cobalt/time.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct timespec now, timeout, delay;
	pthread_mutex_t lock;
	pthread_cond_t cond;
	struct sigevent sev;
	struct mq_attr attr;
	unsigned int prio;
	mqd_t mqd, nbmqd;
	int ret, msg = 42;
	char name[64];
	timer_t timer;
	ssize_t len;
	sem_t sem;

	/*
	 * This thread is not attached to the core, so it may create
	 * objects but should not be allowed to block on them.
	 */
	__Texpr_assert(__EVL(pthread_mutex_init)(&lock, NULL) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&cond, NULL) == 0);
	__Tcall_errno_assert(ret, __EVL(sem_init)(&sem, 0, 0));
	snprintf(name, sizeof(name), "/pthread-unattached:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = 1;
	attr.mq_msgsize = sizeof(int);
	attr.mq_curmsgs = 0;
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL,
						0600, &attr));
	__Tcall_errno_assert(nbmqd, __EVL(mq_open)(name, O_RDWR|O_NONBLOCK));
	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &now));
	timespec_add_ns(&timeout, &now, 10000000);

	/* The core tracks mutex owners, expect the mutex calls to fail. */
	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&lock) == EPERM);
	ret = __EVL(pthread_mutex_timedlock)(&lock, &timeout);
	__Texpr_assert(ret == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == EPERM);

	__Texpr_assert(__EVL(pthread_cond_wait)(&cond, &lock) == EPERM);
	ret = __EVL(pthread_cond_timedwait)(&cond, &lock, &timeout);
	__Texpr_assert(ret == EPERM);

	__Fcall_assert(ret, __EVL(sem_wait)(&sem));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(ret, __EVL(sem_timedwait)(&sem, &timeout));
	__Texpr_assert(errno == EPERM);

	/*
	 * An unattached caller may not use a blocking queue, even if the
	 * call itself would not block.
	 */
	__Fcall_assert(ret, __EVL(mq_send)(mqd, (char *)&msg, sizeof(msg), 0));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(len, __EVL(mq_timedreceive)(mqd, (char *)&msg,
						sizeof(msg), &prio, &timeout));
	__Texpr_assert(errno == EPERM);

	/* We expect a non-blocking descriptor to work though. */
	__Tcall_errno_assert(ret, __EVL(mq_send)(nbmqd, (char *)&msg,
						sizeof(msg), 0));
	__Fcall_assert(len, __EVL(mq_receive)(mqd, (char *)&msg,
						sizeof(msg), &prio));
	__Texpr_assert(errno == EPERM);
	msg = 0;
	__Tcall_errno_assert(len, __EVL(mq_receive)(nbmqd, (char *)&msg,
						sizeof(msg), &prio));
	__Texpr_assert(len == sizeof(msg) && msg == 42);
	__Fcall_assert(len, __EVL(mq_receive)(nbmqd, (char *)&msg,
						sizeof(msg), &prio));
	__Texpr_assert(errno == EAGAIN);

	/*
	 * A signal notification needs a target thread known to the
	 * core, which the caller is not.
	 */
	memset(&sev, 0, sizeof(sev));
	sev.sigev_notify = SIGEV_SIGNAL;
	sev.sigev_signo = SIGUSR1;
	__Fcall_assert(ret, __EVL(mq_notify)(mqd, &sev));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(ret, __EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timer));
	__Texpr_assert(errno == EPERM);

	/* Sleeping should be refused too. */
	delay.tv_sec = 0;
	delay.tv_nsec = 1000000;
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC, 0, &delay, NULL);
	__Texpr_assert(ret == EPERM);
	__Fcall_assert(ret, __EVL(nanosleep)(&delay, NULL));
	__Texpr_assert(errno == EPERM);
	__Fcall_assert(ret, __EVL(usleep)(1000));
	__Texpr_assert(errno == EPERM);

	errno = 0;
	__Texpr_assert(__EVL(sleep)(1) == 1 && errno == EPERM);

	__Tcall_errno_assert(ret, __EVL(mq_close)(nbmqd));
	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));
	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&sem));
	__Texpr_assert(__EVL(pthread_cond_destroy)(&cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&lock) == 0);

	return 0;
}
