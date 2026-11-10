/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "xsi_file_system_tests.h"

#include <dirent.h>
#include <errno.h>

ZTEST_USER(xsi_file_system, test_telldir)
{
	long start;
	long after_one;
	DIR *d = tfs_opendir(TEST_DIR);

	zassert_not_null(d);

	/* the position moves with the entries read; a rewind takes it back to the start */
	start = telldir(d);
	zassert_not_null(tfs_readdir(d));
	after_one = telldir(d);
	zassert_not_equal(after_one, start);
	zassert_not_null(tfs_readdir(d));
	zassert_not_equal(telldir(d), after_one);
	zassert_ok(tfs_rewinddir(d));
	zassert_equal(telldir(d), start);
	zassert_ok(tfs_closedir(d));

	IF_NOT_NATIVE_LIBC({
		errno = 0;
		zassert_equal(telldir(NULL), -1);
		zassert_equal(errno, EBADF);
	})
}
