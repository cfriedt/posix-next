/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>
#include <sys/types.h>
#include <sys/uio.h>

#include <zephyr/sys/fdtable.h>
#include <zephyr/sys/zvfs.h>
#include <zephyr/toolchain.h>

/* the ZVFS element is the POSIX one by layout, so the array is handed over as it is */
BUILD_ASSERT(sizeof(struct iovec) == sizeof(struct zvfs_iovec));
BUILD_ASSERT(offsetof(struct iovec, iov_base) == offsetof(struct zvfs_iovec, iov_base));
BUILD_ASSERT(offsetof(struct iovec, iov_len) == offsetof(struct zvfs_iovec, iov_len));

ssize_t writev(int fildes, const struct iovec *iov, int iovcnt)
{
	return zvfs_writev(fildes, (const struct zvfs_iovec *)iov, iovcnt);
}
