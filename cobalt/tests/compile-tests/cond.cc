/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/cond.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t static_cond = PTHREAD_COND_INITIALIZER;

int main(int argc, char *argv[])
{
	pthread_cond_t dynamic_cond;
	pthread_econdattr_t eattr;
	pthread_condattr_t attr;
	struct timespec timeout;
	clockid_t clock_id;
	const char *name;

	pthread_condattr_init(&attr);
	pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
	__EVL(pthread_cond_init)(&dynamic_cond, &attr);
	pthread_condattr_destroy(&attr);

	pthread_econdattr_init(&eattr);
	pthread_condattr_setpshared(&eattr.std, PTHREAD_PROCESS_SHARED);
	pthread_econdattr_setclock(&eattr, CLOCK_MONOTONIC);
	pthread_econdattr_getclock(&eattr, &clock_id);
	pthread_econdattr_setname(&eattr, "/dynamic_cond");
	pthread_econdattr_getname(&eattr, &name);
	pthread_econd_init(&dynamic_cond, &eattr);
	pthread_econdattr_destroy(&eattr);

	__EVL(pthread_mutex_lock)(&mutex);
	__EVL(pthread_cond_wait)(&static_cond, &mutex);
	clock_gettime(CLOCK_REALTIME, &timeout);
	__EVL(pthread_cond_timedwait)(&static_cond, &mutex, &timeout);
	__EVL(pthread_cond_clockwait)(&static_cond, &mutex, CLOCK_MONOTONIC, &timeout);
	__EVL(pthread_cond_signal)(&static_cond);
	__EVL(pthread_cond_broadcast)(&static_cond);
	__EVL(pthread_mutex_unlock)(&mutex);
	__EVL(pthread_cond_destroy)(&dynamic_cond);
	__EVL(pthread_cond_destroy)(&static_cond);

	return 0;
}
