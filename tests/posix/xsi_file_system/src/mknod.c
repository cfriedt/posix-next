/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "xsi_file_system_tests.h"

#include <errno.h>
#include <sys/stat.h>

ZTEST_USER(xsi_file_system, test_mknod)
{
	bool fifo = false;
	bool regular = false;
	off_t size = 0;

	zassert_ok(mknod(TEST_SCRATCH, S_IFIFO | 0644, 0));
	zassert_ok(tfs_stat(TEST_SCRATCH, &fifo, &regular, NULL));
	zassert_true(fifo);
	errno = 0;
	zassert_equal(mknod(TEST_SCRATCH, S_IFIFO | 0644, 0), -1);
	zassert_equal(errno, EEXIST);
	zassert_ok(tfs_unlink(TEST_SCRATCH));

	/* a regular file, empty; no type at all is a regular file too */
	zassert_ok(mknod(TEST_SCRATCH, S_IFREG | 0644, 0));
	zassert_ok(tfs_stat(TEST_SCRATCH, &fifo, &regular, &size));
	zassert_true(regular);
	zassert_equal(size, 0);
	zassert_ok(tfs_unlink(TEST_SCRATCH));
	zassert_ok(mknod(TEST_SCRATCH, 0644, 0));
	zassert_ok(tfs_stat(TEST_SCRATCH, &fifo, &regular, NULL));
	zassert_true(regular);
	zassert_ok(tfs_unlink(TEST_SCRATCH));

	/* no device special files exist to make; the host makes them */
	IF_NOT_NATIVE_LIBC({
		errno = 0;
		zassert_equal(mknod(TEST_SCRATCH, S_IFCHR | 0644, 0), -1);
		zassert_equal(errno, EINVAL);
	})

	errno = 0;
	zassert_equal(mknod(TEST_NOENT "/x", S_IFREG | 0644, 0), -1);
	zassert_equal(errno, ENOENT);
}
