/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/compat/sys/cobalt.h>

int main(int argc, char *argv[])
{
	struct cobalt_threadstat stat;

	cobalt_thread_stat(0, &stat);
	cobalt_thread_harden();
	cobalt_thread_relax();

	return cobalt_thread_mode() + (int)cobalt_read_ns();
}
