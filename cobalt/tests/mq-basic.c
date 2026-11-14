/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/mqueue.h>
#include "helpers.h"

#define MAXMSG	8
#define MSGSIZE	32

int main(int argc, char *argv[])
{
	static const unsigned int prios[] = { 3, 0, 63, 3, 17, 0, 63, 5 };
	char name[64], path[96], buf[MSGSIZE];
	struct mq_attr attr, oattr;
	int tfd, ret, n, idx = -1;
	unsigned int prio, last;
	mqd_t mqd, mqd2;
	struct stat st;
	ssize_t len;

	__Tcall_assert(tfd, evl_attach_self("mq-basic:%d", getpid()));

	snprintf(name, sizeof(name), "/mq-basic:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = MAXMSG;
	attr.mq_msgsize = MSGSIZE;
	attr.mq_curmsgs = 0;
	umask(022);
	__Tcall_errno_assert(mqd,
			__EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL|O_NONBLOCK,
				0666, &attr));

	/* Check that the queue shows up as a depot... */
	snprintf(path, sizeof(path), "/dev/evl/depot%s", name);
	__Tcall_errno_assert(ret, stat(path, &st));
	/* ...with proper perms and fd flags. */
	__Texpr_assert((st.st_mode & 0777) == 0644);
	__Texpr_assert(fcntl(mqd, F_GETFL) & O_NONBLOCK);

	__Fcall_assert(ret, __EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL,
					0600, &attr));
	__Texpr_assert(errno == EEXIST);
	/* A queue name should start with a slash. */
	__Fcall_assert(ret, __EVL(mq_open)("bad", O_RDWR));
	__Texpr_assert(errno == EINVAL);

	__Tcall_errno_assert(ret, __EVL(mq_getattr)(mqd, &attr));
	__Texpr_assert(attr.mq_maxmsg == MAXMSG);
	__Texpr_assert(attr.mq_msgsize == MSGSIZE);
	__Texpr_assert(attr.mq_curmsgs == 0);
	__Texpr_assert(attr.mq_flags == O_NONBLOCK);

	__Fcall_assert(len, __EVL(mq_receive)(mqd, buf, sizeof(buf), &prio));
	__Texpr_assert(errno == EAGAIN);
	/* Check invalid buffer size detection. */
	__Fcall_assert(len, __EVL(mq_receive)(mqd, buf, sizeof(buf) - 1, &prio));
	__Texpr_assert(errno == EMSGSIZE);
	__Fcall_assert(ret, __EVL(mq_send)(mqd, buf, sizeof(buf) + 1, 0));
	__Texpr_assert(errno == EMSGSIZE);
	/* Also check that invalid priorities are detected. */
	__Fcall_assert(ret, __EVL(mq_send)(mqd, buf, sizeof(buf), 64));
	__Texpr_assert(errno == EINVAL);

	for (n = 0; n < MAXMSG; n++) {
		memset(buf, n, sizeof(buf));
		__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, buf, n + 1,
							prios[n]));
	}

	__Fcall_assert(ret, __EVL(mq_send)(mqd, buf, 1, 0));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(mq_getattr)(mqd, &attr));
	__Texpr_assert(attr.mq_curmsgs == MAXMSG);

	__Tcall_errno_assert(mqd2, __EVL(mq_open)(name, O_RDONLY));
	__Fcall_assert(ret, __EVL(mq_send)(mqd2, buf, 1, 0));
	__Texpr_assert(errno == EBADF);

	/*
	 * Messages should arrive by decreasing priority, in FIFO
	 * order within a priority group.
	 */
	last = 64;
	for (n = 0; n < MAXMSG; n++) {
		__Tcall_errno_assert(len, __EVL(mq_receive)(mqd2, buf,
							sizeof(buf), &prio));
		__Texpr_assert(prio <= last);
		__Texpr_assert(len >= 1 && len <= MAXMSG);
		__Texpr_assert(prios[len - 1] == prio);
		__Texpr_assert(buf[0] == len - 1);
		if (prio == last)
			__Texpr_assert(len - 1 > idx);
		idx = len - 1;
		last = prio;
	}

	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd2));
	__Fcall_assert(ret, __EVL(mq_close)(mqd2));
	__Texpr_assert(errno == EBADF);

	/*
	 * Removing O_NONBLOCK from the attributes should be mirrored
	 * into the fd flags.
	 */
	attr.mq_flags = 0;
	__Tcall_errno_assert(ret, __EVL(mq_setattr)(mqd, &attr, &oattr));
	__Texpr_assert(oattr.mq_flags == O_NONBLOCK);
	__Tcall_errno_assert(ret, __EVL(mq_getattr)(mqd, &attr));
	__Texpr_assert(attr.mq_flags == 0);
	__Texpr_assert(!(fcntl(mqd, F_GETFL) & O_NONBLOCK));

	/*
	 * Check that the queue stays around keeping its contents
	 * until it is explicitely unlinked (i.e. this exercises the
	 * depot pinning feature in the core, basically).
	 */
	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, "p", 1, 2));
	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_RDWR));
	__Tcall_errno_assert(ret, __EVL(mq_getattr)(mqd, &attr));
	__Texpr_assert(attr.mq_curmsgs == 1);
	__Tcall_errno_assert(len, __EVL(mq_receive)(mqd, buf,
						sizeof(buf), &prio));
	__Texpr_assert(len == 1 && buf[0] == 'p' && prio == 2);

	/*
	 * Conversely, an unlinked queue should still be reachable via
	 * open descriptors.
	 */
	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));
	__Fcall_assert(ret, __EVL(mq_unlink)(name));
	__Texpr_assert(errno == ENOENT);
	__Fcall_assert(ret, __EVL(mq_open)(name, O_RDWR));
	__Texpr_assert(errno == ENOENT);

	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, "x", 1, 1));
	__Tcall_errno_assert(len, __EVL(mq_receive)(mqd, buf, sizeof(buf), NULL));
	__Texpr_assert(len == 1 && buf[0] == 'x');

	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));

	return 0;
}
