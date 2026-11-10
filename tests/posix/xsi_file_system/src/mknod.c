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

	/*
	 * A character special file names a device by Linux's numbers (null is 1, 3), and an open
	 * of it reaches the device; no block special files exist to make. The host makes both.
	 */
	IF_NOT_NATIVE_LIBC({
		struct zvfs_stat st;
		char c;
		int fd;

		zassert_ok(mknod(TEST_SCRATCH, S_IFCHR | 0666, (1 << 8) | 3));
		zassert_ok(zvfs_stat(TEST_SCRATCH, &st));
		zassert_equal(st.mode & ZVFS_MODE_IFMT, ZVFS_MODE_IFCHR, "0%o", st.mode);
		zassert_equal(st.rdev, (1 << 8) | 3, "0x%x", st.rdev);
		fd = tfs_open(TEST_SCRATCH);
		zassert_true(fd >= 0, "errno %d", errno);
		zassert_equal(zvfs_read(fd, &c, 1), 0);
		zassert_equal(tfs_write(fd, "x", 1), 1);
		zassert_ok(tfs_close(fd));
		zassert_ok(tfs_unlink(TEST_SCRATCH));

		errno = 0;
		zassert_equal(mknod(TEST_SCRATCH, S_IFBLK | 0644, 0), -1);
		zassert_equal(errno, EINVAL);
	})

	errno = 0;
	zassert_equal(mknod(TEST_NOENT "/x", S_IFREG | 0644, 0), -1);
	zassert_equal(errno, ENOENT);
}
