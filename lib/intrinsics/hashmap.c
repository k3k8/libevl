/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <evl/intrinsics/hashmap.h>

struct hashmap_slot {
	_Atomic(uintptr_t) key;
	_Atomic(uintptr_t) value;
};

/*
 * To keep things simple, this hash map only grows, never
 * shrinks. Removed entries are marked by a tombstone (i.e. zero
 * value), not deallocated. We never free a resized map either, so
 * that concurrent readers never risk treading on free memory.
 */
struct evli_hashmap_table {
	struct evli_hashmap_table *retired;
	unsigned int occupancy;
	unsigned int shift;
	struct hashmap_slot slots[];
};

#define HASHMAP_MIN_SHIFT	5

static inline unsigned int table_size(const struct evli_hashmap_table *t)
{
	return 1U << t->shift;
}

static inline unsigned int hash_key(uintptr_t key, unsigned int shift)
{
	/* Use Golden Ratio hashing. */
	return (unsigned int)
		(((uint64_t)key * 0x9e3779b97f4a7c15ULL) >> (64 - shift));
}

/* Check whether slot points at live data or a tombstone. */
static inline bool is_live_data(const struct hashmap_slot *slot)
{
	return slot->value != 0;
}

uintptr_t evli_lookup_hashmap(struct evli_hashmap *map, uintptr_t key)
{
	struct evli_hashmap_table *t;
	struct hashmap_slot *slot;
	unsigned int n, m, mask;
	uintptr_t k;

	t = atomic_read(&map->table);
	if (t == NULL)
		return 0;

	mask = table_size(t) - 1;
	n = hash_key(key, t->shift);
	for (m = 0; m <= mask; m++, n = (n + 1) & mask) {
		slot = t->slots + n;
		k = atomic_read(&slot->key);
		if (k == 0)
			break;
		if (k == key)
			return atomic_read(&slot->value);
	}

	return 0;
}

static struct evli_hashmap_table *alloc_table(unsigned int shift)
{
	struct evli_hashmap_table *t;

	t = calloc(1, sizeof(*t) + (sizeof(t->slots[0]) << shift));
	if (t == NULL)
		return NULL;

	t->shift = shift;

	return t;
}

/* map->lock held. */
static void set_slot(struct evli_hashmap_table *t,
		uintptr_t key, uintptr_t value)
{
	unsigned int mask = table_size(t) - 1, n;
	struct hashmap_slot *slot;

	for (n = hash_key(key, t->shift);; n = (n + 1) & mask) {
		slot = t->slots + n;
		if (slot->key == 0) {
			t->occupancy++;
			break;
		}
		if (slot->key == key || !is_live_data(slot))
			break;
	}

	atomic_set(&slot->value, value);
	atomic_set(&slot->key, key);
}

/* map->lock held. */
static struct evli_hashmap_table *
rebuild_table(struct evli_hashmap_table *old)
{
	unsigned int n, live = 0, shift = HASHMAP_MIN_SHIFT;
	struct evli_hashmap_table *t;

	if (old) {
		for (n = 0; n < table_size(old); n++)
			live += is_live_data(old->slots + n);
		shift = old->shift;
		if (live + 1 > table_size(old) / 2)
			shift++;
	}

	t = alloc_table(shift);
	if (t == NULL)
		return NULL;

	/*
	 * Keeping the retired table in our books this way is
	 * basically done in order to silence valgrind.
	 */
	t->retired = old;

	if (old) {
		for (n = 0; n < table_size(old); n++) {
			if (is_live_data(old->slots + n))
				set_slot(t, old->slots[n].key,
					old->slots[n].value);
		}
	}

	return t;
}

int evli_insert_hashmap(struct evli_hashmap *map,
			uintptr_t key, uintptr_t value)
{
	struct evli_hashmap_table *t;
	int ret = 0;

	if (key == 0 || value == 0)
		return -EINVAL;

	pthread_mutex_lock(&map->lock);

	t = map->table;
	if (t == NULL || t->occupancy + 1 > table_size(t) / 4 * 3) {
		t = rebuild_table(t);
		if (t == NULL) {
			ret = -ENOMEM;
			goto out;
		}
		set_slot(t, key, value);
		atomic_set(&map->table, t);
	} else {
		set_slot(t, key, value);
	}
out:
	pthread_mutex_unlock(&map->lock);

	return ret;
}

uintptr_t evli_remove_hashmap(struct evli_hashmap *map, uintptr_t key)
{
	struct evli_hashmap_table *t;
	struct hashmap_slot *slot;
	unsigned int n, m, mask;
	uintptr_t value = 0;

	pthread_mutex_lock(&map->lock);

	t = map->table;
	if (t == NULL)
		goto out;

	mask = table_size(t) - 1;
	n = hash_key(key, t->shift);
	for (m = 0; m <= mask; m++, n = (n + 1) & mask) {
		slot = t->slots + n;
		if (slot->key == 0)
			break;
		if (slot->key == key) {
			value = slot->value;
			atomic_set(&slot->value, 0); /* Tombstone. */
			break;
		}
	}
out:
	pthread_mutex_unlock(&map->lock);

	return value;
}
