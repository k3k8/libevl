/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <evl/atomic.h>
#include <evl/intrinsics/sys.h>
#include <evl/syscall.h>
#include <evl/factory-abi.h>
#include <evl/proxy-abi.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/stdio.h>
#include <evl/intrinsics/syslog.h>
#include "internal.h"

#define SYSLOG_BUFSZ	16384
#define SYSLOG_PATH	"/dev/log"
#define IDENT_MAXLEN	64

/*
 * The connection to syslog is lazy, either on openlog() or on first
 * message to send out; this is all in-band work.
 *
 * We don't release proxy fds but park them by pointing them at
 * /dev/null instead, so that any in-flight message sent through a
 * channel being released is binned.
 *
 * No timestamp is generated because it does not fit the oob
 * requirement that well, the receiver can do this.
 */
struct syslog_ident {
	struct syslog_ident *next;
	char name[IDENT_MAXLEN];
};

struct syslog_state {
	_Atomic(const char *) ident;
	struct syslog_ident *idents;
	atomic_t option;
	atomic_t facility;
	atomic_t mask;
	atomic_t conn;
	int sockfd;
	int parkedfd;
	pid_t pid;
};

static struct syslog_state log_state = {
	.facility = LOG_USER,
	.mask = LOG_UPTO(LOG_DEBUG),
	.conn = -1,
	.sockfd = -1,
	.parkedfd = -1,
};

static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;

static pthread_once_t atfork_once = PTHREAD_ONCE_INIT;

static inline int get_conn_fd(int conn)
{
	return conn >> 1;
}

static inline bool is_conn_stream(int conn)
{
	return conn & 1;
}

/* log_lock held. */
static int set_ident(struct syslog_state *st, const char *ident)
{
	struct syslog_ident *id;

	if (ident == NULL) {
		atomic_set(&st->ident, NULL);
		return 0;
	}

	for (id = st->idents; id; id = id->next)
		if (!strncmp(id->name, ident, sizeof(id->name) - 1))
			goto found;

	id = malloc(sizeof(*id));
	if (id == NULL)
		return -ENOMEM;

	snprintf(id->name, sizeof(id->name), "%s", ident);
	id->next = st->idents;
	st->idents = id;
found:
	atomic_set(&st->ident, id->name);

	return 0;
}

/* log_lock held. */
static void disconnect_syslog(struct syslog_state *st, bool flush)
{
	int conn = atomic_read(&st->conn), fd, nullfd;

	if (conn < 0)
		return;

	atomic_set(&st->conn, -1);
	fd = get_conn_fd(conn);

	if (flush)
		while (fsync(fd) && errno == EINTR)
			;

	nullfd = open("/dev/null", O_WRONLY|O_CLOEXEC);
	if (nullfd >= 0 && dup3(nullfd, fd, O_CLOEXEC) == fd)
		st->parkedfd = fd;
	else
		close(fd);
	if (nullfd >= 0)
		close(nullfd);

	close(st->sockfd);
	st->sockfd = -1;
}

static void atfork_prepare(void)
{
	pthread_mutex_lock(&log_lock);
}

static void atfork_parent(void)
{
	pthread_mutex_unlock(&log_lock);
}

static void atfork_child(void)
{
	disconnect_syslog(&log_state, false);
	pthread_mutex_unlock(&log_lock);
}

static void do_atfork_once(void)
{
	pthread_atfork(atfork_prepare, atfork_parent, atfork_child);
}

/* log_lock held. */
static int connect_syslog(struct syslog_state *st)
{
	struct sockaddr_un sun = {
		.sun_family = AF_UNIX,
		.sun_path = SYSLOG_PATH,
	};
	int type = SOCK_DGRAM, fd, ret;
	struct evl_proxy_attrs attrs;

	ret = evli_init();
	if (ret)
		return ret;

	pthread_once(&atfork_once, do_atfork_once);
retry:
	fd = socket(AF_UNIX, type|SOCK_CLOEXEC, 0);
	if (fd < 0)
		return -errno;

	if (connect(fd, (struct sockaddr *)&sun, sizeof(sun))) {
		ret = -errno;
		close(fd);
		if (type == SOCK_DGRAM && ret == -EPROTOTYPE) {
			type = SOCK_STREAM;
			goto retry;
		}
		return ret;
	}

	attrs.fd = fd;
	attrs.bufsz = SYSLOG_BUFSZ;
	attrs.granularity = 0;
	ret = evli_create_element(EVL_PROXY_DEV, NULL, &attrs,
				EVL_CLONE_PRIVATE|EVL_CLONE_OUTPUT|EVL_CLONE_PACKET,
				NULL);
	if (ret < 0) {
		close(fd);
		return ret;
	}

	if (st->parkedfd >= 0) {
		if (dup3(ret, st->parkedfd, O_CLOEXEC) == st->parkedfd) {
			close(ret);
			ret = st->parkedfd;
		} else {
			close(st->parkedfd);
		}
		st->parkedfd = -1;
	}

	st->sockfd = fd;
	st->pid = getpid();
	atomic_set(&st->conn, ret << 1 | (type == SOCK_STREAM));

	return 0;
}

int evli_openlog(const char *ident, int option, int facility)
{
	struct syslog_state *st = &log_state;
	int ret = 0;

	pthread_mutex_lock(&log_lock);

	ret = set_ident(st, ident);
	if (ret)
		goto out;

	atomic_set(&st->option, option);
	if (facility && !(facility & ~LOG_FACMASK))
		atomic_set(&st->facility, facility);

	if (atomic_read(&st->conn) < 0)
		ret = connect_syslog(st);
out:
	pthread_mutex_unlock(&log_lock);

	return ret;
}

int evli_closelog(void)
{
	struct syslog_state *st = &log_state;

	pthread_mutex_lock(&log_lock);
	disconnect_syslog(st, true);
	atomic_set(&st->ident, NULL);
	pthread_mutex_unlock(&log_lock);

	return 0;
}

int evli_setlogmask(int mask)
{
	struct syslog_state *st = &log_state;
	int old;

	old = atomic_read(&st->mask);
	if (mask)
		atomic_set(&st->mask, mask);

	return old;
}

ssize_t evli_vsyslog(int priority, const char *fmt, va_list ap)
{
	int prilen, hdrlen, len, conn, option, ret;
	struct syslog_state *st = &log_state;
	char *buf = __evl_local_fmtbuf;
	const char *ident;
	ssize_t total;

	if (priority & ~(LOG_PRIMASK|LOG_FACMASK))
		return -EINVAL;

	if (!(LOG_MASK(LOG_PRI(priority)) & atomic_read(&st->mask)))
		return 0;

	conn = atomic_read(&st->conn);
	if (conn < 0) {
		pthread_mutex_lock(&log_lock);
		ret = atomic_read(&st->conn) < 0 ? connect_syslog(st) : 0;
		conn = atomic_read(&st->conn);
		pthread_mutex_unlock(&log_lock);
		if (ret)
			return ret;
	}

	if (!(priority & LOG_FACMASK))
		priority |= atomic_read(&st->facility);

	option = atomic_read(&st->option);
	ident = atomic_read(&st->ident) ?: program_invocation_short_name;

	prilen = snprintf(buf, EVL_FMTBUF_LEN, "<%d>", priority);
	hdrlen = prilen + snprintf(buf + prilen, EVL_FMTBUF_LEN - prilen,
				"%s", ident);
	if (option & LOG_PID)
		hdrlen += snprintf(buf + hdrlen, EVL_FMTBUF_LEN - hdrlen,
				"[%d]", (int)st->pid);
	hdrlen += snprintf(buf + hdrlen, EVL_FMTBUF_LEN - hdrlen, ": ");

	/* Leave room for a trailing newline or NUL. */
	len = vsnprintf(buf + hdrlen, EVL_FMTBUF_LEN - hdrlen - 1, fmt, ap);
	if (len < 0)
		return -errno;

	if (len >= EVL_FMTBUF_LEN - hdrlen - 1)
		len = EVL_FMTBUF_LEN - hdrlen - 2;

	total = hdrlen + len;

	if (option & LOG_PERROR) {
		buf[total] = '\n';
		evli_write_stream(stderr, buf + prilen, total - prilen + 1);
	}

	buf[total] = '\0';
	ret = __evl_transparent_io(get_conn_fd(conn), write, buf,
				total + (is_conn_stream(conn) ? 1 : 0));

	return ret < 0 ? ret : total;
}

ssize_t evli_syslog(int priority, const char *fmt, ...)
{
	ssize_t ret;
	va_list ap;

	va_start(ap, fmt);
	ret = evli_vsyslog(priority, fmt, ap);
	va_end(ap);

	return ret;
}
