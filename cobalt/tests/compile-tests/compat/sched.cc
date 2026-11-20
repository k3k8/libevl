/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/compat/sched.h>

int main(int argc, char *argv[])
{
	struct sched_param_ex param_ex;
	int policy;

	param_ex.sched_priority = sched_get_priority_min_ex(SCHED_FIFO);
	sched_setscheduler_ex(0, SCHED_FIFO, &param_ex);
	sched_getscheduler_ex(0, &policy, &param_ex);

	return sched_get_priority_max_ex(policy);
}
