/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <pthread.h>
#include <stdlib.h>
#include <sched.h>
#include <stdio.h>
#include <evl/atomic.h>
#include <evl/ring_ptr.h>
#include "helpers.h"

#define RING_ORDER	3
#define NR_PRODUCERS	4
#define NR_CONSUMERS	4
#define PER_PRODUCER	400000UL
#define TOTAL		(NR_PRODUCERS * PER_PRODUCER)

#if NR_PRODUCERS + NR_CONSUMERS > (1 << RING_ORDER)
#error "too many threads for the ring size"
#endif

DEFINE_EVL_RINGPTR_STATIC(ring_stress, RING_ORDER);

static _Atomic(unsigned char) *seen;

static _Atomic unsigned long consumed;

static void *producer(void *arg)
{
	unsigned long id = (unsigned long)arg, n;
	struct evl_ring_cursor cursor;
	void *ptr;

	evl_init_cursor_ring_stress(&cursor);

	for (n = 0; n < PER_PRODUCER; n++) {
		ptr = (void *)(id * PER_PRODUCER + n + 1);
		while (!evl_enqueue_ring_stress(&ring_stress, ptr, &cursor))
			sched_yield();
	}

	return NULL;
}

static void *consumer(void *arg)
{
	unsigned long v;
	void *ptr;

	for (;;) {
		if (atomic_read_seqcst(&consumed) == TOTAL)
			return NULL;
		if (!evl_dequeue_ring_stress(&ring_stress, &ptr)) {
			sched_yield();
			continue;
		}
		v = (unsigned long)ptr;
		__Texpr_assert(v >= 1 && v <= TOTAL);
		__Texpr_assert(atomic_fetch_add_acqrel(&seen[v - 1], 1) == 0);
		atomic_fetch_add_acqrel(&consumed, 1);
	}
}

int main(int argc, char *argv[])
{
	pthread_t producers[NR_PRODUCERS], consumers[NR_CONSUMERS];
	unsigned long n;
	void *ptr;

	seen = calloc(TOTAL, 1);
	__Texpr_assert(seen);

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

	for (n = 0; n < TOTAL; n++)
		__Texpr_assert(seen[n] == 1);

	__Texpr_assert(!evl_dequeue_ring_stress(&ring_stress, &ptr));

	return 0;
}
