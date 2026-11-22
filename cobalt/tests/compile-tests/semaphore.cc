/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/semaphore.h>

int main(int argc, char *argv[])
{
	struct timespec timeout;
	sem_t sem;
	int value;

	__EVL(sem_init)(&sem, 0, 1);
	__EVL(sem_post)(&sem);
	__EVL(sem_wait)(&sem);
	clock_gettime(CLOCK_REALTIME, &timeout);
	__EVL(sem_timedwait)(&sem, &timeout);
	__EVL(sem_clockwait)(&sem, CLOCK_MONOTONIC, &timeout);
	__EVL(sem_trywait)(&sem);
	__EVL(sem_getvalue)(&sem, &value);
	__EVL(sem_destroy)(&sem);

	return 0;
}
