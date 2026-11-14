/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <fcntl.h>
#include <cobalt/mqueue.h>

int main(int argc, char *argv[])
{
	struct mq_attr attr, oattr;
	struct timespec timeout;
	struct sigevent sev;
	unsigned int prio;
	char buf[64];
	mqd_t mqd;

	attr.mq_maxmsg = 4;
	attr.mq_msgsize = sizeof(buf);
	mqd = __EVL(mq_open)("/mq", O_RDWR|O_CREAT, 0600, &attr);
	__EVL(mq_send)(mqd, buf, sizeof(buf), 1);
	__EVL(mq_receive)(mqd, buf, sizeof(buf), &prio);
	clock_gettime(CLOCK_REALTIME, &timeout);
	__EVL(mq_timedsend)(mqd, buf, sizeof(buf), 1, &timeout);
	__EVL(mq_timedreceive)(mqd, buf, sizeof(buf), &prio, &timeout);
	__EVL(mq_getattr)(mqd, &attr);
	__EVL(mq_setattr)(mqd, &attr, &oattr);
	sev.sigev_notify = SIGEV_NONE;
	__EVL(mq_notify)(mqd, &sev);
	__EVL(mq_close)(mqd);
	__EVL(mq_unlink)("/mq");

	return 0;
}
