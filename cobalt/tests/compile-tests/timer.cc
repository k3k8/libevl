/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/time.h>

int main(int argc, char *argv[])
{
	struct itimerspec value, ovalue;
	timer_t timerid = NULL;
	struct sigevent sev;

	__EVL(timer_create)(CLOCK_MONOTONIC, NULL, &timerid);
	sev.sigev_notify = SIGEV_SIGNAL;
	sev.sigev_signo = SIGRTMIN;
	sev.sigev_value.sival_int = 42;
	__EVL(timer_create)(CLOCK_REALTIME, &sev, &timerid);
	sev.sigev_notify = SIGEV_THREAD_ID;
	sev.sigev_notify_thread_id = 0;
	__EVL(timer_create)(CLOCK_REALTIME, &sev, &timerid);
	value.it_value.tv_sec = 1;
	value.it_value.tv_nsec = 0;
	value.it_interval.tv_sec = 0;
	value.it_interval.tv_nsec = 500000000;
	__EVL(timer_settime)(timerid, 0, &value, &ovalue);
	__EVL(timer_settime)(timerid, TIMER_ABSTIME, &value, NULL);
	__EVL(timer_gettime)(timerid, &value);
	__EVL(timer_getoverrun)(timerid);
	__EVL(timer_delete)(timerid);

	return 0;
}
