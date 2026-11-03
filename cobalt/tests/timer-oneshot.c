/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include <cobalt/time.h>
#include "helpers.h"

#define DELAY_NS	5000000

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 1 }, now;
	struct itimerspec its, oits;
	struct sigevent sev;
	siginfo_t info;
	timer_t timerid;
	int tfd, ret;
	sigset_t set;

	__Tcall_assert(tfd, evl_attach_self("timer-oneshot:%d", getpid()));

	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	sev.sigev_notify = SIGEV_SIGNAL;
	sev.sigev_signo = SIGUSR1;
	sev.sigev_value.sival_int = 42;
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));

	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = DELAY_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, &oits));
	__Texpr_assert(oits.it_value.tv_sec == 0 && oits.it_value.tv_nsec == 0);
	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec > 0 &&
		its.it_value.tv_nsec <= DELAY_NS);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_signo == SIGUSR1);
	__Texpr_assert(info.si_code == SI_TIMER);
	__Texpr_assert(info.si_value.sival_int == 42);
	/* We expect a one-shot timer to be disarmed once fired. */
	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_MONOTONIC, &now));
	timespec_add_ns(&its.it_value, &now, DELAY_NS);
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, TIMER_ABSTIME,
						&its, NULL));
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_code == SI_TIMER);
	__Texpr_assert(info.si_value.sival_int == 42);

	its.it_value.tv_sec = 1;
	its.it_value.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	/* Disarming a pending timer should report the time left. */
	its.it_value.tv_sec = 0;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, &oits));
	__Texpr_assert(oits.it_value.tv_sec > 0 || oits.it_value.tv_nsec > 0);
	__Texpr_assert(oits.it_value.tv_sec < 1 ||
		(oits.it_value.tv_sec == 1 && oits.it_value.tv_nsec == 0));
	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);
	/* Since the timer never fired, no signal should be sent. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 10000000;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));
	/* The timer id must appear as invalid once deleted. */
	__Fcall_assert(ret, __EVL(timer_delete)(timerid));
	__Texpr_assert(errno == EINVAL);

	/* In absence of signal spec in sigevent, SIGALRM is the default. */
	sigemptyset(&set);
	sigaddset(&set, SIGALRM);
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_REALTIME, NULL, &timerid));
	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = DELAY_NS;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	timeout.tv_sec = 1;
	timeout.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGALRM);
	__Texpr_assert(info.si_code == SI_TIMER);
	__Texpr_assert(info.si_value.sival_int == (int)(intptr_t)timerid);
	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));

	return 0;
}
