/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum <rpm@xenomai.org>
 *
 * A lightweight, lock-free mp/mc FIFO ring of indices based on Ruslan
 * Nikolaev's Scalable Circular Queue (single-width CAS variant):
 * http://drops.dagstuhl.de/opus/volltexte/2019/11335/pdf/LIPIcs-DISC-2019-28.pdf
 * https://github.com/rusnikola/lfqueue.git
 *
 * Copyright (C) 2019 Ruslan Nikolaev
 *
 * With k: number of concurrent readers/writers,
 *      n: ring entries (i.e. 1 << order)
 * Requirement: k <= n
 *
 * The ring carries indices in the [0, n) range, each of them present
 * at most once at any time, so that it can never be full. The ring
 * holds no pointer, which makes it suitable for sharing between
 * processes mapping it at different addresses.
 *
 * DEFINE_EVL_RING(name=foo, order=10); defines a ring data structure
 * typenamed "foo" with 2^10 entries, along with the inline operations:
 *
 * void evl_enqueue_foo(struct foo *ring, unsigned int idx);	// push an index
 * bool evl_dequeue_foo(struct foo *ring, unsigned int *pidx);	// pop oldest pending index
 * void evl_clear_foo(struct foo *ring);			// clear the ring
 * void evl_fill_foo(struct foo *ring);				// fill the ring with a 0-based seq of indices
 *
 * DEFINE_EVL_RING_STATIC(name=foo, order=10) defines a ring
 * statically as a variable named "foo".
 *
 * CAUTION:
 *
 * - Unlike evl_enqueue_foo() and evl_dequeue_foo() which are
 * intrinsically lockless operations, evl_clear_foo() and
 * evl_fill_foo() need explicit serialization with concurrent callers.
 *
 * - Rings living in dynamically allocated or shared memory need
 * SIZEOF_EVL_RING(order) bytes aligned on EVL_RING_ALIGNMENT.
 */

#ifndef _EVL_RING_H
#define _EVL_RING_H

#include <evl/ring_base.h>

#if __SIZEOF_POINTER__ == 8
#define EVL_RING_MINORDER		(EVL_RING_CACHELINE_SHIFT - 3)
#else
#define EVL_RING_MINORDER		(EVL_RING_CACHELINE_SHIFT - 2)
#endif

#define __evl_ring_unsafe_spins		10000

#define __evl_ring_threshold3(__half, __n)	((long)((__half) + (__n) - 1))

struct __evl_ring {
	struct __evl_ring_base base;
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_t) array[0];
};

static inline void __evl_ring_clear(struct __evl_ring *ring, size_t order)
{
	size_t n = __evl_ring_cells(order), m;

	for (m = 0; m < n; m++)
		atomic_init(&ring->array[m], (lfatomic_t)-1);

	atomic_init(&ring->base.head, 0);
	atomic_init(&ring->base.tail, 0);
	atomic_init(&ring->base.threshold, -1);
}

static inline void __evl_ring_fill(struct __evl_ring *ring, size_t order)
{
	size_t half = (size_t)1U << order, n = half * 2, m, idx;

	for (m = 0; m < half; m++) {
		idx = __evl_ring_map(m, order, n, EVL_RING_MINORDER);
		atomic_init(&ring->array[idx], n +
			__evl_ring_map_raw(m, order, half, EVL_RING_MINORDER));
	}

	for (; m < n; m++) {
		idx = __evl_ring_map(m, order, n, EVL_RING_MINORDER);
		atomic_init(&ring->array[idx], (lfatomic_t)-1);
	}

	atomic_init(&ring->base.head, 0);
	atomic_init(&ring->base.tail, half);
	atomic_init(&ring->base.threshold, __evl_ring_threshold3(half, n));
}

static __always_inline
void __evl_ring_enqueue(struct __evl_ring *ring, size_t order, unsigned int idx)
{
	size_t tidx, half = (size_t)1U << order, n = half * 2;
	lfatomic_t tail, entry, ecycle, tcycle, eidx;

	eidx = idx ^ (n - 1);

	for (;;) {
		tail = atomic_fetch_add_acqrel(&ring->base.tail, 1);
		tcycle = (tail << 1) | (2 * n - 1);
		tidx = __evl_ring_map(tail, order, n, EVL_RING_MINORDER);
		entry = atomic_read(&ring->array[tidx]);
	retry:
		ecycle = entry | (2 * n - 1);
		if (__evl_ring_cmp(ecycle, <, tcycle) &&
			(entry == ecycle ||
				(entry == (ecycle ^ n) &&
					__evl_ring_cmp(atomic_read(&ring->base.head),
							<=, tail)))) {
			if (!atomic_try_cmpxchg_weak(&ring->array[tidx], &entry,
							tcycle ^ eidx))
				goto retry;

			if (atomic_read_seqcst(&ring->base.threshold) !=
				__evl_ring_threshold3(half, n))
				atomic_set_seqcst(&ring->base.threshold,
						__evl_ring_threshold3(half, n));

			return;
		}
	}
}

static __always_inline
bool __evl_ring_dequeue(struct __evl_ring *ring, size_t order, unsigned int *pidx)
{
	lfatomic_t head, entry, entry_new, ecycle, hcycle, tail;
	size_t hidx, n = __evl_ring_cells(order);
	unsigned int spins;

	if (atomic_read_seqcst(&ring->base.threshold) < 0)
		return false;

	for (;;) {
		head = atomic_fetch_add_acqrel(&ring->base.head, 1);
		hcycle = (head << 1) | (2 * n - 1);
		hidx = __evl_ring_map(head, order, n, EVL_RING_MINORDER);
		spins = 0;
	again:
		entry = atomic_read(&ring->array[hidx]);
		do {
			ecycle = entry | (2 * n - 1);
			if (ecycle == hcycle) {
				atomic_fetch_or_acqrel(&ring->array[hidx], n - 1);
				*pidx = entry & (n - 1);
				return true;
			}
			if ((entry | n) != ecycle) {
				entry_new = entry & ~(lfatomic_t)n;
				if (entry == entry_new)
					break;
			} else {
				if (++spins <= __evl_ring_unsafe_spins)
					goto again;
				entry_new = hcycle ^ ((~entry) & n);
			}
		} while (__evl_ring_cmp(ecycle, <, hcycle) &&
			!atomic_try_cmpxchg_weak(&ring->array[hidx],
						&entry, entry_new));

		tail = atomic_read(&ring->base.tail);
		if (__evl_ring_cmp(tail, <=, head + 1)) {
			__evl_ring_catchup(&ring->base, tail, head + 1);
			atomic_fetch_sub_acqrel(&ring->base.threshold, 1);
			return false;
		}
		if (atomic_fetch_sub_acqrel(&ring->base.threshold, 1) <= 0)
			return false;
	}
}

#define TYPEOF_EVL_RING(__name, __order)					\
struct __name {									\
	struct __evl_ring_base base;						\
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_t)			\
		array[__evl_ring_cells(__order)];				\
} __aligned(EVL_RING_ALIGNMENT)

#define SIZEOF_EVL_RING(__order)	\
	sizeof(TYPEOF_EVL_RING(, __order))

#define DEFINE_EVL_RING(__name, __order)				\
									\
TYPEOF_EVL_RING(__name, __order);					\
									\
static inline void							\
evl_enqueue_ ## __name (struct __name *ring, unsigned int idx)		\
{									\
	__evl_ring_enqueue((struct __evl_ring *)ring, __order, idx);	\
}									\
									\
static inline bool							\
evl_dequeue_ ## __name (struct __name *ring, unsigned int *pidx)	\
{									\
	return __evl_ring_dequeue((struct __evl_ring *)ring, __order, pidx); \
}									\
									\
static inline void							\
evl_clear_ ## __name (struct __name *ring)				\
{									\
	__evl_ring_clear((struct __evl_ring *)ring, __order);		\
}									\
									\
static inline void							\
evl_fill_ ## __name (struct __name *ring)				\
{									\
	__evl_ring_fill((struct __evl_ring *)ring, __order);		\
}									\
struct __evl_ring_decl_ ## __name

#define DEFINE_EVL_RING_STATIC(__name, __order)				\
	DEFINE_EVL_RING(__name, __order);				\
	struct __name __name = {					\
		.base = {						\
			.head = 0,					\
			.tail = 0,					\
			.threshold = -1,				\
		},							\
		.array = { [0 ... __evl_ring_cells(__order) - 1] =	\
			(lfatomic_t)-1 },				\
	}

#endif /* _EVL_RING_H */
