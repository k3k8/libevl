/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cstdarg>
#include <cobalt/stdio.h>

static int vprint(FILE *fp, const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = __EVL(vfprintf)(fp, fmt, ap);
	va_end(ap);
	va_start(ap, fmt);
	ret += __EVL(vprintf)(fmt, ap);
	va_end(ap);
	va_start(ap, fmt);
	ret += __EVL(__vfprintf_chk)(fp, 1, fmt, ap);
	va_end(ap);
	va_start(ap, fmt);
	ret += __EVL(__vprintf_chk)(1, fmt, ap);
	va_end(ap);

	return ret;
}

int main(int argc, char *argv[])
{
	FILE *fp = stderr;
	int ret;

	ret = __EVL(printf)("%d\n", argc);
	ret += __EVL(fprintf)(fp, "%s\n", argv[0]);
	ret += __EVL(__printf_chk)(1, "%d\n", argc);
	ret += __EVL(__fprintf_chk)(fp, 1, "%s\n", argv[0]);
	ret += vprint(fp, "%d\n", argc);
	ret += __EVL(puts)("puts");
	ret += __EVL(fputs)("fputs", fp);
	ret += __EVL(putchar)('c');
	ret += __EVL(fputc)('c', fp);
	ret += (int)__EVL(fwrite)("fwrite", 1, 6, fp);
	ret += __EVL(fclose)(fp);

	return ret;
}
