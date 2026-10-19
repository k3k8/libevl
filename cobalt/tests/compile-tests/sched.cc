/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/sched.h>

int main(int argc, char *argv[])
{
	struct sched_eparam eparam;
	struct sched_param param;
	int policy;

	__EVL(sched_yield)();
	__EVL(sched_get_priority_min)(SCHED_WEAK);
	__EVL(sched_get_priority_max)(SCHED_QUOTA);
	param.sched_priority = 10;
	__EVL(sched_setscheduler)(0, SCHED_FIFO, &param);
	policy = __EVL(sched_getscheduler)(0);
	eparam.evl.sched_policy = SCHED_TP;
	eparam.evl.sched_priority = 20;
	eparam.evl.sched_tp_partition = 1;
	sched_esetscheduler(0, SCHED_TP, &eparam);
	eparam.evl.sched_quota_group = 1;
	sched_esetscheduler(0, SCHED_QUOTA, &eparam);
	policy = sched_egetscheduler(0, &eparam);

	return policy;
}
