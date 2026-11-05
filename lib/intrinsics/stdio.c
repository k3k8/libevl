/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <evl/intrinsics/sys.h>
#include <evl/syscall.h>
#include <evl/factory-abi.h>
#include <evl/proxy-abi.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/stdio.h>
#include <evl/intrinsics/hashmap.h>
#include "internal.h"

#define STREAM_BUFSZ	16384

/* FILE to proxyfd map. */
static struct evli_hashmap stream_map = EVLI_HASHMAP_INITIALIZER;

static pthread_mutex_t attach_lock = PTHREAD_MUTEX_INITIALIZER;

static int *parked_fds;

static int nr_parked, max_parked;

int evli_stream_fd(FILE *fp)
{
	uintptr_t v = evli_lookup_hashmap(&stream_map, (uintptr_t)fp);

	return v ? (int)v - 1 : -EBADF;
}

/* attach_lock held. */
static int park_fd(int fd)
{
	int nullfd, *fds;

	if (nr_parked == max_parked) {
		fds = realloc(parked_fds, (max_parked + 8) * sizeof(*fds));
		if (fds == NULL)
			goto fail;
		parked_fds = fds;
		max_parked += 8;
	}

	nullfd = open("/dev/null", O_WRONLY|O_CLOEXEC);
	if (nullfd < 0)
		goto fail;

	if (dup3(nullfd, fd, O_CLOEXEC) != fd) {
		close(nullfd);
		goto fail;
	}

	close(nullfd);
	parked_fds[nr_parked++] = fd;

	return 0;
fail:
	return close(fd) ? -errno : 0;
}

/* attach_lock held. */
static int reuse_parked_fd(int fd)
{
	int parkedfd;

	if (nr_parked == 0)
		return fd;

	parkedfd = parked_fds[nr_parked - 1];
	if (dup3(fd, parkedfd, O_CLOEXEC) != parkedfd)
		return fd;

	nr_parked--;
	close(fd);

	return parkedfd;
}

int evli_attach_stream(FILE *fp)
{
	struct evl_proxy_attrs attrs;
	int fd, ret;

	pthread_mutex_lock(&attach_lock);

	fd = evli_stream_fd(fp);
	if (fd >= 0)
		goto out;

	fd = fileno(fp);
	if (fd < 0) {
		fd = -EBADF;
		goto out;
	}

	attrs.fd = fd;
	attrs.bufsz = STREAM_BUFSZ;
	attrs.granularity = 0;
	fd = evli_create_element(EVL_PROXY_DEV, NULL, &attrs,
				EVL_CLONE_PRIVATE|EVL_CLONE_OUTPUT, NULL);
	if (fd < 0)
		goto out;

	fd = reuse_parked_fd(fd);
	ret = evli_insert_hashmap(&stream_map, (uintptr_t)fp, fd + 1);
	if (ret) {
		park_fd(fd);
		fd = ret;
	}
out:
	pthread_mutex_unlock(&attach_lock);

	return fd;
}

int evli_detach_stream(FILE *fp)
{
	uintptr_t v;
	int fd, ret;

	pthread_mutex_lock(&attach_lock);
	v = evli_remove_hashmap(&stream_map, (uintptr_t)fp);
	pthread_mutex_unlock(&attach_lock);
	if (!v)
		return -EBADF;

	/* Releasing the proxy drops any output it did not send yet. */
	fd = (int)v - 1;
	while (fsync(fd) && errno == EINTR)
		;

	pthread_mutex_lock(&attach_lock);
	ret = park_fd(fd);
	pthread_mutex_unlock(&attach_lock);

	return ret;
}

/*
 * A stream which is not attached yet gets its proxy on first use.
 *
 * CAUTION: this late init causes oob callers to switch in-band; call
 * evli_attach_stream() explicitly from an innocuous place if this is
 * a problem.
 */
static int get_stream_fd(FILE *fp)
{
	int fd = evli_stream_fd(fp), ret;

	if (fd >= 0)
		return fd;

	/* This is an implicit lib bootstrap point. */
	ret = evli_init();
	if (ret)
		return ret;

	return evli_attach_stream(fp);
}

ssize_t evli_write_stream(FILE *fp, const void *buf, size_t count)
{
	ssize_t ret, done = 0;
	size_t n;
	int fd;

	fd = get_stream_fd(fp);
	if (fd < 0)
		return fd;

	while (done < (ssize_t)count) {
		n = count - done;
		if (n > STREAM_BUFSZ)
			n = STREAM_BUFSZ;
		ret = __evl_transparent_io(fd, write,
					(const char *)buf + done, n);
		if (ret < 0)
			return done ?: ret;
		done += ret;
	}

	return done;
}

ssize_t evli_puts_stream(FILE *fp, const char *s)
{
	size_t len = strlen(s);
	ssize_t ret;

	if (len < EVL_FMTBUF_LEN) {
		memcpy(__evl_local_fmtbuf, s, len);
		__evl_local_fmtbuf[len] = '\n';
		return evli_write_stream(fp, __evl_local_fmtbuf, len + 1);
	}

	ret = evli_write_stream(fp, s, len);
	if (ret < 0)
		return ret;

	ret = evli_write_stream(fp, "\n", 1);

	return ret < 0 ? ret : (ssize_t)len + 1;
}

ssize_t evli_vprint_stream(FILE *fp, const char *fmt, va_list ap)
{
	char *buf = __evl_local_fmtbuf, *bigbuf = NULL;
	ssize_t ret;
	va_list aq;
	int len;

	va_copy(aq, ap);
	len = vsnprintf(buf, EVL_FMTBUF_LEN, fmt, aq);
	va_end(aq);
	if (len < 0)
		return -errno;	/* assume errno is set. */

	/*
	 * Output might be truncated for oob callers if it exceeds the
	 * size of the TLS-based formatting buffer.
	 */
	if (len >= EVL_FMTBUF_LEN) {
		if (evli_is_inband()) {
			bigbuf = malloc(len + 1);
			if (bigbuf == NULL)
				return -ENOMEM;
			vsnprintf(bigbuf, len + 1, fmt, ap);
			buf = bigbuf;
		} else {
			len = EVL_FMTBUF_LEN - 1;
		}
	}

	ret = evli_write_stream(fp, buf, len);
	if (bigbuf)
		free(bigbuf);

	return ret;
}

ssize_t evli_print_stream(FILE *fp, const char *fmt, ...)
{
	ssize_t ret;
	va_list ap;

	va_start(ap, fmt);
	ret = evli_vprint_stream(fp, fmt, ap);
	va_end(ap);

	return ret;
}
