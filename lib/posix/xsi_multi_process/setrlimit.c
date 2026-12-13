/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "rlimit_internal.h"

#include <errno.h>
#include <stddef.h>
#include <sys/resource.h>

#include <zephyr/kernel.h>

int setrlimit(int resource, const struct rlimit *rlp)
{
	struct rlimit rl;
	int ret;

	if (rlp == NULL) {
		errno = EINVAL;
		return -1;
	}

	ret = z_posix_rlimit(resource, &rl);
	if (ret < 0) {
		errno = -ret;
		return -1;
	}

	if (rlp->rlim_cur > rlp->rlim_max) {
		errno = EINVAL;
		return -1;
	}

	if ((resource == RLIMIT_AS) && IS_ENABLED(CONFIG_ZVFS_RLIMIT_AS)) {
		struct zvfs_rlimit as = {
			.cur = rlim_to_zvfs(rlp->rlim_cur),
			.max = rlim_to_zvfs(rlp->rlim_max),
		};

		/* the process's own: lowered freely, the hard limit never raised (EPERM) */
		return zvfs_setrlimit(ZVFS_RLIMIT_AS, &as);
	}

	/* the other limits are the build's: the current ones are accepted, any change is refused */
	if ((rlp->rlim_cur != rl.rlim_cur) || (rlp->rlim_max != rl.rlim_max)) {
		errno = EPERM;
		return -1;
	}

	return 0;
}
