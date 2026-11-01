/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/signal.h>
#include <cobalt/pthread.h>

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 1, .tv_nsec = 0 };
	union sigval value = { .sival_int = 42 };
	siginfo_t info;
	sigset_t set;
	int sig, ret;

	sigemptyset(&set);
	sigaddset(&set, SIGRTMIN);
	ret = __EVL(sigwait)(&set, &sig);
	ret += __EVL(sigwaitinfo)(&set, &info);
	ret += __EVL(sigtimedwait)(&set, &info, &timeout);
	ret += __EVL(sigtimedwait)(&set, NULL, NULL);
	ret += __EVL(sigpending)(&set);
	ret += __EVL(kill)(getpid(), SIGRTMIN);
	ret += __EVL(sigqueue)(getpid(), SIGRTMIN, value);
	ret += __EVL(pthread_kill)(pthread_self(), SIGRTMIN);

	return ret;
}
