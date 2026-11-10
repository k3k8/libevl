/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_MQ_H
#define _EVL_INTRINSINCS_MQ_H

#include <stddef.h>
#include <stdbool.h>
#include <sys/types.h>
#include <time.h>
#include <evl/depot-abi.h>
#include <evl/intrinsics/monitor.h>

/* Valid range is [0 .. =EVLI_MQ_PRIO_MAX - 1] */
#define EVLI_MQ_PRIO_MAX	64

#define EVLI_MQ_MAXMSG_MAX	EVL_DEPOT_CAPACITY_MAX
#define EVLI_MQ_MSGSIZE_MAX	EVL_DEPOT_ITEMSIZE_MAX

#define EVLI_MQ_NONBLOCK	(1 << 0)

struct evli_mq {
	int efd;
	int accmode;
	void *base;
	size_t size;
	__u32 maxmsg;
	__u32 msgsize;
	__u32 order;
	struct evli_monitor items;
	struct evli_monitor slots;
};

#ifdef __cplusplus
extern "C" {
#endif

int evli_create_mq(const char *name, int clone_flags,
		int clockfd, __u32 maxmsg, __u32 msgsize, mode_t mode);

int evli_open_mq(const char *name, int oflag);

int evli_unlink_mq(const char *name);

int evli_attach_mq(struct evli_mq *mq, int efd);

void evli_detach_mq(struct evli_mq *mq);

int evli_send_mq(struct evli_mq *mq,
		const void *buf, size_t len, unsigned int prio,
		const struct timespec *timeout, int flags);

ssize_t evli_receive_mq(struct evli_mq *mq,
			void *buf, size_t len, unsigned int *prio,
			const struct timespec *timeout, int flags);

int evli_get_mq_count(struct evli_mq *mq);

int evli_set_mq_notify(struct evli_mq *mq,
		fundle_t target, int signo,
		__u64 value, int sigflags);

int evli_clear_mq_notify(struct evli_mq *mq);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_MQ_H */
