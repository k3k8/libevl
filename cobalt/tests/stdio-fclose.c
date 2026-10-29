/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <stdarg.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/thread.h>
#include <cobalt/stdio.h>
#include "helpers.h"

#define LINE_COUNT  1024

#define EXPECTED_HEAD				\
	"fprintf 1 one\n"			\
	"fputs\n"				\
	"c"					\
	"fwrite\n"				\
	"abcd"					\
	"vfprintf 2\n"				\
	"fprintf_chk 3\n"			\
	"vfprintf_chk 4\n"

static int vprint_file(FILE *fp, const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = __EVL(vfprintf)(fp, fmt, ap);
	va_end(ap);

	return ret;
}

static int vprint_chk_file(FILE *fp, const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = __EVL(__vfprintf_chk)(fp, 1, fmt, ap);
	va_end(ap);

	return ret;
}

static void *writer(void *arg)
{
	int ret, tfd, n;
	FILE *fp = arg;
	size_t count;

	__Tcall_assert(tfd, evl_attach_self("stdio-fclose-writer:%d",
					getpid()));

	__Tcall_errno_assert(ret, __EVL(fprintf)(fp, "fprintf %d %s\n",
						1, "one"));
	__Texpr_assert(ret == (int)strlen("fprintf 1 one\n"));
	__Tcall_errno_assert(ret, __EVL(fputs)("fputs\n", fp));
	__Tcall_errno_assert(ret, __EVL(fputc)('c', fp));
	__Texpr_assert(ret == 'c');
	count = __EVL(fwrite)("fwrite\n", 7, 1, fp);
	__Texpr_assert(count == 1);
	count = __EVL(fwrite)("abcd", 1, 4, fp);
	__Texpr_assert(count == 4);
	count = __EVL(fwrite)("zzzz", 0, 4, fp);
	__Texpr_assert(count == 0);
	__Tcall_errno_assert(ret, vprint_file(fp, "vfprintf %d\n", 2));
	__Texpr_assert(ret == (int)strlen("vfprintf 2\n"));
	__Tcall_errno_assert(ret, __EVL(__fprintf_chk)(fp, 1,
						"fprintf_chk %d\n", 3));
	__Texpr_assert(ret == (int)strlen("fprintf_chk 3\n"));
	__Tcall_errno_assert(ret, vprint_chk_file(fp, "vfprintf_chk %d\n", 4));
	__Texpr_assert(ret == (int)strlen("vfprintf_chk 4\n"));

	for (n = 0; n < LINE_COUNT; n++) {
		__Tcall_errno_assert(ret, __EVL(fprintf)(fp, "line %04d\n", n));
		__Texpr_assert(ret == 10);
	}

	/* fclose() should push out whatever the proxy did not send yet. */
	__Tcall_errno_assert(ret, __EVL(fclose)(fp));

	return NULL;
}

int main(int argc, char *argv[])
{
	static char expected[sizeof(EXPECTED_HEAD) + LINE_COUNT * 10];
	static char buf[sizeof(expected) + 1];
	size_t len, count = 0;
	int pipefd[2], tfd, n;
	pthread_t tid;
	ssize_t ret;
	FILE *fp;

	strcpy(expected, EXPECTED_HEAD);
	len = sizeof(EXPECTED_HEAD) - 1;
	for (n = 0; n < LINE_COUNT; n++)
		len += sprintf(expected + len, "line %04d\n", n);

	__Tcall_assert(tfd, evl_attach_self("stdio-fclose:%d", getpid()));

	__Tcall_errno_assert(ret, pipe(pipefd));
	fp = fdopen(pipefd[1], "w");
	__Texpr_assert(fp);

	new_thread(&tid, SCHED_FIFO, 1, writer, fp);
	pthread_join(tid, NULL);

	/* We expect to read the whole output then, up to EOF. */
	for (;;) {
		__Tcall_errno_assert(ret, read(pipefd[0], buf + count,
					sizeof(buf) - count));
		if (ret == 0)
			break;
		count += ret;
		__Texpr_assert(count <= len);
	}

	__Texpr_assert(count == len);
	__Texpr_assert(!memcmp(buf, expected, len));

	return 0;
}
