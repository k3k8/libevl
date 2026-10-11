/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_HASHMAP_H
#define _EVL_INTRINSINCS_HASHMAP_H

#ifdef __cplusplus
/*
 * C11 and C++ atomic APIs do not mix well at the moment.
 */
#error "hash map API is not available from C++"
#endif

#include <pthread.h>
#include <stdint.h>
#include <evl/atomic.h>

/*
 * A basic hash map offering lock-free lookups. Updaters must run
 * in-band, serialized by a regular mutex.
 */
struct evli_hashmap_table;

struct evli_hashmap {
	_Atomic(struct evli_hashmap_table *) table;
	pthread_mutex_t lock;
};

#define EVLI_HASHMAP_INITIALIZER	{ .lock = PTHREAD_MUTEX_INITIALIZER }

#ifdef __cplusplus
extern "C" {
#endif

uintptr_t evli_lookup_hashmap(struct evli_hashmap *map,
			uintptr_t key);

int evli_insert_hashmap(struct evli_hashmap *map,
			uintptr_t key, uintptr_t value);

uintptr_t evli_remove_hashmap(struct evli_hashmap *map,
			uintptr_t key);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_HASHMAP_H */
