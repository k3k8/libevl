/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/mqueue.h>
#include "helpers.h"

#define NR_MSGS  256

static void sender(const char *name)
{
	int tfd, ret, n;
	mqd_t mqd;

	/* A regular thread (unattached) may send in nbio mode. */
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_WRONLY|O_NONBLOCK));
	n = 0;
	__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, (char *)&n, sizeof(n), 2));

	/*
	 * Attach and reopen in blocking mode. The queue only has room
	 * for only four messages, so we expect to wait for the
	 * receiver now and then.
	 */
	__Tcall_assert(tfd, evl_attach_self("mq-fork-sender:%d", getpid()));
	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_WRONLY));
	for (n = 1; n < NR_MSGS; n++)
		__Tcall_errno_assert(ret, __EVL(mq_send)(mqd, (char *)&n,
							sizeof(n), 2));

	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));

	exit(0);
}

int main(int argc, char *argv[])
{
	int tfd, ret, n, msg;
	struct mq_attr attr;
	unsigned int prio;
	char name[64];
	ssize_t len;
	pid_t pid;
	mqd_t mqd;

	snprintf(name, sizeof(name), "/mq-fork:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = 4;
	attr.mq_msgsize = sizeof(int);
	attr.mq_curmsgs = 0;
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_RDONLY|O_CREAT|O_EXCL,
						0600, &attr));

	pid = fork();
	__Texpr_assert(pid >= 0);
	if (pid == 0)
		sender(name);

	__Tcall_assert(tfd, evl_attach_self("mq-fork:%d", getpid()));

	for (n = 0; n < NR_MSGS; n++) {
		__Tcall_errno_assert(len, __EVL(mq_receive)(mqd, (char *)&msg,
							sizeof(msg), &prio));
		__Texpr_assert(len == sizeof(msg) && msg == n && prio == 2);
	}

	__Texpr_assert(waitpid(pid, &ret, 0) == pid);
	__Texpr_assert(WIFEXITED(ret) && WEXITSTATUS(ret) == 0);

	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));
	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));

	return 0;
}
