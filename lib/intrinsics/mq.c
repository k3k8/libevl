/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 *
 * This is a zero-copy message queue implementation, built on the EVL
 * depot element. The maximum number of priority levels is 64.
 *
 * Peers map the shared region of the depot, which holds a pool of
 * fixed-size slots to store 'items'. We use Nikolaev rings to manage
 * the free and busy slot lists in a lockless way. There is a single
 * free list, and one busy list per message priority.  The depot
 * element provides us with a couple of counting monitors to wait for
 * availability events on either of the list types (free slot avail
 * and/or readable data avail [in any busy list]).
 *
 * We maintain the following meta-data in the shared memory region:
 *
 *  +-------------------------+
 *  | header                  |
 *  +-------------------------+
 *  | free ring               |
 *  +-------------------------+
 *  | busy ring priority 0    |
 *  |   ...                   |
 *  | busy ring priority 63   |
 *  +-------------------------+
 *  | slot 0                  |
 *  |   ...                   |
 *  | slot maxmsg - 1         |
 *  +-------------------------+
 *
 * CAUTION: Nikolaev rings need at least as many entries as concurrent
 * peers.
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <evl/compiler.h>
#include <evl/atomic.h>
#include <evl/ring.h>
#include <evl/intrinsics/sys.h>
#include <evl/syscall.h>
#include <evl/monitor-abi.h>
#include <evl/intrinsics/mq.h>
#include <evl/intrinsics/sem.h>
#include <evl/intrinsics/signal.h>
#include <evl/intrinsics/thread.h>
#include "internal.h"

#define MQ_SLOT_ALIGN		16

/*
 * A slot owner is either a thread fundle, or a process id with the
 * top bit set for threads not attached to the core (plain fundles
 * never have the top bit set).
 */
#define MQ_PID_TAG		(1U << 31)

#define MQ_NOTIFY_IDLE		0
#define MQ_NOTIFY_BUSY		1
#define MQ_NOTIFY_ARMED		2

struct __evl_mq_header {
	uatomic_t counts[EVLI_MQ_PRIO_MAX];
	uatomic_t notify_state;
	__u32 notify_pid;
	__u32 notify_target;
	__s32 notify_signo;
	__u32 notify_flags;
	__u64 notify_value;
};

struct __evl_mq_slot {
	uatomic_t owner;
	__u32 size;
	__u64 __reserved;
	char data[];
};

struct mq_layout {
	size_t ring_size;
	size_t free_offset;
	size_t rings_offset;
	size_t slots_offset;
	size_t slot_size;
	size_t size;
	__u32 order;
};

static inline size_t align_size(size_t size, size_t align)
{
	return (size + align - 1) & ~(align - 1);
}

static inline size_t ring_size(__u32 order)
{
	return align_size(offsetof(struct __evl_ring, array) +
			__evl_ring_cells(order) * sizeof(lfatomic_t),
			EVL_RING_ALIGNMENT);
}

static inline size_t slot_size(__u32 msgsize)
{
	return align_size(sizeof(struct __evl_mq_slot) + msgsize,
			MQ_SLOT_ALIGN);
}

static void get_layout(__u32 maxmsg, __u32 msgsize,
		struct mq_layout *l)
{
	__u32 order = 0;

	while ((1U << order) < maxmsg)
		order++;

	l->order = order;
	l->ring_size = ring_size(order);
	l->free_offset = align_size(sizeof(struct __evl_mq_header),
				EVL_RING_ALIGNMENT);
	l->rings_offset = l->free_offset + l->ring_size;
	l->slots_offset = l->rings_offset + l->ring_size * EVLI_MQ_PRIO_MAX;
	l->slot_size = slot_size(msgsize);
	l->size = align_size(l->slots_offset + l->slot_size * maxmsg,
			(size_t)sysconf(_SC_PAGESIZE));
}

static inline struct __evl_mq_header *get_header(struct evli_mq *mq)
{
	return mq->base;
}

static inline struct __evl_ring *get_free_ring(struct evli_mq *mq)
{
	return mq->base + align_size(sizeof(struct __evl_mq_header),
				EVL_RING_ALIGNMENT);
}

static inline struct __evl_ring *
get_prio_ring(struct evli_mq *mq, unsigned int prio)
{
	size_t rsz = ring_size(mq->order);

	return (void *)get_free_ring(mq) + rsz * (prio + 1);
}

static inline struct __evl_mq_slot *
get_slot(struct evli_mq *mq, unsigned int idx)
{
	void *slots = get_prio_ring(mq, EVLI_MQ_PRIO_MAX);

	return slots + slot_size(mq->msgsize) * idx;
}

static inline __u32 get_owner_tag(void)
{
	return evli_current() ?: MQ_PID_TAG | (__u32)getpid();
}

int evli_create_mq(const char *name, int clone_flags,
		int clockfd, __u32 maxmsg, __u32 msgsize, mode_t mode)
{
	struct evl_depot_attrs attrs;
	struct __evl_ring *ring;
	struct mq_layout l;
	unsigned int n;
	void *image;
	int ret;

	if (maxmsg == 0 || maxmsg > EVLI_MQ_MAXMSG_MAX ||
		msgsize == 0 || msgsize > EVLI_MQ_MSGSIZE_MAX)
		return -EINVAL;

	get_layout(maxmsg, msgsize, &l);
	if (l.size > EVL_DEPOT_SIZE_MAX)
		return -EINVAL;

	ret = posix_memalign(&image, EVL_RING_ALIGNMENT, l.slots_offset);
	if (ret)
		return -ret;

	/*
	 * This is the image we pass to the core for atomic
	 * publication.
	 */
	memset(image, 0, l.slots_offset);

	/* Prep the free list. */
	ring = image + l.free_offset;
	__evl_ring_clear(ring, l.order);
	for (n = 0; n < maxmsg; n++)
		__evl_ring_enqueue(ring, l.order, n);

	/* Then build each busy list. */
	for (n = 0; n < EVLI_MQ_PRIO_MAX; n++) {
		ring = image + l.rings_offset + l.ring_size * n;
		__evl_ring_clear(ring, l.order);
	}

	memset(&attrs, 0, sizeof(attrs));
	attrs.size = l.size;
	attrs.image_ptr = __evl_ptr64(image);
	attrs.image_size = l.slots_offset;
	attrs.capacity = maxmsg;
	attrs.itemsize = msgsize;
	attrs.clockfd = clockfd;
	attrs.mode = mode;
	ret = evli_create_element(EVL_DEPOT_DEV, name, &attrs,
				clone_flags, NULL);
	free(image);

	return ret;
}

int evli_open_mq(const char *name, int oflag)
{
	return evli_open_element(EVL_DEPOT_DEV, oflag & (O_ACCMODE|O_NONBLOCK),
				"%s", name);
}

int evli_unlink_mq(const char *name)
{
	int efd, ret;

	efd = evli_open_mq(name, O_RDONLY);
	if (efd < 0)
		return efd;

	ret = ioctl(efd, EVL_DEPIOC_UNLINK) ? -errno : 0;
	close(efd);

	return ret;
}

int evli_attach_mq(struct evli_mq *mq, int efd)
{
	struct evl_depot_binding bind;
	struct mq_layout l;

	if (ioctl(efd, EVL_DEPIOC_BIND, &bind))
		return -errno;

	/* All peers must agree on the layout. */
	get_layout(bind.capacity, bind.itemsize, &l);
	if (l.size != bind.size) {
		munmap((void *)(uintptr_t)bind.addr, bind.size);
		return -EINVAL;
	}

	mq->efd = efd;
	mq->accmode = bind.accmode;
	mq->base = (void *)(uintptr_t)bind.addr;
	mq->size = bind.size;
	mq->maxmsg = bind.capacity;
	mq->msgsize = bind.itemsize;
	mq->order = l.order;
	evli_init_sem(&mq->items, bind.items.sstate_offset);
	evli_init_sem(&mq->slots, bind.slots.sstate_offset);

	return 0;
}

static inline bool is_polled(struct __evl_monitor_sstate *sst)
{
	return !!atomic_read_seqcst(&sst->u.event.pollrefs);
}

/*
 * Pretty much the same as evli_tryput_sem(), also telling whether we
 * transitioned from zero to non-zero count.
 */
static int post_count(struct evli_monitor *mon, bool *was_empty)
{
	struct __evl_monitor_sstate *sst;
	__s32 val, sigval = 1;

	sst = __evl_shared_memory + mon->sstate_offset;
	val = atomic_read(&sst->u.event.value);
	*was_empty = val == 0;

	if (val < 0 || is_polled(sst))
		goto slow_path;

	while (!atomic_try_cmpxchg_weak_release(&sst->u.event.value,
						&val, val + 1)) {
		if (val < 0)
			goto slow_path;
	}

	*was_empty = val == 0;
	/* Pairs with smp_mb__after_atomic() on pollrefs in the core. */
	atomic_fence_seqcst();
	if (!is_polled(sst))
		return 0;

	sigval = 0;
slow_path:
	return __evl_transparent_functl(evli_monitor_fundle(mon),
					EVL_MONIOC_SIGNAL, &sigval);
}

/*
 * A thread which is not attached to the core may only issue
 * non-blocking requests, whether or not the call would block.
 */
static int check_caller(struct evli_mq *mq, int flags)
{
	int fflags;

	if (flags & EVLI_MQ_NONBLOCK || evli_current() != EVL_NO_HANDLE)
		return 0;

	fflags = fcntl(mq->efd, F_GETFL);
	if (fflags < 0)
		return -errno;

	return fflags & O_NONBLOCK ? 0 : -EPERM;
}

static int wait_count(struct evli_mq *mq, struct evli_monitor *mon,
		unsigned long request, const struct timespec *timeout,
		int flags)
{
	int ret, mode;

	mode = evli_current_mode();
	if (flags & EVLI_MQ_NONBLOCK ||
		evli_current() == EVL_NO_HANDLE ||
		(mode & (EVL_T_INBAND|EVL_T_WEAK)) != EVL_T_INBAND) {
		ret = evli_tryget_sem(mon);
		if (ret != -EAGAIN || flags & EVLI_MQ_NONBLOCK)
			return ret;
	}

	if (evli_current() == EVL_NO_HANDLE ||
		(mode & (EVL_T_WEAK|EVL_T_INBAND)) == (EVL_T_WEAK|EVL_T_INBAND))
		ret = ioctl(mq->efd, request, timeout);
	else
		ret = oob_ioctl(mq->efd, request, timeout);

	return ret ? -errno : 0;
}

static void push_msg(struct evli_mq *mq, unsigned int idx,
		unsigned int prio)
{
	__evl_ring_enqueue(get_prio_ring(mq, prio), mq->order, idx);
	atomic_fetch_add_acqrel(&get_header(mq)->counts[prio], 1);
}

static bool claim_msg(struct __evl_mq_header *hdr, unsigned int prio)
{
	__u32 count = atomic_read(&hdr->counts[prio]);

	while (count > 0)
		if (atomic_try_cmpxchg_weak(&hdr->counts[prio],
						&count, count - 1))
			return true;

	return false;
}

/*
 * A caller has received permission to pull one busy item from the
 * ring. Do so, dealing with concurrent readers which pull theirs.
 */
static unsigned int pull_msg(struct evli_mq *mq, unsigned int *pidx)
{
	struct __evl_mq_header *hdr = get_header(mq);
	unsigned int prio;

	for (;;) {
		prio = EVLI_MQ_PRIO_MAX;
		while (prio-- > 0) {
			if (!claim_msg(hdr, prio))
				continue;
			while (!__evl_ring_dequeue(get_prio_ring(mq, prio),
							mq->order, pidx))
				;
			return prio;
		}
	}
}

static unsigned int get_free_slot(struct evli_mq *mq)
{
	unsigned int idx;

	while (!__evl_ring_dequeue(get_free_ring(mq), mq->order, &idx))
		;

	return idx;
}

static int put_free_slot(struct evli_mq *mq, unsigned int idx)
{
	bool was_empty;

	__evl_ring_enqueue(get_free_ring(mq), mq->order, idx);

	return post_count(&mq->slots, &was_empty);
}

static void fire_notify(struct evli_mq *mq)
{
	struct __evl_mq_header *hdr = get_header(mq);
	__u32 state = MQ_NOTIFY_ARMED, target, flags;
	__u64 value;
	int signo;

	if (atomic_read(&hdr->notify_state) != MQ_NOTIFY_ARMED)
		return;

	if (!atomic_try_cmpxchg(&hdr->notify_state, &state, MQ_NOTIFY_BUSY))
		return;

	target = hdr->notify_target;
	signo = hdr->notify_signo;
	value = hdr->notify_value;
	flags = hdr->notify_flags;
	atomic_set(&hdr->notify_state, MQ_NOTIFY_IDLE);

	if (signo)
		evli_sigsend(target, signo, SI_MESGQ, value, flags);
}

/*
 * Sending is simple: we allocate a free slot for sending, possibly
 * waiting for it, then we publish the data by posting its index to
 * the busy ring holding messages of the given priority.
 */
int evli_send_mq(struct evli_mq *mq,
		const void *buf, size_t len, unsigned int prio,
		const struct timespec *timeout, int flags)
{
	struct __evl_mq_slot *slot;
	unsigned int idx;
	bool was_empty;
	int ret;

	if (mq->accmode == O_RDONLY)
		return -EBADF;

	if (len > mq->msgsize)
		return -EMSGSIZE;

	if (prio >= EVLI_MQ_PRIO_MAX)
		return -EINVAL;

	ret = check_caller(mq, flags);
	if (ret)
		return ret;

	ret = wait_count(mq, &mq->slots, EVL_DEPIOC_WAIT_SLOT,
			timeout, flags);
	if (ret)
		return ret;

	idx = get_free_slot(mq);
	slot = get_slot(mq, idx);
	atomic_set(&slot->owner, get_owner_tag());
	memcpy(slot->data, buf, len);
	slot->size = len;
	atomic_set(&slot->owner, 0);
	push_msg(mq, idx, prio);

	ret = post_count(&mq->items, &was_empty);
	if (ret)
		return ret;

	if (was_empty)
		fire_notify(mq);

	return 0;
}

/*
 * Receiving is even simpler: we wait for a message to appear in any
 * busy ring, we claim it, then we release the consumed slot to the
 * global free list.
 */
ssize_t evli_receive_mq(struct evli_mq *mq,
			void *buf, size_t len, unsigned int *prio,
			const struct timespec *timeout, int flags)
{
	struct __evl_mq_slot *slot;
	unsigned int idx, level;
	size_t size;
	int ret;

	if (mq->accmode == O_WRONLY)
		return -EBADF;

	if (len < mq->msgsize)
		return -EMSGSIZE;

	ret = check_caller(mq, flags);
	if (ret)
		return ret;

	ret = wait_count(mq, &mq->items, EVL_DEPIOC_WAIT_ITEM,
			timeout, flags);
	if (ret)
		return ret;

	level = pull_msg(mq, &idx);
	slot = get_slot(mq, idx);
	atomic_set(&slot->owner, get_owner_tag());
	size = slot->size;
	if (size > mq->msgsize)
		size = mq->msgsize;
	memcpy(buf, slot->data, size);
	atomic_set(&slot->owner, 0);
	ret = put_free_slot(mq, idx);
	if (ret)
		return ret;

	if (prio)
		*prio = level;

	return size;
}

int evli_get_mq_count(struct evli_mq *mq)
{
	int count = (int)evli_monitor_value(&mq->items);

	return count < 0 ? 0 : count;
}

static bool is_stale_process(pid_t pid)
{
	return kill(pid, 0) && errno == ESRCH;
}

static bool is_stale_owner(__u32 tag)
{
	int ret;

	if (tag & MQ_PID_TAG)
		return is_stale_process(tag & ~MQ_PID_TAG);

	/* Check owner for existence (signal 0). */
	ret = evli_sigsend(tag, 0, SI_USER, 0, 0);

	return ret == -EINVAL || ret == -ESTALE;
}

int evli_set_mq_notify(struct evli_mq *mq,
		fundle_t target, int signo,
		__u64 value, int sigflags)
{
	struct __evl_mq_header *hdr = get_header(mq);
	__u32 state = MQ_NOTIFY_IDLE;
	pid_t pid = getpid();

	if (!atomic_try_cmpxchg(&hdr->notify_state, &state,
					MQ_NOTIFY_BUSY)) {
		/* Take over a registration left by a dead process. */
		if (state != MQ_NOTIFY_ARMED ||
			hdr->notify_pid == (__u32)pid ||
			!is_stale_process(hdr->notify_pid))
			return -EBUSY;
		if (!atomic_try_cmpxchg(&hdr->notify_state, &state,
						MQ_NOTIFY_BUSY))
			return -EBUSY;
	}

	hdr->notify_pid = pid;
	hdr->notify_target = target;
	hdr->notify_signo = signo;
	hdr->notify_value = value;
	hdr->notify_flags = sigflags;
	atomic_set(&hdr->notify_state, MQ_NOTIFY_ARMED);

	return 0;
}

int evli_clear_mq_notify(struct evli_mq *mq)
{
	struct __evl_mq_header *hdr = get_header(mq);
	__u32 state = MQ_NOTIFY_ARMED;

	if (atomic_read(&hdr->notify_state) == MQ_NOTIFY_ARMED &&
		hdr->notify_pid == (__u32)getpid())
		atomic_try_cmpxchg(&hdr->notify_state, &state,
				MQ_NOTIFY_IDLE);

	return 0;
}

/*
 * Collect and release the slots allocated by threads who died while
 * sending or receiving. This is best effort only: we cannot recover a
 * slot allocated by a thread who did not live long enough to tag it
 * afterwards.
 */
static void sweep_slots(struct evli_mq *mq)
{
	struct __evl_mq_slot *slot;
	unsigned int n;
	__u32 tag;

	for (n = 0; n < mq->maxmsg; n++) {
		slot = get_slot(mq, n);
		tag = atomic_read(&slot->owner);
		if (tag == 0 || !is_stale_owner(tag))
			continue;
		if (atomic_try_cmpxchg(&slot->owner, &tag, 0))
			put_free_slot(mq, n);
	}
}

void evli_detach_mq(struct evli_mq *mq)
{
	evli_clear_mq_notify(mq);
	sweep_slots(mq);
	munmap(mq->base, mq->size);
	mq->base = NULL;
}
