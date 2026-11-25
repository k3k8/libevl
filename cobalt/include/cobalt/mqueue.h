/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_MQUEUE_H
#define _EVL_COBALT_MQUEUE_H

#include <mqueue.h>
#include <time.h>
#include <signal.h>
#include <sys/types.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(mqd_t, mq_open, (const char *name, int oflag, ...));

COBALT_DECL(int, mq_close, (mqd_t mqd));

COBALT_DECL(int, mq_unlink, (const char *name));

COBALT_DECL(int, mq_getattr, (mqd_t mqd, struct mq_attr *attr));

COBALT_DECL(int, mq_setattr,
	(mqd_t mqd, const struct mq_attr *__restrict newattr,
		struct mq_attr *__restrict oldattr));

COBALT_DECL(int, mq_send,
	(mqd_t mqd, const char *msg_ptr,
		size_t msg_len, unsigned int msg_prio));

COBALT_DECL(int, mq_timedsend,
	(mqd_t mqd, const char *msg_ptr, size_t msg_len, unsigned int msg_prio,
		const struct timespec *abs_timeout));

COBALT_DECL(ssize_t, mq_receive,
	(mqd_t mqd, char *msg_ptr, size_t msg_len, unsigned int *msg_prio));

COBALT_DECL(ssize_t, mq_timedreceive,
	(mqd_t mqd, char *__restrict msg_ptr,
		size_t msg_len, unsigned int *__restrict msg_prio,
		const struct timespec *__restrict abs_timeout));

COBALT_DECL(int, mq_notify, (mqd_t mqd, const struct sigevent *sevp));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_MQUEUE_H */
