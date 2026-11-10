/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "xsi_file_system_tests.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

ZTEST_USER(xsi_file_system, test_sync)
{
	bool fifo = false;
	bool regular = false;
	off_t size = 0;
	int fd = tfs_create(TEST_SCRATCH);

	zassert_true(fd >= 0, "errno %d", errno);
	zassert_equal(tfs_write(fd, TEST_CONTENT, strlen(TEST_CONTENT)), strlen(TEST_CONTENT));

	/* the buffered write reaches the file; errno is left alone */
	errno = 0;
	sync();
	zassert_equal(errno, 0);
	zassert_ok(tfs_stat(TEST_SCRATCH, &fifo, &regular, &size));
	zassert_equal(size, (off_t)strlen(TEST_CONTENT));

	zassert_ok(tfs_close(fd));
	zassert_ok(tfs_unlink(TEST_SCRATCH));

	/* nothing open: nothing to do */
	sync();
}
