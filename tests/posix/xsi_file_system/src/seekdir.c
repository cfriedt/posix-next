/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "xsi_file_system_tests.h"

#include <dirent.h>
#include <string.h>

ZTEST_USER(xsi_file_system, test_seekdir)
{
	char first[ZVFS_NAME_MAX + 1];
	char second[ZVFS_NAME_MAX + 1];
	long at_first;
	long at_second;
	long at_end;
	const char *name;
	DIR *d = tfs_opendir(TEST_DIR);

	zassert_not_null(d);

	/* the positions telldir() reports, before each entry and at the end */
	at_first = telldir(d);
	name = tfs_readdir(d);
	zassert_not_null(name);
	strcpy(first, name);
	at_second = telldir(d);
	name = tfs_readdir(d);
	zassert_not_null(name);
	strcpy(second, name);
	at_end = telldir(d);
	zassert_is_null(tfs_readdir(d));

	/* back to a reported position, then forward again; past the end reads nothing */
	seekdir(d, at_first);
	name = tfs_readdir(d);
	zassert_not_null(name);
	zassert_str_equal(name, first);
	seekdir(d, at_second);
	name = tfs_readdir(d);
	zassert_not_null(name);
	zassert_str_equal(name, second);
	seekdir(d, at_first);
	seekdir(d, at_end);
	zassert_is_null(tfs_readdir(d));
	zassert_ok(tfs_closedir(d));

	/* no stream: nothing happens */
	IF_NOT_NATIVE_LIBC(seekdir(NULL, 0);)
}
