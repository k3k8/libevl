/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/mutex.h>

static pthread_mutex_t static_mutex = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char *argv[])
{
	pthread_mutex_t dynamic_mutex;
	pthread_emutexattr_t eattr;
	pthread_mutexattr_t attr;
	struct timespec timeout;
	clockid_t clock_id;
	const char *name;
	int ceiling;

	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutexattr_setprotocol(&attr, PTHREAD_PRIO_INHERIT);
	__EVL(pthread_mutex_init)(&dynamic_mutex, &attr);
	pthread_mutexattr_destroy(&attr);

	pthread_emutexattr_init(&eattr);
	pthread_mutexattr_setprotocol(&eattr.std, PTHREAD_PRIO_PROTECT);
	pthread_mutexattr_setprioceiling(&eattr.std, 50);
	pthread_mutexattr_setpshared(&eattr.std, PTHREAD_PROCESS_SHARED);
	pthread_emutexattr_setclock(&eattr, CLOCK_MONOTONIC);
	pthread_emutexattr_getclock(&eattr, &clock_id);
	pthread_emutexattr_setname(&eattr, "/dynamic_mutex");
	pthread_emutexattr_getname(&eattr, &name);
	pthread_emutex_init(&dynamic_mutex, &eattr);
	pthread_emutexattr_destroy(&eattr);

	__EVL(pthread_mutex_lock)(&static_mutex);
	clock_gettime(CLOCK_REALTIME, &timeout);
	__EVL(pthread_mutex_timedlock)(&static_mutex, &timeout);
	__EVL(pthread_mutex_clocklock)(&static_mutex, CLOCK_MONOTONIC, &timeout);
	__EVL(pthread_mutex_trylock)(&static_mutex);
	__EVL(pthread_mutex_unlock)(&static_mutex);
	__EVL(pthread_mutex_setprioceiling)(&dynamic_mutex, 60, &ceiling);
	__EVL(pthread_mutex_getprioceiling)(&dynamic_mutex, &ceiling);
	__EVL(pthread_mutex_destroy)(&dynamic_mutex);
	__EVL(pthread_mutex_destroy)(&static_mutex);

	return 0;
}
