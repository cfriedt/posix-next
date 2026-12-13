/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <sys/mman.h>
#include <sys/resource.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

/* RLIMIT_AS is in force on mmap() at once */
static void setrlimit_as_mmap(size_t page)
{
	void *p;

	p = mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	zassert_not_equal(p, MAP_FAILED, "errno %d", errno);
	/* the mapping that would cross the limit fails whole */
	errno = 0;
	zassert_equal(mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0),
		      MAP_FAILED);
	zassert_equal(errno, ENOMEM);
	zassert_ok(munmap(p, page));
}

/* RLIMIT_AS is the process's own: set within the hard limit */
static void setrlimit_as(void)
{
	const size_t page = CONFIG_POSIX_PAGE_SIZE;
	struct rlimit was, rl, got;

	zassert_ok(getrlimit(RLIMIT_AS, &was));
	rl = was;
	rl.rlim_cur = 2 * page;
	zassert_ok(setrlimit(RLIMIT_AS, &rl), "errno %d", errno);
	zassert_ok(getrlimit(RLIMIT_AS, &got));
	zassert_equal(got.rlim_cur, 2 * page);
	zassert_equal(got.rlim_max, was.rlim_max);
	/* a user thread's mapping needs a protection region of its own: an MPU has none to spare */
	if (IS_ENABLED(CONFIG_MMU) || !k_is_user_context()) {
		setrlimit_as_mmap(page);
	}
	/* the hard limit is lowered, never raised: an infinite one has nowhere to go */
	if (was.rlim_max != RLIM_INFINITY) {
		rl.rlim_max = was.rlim_max + 1;
		rl.rlim_cur = rl.rlim_max;
		errno = 0;
		zassert_equal(setrlimit(RLIMIT_AS, &rl), -1);
		zassert_equal(errno, EPERM);
	}
	zassert_ok(setrlimit(RLIMIT_AS, &was));
}

ZTEST_USER(xsi_multi_process, test_setrlimit)
{
	struct rlimit rl;
	struct rlimit bad;

	zassert_ok(getrlimit(RLIMIT_NOFILE, &rl));

	/* the current limits are accepted as they are */
	zassert_ok(setrlimit(RLIMIT_NOFILE, &rl));

	/* a soft limit above the hard limit is no limit */
	if (rl.rlim_max != RLIM_INFINITY) {
		bad = rl;
		bad.rlim_cur = bad.rlim_max + 1;
		errno = 0;
		zassert_equal(setrlimit(RLIMIT_NOFILE, &bad), -1);
		zassert_equal(errno, EINVAL);
	}

	errno = 0;
	zassert_equal(setrlimit(-1, &rl), -1);
	zassert_equal(errno, EINVAL);

	if (!IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		/* the limits are the build's: a change, up or down, is refused */
		bad = rl;
		bad.rlim_cur = rl.rlim_cur - 1;
		errno = 0;
		zassert_equal(setrlimit(RLIMIT_NOFILE, &bad), -1);
		zassert_equal(errno, EPERM);
		bad = rl;
		bad.rlim_max = rl.rlim_max + 1;
		bad.rlim_cur = bad.rlim_max;
		errno = 0;
		zassert_equal(setrlimit(RLIMIT_NOFILE, &bad), -1);
		zassert_equal(errno, EPERM);
		/* and what it refused is still in force */
		zassert_ok(getrlimit(RLIMIT_NOFILE, &bad));
		zassert_equal(bad.rlim_cur, rl.rlim_cur);
		zassert_equal(bad.rlim_max, rl.rlim_max);
	}

	/* the host's RLIMIT_AS is the host process's: not lowered from a test */
	if (!IS_ENABLED(CONFIG_NATIVE_LIBC) && IS_ENABLED(CONFIG_ZVFS_RLIMIT_AS) &&
	    IS_ENABLED(CONFIG_POSIX_MAPPED_FILES)) {
		setrlimit_as();
	}
}
