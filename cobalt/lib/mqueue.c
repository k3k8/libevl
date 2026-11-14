/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <evl/clock.h>
#include <evl/intrinsics/mq.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/mqueue.h>
#include <cobalt/time.h>
#include <evl/intrinsics/hashmap.h>
#include "internal.h"

#define MQ_DEFAULT_MAXMSG	10
#define MQ_DEFAULT_MSGSIZE	8192

/* mqd_t -> evli_mq map (mqd_t handle == file descriptor). */
static struct evli_hashmap mqd_map = EVLI_HASHMAP_INITIALIZER;

static inline int fail(int err)
{
	errno = err;

	return -1;
}

static struct evli_mq *get_mq(mqd_t mqd)
{
	if (mqd < 0)
		return NULL;

	return (struct evli_mq *)
		evli_lookup_hashmap(&mqd_map, (uintptr_t)mqd + 1);
}

static bool valid_name(const char *name)
{
	return name[0] == '/' && name[1] && strchr(name + 1, '/') == NULL;
}

static int open_queue(const char *name, int oflag, mode_t mode,
		const struct mq_attr *attr)
{
	long maxmsg = MQ_DEFAULT_MAXMSG, msgsize = MQ_DEFAULT_MSGSIZE;
	int cfd, efd;

	if (attr) {
		maxmsg = attr->mq_maxmsg;
		msgsize = attr->mq_msgsize;
		if (maxmsg <= 0 || maxmsg > EVLI_MQ_MAXMSG_MAX ||
			msgsize <= 0 || msgsize > EVLI_MQ_MSGSIZE_MAX)
			return -EINVAL;
	}

	/* The retry loop closes a race: create_failed->unlink->open. */
	for (;;) {
		if (oflag & O_CREAT) {
			cfd = evli_create_mq(name, EVL_CLONE_PERSISTENT,
					EVL_CLOCK_REALTIME,
					maxmsg, msgsize, mode);
			if (cfd >= 0) {
				efd = evli_open_mq(name + 1, oflag);
				close(cfd);
				return efd;
			}
			if (cfd != -EEXIST || oflag & O_EXCL)
				return cfd;
		}

		efd = evli_open_mq(name + 1, oflag);
		if (efd != -ENOENT || !(oflag & O_CREAT))
			return efd;
	}
}

COBALT_IMPL(mqd_t, mq_open, (const char *name, int oflag, ...))
{
	struct mq_attr *attr = NULL;
	struct evli_mq *mq;
	mode_t mode = 0;
	int efd, ret;
	va_list ap;

	if (!valid_name(name))
		return fail(EINVAL);

	if (oflag & O_CREAT) {
		va_start(ap, oflag);
		mode = va_arg(ap, mode_t);
		attr = va_arg(ap, struct mq_attr *);
		va_end(ap);
	}

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	mq = malloc(sizeof(*mq));
	if (mq == NULL)
		return fail(ENOMEM);

	efd = open_queue(name, oflag, mode, attr);
	if (efd < 0) {
		ret = efd;
		goto fail_open;
	}

	ret = evli_attach_mq(mq, efd);
	if (ret)
		goto fail_attach;

	ret = evli_insert_hashmap(&mqd_map, (uintptr_t)efd + 1, (uintptr_t)mq);
	if (ret)
		goto fail_map;

	return efd;

fail_map:
	evli_detach_mq(mq);
fail_attach:
	close(efd);
fail_open:
	free(mq);

	return fail(-ret);
}

COBALT_IMPL(int, mq_close, (mqd_t mqd))
{
	struct evli_mq *mq;

	if (mqd < 0)
		return fail(EBADF);

	mq = (struct evli_mq *)
		evli_remove_hashmap(&mqd_map, (uintptr_t)mqd + 1);
	if (mq == NULL)
		return fail(EBADF);

	evli_detach_mq(mq);
	close(mqd);
	free(mq);

	return 0;
}

COBALT_IMPL(int, mq_unlink, (const char *name))
{
	int ret;

	if (!valid_name(name))
		return fail(EINVAL);

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	ret = evli_unlink_mq(name + 1);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, mq_getattr, (mqd_t mqd, struct mq_attr *attr))
{
	struct evli_mq *mq = get_mq(mqd);
	int flags;

	if (mq == NULL)
		return fail(EBADF);

	flags = fcntl(mqd, F_GETFL);
	if (flags < 0)
		return -1;

	attr->mq_flags = flags & O_NONBLOCK;
	attr->mq_maxmsg = mq->maxmsg;
	attr->mq_msgsize = mq->msgsize;
	attr->mq_curmsgs = evli_get_mq_count(mq);

	return 0;
}

COBALT_IMPL(int, mq_setattr,
	(mqd_t mqd, const struct mq_attr *__restrict newattr,
		struct mq_attr *__restrict oldattr))
{
	struct evli_mq *mq = get_mq(mqd);
	int flags;

	if (mq == NULL)
		return fail(EBADF);

	if (newattr->mq_flags & ~O_NONBLOCK)
		return fail(EINVAL);

	if (oldattr && __COBALT(mq_getattr)(mqd, oldattr))
		return -1;

	flags = fcntl(mqd, F_GETFL);
	if (flags < 0)
		return -1;

	flags = (flags & ~O_NONBLOCK) | (newattr->mq_flags & O_NONBLOCK);

	return fcntl(mqd, F_SETFL, flags) ? -1 : 0;
}

static int send_message(mqd_t mqd, const char *msg_ptr,
			size_t msg_len, unsigned int msg_prio,
			const struct timespec *abs_timeout)
{
	struct evli_mq *mq = get_mq(mqd);
	int ret;

	if (mq == NULL)
		return fail(EBADF);

	ret = evli_send_mq(mq, msg_ptr, msg_len, msg_prio, abs_timeout, 0);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, mq_send,
	(mqd_t mqd, const char *msg_ptr, size_t msg_len, unsigned int msg_prio))
{
	return send_message(mqd, msg_ptr, msg_len, msg_prio, NULL);
}

COBALT_IMPL(int, mq_timedsend,
	(mqd_t mqd, const char *msg_ptr, size_t msg_len, unsigned int msg_prio,
		const struct timespec *abs_timeout))
{
	if (abs_timeout == NULL)
		return fail(EINVAL);

	return send_message(mqd, msg_ptr, msg_len, msg_prio, abs_timeout);
}

static ssize_t receive_message(mqd_t mqd, char *msg_ptr,
			size_t msg_len, unsigned int *msg_prio,
			const struct timespec *abs_timeout)
{
	struct evli_mq *mq = get_mq(mqd);
	ssize_t ret;

	if (mq == NULL)
		return fail(EBADF);

	ret = evli_receive_mq(mq, msg_ptr, msg_len, msg_prio, abs_timeout, 0);

	return ret < 0 ? fail(-ret) : ret;
}

COBALT_IMPL(ssize_t, mq_receive,
	(mqd_t mqd, char *msg_ptr, size_t msg_len, unsigned int *msg_prio))
{
	return receive_message(mqd, msg_ptr, msg_len, msg_prio, NULL);
}

COBALT_IMPL(ssize_t, mq_timedreceive,
	(mqd_t mqd, char *__restrict msg_ptr,
		size_t msg_len, unsigned int *__restrict msg_prio,
		const struct timespec *__restrict abs_timeout))
{
	if (abs_timeout == NULL)
		return fail(EINVAL);

	return receive_message(mqd, msg_ptr, msg_len, msg_prio, abs_timeout);
}

COBALT_IMPL(int, mq_notify, (mqd_t mqd, const struct sigevent *sevp))
{
	int signo = 0, flags = EVL_SIG_GROUP, ret;
	struct evli_mq *mq = get_mq(mqd);
	fundle_t target = evli_current();
	__u64 value = 0;

	if (mq == NULL)
		return fail(EBADF);

	if (sevp == NULL)
		return evli_clear_mq_notify(mq);

	switch (sevp->sigev_notify) {
	case SIGEV_NONE:
		break;
	case SIGEV_SIGNAL:
		signo = sevp->sigev_signo;
		break;
	case SIGEV_THREAD_ID:
		signo = sevp->sigev_signo;
		flags = 0;
		target = __evl_cobalt_lookup_tid(sevp->sigev_notify_thread_id);
		if (target == EVL_NO_HANDLE)
			return fail(EINVAL);
		break;
	default:
		return fail(EINVAL);
	}

	if (signo && (signo < 1 || signo > EVL_SIGMAX))
		return fail(EINVAL);

	if (signo && target == EVL_NO_HANDLE)
		return fail(EPERM);

	memcpy(&value, &sevp->sigev_value, sizeof(sevp->sigev_value));
	ret = evli_set_mq_notify(mq, target, signo, value, flags);

	return ret ? fail(-ret) : 0;
}
