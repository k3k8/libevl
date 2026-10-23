/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2021 Philippe Gerum <rpm@xenomai.org>
 *
 * A lighweight, lock-free mp/mc FIFO ring data structure based on
 * Ruslan Nikolaev's Scalable Circular Queue (double-width CAS
 * variant):
 * http://drops.dagstuhl.de/opus/volltexte/2019/11335/pdf/LIPIcs-DISC-2019-28.pdf
 * https://github.com/rusnikola/lfqueue.git
 *
 * Copyright (C) 2019 Ruslan Nikolaev
 *
 * With k: number of concurrent readers/writers,
 *      n: ring entries (i.e. 1 << order)
 * Requirement: k <= n
 *
 * Adaptation to EVL:
 *
 * The EVL ring lives in a header-only library in order to benefit the
 * most from compile-time optimizations (typically constant
 * folding/propagation) for any given constant size. When expanded,
 * DEFINE_EVL_RINGPTR() defines:
 *
 * - a ring data structure type of the required size (number of entries).
 * - an API, namely the queue, dequeue and reset inline routines to
 *   manipulate that particular ring type.
 *
 * e.g. DEFINE_EVL_RINGPTR(name=foo, order=10); defines a ring data
 * structure typenamed "foo" with 2^10 entries. The inline operations
 * generated would be:
 *
 * bool evl_enqueue_foo(struct foo *ring, void *data,
 *			struct evl_ring_cursor *cursor) // push next data
 * bool evl_dequeue_foo(struct foo *ring, void **pdata) // pull heading data
 * void evl_clear_foo(struct foo *ring)	// clear ring (no concurrent access)
 * void evl_init_cursor_foo(struct evl_ring_cursor *cursor) // reset write cursor to ring
 *
 * DEFINE_EVL_RINGPTR_STATIC(name=foo, order=10); defines the same, plus
 * the empty ring instance "foo". A large ring may have to be
 * allocated at runtime. Use DEFINE_EVL_RINGPTR_DYNAMIC() for this,
 * which also defines:
 *
 * struct foo *evl_alloc_foo(void)	// allocate an empty ring
 *
 * evl_alloc_foo() returns NULL and sets errno on failure.
 *
 * If you need to share a single ring data structure between distinct
 * compilation units, you should define it once in a particular unit,
 * then export its API which encapsulates calls to the associated
 * queue and dequeue routines.
 *
 * libatomic might be needed to use this code on some platform/gcc
 * combos in order to obtain cmpxchg16.
 */

#ifndef _EVL_RINGPTR_H
#define _EVL_RINGPTR_H

#include <errno.h>
#include <string.h>
#include <evl/ring_base.h>

#if __SIZEOF_POINTER__ == 8
#define EVL_RINGPTR_MINORDER		(EVL_RING_CACHELINE_SHIFT - 4)
#else
#define EVL_RINGPTR_MINORDER		(EVL_RING_CACHELINE_SHIFT - 3)
#endif

#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define __evl_ringptr_array_entry(__x)	((_Atomic(lfatomic_t) *)(__x) + 1)
#else
#define __evl_ringptr_array_entry(__x)	((_Atomic(lfatomic_t) *)(__x))
#endif

#define __evl_ringptr_aba_shift	(sizeof(lfatomic_big_t) * 4)
#define __evl_ringptr_aba_mask	(~(lfatomic_big_t)0U << __evl_ringptr_aba_shift)

#define __evl_ringptr_entry(__x)	((lfatomic_t)(((__x) & __evl_ringptr_aba_mask) >> __evl_ringptr_aba_shift))
#define __evl_ringptr_pointer(__x)	((lfatomic_t)(((__x) & ~__evl_ringptr_aba_mask)))
#define __evl_ringptr_pair(__e, __p)	\
	(((lfatomic_big_t)(__e) << __evl_ringptr_aba_shift) | ((lfatomic_big_t)(__p)))

struct __evl_ringptr {
	struct __evl_ring_base base;
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_big_t) array[0];
};

struct evl_ring_cursor {
	lfatomic_t head;
};

/*
 * Probing a cell does not need a fully atomic load, which would
 * involve a locked RMW operation on most architectures. A split load
 * is enough.
 */
static inline lfatomic_big_t __evl_ringptr_load(_Atomic(lfatomic_big_t) *cell)
{
	_Atomic(lfatomic_t) *half = (_Atomic(lfatomic_t) *)cell;
	lfatomic_t words[2];
	lfatomic_big_t pair;

	words[0] = atomic_read(half);
	words[1] = atomic_read(half + 1);
	memcpy(&pair, words, sizeof(pair));

	return pair;
}

static inline size_t __evl_ringptr_map(lfatomic_t idx, size_t order, size_t n)
{
	return __evl_ring_map(idx, order, n, EVL_RINGPTR_MINORDER);
}

#define __evl_ringptr_threshold4(__n) ((long)(2 * (__n) - 1))

static inline void __evl_ringptr_clear(struct __evl_ringptr *ring, size_t order)
{
	size_t n = __evl_ring_cells(order), m;

	for (m = 0; m < n; m++)
		atomic_init(&ring->array[m], 0);

	atomic_init(&ring->base.head, n);
	atomic_init(&ring->base.tail, n);
	atomic_init(&ring->base.threshold, -1);
}

static __always_inline
bool __evl_ringptr_enqueue(struct __evl_ringptr *ring, size_t order,
			void *ptr, struct evl_ring_cursor *cursor)
{
	size_t tidx, n = __evl_ring_cells(order);
	lfatomic_t tail, entry, ecycle, tcycle;
	lfatomic_big_t pair;

	tail = atomic_read_seqcst(&ring->base.tail);
	if (tail >= cursor->head + n) {
		cursor->head = atomic_read_seqcst(&ring->base.head);
		if (tail >= cursor->head + n)
			return false;
	}

	for (;;) {
		tail = atomic_fetch_add_acqrel(&ring->base.tail, 1);
		tcycle = tail & ~(lfatomic_t)(n - 1);
		tidx = __evl_ringptr_map(tail, order, n);
		pair = __evl_ringptr_load(&ring->array[tidx]);
	retry:
		entry = __evl_ringptr_entry(pair);
		ecycle = entry & ~(lfatomic_t)(n - 1);
		if (__evl_ring_cmp(ecycle, <, tcycle) &&
			(entry == ecycle ||
				(entry == (ecycle | 0x2) &&
					atomic_read(&ring->base.head) <= tail))) {
			if (!atomic_try_cmpxchg_weak(&ring->array[tidx], &pair,
					__evl_ringptr_pair(tcycle | 0x1, (lfatomic_t)ptr)))
				goto retry;

			if (atomic_read_seqcst(&ring->base.threshold) !=
				__evl_ringptr_threshold4(n))
				atomic_set_seqcst(&ring->base.threshold,
						__evl_ringptr_threshold4(n));

			return true;
		}

		if (tail + 1 >= cursor->head + n) {
			cursor->head = atomic_read_seqcst(&ring->base.head);
			if (tail + 1 >= cursor->head + n)
				return false;
		}
	}
}

static __always_inline
bool __evl_ringptr_dequeue(struct __evl_ringptr *ring, size_t order,
			void **ptr)
{
	lfatomic_t head, entry, entry_new, ecycle, hcycle, tail;
	size_t hidx, n = __evl_ring_cells(order);
	lfatomic_big_t pair;

	if (atomic_read_seqcst(&ring->base.threshold) < 0)
		return false;

	for (;;) {
		head = atomic_fetch_add_acqrel(&ring->base.head, 1);
		hcycle = head & ~(lfatomic_t)(n - 1);
		hidx = __evl_ringptr_map(head, order, n);
		entry = atomic_read(__evl_ringptr_array_entry(&ring->array[hidx]));
		do {
			ecycle = entry & ~(lfatomic_t)(n - 1);
			if (ecycle == hcycle) {
				pair = atomic_fetch_and_acqrel(&ring->array[hidx],
						__evl_ringptr_pair(~(lfatomic_t) 0x1, 0));
				*ptr = (void *)__evl_ringptr_pointer(pair);
				return true;
			}
			if ((entry & (~(lfatomic_t) 0x2)) != ecycle) {
				entry_new = entry | 0x2;
				if (entry == entry_new)
					break;
			} else {
				entry_new = hcycle | (entry & 0x2);
			}
		} while (__evl_ring_cmp(ecycle, <, hcycle) &&
			!atomic_try_cmpxchg_weak(
				__evl_ringptr_array_entry(&ring->array[hidx]),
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

#define TYPEOF_EVL_RINGPTR(__name, __order)					\
struct __name {									\
	struct __evl_ring_base base;						\
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_big_t)		\
		array[__evl_ring_cells(__order)];				\
} __aligned(EVL_RING_ALIGNMENT)

#define SIZEOF_EVL_RINGPTR(__order)	\
	sizeof(TYPEOF_EVL_RINGPTR(, __order))

#define DEFINE_EVL_RINGPTR(__name, __order)				\
									\
TYPEOF_EVL_RINGPTR(__name, __order);					\
									\
static inline bool							\
evl_enqueue_ ## __name (struct __name *ring, void *ptr,		\
			struct evl_ring_cursor *cursor)			\
{									\
	return __evl_ringptr_enqueue((struct __evl_ringptr *)ring,	\
				__order, ptr, cursor);			\
}									\
									\
static inline bool							\
evl_dequeue_ ## __name (struct __name *ring, void **pptr)		\
{									\
	return __evl_ringptr_dequeue((struct __evl_ringptr *)ring,	\
				__order, pptr);				\
}									\
									\
static inline void							\
evl_init_cursor_ ## __name (struct evl_ring_cursor *cursor)		\
{									\
	cursor->head = __evl_ring_cells(__order);			\
}									\
									\
static inline void							\
evl_clear_ ## __name (struct __name *ring)				\
{									\
	__evl_ringptr_clear((struct __evl_ringptr *)ring, __order);	\
}									\
struct __evl_ringptr_decl_ ## __name

#define DEFINE_EVL_RINGPTR_STATIC(__name, __order)			\
	DEFINE_EVL_RINGPTR(__name, __order);				\
	struct __name __name = {					\
		.base = {						\
			.head = __evl_ring_cells(__order),		\
			.tail = __evl_ring_cells(__order),		\
			.threshold = -1,				\
		},							\
		.array = { 0 },						\
	}

#define DEFINE_EVL_RINGPTR_DYNAMIC(__name, __order)			\
	DEFINE_EVL_RINGPTR(__name, __order);				\
									\
static inline struct __name *						\
evl_alloc_ ## __name (void)						\
{									\
	void *memptr;							\
	int ret;							\
									\
	ret = posix_memalign(&memptr, EVL_RING_ALIGNMENT,		\
			SIZEOF_EVL_RINGPTR(__order));			\
	if (ret) {							\
		errno = ret;						\
		return NULL;						\
	}								\
									\
	evl_clear_ ## __name (memptr);					\
									\
	return memptr;							\
}									\
struct __evl_ringptr_decl_dyn_ ## __name

#endif /* _EVL_RINGPTR_H */
