/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "posix_clock.h"

#include <errno.h>
#include <time.h>

#include <zephyr/sys/clock.h>
#include <zephyr/sys/timeutil.h>

int clock_nanosleep(clockid_t clock_id, int flags, const struct timespec *rqtp,
		    struct timespec *rmtp)
{
	int ret;

	if ((flags & ~TIMER_ABSTIME) != 0) {
		return EINVAL;
	}

	if ((rqtp == NULL) || (rqtp->tv_sec < 0) || !timespec_is_valid(rqtp)) {
		return EINVAL;
	}

	ret = sys_clock_nanosleep(sys_clock_from_clockid((int)clock_id), flags, rqtp, rmtp);
	if (ret < 0) {
		return -ret;
	}

	return 0;
}
