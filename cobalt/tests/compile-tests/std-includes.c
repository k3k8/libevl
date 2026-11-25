/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <fcntl.h>
#include <mqueue.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/timerfd.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char *argv[])
{
	struct itimerspec its = { 0 };
	struct timespec now;
	struct timeval tv;
	sem_t sem;
	mqd_t mqd;
	int tfd;

	__EVL(pthread_mutex_lock)(&lock);
	__EVL(sched_yield)();
	__EVL(sem_init)(&sem, 0, 0);
	__EVL(clock_gettime)(CLOCK_MONOTONIC, &now);
	__EVL(gettimeofday)(&tv, NULL);
	__EVL(usleep)(1000);
	__EVL(sleep)(1);
	mqd = __EVL(mq_open)("/std-includes", O_RDWR);
	__EVL(mq_close)(mqd);
	__EVL(kill)(0, 0);
	__EVL(pthread_kill)(pthread_self(), 0);
	__EVL(printf)("%d\n", argc);
	__EVL(syslog)(LOG_INFO, "%s", argv[0]);
	tfd = __EVL(timerfd_create)(CLOCK_MONOTONIC, 0);
	__EVL(timerfd_settime)(tfd, 0, &its, NULL);
	__EVL(pthread_mutex_unlock)(&lock);

	return 0;
}
