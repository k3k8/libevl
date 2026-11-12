/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <evl/sys.h>
#include <evl/mq.h>
#include "internal.h"

#define __MQ_ACTIVE_MAGIC	0xab17ab17
#define __MQ_DEAD_MAGIC		0

static int attach_mq(struct evl_mq *mq, int efd)
{
	int ret;

	ret = evli_attach_mq(&mq->u.active.mq, efd);
	if (ret) {
		close(efd);
		return ret;
	}

	mq->magic = __MQ_ACTIVE_MAGIC;

	return efd;
}

int evl_create_mq(struct evl_mq *mq, int clockfd,
		size_t maxmsg, size_t msgsize, int flags,
		const char *fmt, ...)
{
	char *name = NULL;
	int efd, ret;
	va_list ap;

	if (__evl_shared_memory == NULL)
		return -ENXIO;

	if (maxmsg > EVL_MQ_MAXMSG_MAX || msgsize > EVL_MQ_MSGSIZE_MAX)
		return -EINVAL;

	if (fmt) {
		va_start(ap, fmt);
		ret = vasprintf(&name, fmt, ap);
		va_end(ap);
		if (ret < 0)
			return -ENOMEM;
	}

	efd = evli_create_mq(name, flags, clockfd, maxmsg, msgsize, 0);
	if (name)
		free(name);
	if (efd < 0)
		return efd;

	return attach_mq(mq, efd);
}

int evl_open_mq(struct evl_mq *mq, const char *fmt, ...)
{
	va_list ap;
	int efd;

	if (__evl_shared_memory == NULL)
		return -ENXIO;

	va_start(ap, fmt);
	efd = evl_open_element_vargs(EVL_DEPOT_DEV, fmt, ap);
	va_end(ap);
	if (efd < 0)
		return efd;

	return attach_mq(mq, efd);
}

int evl_unlink_mq(const char *fmt, ...)
{
	char *name;
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = vasprintf(&name, fmt, ap);
	va_end(ap);
	if (ret < 0)
		return -ENOMEM;

	ret = evli_unlink_mq(name);
	free(name);

	return ret;
}

int evl_close_mq(struct evl_mq *mq)
{
	int ret;

	if (mq->magic == __MQ_UNINIT_MAGIC)
		return 0;

	if (mq->magic != __MQ_ACTIVE_MAGIC)
		return -EINVAL;

	evli_detach_mq(&mq->u.active.mq);
	ret = close(mq->u.active.mq.efd);
	mq->u.active.mq.efd = -1;
	mq->magic = __MQ_DEAD_MAGIC;

	return ret ? -errno : 0;
}

/*
 * This check contains the lazy-init code for statically-defined
 * queues.
 */
static int check_sanity(struct evl_mq *mq)
{
	int efd;

	if (mq->magic == __MQ_UNINIT_MAGIC) {
		efd = evl_create_mq(mq,
				mq->u.uninit.clockfd,
				mq->u.uninit.maxmsg,
				mq->u.uninit.msgsize,
				mq->u.uninit.flags,
				"%s", mq->u.uninit.name);
		return efd < 0 ? efd : 0;
	}

	return mq->magic != __MQ_ACTIVE_MAGIC ? -EINVAL : 0;
}

static int send_mq(struct evl_mq *mq, const void *buf, size_t len,
		unsigned int prio, const struct timespec *timeout,
		int flags)
{
	int ret;

	ret = check_sanity(mq);
	if (ret)
		return ret;

	return evli_send_mq(&mq->u.active.mq, buf, len, prio,
			timeout, flags);
}

int evl_timedsend_mq(struct evl_mq *mq,
		const void *buf, size_t len, unsigned int prio,
		const struct timespec *timeout)
{
	return send_mq(mq, buf, len, prio, timeout, 0);
}

int evl_send_mq(struct evl_mq *mq,
		const void *buf, size_t len, unsigned int prio)
{
	return send_mq(mq, buf, len, prio, NULL, 0);
}

int evl_trysend_mq(struct evl_mq *mq,
		const void *buf, size_t len, unsigned int prio)
{
	return send_mq(mq, buf, len, prio, NULL, EVLI_MQ_NONBLOCK);
}

static ssize_t receive_mq(struct evl_mq *mq, void *buf, size_t len,
			unsigned int *r_prio,
			const struct timespec *timeout,
			int flags)
{
	int ret;

	ret = check_sanity(mq);
	if (ret)
		return ret;

	return evli_receive_mq(&mq->u.active.mq, buf, len, r_prio,
			timeout, flags);
}

ssize_t evl_timedreceive_mq(struct evl_mq *mq,
			void *buf, size_t len,
			unsigned int *r_prio,
			const struct timespec *timeout)
{
	return receive_mq(mq, buf, len, r_prio, timeout, 0);
}

ssize_t evl_receive_mq(struct evl_mq *mq,
		void *buf, size_t len, unsigned int *r_prio)
{
	return receive_mq(mq, buf, len, r_prio, NULL, 0);
}

ssize_t evl_tryreceive_mq(struct evl_mq *mq,
			void *buf, size_t len,
			unsigned int *r_prio)
{
	return receive_mq(mq, buf, len, r_prio, NULL, EVLI_MQ_NONBLOCK);
}

int evl_peek_mq(struct evl_mq *mq, int *r_count)
{
	int ret;

	ret = check_sanity(mq);
	if (ret)
		return ret;

	*r_count = evli_get_mq_count(&mq->u.active.mq);

	return 0;
}
