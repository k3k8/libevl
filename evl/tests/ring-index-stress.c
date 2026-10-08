/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <pthread.h>
#include <stdlib.h>
#include <sched.h>
#include <unistd.h>
#include <evl/atomic.h>
#include <evl/ring.h>
#include "helpers.h"

#define RING_ORDER	4
#define NR_SLOTS	(1U << RING_ORDER)
#define NR_PRODUCERS	4
#define NR_CONSUMERS	4
#define PER_PRODUCER	200000UL
#define TOTAL		(NR_PRODUCERS * PER_PRODUCER)

#if NR_PRODUCERS + NR_CONSUMERS > NR_SLOTS
#error "too many peers for the ring size"
#endif

DEFINE_EVL_RING(index_ring, RING_ORDER);

struct shared_state {
	struct index_ring pool;
	struct index_ring data;
	_Atomic unsigned long consumed;
	_Atomic unsigned long payload[NR_SLOTS];
	_Atomic unsigned char seen[TOTAL];
};

static struct shared_state *shared;

static void *producer(void *arg)
{
	unsigned long id = (unsigned long)arg, n;
	unsigned int slot;

	for (n = 0; n < PER_PRODUCER; n++) {
		while (!evl_dequeue_index_ring(&shared->pool, &slot))
			sched_yield();
		__Texpr_assert(slot < NR_SLOTS);
		atomic_set_seqcst(&shared->payload[slot],
				id * PER_PRODUCER + n + 1);
		evl_enqueue_index_ring(&shared->data, slot);
	}

	return NULL;
}

static void *consumer(void *arg)
{
	unsigned int slot;
	unsigned long v;

	for (;;) {
		if (atomic_read_seqcst(&shared->consumed) == TOTAL)
			return NULL;
		if (!evl_dequeue_index_ring(&shared->data, &slot)) {
			sched_yield();
			continue;
		}
		__Texpr_assert(slot < NR_SLOTS);
		v = atomic_read_seqcst(&shared->payload[slot]);
		__Texpr_assert(v >= 1 && v <= TOTAL);
		__Texpr_assert(atomic_fetch_add_acqrel(&shared->seen[v - 1], 1) == 0);
		atomic_set_seqcst(&shared->payload[slot], 0);
		evl_enqueue_index_ring(&shared->pool, slot);
		atomic_fetch_add_acqrel(&shared->consumed, 1);
	}
}

static void reset(void)
{
	unsigned long n;

	evl_fill_index_ring(&shared->pool);
	evl_clear_index_ring(&shared->data);
	atomic_set_seqcst(&shared->consumed, 0);
	for (n = 0; n < TOTAL; n++)
		atomic_set_seqcst(&shared->seen[n], 0);
}

static void check(void)
{
	unsigned long n, count = 0;
	unsigned int slot;

	for (n = 0; n < TOTAL; n++)
		__Texpr_assert(atomic_read_seqcst(&shared->seen[n]) == 1);

	__Texpr_assert(!evl_dequeue_index_ring(&shared->data, &slot));

	while (evl_dequeue_index_ring(&shared->pool, &slot))
		count++;

	__Texpr_assert(count == NR_SLOTS);
}

static void run_threads(void)
{
	pthread_t producers[NR_PRODUCERS], consumers[NR_CONSUMERS];
	unsigned long n;

	for (n = 0; n < NR_CONSUMERS; n++)
		__Texpr_assert(pthread_create(consumers + n, NULL,
					consumer, NULL) == 0);

	for (n = 0; n < NR_PRODUCERS; n++)
		__Texpr_assert(pthread_create(producers + n, NULL,
					producer, (void *)n) == 0);

	for (n = 0; n < NR_PRODUCERS; n++)
		__Texpr_assert(pthread_join(producers[n], NULL) == 0);

	for (n = 0; n < NR_CONSUMERS; n++)
		__Texpr_assert(pthread_join(consumers[n], NULL) == 0);
}

static void run_processes(void)
{
	unsigned long n;
	int status;
	pid_t pid;

	for (n = 0; n < NR_CONSUMERS; n++) {
		pid = fork();
		__Texpr_assert(pid >= 0);
		if (pid == 0) {
			consumer(NULL);
			_exit(0);
		}
	}

	for (n = 0; n < NR_PRODUCERS; n++) {
		pid = fork();
		__Texpr_assert(pid >= 0);
		if (pid == 0) {
			producer((void *)n);
			_exit(0);
		}
	}

	for (n = 0; n < NR_PRODUCERS + NR_CONSUMERS; n++) {
		__Texpr_assert(wait(&status) > 0);
		__Texpr_assert(status == 0);
	}
}

int main(int argc, char *argv[])
{
	shared = mmap(NULL, sizeof(*shared), PROT_READ|PROT_WRITE,
		MAP_SHARED|MAP_ANONYMOUS, -1, 0);
	__Texpr_assert(shared != MAP_FAILED);
	__Texpr_assert(((unsigned long)shared & (EVL_RING_ALIGNMENT - 1)) == 0);

	reset();
	run_threads();
	check();

	reset();
	run_processes();
	check();

	return 0;
}
