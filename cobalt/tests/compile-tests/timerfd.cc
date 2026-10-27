/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/sys/timerfd.h>

int main(int argc, char *argv[])
{
	struct itimerspec value, ovalue;
	int fd;

	fd = __EVL(timerfd_create)(CLOCK_MONOTONIC, TFD_NONBLOCK|TFD_CLOEXEC);
	value.it_value.tv_sec = 1;
	value.it_value.tv_nsec = 0;
	value.it_interval.tv_sec = 0;
	value.it_interval.tv_nsec = 500000000;
	__EVL(timerfd_settime)(fd, 0, &value, &ovalue);
	__EVL(timerfd_settime)(fd, TFD_TIMER_ABSTIME, &value, NULL);
	__EVL(timerfd_gettime)(fd, &value);

	return 0;
}
