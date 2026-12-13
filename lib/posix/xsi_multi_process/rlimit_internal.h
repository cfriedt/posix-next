/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_LIB_POSIX_XSI_MULTI_PROCESS_RLIMIT_INTERNAL_H_
#define ZEPHYR_LIB_POSIX_XSI_MULTI_PROCESS_RLIMIT_INTERNAL_H_

#include <stdint.h>
#include <sys/resource.h>

#include <zephyr/sys/zvfs.h>

int z_posix_rlimit(int resource, struct rlimit *rl);

static inline rlim_t rlim_from_zvfs(size_t limit)
{
	return (limit == ZVFS_RLIM_INFINITY) ? RLIM_INFINITY : (rlim_t)limit;
}

static inline size_t rlim_to_zvfs(rlim_t limit)
{
	/* a limit the address space cannot reach is no limit */
	return (limit >= (rlim_t)SIZE_MAX) ? ZVFS_RLIM_INFINITY : (size_t)limit;
}

#endif /* ZEPHYR_LIB_POSIX_XSI_MULTI_PROCESS_RLIMIT_INTERNAL_H_ */
