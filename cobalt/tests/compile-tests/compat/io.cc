/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/compat/unistd.h>
#include <cobalt/compat/sys/ioctl.h>

int main(int argc, char *argv[])
{
	char buf[16];
	int n = 0;

	__EVL(write)(1, "x", 1);
	__EVL(read)(0, buf, sizeof(buf));
	__EVL(ioctl)(0, FIONREAD, &n);

	return n;
}
