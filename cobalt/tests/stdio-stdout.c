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

#define EXPECTED_OUTPUT				\
	"printf 42 out\n"			\
	"puts\n"				\
	"x"					\
	"vprintf 7\n"				\
	"printf_chk 3\n"			\
	"vprintf_chk 9\n"			\
	"fputs\n"

static int pipefd[2];

static int vprint_out(const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = __EVL(vprintf)(fmt, ap);
	va_end(ap);

	return ret;
}

static int vprint_chk_out(const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = __EVL(__vprintf_chk)(1, fmt, ap);
	va_end(ap);

	return ret;
}

static void *writer(void *arg)
{
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("stdio-stdout-writer:%d",
					getpid()));

	__Tcall_errno_assert(ret, __EVL(printf)("printf %d %s\n", 42, "out"));
	__Texpr_assert(ret == (int)strlen("printf 42 out\n"));
	__Tcall_errno_assert(ret, __EVL(puts)("puts"));
	__Tcall_errno_assert(ret, __EVL(putchar)('x'));
	__Texpr_assert(ret == 'x');
	__Tcall_errno_assert(ret, vprint_out("vprintf %d\n", 7));
	__Texpr_assert(ret == (int)strlen("vprintf 7\n"));
	__Tcall_errno_assert(ret, __EVL(__printf_chk)(1, "printf_chk %d\n", 3));
	__Texpr_assert(ret == (int)strlen("printf_chk 3\n"));
	__Tcall_errno_assert(ret, vprint_chk_out("vprintf_chk %d\n", 9));
	__Texpr_assert(ret == (int)strlen("vprintf_chk 9\n"));
	__Tcall_errno_assert(ret, __EVL(fputs)("fputs\n", stdout));

	return NULL;
}

int main(int argc, char *argv[])
{
	char buf[sizeof(EXPECTED_OUTPUT)];
	size_t count = 0;
	pthread_t tid;
	ssize_t ret;
	int tfd;

	__Tcall_errno_assert(ret, pipe(pipefd));
	__Tcall_errno_assert(ret, dup2(pipefd[1], STDOUT_FILENO));
	__Tcall_assert(tfd, evl_attach_self("stdio-stdout:%d", getpid()));

	new_thread(&tid, SCHED_FIFO, 1, writer, NULL);
	pthread_join(tid, NULL);

	/* Nobody flushed stdout, all output should reach the pipe though. */
	while (count < sizeof(EXPECTED_OUTPUT) - 1) {
		__Tcall_errno_assert(ret, read(pipefd[0], buf + count,
					sizeof(buf) - 1 - count));
		__Texpr_assert(ret > 0);
		count += ret;
	}

	__Texpr_assert(!memcmp(buf, EXPECTED_OUTPUT, count));

	return 0;
}
