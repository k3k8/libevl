/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cstddef>
#include <cobalt/compat/pthread.h>

static void *body(void *arg)
{
	return arg;
}

int main(int argc, char *argv[])
{
	struct sched_param_ex param_ex;
	pthread_attr_ex_t attr_ex;
	pthread_t tid;
	int mode, policy;

	pthread_setmode_np(0, PTHREAD_WARNSW, &mode);
	pthread_setmode_np(PTHREAD_WARNSW, 0, NULL);
	pthread_attr_init_ex(&attr_ex);
	pthread_attr_setschedpolicy_ex(&attr_ex, SCHED_FIFO);
	param_ex.sched_priority = 1;
	pthread_attr_setschedparam_ex(&attr_ex, &param_ex);
	pthread_create_ex(&tid, &attr_ex, body, NULL);
	pthread_getschedparam_ex(tid, &policy, &param_ex);
	pthread_setschedparam_ex(tid, policy, &param_ex);

	return pthread_attr_destroy_ex(&attr_ex);
}
