/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <fmtmsg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>

#include <zephyr/ztest.h>

#define MSG "hello world"
#define MSG_LEN (sizeof(MSG) - 1)

/* a read of two elements out of one write: the data lands across them in order */
static void readv_scatter(void)
{
	int p[2];
	char a[5] = {0};
	char b[7] = {0};
	struct iovec iov[] = {
		{.iov_base = a, .iov_len = sizeof(a)},
		{.iov_base = b, .iov_len = sizeof(b) - 1},
	};

	zassert_ok(pipe(p));
	zassert_equal(write(p[1], MSG, MSG_LEN), MSG_LEN);
	zassert_equal(readv(p[0], iov, 2), MSG_LEN);
	zassert_mem_equal(a, "hello", 5);
	zassert_str_equal(b, " world");

	/* an empty vector reads nothing and leaves the data in place */
	zassert_equal(write(p[1], "!", 1), 1);
	zassert_equal(readv(p[0], iov, 0), 0);
	zassert_equal(readv(p[0], iov, 1), 1);
	zassert_equal(a[0], '!');

	zassert_ok(close(p[0]));
	zassert_ok(close(p[1]));
}

static void readv_errors(void)
{
	int p[2];
	char a[4];
	struct iovec iov = {.iov_base = a, .iov_len = sizeof(a)};
	/* a count the compiler cannot see is negative */
	volatile int negative = -1;

	zassert_ok(pipe(p));
	zassert_equal(readv(p[0], &iov, negative), -1);
	zassert_equal(errno, EINVAL);
	{
		/* one element past IOV_MAX: refused, not a read that waits on the empty pipe */
		long iov_max = sysconf(_SC_IOV_MAX);
		struct iovec many[iov_max + 1];

		zassert_true(iov_max > 0);
		for (size_t i = 0; i < ARRAY_SIZE(many); i++) {
			many[i] = iov;
		}
		zassert_equal(readv(p[0], many, ARRAY_SIZE(many)), -1);
		zassert_equal(errno, EINVAL);
	}
	zassert_ok(close(p[0]));
	zassert_ok(close(p[1]));
	zassert_equal(readv(p[0], &iov, 1), -1);
	zassert_equal(errno, EBADF);
}

ZTEST_USER(xsi_device_io, test_readv)
{
	readv_scatter();
	readv_errors();
}

/* a write of two elements arrives as one piece, read back whole */
static void writev_gather(void)
{
	int p[2];
	char hello[] = "hello";
	char world[] = " world";
	char out[32] = {0};
	struct iovec iov[] = {
		{.iov_base = hello, .iov_len = 5},
		{.iov_base = world, .iov_len = 6},
	};

	zassert_ok(pipe(p));
	zassert_equal(writev(p[1], iov, 2), MSG_LEN);
	zassert_equal(read(p[0], out, sizeof(out)), MSG_LEN);
	zassert_str_equal(out, MSG);

	zassert_equal(writev(p[1], iov, 0), 0);
	zassert_equal(writev(p[1], iov, 1), 5);
	zassert_equal(read(p[0], out, sizeof(out)), 5);

	zassert_ok(close(p[0]));
	zassert_ok(close(p[1]));
}

static void writev_errors(void)
{
	int p[2];
	char a[4] = "abc";
	struct iovec iov = {.iov_base = a, .iov_len = 3};
	volatile int negative = -1;

	zassert_ok(pipe(p));
	zassert_equal(writev(p[1], &iov, negative), -1);
	zassert_equal(errno, EINVAL);
	zassert_ok(close(p[0]));
	zassert_ok(close(p[1]));
	zassert_equal(writev(p[1], &iov, 1), -1);
	zassert_equal(errno, EBADF);
}

ZTEST_USER(xsi_device_io, test_writev)
{
	writev_gather();
	writev_errors();
}

ZTEST_USER(xsi_device_io, test_fmtmsg)
{
	const long class = MM_PRINT | MM_UTIL | MM_SOFT | MM_RECOVER;

	/* the whole message, then each of the displays, then nothing to display */
	zassert_equal(fmtmsg(class, "UX:xsi_device_io", MM_ERROR, "a condition to report",
			     "nothing, this is a test", "UX:xsi_device_io:001"),
		      MM_OK);
	zassert_equal(fmtmsg(MM_CONSOLE | MM_OPSYS, "UX:xsi_device_io", MM_WARNING,
			     "the console display", MM_NULLACT, MM_NULLTAG),
		      MM_OK);
	zassert_equal(fmtmsg(MM_NULLMC, "UX:xsi_device_io", MM_INFO, "never displayed", MM_NULLACT,
			     MM_NULLTAG),
		      MM_OK);
	zassert_equal(fmtmsg(MM_PRINT, MM_NULLLBL, MM_NOSEV, MM_NULLTXT, MM_NULLACT, MM_NULLTAG),
		      MM_OK);

	/* MSGVERB selects the components; an unknown one selects them all */
	zassert_ok(setenv("MSGVERB", "text:tag", 1));
	zassert_equal(fmtmsg(class, "UX:xsi_device_io", MM_HALT, "text and tag only",
			     "not shown", "UX:xsi_device_io:002"),
		      MM_OK);
	zassert_ok(setenv("MSGVERB", "nonsense", 1));
	zassert_equal(fmtmsg(class, "UX:xsi_device_io", MM_INFO, "the whole message again",
			     "nothing", "UX:xsi_device_io:003"),
		      MM_OK);
	zassert_ok(unsetenv("MSGVERB"));
}

ZTEST_SUITE(xsi_device_io, NULL, NULL, NULL, NULL, NULL);
