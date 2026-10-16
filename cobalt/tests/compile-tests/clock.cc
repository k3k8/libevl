/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/time.h>

int main(int argc, char *argv[])
{
	struct timespec ts, rem;
	struct timeval tv;
	time_t now;

	__EVL(clock_getres)(CLOCK_MONOTONIC, &ts);
	__EVL(clock_gettime)(CLOCK_MONOTONIC, &ts);
	__EVL(clock_settime)(CLOCK_REALTIME, &ts);
	__EVL(clock_nanosleep)(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
	__EVL(clock_nanosleep)(CLOCK_MONOTONIC, 0, &ts, &rem);
	__EVL(nanosleep)(&ts, &rem);
	__EVL(sleep)(1);
	__EVL(usleep)(1000);
	__EVL(gettimeofday)(&tv, NULL);
	now = __EVL(time)(NULL);
	__EVL(time)(&now);

	return 0;
}
