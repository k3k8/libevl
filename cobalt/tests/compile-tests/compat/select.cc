/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/compat/sys/select.h>

int main(int argc, char *argv[])
{
	struct timeval tv;
	fd_set rfds;

	FD_ZERO(&rfds);
	FD_SET(0, &rfds);
	tv.tv_sec = 0;
	tv.tv_usec = 0;

	return __EVL(select)(1, &rfds, NULL, NULL, &tv);
}
