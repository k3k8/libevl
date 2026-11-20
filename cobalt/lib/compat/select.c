/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>
#include <poll.h>
#include <sys/select.h>
#include <evl/clock.h>
#include <evl/poll.h>
#include <cobalt/compat/sys/select.h>
#include "internal.h"

static pthread_key_t group_key;

static pthread_once_t group_once = PTHREAD_ONCE_INIT;

static inline int fail(int err)
{
	errno = err;

	return -1;
}

static void close_group(void *arg)
{
	close((int)(intptr_t)arg - 1);
}

static void init_group_key(void)
{
	pthread_key_create(&group_key, close_group);
}

static int get_group(void)
{
	void *p;
	int efd;

	pthread_once(&group_once, init_group_key);

	p = pthread_getspecific(group_key);
	if (p)
		return (int)(intptr_t)p - 1;

	efd = evl_new_poll();
	if (efd < 0)
		return efd;

	pthread_setspecific(group_key, (void *)(intptr_t)(efd + 1));

	return efd;
}

static bool first_of(struct pollfd *fds, nfds_t n)
{
	nfds_t m;

	for (m = 0; m < n; m++) {
		if (fds[m].fd == fds[n].fd)
			return false;
	}

	return true;
}

static short polled_events(struct pollfd *fds, nfds_t nfds, int fd)
{
	short events = 0;
	nfds_t n;

	for (n = 0; n < nfds; n++) {
		if (fds[n].fd == fd)
			events |= fds[n].events;
	}

	return events;
}

static int do_poll(struct pollfd *fds, nfds_t nfds,
		const struct timespec *timeout)
{
	struct evl_poll_event pollset[nfds ?: 1];
	union evl_value pollval = { .val = 0 };
	int efd, ret, count = 0, items = 0;
	nfds_t n, m, added;

	efd = get_group();
	if (efd < 0)
		return efd;

	for (added = 0; added < nfds; added++) {
		fds[added].revents = 0;
		if (fds[added].fd < 0 || !first_of(fds, added))
			continue;
		ret = evl_add_pollfd(efd, fds[added].fd,
				polled_events(fds, nfds, fds[added].fd),
				pollval);
		if (ret)
			goto out;
		items++;
	}

	if (!items)
		return -EBADF;

	ret = evl_timedpoll(efd, pollset, nfds ?: 1, timeout);
	if (ret == -ETIMEDOUT)
		ret = 0;
	if (ret < 0)
		goto out;

	for (m = 0; m < (nfds_t)ret; m++) {
		for (n = 0; n < nfds; n++) {
			if (fds[n].fd != (int)pollset[m].fd)
				continue;
			fds[n].revents = pollset[m].events &
				(fds[n].events | POLLERR | POLLHUP | POLLNVAL);
		}
	}

	for (n = 0; n < nfds; n++) {
		if (fds[n].revents)
			count++;
	}

	ret = count;
out:
	for (n = 0; n < added; n++) {
		if (fds[n].fd >= 0 && first_of(fds, n))
			evl_del_pollfd(efd, fds[n].fd);
	}

	return ret;
}

static const struct timespec *
get_date(struct timespec *date, long sec, long nsec)
{
	evl_read_clock(EVL_CLOCK_MONOTONIC, date);
	date->tv_sec += sec;
	date->tv_nsec += nsec;
	if (date->tv_nsec >= 1000000000) {
		date->tv_sec++;
		date->tv_nsec -= 1000000000;
	}

	return date;
}

COBALT_IMPL(int, select,
	(int nfds, fd_set *__restrict readfds,
		fd_set *__restrict writefds,
		fd_set *__restrict exceptfds,
		struct timeval *__restrict timeout))
{
	const struct timespec *datep = NULL;
	struct pollfd fds[nfds > 0 ? nfds : 1];
	struct timespec date;
	int fd, ret, count = 0;
	nfds_t n = 0;

	if (nfds < 0 || nfds > FD_SETSIZE)
		return fail(EINVAL);

	if (timeout) {
		if (timeout->tv_sec < 0 || timeout->tv_usec < 0 ||
			timeout->tv_usec >= 1000000)
			return fail(EINVAL);
		datep = get_date(&date, timeout->tv_sec,
				timeout->tv_usec * 1000);
	}

	for (fd = 0; fd < nfds; fd++) {
		fds[n].events = 0;
		if (readfds && FD_ISSET(fd, readfds))
			fds[n].events |= POLLIN;
		if (writefds && FD_ISSET(fd, writefds))
			fds[n].events |= POLLOUT;
		if (exceptfds && FD_ISSET(fd, exceptfds))
			fds[n].events |= POLLPRI;
		if (fds[n].events)
			fds[n++].fd = fd;
	}

	ret = do_poll(fds, n, datep);
	if (ret == -EBADF)
		return select(nfds, readfds, writefds, exceptfds, timeout);
	if (ret < 0)
		return fail(-ret);

	if (readfds)
		FD_ZERO(readfds);
	if (writefds)
		FD_ZERO(writefds);
	if (exceptfds)
		FD_ZERO(exceptfds);

	while (n-- > 0) {
		if ((fds[n].events & POLLIN) &&
			(fds[n].revents & (POLLIN|POLLHUP|POLLERR))) {
			FD_SET(fds[n].fd, readfds);
			count++;
		}
		if ((fds[n].events & POLLOUT) &&
			(fds[n].revents & (POLLOUT|POLLERR))) {
			FD_SET(fds[n].fd, writefds);
			count++;
		}
		if ((fds[n].events & POLLPRI) && (fds[n].revents & POLLPRI)) {
			FD_SET(fds[n].fd, exceptfds);
			count++;
		}
	}

	return count;
}
