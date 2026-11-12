/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_MQ_H
#define _EVL_MQ_H

#include <time.h>
#include <sys/types.h>
#include <evl/compiler.h>
#include <evl/clock-abi.h>
#include <evl/factory-abi.h>
#include <evl/intrinsics/mq.h>

#define EVL_MQ_PRIO_MAX		EVLI_MQ_PRIO_MAX
#define EVL_MQ_MAXMSG_MAX	EVLI_MQ_MAXMSG_MAX
#define EVL_MQ_MSGSIZE_MAX	EVLI_MQ_MSGSIZE_MAX

struct evl_mq {
	unsigned int magic;
	union {
		struct {
			struct evli_mq mq;
		} active;
		struct {
			const char *name;
			int clockfd;
			size_t maxmsg;
			size_t msgsize;
			int flags;
		} uninit;
	} u;
};

#define __MQ_UNINIT_MAGIC	0xab15ab15

#define EVL_MQ_INITIALIZER(__name, __clockfd, __maxmsg, __msgsize, __flags) \
	(struct evl_mq) {						\
		.magic = __MQ_UNINIT_MAGIC,				\
		.u = {							\
			.uninit = {					\
			.name = (__name),				\
			.clockfd = (__clockfd),				\
			.maxmsg = (__maxmsg),				\
			.msgsize = (__msgsize),				\
			.flags = (__flags),				\
			}						\
		}							\
	}

#define DEFINE_EVL_MQ(__name, __maxmsg, __msgsize)			\
	struct evl_mq __name =						\
	  EVL_MQ_INITIALIZER(#__name, EVL_CLOCK_MONOTONIC,		\
			__maxmsg, __msgsize, EVL_CLONE_PRIVATE)

#define evl_new_mq(__mq, __maxmsg, __msgsize, __fmt, __args...)		\
	evl_create_mq(__mq, EVL_CLOCK_MONOTONIC,			\
		__maxmsg, __msgsize, EVL_CLONE_PRIVATE,			\
		__fmt, ##__args)

#ifdef __cplusplus
extern "C" {
#endif

int evl_create_mq(struct evl_mq *mq, int clockfd,
		size_t maxmsg, size_t msgsize, int flags,
		const char *fmt, ...) __check_printf(6, 7);

int evl_open_mq(struct evl_mq *mq,
		const char *fmt, ...) __check_printf(2, 3);

int evl_close_mq(struct evl_mq *mq);

int evl_unlink_mq(const char *fmt, ...) __check_printf(1, 2);

int evl_send_mq(struct evl_mq *mq,
		const void *buf, size_t len,
		unsigned int prio);

int evl_timedsend_mq(struct evl_mq *mq,
		const void *buf, size_t len,
		unsigned int prio,
		const struct timespec *timeout);

int evl_trysend_mq(struct evl_mq *mq,
		const void *buf, size_t len, unsigned int prio);

ssize_t evl_receive_mq(struct evl_mq *mq,
		void *buf, size_t len,
		unsigned int *r_prio);

ssize_t evl_timedreceive_mq(struct evl_mq *mq,
			void *buf, size_t len,
			unsigned int *r_prio,
			const struct timespec *timeout);

ssize_t evl_tryreceive_mq(struct evl_mq *mq,
			void *buf, size_t len,
			unsigned int *r_prio);

int evl_peek_mq(struct evl_mq *mq, int *r_count);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_MQ_H */
