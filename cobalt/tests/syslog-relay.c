/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sched.h>
#include <stdarg.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/thread.h>
#include <cobalt/syslog.h>
#include "helpers.h"

#define LOG_PATH	"/dev/log"
#define MSG_COUNT	5

static void vlog(int priority, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	__EVL(vsyslog)(priority, fmt, ap);
	va_end(ap);
}

static void *logger(void *arg)
{
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("syslog-relay-logger:%d",
					getpid()));

	/* Logging before openlog() should work, using the defaults. */
	__EVL(syslog)(LOG_INFO, "lazy %d", 0);
	__EVL(openlog)("syslog-relay", LOG_PID, LOG_LOCAL1);
	ret = __EVL(setlogmask)(LOG_UPTO(LOG_NOTICE));
	__Texpr_assert(ret == LOG_UPTO(LOG_DEBUG));
	/* A zero mask is a nop, returning the current one. */
	ret = __EVL(setlogmask)(0);
	__Texpr_assert(ret == LOG_UPTO(LOG_NOTICE));
	__EVL(syslog)(LOG_DEBUG, "dropped %d", 1);
	__EVL(syslog)(LOG_NOTICE, "notice %d", 2);
	/* A facility passed with the priority should override ours. */
	vlog(LOG_DAEMON|LOG_ERR, "vsyslog %s", "three");
	__EVL(__syslog_chk)(LOG_WARNING, 1, "chk %d", 4);
	__EVL(syslog)(LOG_INFO, "dropped %d", 5);
	__EVL(closelog)();

	__EVL(setlogmask)(LOG_UPTO(LOG_DEBUG));
	/* Setting a zero facility is a nop, the previous one still applies. */
	__EVL(openlog)(NULL, 0, 0);
	/* Invalid priority bits should cause a message drop. */
	__EVL(syslog)(LOG_INFO|0x10000, "dropped %d", 6);
	__EVL(syslog)(LOG_INFO, "reopened %d", 7);
	__EVL(closelog)();

	return NULL;
}

int main(int argc, char *argv[])
{
	struct sockaddr_un sun = { .sun_family = AF_UNIX };
	char expected[MSG_COUNT][128], buf[1024];
	bool private_log = false;
	int sockfd, tfd, n;
	struct stat st;
	pthread_t tid;
	ssize_t ret;

	/*
	 * We need to capture /dev/log, but a system logger may
	 * already own it. If so, bind mount our test socket over
	 * /dev/log in a private namespace, so that connecting to
	 * /dev/log from our process actually reaches that socket.
	 * This hack may fail if we don't have the CAP_SYS_ADMIN
	 * capability to unshare and mount, in which case we leave the
	 * test with a no-support status condition (not a failure).
	 */
	if (lstat(LOG_PATH, &st)) {
		snprintf(sun.sun_path, sizeof(sun.sun_path), "%s", LOG_PATH);
		private_log = true;
	} else {
		if (unshare(CLONE_NEWNS)) {
			emit_info("cannot unshare mount namespace (%s)",
				strerror(errno));
			return EXIT_NO_SUPPORT;
		}
		__Tcall_errno_assert(ret, mount(NULL, "/", NULL,
						MS_REC|MS_PRIVATE, NULL));
		snprintf(sun.sun_path, sizeof(sun.sun_path),
			"/tmp/syslog-relay:%d", getpid());
	}

	__Tcall_errno_assert(sockfd,
			socket(AF_UNIX, SOCK_DGRAM|SOCK_CLOEXEC, 0));
	if (bind(sockfd, (struct sockaddr *)&sun, sizeof(sun))) {
		emit_info("cannot bind %s (%s)", sun.sun_path, strerror(errno));
		return EXIT_NO_SUPPORT;
	}

	if (!private_log &&
		mount(sun.sun_path, LOG_PATH, NULL, MS_BIND, NULL)) {
		emit_info("cannot bind mount %s (%s)", LOG_PATH,
			strerror(errno));
		unlink(sun.sun_path);
		return EXIT_NO_SUPPORT;
	}

	snprintf(expected[0], sizeof(expected[0]), "<%d>%s: lazy 0",
		LOG_USER|LOG_INFO, program_invocation_short_name);
	snprintf(expected[1], sizeof(expected[1]),
		"<%d>syslog-relay[%d]: notice 2",
		LOG_LOCAL1|LOG_NOTICE, getpid());
	snprintf(expected[2], sizeof(expected[2]),
		"<%d>syslog-relay[%d]: vsyslog three",
		LOG_DAEMON|LOG_ERR, getpid());
	snprintf(expected[3], sizeof(expected[3]),
		"<%d>syslog-relay[%d]: chk 4",
		LOG_LOCAL1|LOG_WARNING, getpid());
	snprintf(expected[4], sizeof(expected[4]), "<%d>%s: reopened 7",
		LOG_LOCAL1|LOG_INFO, program_invocation_short_name);

	__Tcall_assert(tfd, evl_attach_self("syslog-relay:%d", getpid()));

	new_thread(&tid, SCHED_FIFO, 1, logger, NULL);

	for (n = 0; n < MSG_COUNT; n++) {
		__Tcall_errno_assert(ret, recv(sockfd, buf, sizeof(buf), 0));
		__Texpr_assert(ret == (ssize_t)strlen(expected[n]));
		__Texpr_assert(!memcmp(buf, expected[n], ret));
	}

	pthread_join(tid, NULL);

	close(sockfd);
	unlink(sun.sun_path);

	return 0;
}
