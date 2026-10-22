/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2021 Philippe Gerum <rpm@xenomai.org>
 *
 * Definitions shared by the lock-free mp/mc FIFO rings based on
 * Ruslan Nikolaev's Scalable Circular Queue:
 * http://drops.dagstuhl.de/opus/volltexte/2019/11335/pdf/LIPIcs-DISC-2019-28.pdf
 * https://github.com/rusnikola/lfqueue.git
 *
 * Copyright (C) 2019 Ruslan Nikolaev
 */

#ifndef _EVL_RING_BASE_H
#define _EVL_RING_BASE_H

#ifdef __cplusplus
/*
 * C11 and C++ atomic APIs do not mix well at the moment.
 */
#error "ring API is not available from C++"
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <evl/compiler.h>
#include <evl/atomic.h>

/*
 * Assume a large 128-byte cacheline size which fits all architectures
 * we run on. Minimum cacheline size we support is 32 bytes.
 */
#define EVL_RING_CACHELINE_SHIFT	7U
#define EVL_RING_CACHELINE_BYTES	(1U << EVL_RING_CACHELINE_SHIFT)
#define EVL_RING_ALIGNMENT		(EVL_RING_CACHELINE_BYTES * 2)

#if __SIZEOF_POINTER__ > 8
#error "pointers wider than 64 bits are not supported"
#elif __SIZEOF_POINTER__ == 8
typedef int64_t lfsatomic_t;
typedef uint64_t lfatomic_t;
typedef __uint128_t lfatomic_big_t;
#else
typedef int32_t lfsatomic_t;
typedef uint32_t lfatomic_t;
typedef uint64_t lfatomic_big_t;
#endif

#define __evl_ring_cmp(__x, __op, __y)	((lfsatomic_t)((__x) - (__y)) __op 0)

#define __evl_ring_cells(__order)	((size_t)1U << ((__order) + 1))

struct __evl_ring_base {
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_t) head;
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfsatomic_t) threshold;
	__aligned(EVL_RING_CACHELINE_BYTES) _Atomic(lfatomic_t) tail;
};

static inline size_t __evl_ring_map_raw(lfatomic_t idx, size_t order,
					size_t n, size_t minorder)
{
	if (order < minorder)
		return (size_t)(idx & (n - 1));

	return (size_t)(((idx & (n - 1)) >> (order - minorder)) |
			((idx << minorder) & (n - 1)));
}

static inline size_t __evl_ring_map(lfatomic_t idx, size_t order,
				size_t n, size_t minorder)
{
	return __evl_ring_map_raw(idx, order + 1, n, minorder);
}

static __always_inline
void __evl_ring_catchup(struct __evl_ring_base *ring,
			lfatomic_t tail, lfatomic_t head)
{
	while (!atomic_try_cmpxchg_weak(&ring->tail, &tail, head)) {
		head = atomic_read(&ring->head);
		tail = atomic_read(&ring->tail);
		if (__evl_ring_cmp(tail, >=, head))
			break;
	}
}

#endif /* _EVL_RING_BASE_H */
