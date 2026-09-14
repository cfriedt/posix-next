/*
 * Copyright (c) 2017 Intel Corporation
 * Copyright (c) 2023 Meta
 * Copyright (c) 2025, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "posix_internal.h"

#include <pthread.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/condvar.h>
#include <zephyr/sys/elastipool.h>
#include <zephyr/sys/mutex.h>
#include <zephyr/sys/sem.h>

struct posix_barrier {
	struct sys_mutex mutex;
	struct sys_condvar cond;
	uint32_t max;
	uint32_t count;
	uint32_t cycle;
	uint32_t inside;
};

struct posix_barrierattr {
	uint32_t pshared;
};
BUILD_ASSERT(sizeof(struct posix_barrierattr) <= sizeof(pthread_barrierattr_t));
BUILD_ASSERT(__alignof__(struct posix_barrierattr) <= __alignof__(pthread_barrierattr_t));

static SYS_SEM_DEFINE(posix_barrier_lock, 1, 1);
static struct posix_barrier posix_barrier_pool_storage[CONFIG_MAX_PTHREAD_BARRIER_COUNT];
SYS_ELASTIPOOL_DEFINE_ADVANCED(posix_barrier_pool, sizeof(struct posix_barrier),
			       __alignof(struct posix_barrier), CONFIG_MAX_PTHREAD_BARRIER_COUNT,
			       CONFIG_MAX_PTHREAD_BARRIER_COUNT, NULL, posix_barrier_pool_storage,
			       static);

int pthread_barrier_wait(pthread_barrier_t *b)
{
	int ret;
	int err;
	uint32_t cycle;
	struct posix_barrier *bar;

	bar = posix_get_pool_obj(&posix_barrier_pool, &posix_barrier_lock, *b);
	if (bar == NULL) {
		return EINVAL;
	}

	err = sys_mutex_lock(&bar->mutex, K_FOREVER);
	__ASSERT_NO_MSG(err == 0);

	++bar->inside;
	cycle = bar->cycle;

	if (++bar->count == bar->max) {
		bar->cycle++;
		bar->count = 0;
		ret = PTHREAD_BARRIER_SERIAL_THREAD;
		err = sys_condvar_broadcast(&bar->cond);
		__ASSERT_NO_MSG(err == 0);

		goto unlock;
	}

	while (cycle == bar->cycle) {
		err = sys_condvar_wait(&bar->cond, &bar->mutex, K_FOREVER);
		__ASSERT_NO_MSG(err == 0);
	}

	ret = 0;

unlock:
	if (--bar->inside == 0) {
		err = sys_condvar_signal(&bar->cond);
		__ASSERT_NO_MSG(err == 0);
	}

	err = sys_mutex_unlock(&bar->mutex);
	__ASSERT_NO_MSG(err == 0);

	return ret;
}

int pthread_barrier_init(pthread_barrier_t *b, const pthread_barrierattr_t *attr,
			 unsigned int count)
{
	int err = -EAGAIN;
	struct posix_barrier *bar = NULL;

	if (count == 0) {
		return EINVAL;
	}

	SYS_SEM_LOCK(&posix_barrier_lock) {
		err = sys_elastipool_alloc(&posix_barrier_pool, (void **)&bar);
	}
	if (err < 0) {
		return ENOMEM;
	}

	(void)sys_mutex_init_ext(&bar->mutex, K_MUTEX_NORMAL);
	sys_condvar_init(&bar->cond);

	bar->max = count;
	bar->count = 0;
	bar->cycle = 0;
	bar->inside = 0;

	*b = (pthread_barrier_t)(uintptr_t)bar;

	return 0;
}

int pthread_barrier_destroy(pthread_barrier_t *b)
{
	int err;
	int ret = EINVAL;
	struct posix_barrier *bar;

	bar = posix_get_pool_obj(&posix_barrier_pool, &posix_barrier_lock, *b);
	if (bar == NULL) {
		return EINVAL;
	}

	err = sys_mutex_lock(&bar->mutex, K_FOREVER);
	__ASSERT_NO_MSG(err == 0);

	/* threads released by the last trip may not have left pthread_barrier_wait() yet */
	while (bar->count == 0 && bar->inside > 0) {
		err = sys_condvar_broadcast(&bar->cond);
		__ASSERT_NO_MSG(err == 0);
		err = sys_condvar_wait(&bar->cond, &bar->mutex, K_FOREVER);
		__ASSERT_NO_MSG(err == 0);
	}

	ret = (bar->count > 0) ? EBUSY : 0;

	err = sys_mutex_unlock(&bar->mutex);
	__ASSERT_NO_MSG(err == 0);

	if (ret != 0) {
		return ret;
	}

	(void)sys_condvar_destroy(&bar->cond);
	(void)sys_mutex_destroy(&bar->mutex);

	SYS_SEM_LOCK(&posix_barrier_lock) {
		ret = sys_elastipool_free(&posix_barrier_pool, (void *)bar);
		if (ret < 0) {
			ret = -ret;
		}
	}

	if (ret == 0) {
		*b = -1;
	}

	return ret;
}

int pthread_barrierattr_init(pthread_barrierattr_t *attr)
{
	__ASSERT_NO_MSG(attr != NULL);
	struct posix_barrierattr *_attr = (struct posix_barrierattr *)attr;

	_attr->pshared = PTHREAD_PROCESS_PRIVATE;

	return 0;
}

#if defined(_POSIX_THREAD_PROCESS_SHARED)
int pthread_barrierattr_setpshared(pthread_barrierattr_t *attr, int pshared)
{
	__ASSERT_NO_MSG(attr != NULL);
	struct posix_barrierattr *_attr = (struct posix_barrierattr *)attr;

	if (pshared != PTHREAD_PROCESS_PRIVATE && pshared != PTHREAD_PROCESS_SHARED) {
		return -EINVAL;
	}

	_attr->pshared = pshared;
	return 0;
}

int pthread_barrierattr_getpshared(const pthread_barrierattr_t *ZRESTRICT attr,
				   int *ZRESTRICT pshared)
{
	__ASSERT_NO_MSG(attr != NULL);
	const struct posix_barrierattr *_attr = (const struct posix_barrierattr *)attr;

	*pshared = _attr->pshared;

	return 0;
}
#endif

int pthread_barrierattr_destroy(pthread_barrierattr_t *attr)
{
	ARG_UNUSED(attr);

	return 0;
}
